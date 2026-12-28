#!/usr/bin/env sh
# Build each theory research paper under theory/ with XeLaTeX, into build/theory/<research_paper>/.
#
#   Usage:  sh utils/maint/texbuild/build_theory.sh [<research_paper> ...]
#
# Two passes, because the first pass writes the table of contents and the second reads it. The engine
# is xelatex and not pdflatex. These research papers quote Salishan orthography, IPA and Greek, and
# pdflatex stops with a fatal error on the first Greek character that it meets. It is xelatex and not
# lualatex because arXiv runs xelatex and does not run lualatex. A local build on another engine than
# the archive's proves nothing about the archive's.
#
# Each output lands under build/, and one file goes beside the source. A research paper that builds
# clean gets a copy of its PDF next to its main.tex, named after its directory. The PDF of
# theory/theory/delta_null is theory/theory/delta_null/delta_null.pdf. A paper that fails, or that drops
# a glyph, leaves the PDF beside its source as it was. A paper with a generate.sh beside its main.tex
# runs it first, and its files go where it puts them.
#
# With THEORY_GENERATE=0 no generate.sh runs, and the paper takes its files as they are. The pre-commit
# hook calls this with THEORY_GENERATE=0.
#
# The engine reports an absent glyph as "Missing character", and is otherwise silent. The PDF loses the
# character, and the run still succeeds. This script counts them, and fails when any research paper
# drops one. A research paper about a language that drops a character of it is wrong.

set -e

ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
MIKTEX="/c/Users/Douglas/AppData/Local/Programs/MiKTeX/miktex/bin/x64"
if [ -d "$MIKTEX" ]; then
    PATH="$MIKTEX:$PATH"
    export PATH
fi

# Each directory under theory/ with a main.tex. A new research paper builds once it exists.
if [ $# -gt 0 ]; then
    RESEARCH_PAPERS=$*
else
    # Two depths, because a research paper sits on a shelf and may sit under a subject directory too.
    # The majority sit at theory/<shelf>/<research_paper>/, and the cryptography one sits at
    # theory/theory/<subject>/<research_paper>/. The shelves are theory/, workbooks/ and
    # thought_experiments/. The loop keeps the path below theory/, and not the basename, since the loop
    # below joins that back onto $ROOT.
    RESEARCH_PAPERS=$(for one in "$ROOT"/theory/*/*/main.tex "$ROOT"/theory/*/*/*/main.tex; do
        [ -f "$one" ] || continue
        one_dir=$(dirname "$one")
        echo "${one_dir#"$ROOT"/theory/}"
    done)
fi
STATUS=0

# Each paper builds apart from the others, and the script calls itself with THEORY_LANE=1 for one paper. LANES papers
# build at the same time. A generate.sh measures, and thus a run that calls it takes one paper at a time.
if [ "${THEORY_LANE:-0}" = 1 ]; then
    LANES=0
elif [ "${THEORY_GENERATE:-1}" != 0 ]; then
    LANES=1
else
    LANES=$(( $(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2) / 2 ))
    [ "$LANES" -ge 1 ] || LANES=1
fi

# The chapters of a research paper come from the markdown beside them (theory_tex.py) before any paper
# goes to the engine, with THEORY_GENERATE or not. The markdown is the source, and a chapter not written from it
# says what the markdown no longer says.
if [ "$LANES" -gt 0 ] && ! python "$ROOT/utils/maint/texbuild/theory_tex.py"; then
    echo "  theory_tex.py failed, and no chapter is written from its markdown"
    exit 1
fi

# the lines of one paper come out together, after its build
if [ "$LANES" -gt 0 ]; then
    export THEORY_LANE=1
    # shellcheck disable=SC2016
    printf '%s\n' $RESEARCH_PAPERS | xargs -P "$LANES" -n 1 sh -c 'said=$(sh "$0" "$1" 2>&1); code=$?; printf "%s\n" "$said"; exit $code' "$ROOT/utils/maint/texbuild/build_theory.sh"
    exit $?
fi

for research_paper in $RESEARCH_PAPERS; do
    src="$ROOT/theory/$research_paper"
    out="$ROOT/build/theory/$research_paper"
    if [ ! -f "$src/main.tex" ]; then
        echo "  no such research paper: $research_paper"
        STATUS=1
        continue
    fi
    # \include writes each chapter's .aux under the output directory at the chapter's own path,
    # and xelatex does not make the directory.
    mkdir -p "$out/chapters" "$out/frontmatter"
    # A PDF left from an earlier run would read as the output of this run, and the copy would call it
    # clean. Nothing can remove a PDF that another program holds open, and that fails this paper and no
    # other.
    if ! rm -f "$out/main.pdf"; then
        echo "  $research_paper: $out/main.pdf is held open and cannot be replaced"
        STATUS=1
        continue
    fi
    # A paper with measured figures carries a generate.sh beside its main.tex, and it runs before the
    # build of the paper. The paper then takes what the checks measure now. A generator prints
    # "  wrote <path>" for each file that it rewrites, and this shows it. A generator that fails fails
    # its paper.
    if [ -f "$src/generate.sh" ] && [ "${THEORY_GENERATE:-1}" != 0 ]; then
        if ! bash "$src/generate.sh" > "$out/generate.log" 2>&1; then
            echo "  $research_paper: generate.sh failed, see $out/generate.log"
            tail -n 5 "$out/generate.log" | sed "s/^/      /"
            STATUS=1
            continue
        fi
        sed -n 's/^  wrote /      wrote /p' "$out/generate.log"
    fi
    clean=1
    cd "$src"
    for pass in 1 2; do
        if ! xelatex -interaction=nonstopmode -file-line-error \
                -output-directory="$out" main.tex > "$out/pass$pass.log" 2>&1; then
            echo "  $research_paper: xelatex failed on pass $pass, see $out/pass$pass.log"
            grep -m 5 -E "^[^ ]+\.tex:[0-9]+:" "$out/main.log" 2>/dev/null || true
            STATUS=1
            clean=0
        fi
    done

    if [ ! -f "$out/main.pdf" ]; then
        echo "  $research_paper: no PDF produced"
        STATUS=1
        continue
    fi

    # grep -c exits 1 when it counts nothing. The count ignores the exit. A pipe through wc keeps a
    # single number, even when the log is absent.
    dropped=$(grep -c "^Missing character" "$out/main.log" 2>/dev/null | head -n 1)
    dropped=${dropped:-0}
    bytes=$(wc -c < "$out/main.pdf")
    printf "  %-20s %8s bytes, %s dropped glyphs\n" "$research_paper" "$bytes" "$dropped"
    if [ "$dropped" != "0" ]; then
        grep "^Missing character" "$out/main.log" | sed "s/^/      /" | sort -u | head -n 12
        STATUS=1
        clean=0
    fi
    if [ "$clean" = "1" ]; then
        cp "$out/main.pdf" "$src/$(basename "$src").pdf"
    fi
done

exit $STATUS
