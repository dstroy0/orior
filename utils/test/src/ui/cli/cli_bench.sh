#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# cli_bench.sh: the command line's common paths timed. ui/cli/build.sh builds its library, and bench/cli_bench.c
# compiles against it at -O2. The bench reads its corpus from build/cli_test. The corpus holds the C and headers of
# ui/cli/src.
# build/harness/bench/bench.tsv keeps each row that it writes, after the run's stamp and label. Thus a run before a
# change is beside the run after it. The first argument is the label, the second the repeats.
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
CC="${CC:-clang}"
LABEL="${1:-}"
REPEAT="${2:-5}"
source "$TOP/deps/base/includes/program/build_parts/lto_words.sh"

case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) HOST="x86_64-pc-windows-msvc"; SUFFIX=".exe"
                          LIBRARIES=(-lws2_32 -lsynchronization -lsecur32 -lcrypt32 -lshell32 -ladvapi32 -luser32) ;;
    Darwin) HOST="$(uname -m)-apple-darwin"; SUFFIX=""; LIBRARIES=(-lpthread -lm -framework CoreServices -framework Security) ;;
    *) HOST="$(uname -m)-unknown-linux-gnu"; SUFFIX=""; LIBRARIES=(-lpthread -ldl -lm -lrt) ;;
esac
MMGR="$TOP/deps/mmgr"
MMGR_WORDS=(-I "$MMGR/include" -I "$MMGR/src" -I "$TOP/deps/embedded_types/include" -DMMGR_ENABLE_DMA=0
    -DMMGR_ENABLE_EXTRAM=0 -DMMGR_ALIGN_BYTES=32 -DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1
    -DMMGR_CARCER_OWNERS=1024u -include "$TOP/ui/cli/src/cli_owners.h"
    -DMMGR_CARCER_REGIONS=16u -DMMGR_CARCER_REGION_BYTES=4194304u -DMMGR_CARCER_LARGE_REGION_BYTES=68157440u)
for folder in "$TOP/includes" "$TOP"/deps/*/includes; do
    MMGR_WORDS+=(-I "$folder")
done

bash "$TOP/ui/cli/build.sh" library "$HOST" || { echo "bench exit 1"; exit 1; }
CLI_NAME="$(awk -F'\t' '$1 == "cli" { print $2 }' "$TOP/bin_names.tsv")"
LIBRARY="$TOP/build/cli/$HOST/lib$CLI_NAME.a"
RUN="$TOP/build/cli_test"
RETAINED="$TOP/build/harness/bench"
mkdir -p "$RUN" "$RETAINED"

if ! "$CC" "--target=$HOST" -std=c11 -O2 "${LTO_WORDS[@]}" "${LINK_WORDS[@]}" "${MMGR_WORDS[@]}" -o "$RUN/cli_bench$SUFFIX" "$HERE/bench/cli_bench.c" "$HERE/bench/cli_bench_rules.c" "$HERE/bench/cli_bench_files.c" "$LIBRARY" \
    "${LIBRARIES[@]}" > "$RUN/cli_bench.log" 2>&1; then
    echo "  build failed: cli_bench did not compile"
    tail -20 "$RUN/cli_bench.log"
    echo "bench exit 1"
    exit 1
fi

CORPUS="$RUN/bench_corpus.txt"
TREE="$TOP"
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) TREE="$(cygpath -m "$TOP")" ;; esac
(cd "$TOP" && find ui/cli/src -name '*.c' -o -name '*.h' | sort | sed "s|^|$TREE/|") > "$CORPUS"
STAMP="$(date +%Y%m%d-%H%M%S)"
echo "== cli_bench $STAMP $LABEL"
printf 'name\tbytes\tus\tMiB_s\n'
ROWS="$RUN/bench_rows.tsv"
(cd "$RUN" && "./cli_bench$SUFFIX" "$CORPUS" "$TREE" "$REPEAT") > "$ROWS"
CODE=$?
cat "$ROWS"
sed "s|^|$STAMP\t$LABEL\t|" "$ROWS" >> "$RETAINED/bench.tsv"
echo "bench exit $CODE"
