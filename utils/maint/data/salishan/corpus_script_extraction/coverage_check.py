#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Check that each token of the language in a paper reached the file extracted from it.
#
#   Usage:  python maint/data/salishan/corpus_script_extraction/coverage_check.py
#
# A per-paper extractor fits the layout of one paper, and it can miss a section with no word about it.
# Story 3 of the Garcia narratives had other numbers than stories 1 and 2, and came back empty.
# Section 4 of the Matthewson paper fell from thirty-four blocks to two because a footnote marker matched
# a heading. The Alexander story sits in subsections, and a read of the bare numbers returned two
# appendices and none of the narrative. Each one of those was silent.
#
# The check that catches them is a diff. Each token in the source with a character of the language
# should appear in the extraction.
# The count of misses should be zero.
#
# Both sides have to go through the same transformation first, which the first version of this file
# did not do. Some extractors repair the source before they write it. They close the space that the
# PDF put after each combining mark. Two papers had a font that wrote plain characters in place of
# the orthography. A compare of a repaired extraction against an unrepaired source reports each
# correctly repaired word as a hole: 173 false holes in one paper. Thus this file
# applies the repairs to the source lines before it splits either side into tokens.
#
# A lossy repair does no harm while both sides receive it.
#
# What this reports that is not an error: the check counts a token as covered if it appears anywhere
# in the extraction. A form that lives only in a footnote counts wherever the extractor kept it. What
# it reports as an error: a form in prose that no section captures, an unread
# appendix, and a sentence that a splitter dropped.

import io
import os
import re
import subprocess
import sys
import unicodedata

from font_repair import repaired_line
from glyph_names import decoded
from inserted_space import closed_spaces
from line_breaks import joined
from mellesmoen_kye_repair import repaired as mellesmoen_repaired

# An alias, because this file already calls the directory of paper texts PAPERS. An import of the
# config under the same name hid it behind a string that iterated as characters.
from paper_config import PAPERS as EVERY_PAPER
from salish_marking import MARKED, PRACTICAL, unligatured
from salish_unsorted import is_language_token
from space_repair import joined_words


def _repository_root():
    """This repository, as git answers it, and not as a marker directory suggests.

    A marker that the repository makes, such as build/, is absent from a linked worktree and from a
    clone that nobody built. A climb to it can pass this root and land in another checkout whose
    paths look valid. A marker infers the root. Git answers it. The climb below serves only an
    exported tree with no git directory. It looks for src/cu/engine, which the repository tracks and
    each checkout of it holds.

    The call clears the own variables of git first. Inside a hook, GIT_DIR is in the environment.
    A rev-parse that inherits it answers about that repository, and not about the directory of the
    question. It returns the current directory in place of the root.
    """
    start = os.path.dirname(os.path.abspath(__file__))
    environment = dict(os.environ)
    for key in (
        "GIT_DIR",
        "GIT_WORK_TREE",
        "GIT_INDEX_FILE",
        "GIT_PREFIX",
        "GIT_COMMON_DIR",
    ):
        environment.pop(key, None)

    try:
        said = subprocess.check_output(
            ["git", "rev-parse", "--show-toplevel"],
            cwd=start,
            stderr=subprocess.PIPE,
            env=environment,
        )
    except (OSError, subprocess.CalledProcessError):
        said = b""

    top = said.decode("utf-8", "replace").strip()
    if top and os.path.isdir(top):
        return os.path.abspath(top)

    climbed = start
    while (climbed != os.path.dirname(climbed)) and not os.path.isdir(
        os.path.join(climbed, "src", "cu", "engine")
    ):
        climbed = os.path.dirname(climbed)
    return climbed


ROOT = _repository_root()
PAPERS = os.path.join(ROOT, "build", "papers")
CORPORA = os.path.join(ROOT, "build", "corpora")

PAGE = re.compile(r"^===== page (\d+) =====$")

# The span marker a record writes ahead of each run, as T.spoken.transcription: or N.derived.gloss:
MARKER = re.compile(r"\b[TN](?:\.[^:\s{}]*)*:")

# A brace is punctuation on both sides of the comparison. The record delimits a span with them and
# one paper cites a reduplication template written in them. Neither side may retain them.
EDGES = ".,!?;:“”‘’\"'()[]…«»{}"

# A token with any of these is the language. The union of every orthography in the set, since a
# checker that knows one paper's alphabet reports the others as empty.
MARKS = MARKED + PRACTICAL + "̓̔̕ʷ˽"

"""The font substitution that two of these papers needed lives in font_repair.py, and its guarded
form belongs here. The readers apply each substitution inside a language column and the guarded
one everywhere else, and the check has no columns to work from. It takes the guarded form for the
whole source. That leaves an all-caps gloss label and an address alone. Thus INCEPT and
jmlyon@sfu.ca do not count as words of the language, and do not show up as holes.

The cost is that a word like Paks keeps its capital here, and the check does not count it as a
language token at all. The check under-counts by about ten tokens a paper and never invents a hole,
the right direction of error for a measurement."""

# The marks after which the extraction put a space, which the Hall and Phillips reader closes
JOINING = "̴̡̢̧̨̰̱̮̓̕"

# The Lyon extraction ran the first two columns of a word together wherever the segmentation opens
# at the root. It gives ’qwQaylqs√ ’qwQay=lqs where the paper prints a word above its own analysis.
# Both readers split that, and this check splits the source the same way. Without that split, the
# source carries one token that the extraction has no reason to hold. The check then reported 46
# words of one paper as holes, though they sat in the file under their own two names. The reader's
# test: a root marker after a bare word is two columns, and one after morpheme
# separators is a segmentation.
COLUMN = re.compile(r"^([^-=•+√]+)(√.*)$")

# paper, extraction, the repairs that the extractor applied to the source, and the alphabet of the
# language of that paper.
#
# Each one of these had a second copy here until this file read the config. The alphabets were
# literals that copied hand_extraction/papers.py. This check read a paper added to one and not the
# other with the wrong alphabet, and then reported it as fully covered. The file paper_config.py
# describes each paper, and the notes behind each entry are there.
#
# Two of the repair lists still differ from the lists of the oracle check, and neither difference
# was deliberate. The class paper_config.Paper says which and why.
PAIRS = tuple((one.stem, one.record, one.coverage, one.marks) for one in EVERY_PAPER)


def close_spaces(line):
    """Take out the space the extraction inserted between a consonant's mark and the rest of it."""
    out = []
    for symbol in line:
        if (symbol == " ") and out and (out[-1] in JOINING):
            continue
        out.append(symbol)
    return "".join(out)


def font_repaired(line):
    """Apply to this line the substitution of the paper's own reader."""
    return repaired_line(line)


def split_columns(line):
    """Put back the space between two columns the extraction ran together."""
    out = []
    for token in line.split():
        found = COLUMN.match(token)
        if found:
            out.append(found.group(1))
            out.append(found.group(2))
        else:
            out.append(token)
    return " ".join(out)


def vocabulary_beside(target):
    """The word list that a reader wrote out beside its record, if it wrote one.

    A reader that puts words back together publishes the list that it used. A second list built here
    from the same paper was a different one. It joined words that the reader left apart, and then
    reported each one of them as a hole. The call reads the list here, and never builds it again.
    """
    path = target[:-4] + ".words.txt"
    if not os.path.isfile(path):
        return set()
    held = set()
    with open(path, encoding="utf-8", errors="replace") as handle:
        for line in handle:
            if line.startswith("#"):
                continue
            word = line.strip()
            if word:
                held.add(word)
    return held


def prepared(line, repairs, vocabulary=None):
    """One source line put through the same transformation its extractor applied."""
    # Applied to every paper. A ligature is one codepoint for two characters and the readers take
    # them out on the way in. A source that keeps them reports every repaired word as a hole.
    line = unligatured(line)
    if "font" in repairs:
        line = font_repaired(line)
    if "spaces" in repairs:
        line = close_spaces(line)
    if "columns" in repairs:
        line = split_columns(line)
    if "inserted spaces" in repairs:
        line = closed_spaces(line)
    if "mellesmoen" in repairs:
        line = mellesmoen_repaired(line)
    if "glyph names" in repairs:
        line = decoded(line)
    if vocabulary:
        line = joined_words(line, vocabulary)
    return line


def marked_tokens(text, marks=MARKS):
    """Each token with a character of the language, without the punctuation around it.

    The rule salish_unsorted decides what counts as one, and the readers get it there too. Two copies
    of that rule drift apart. A check that counts something that the reader never looks for reports
    holes that no extraction can close.
    """
    held = {}
    for token in text.split():
        plain = token.strip(EDGES)
        if is_language_token(plain, marks):
            held[plain] = held.get(plain, 0) + 1
    return held


def source_tokens(path, repairs, vocabulary=None, marks=MARKS):
    """The language tokens of a paper, with the page of the first sight of each.

    The read is whole where the reader joined words across a line break, because that
    repair does not work a line at a time. Robertson's extraction breaks /ncéweʔ as /n above céweʔ,
    and the reader welds it. A check that read a line at a time reported the visible half
    as a hole that the extraction had no way to hold.
    """
    with open(path, encoding="utf-8", errors="replace") as handle:
        lines = [one.rstrip("\n") for one in handle]
    if "line joins" in repairs:
        lines = joined(lines)[0]

    held = {}
    where = {}
    page = 0
    for line in lines:
        found = PAGE.match(line.strip())
        if found:
            page = int(found.group(1))
            continue
        for token, times in marked_tokens(
            prepared(line, repairs, vocabulary), marks
        ).items():
            held[token] = held.get(token, 0) + times
            where.setdefault(token, page)
    return held, where


def extracted_tokens(path, marks=MARKS):
    """The language tokens anywhere in the content column of an extracted file.

    The read takes the whole content column, and not the braces inside it. The record writes a span
    as type:{text}. One of these papers cites a reduplication template in braces,
    {C1aC2-ɬəχ.t.ana(n).θot}, which ended a span early and lost the token. The span markers hold no
    character of any of these languages. The whole column costs nothing, and the column is the last
    field of the format of each paper.
    """
    held = {}
    with open(path, encoding="utf-8", errors="replace") as handle:
        for line in handle:
            if line.startswith("#"):
                continue
            content = line.rstrip("\n").split("\t")[-1]
            # The marker runs into the first word of its span, which gives T.spoken.transcription:{iʔ
            # as one token. It comes out before the split of the column into words.
            content = MARKER.sub(" ", content).replace("{", " ").replace("}", " ")
            for token, times in marked_tokens(content, marks).items():
                held[token] = held.get(token, 0) + times
    return held


def main():
    out = io.TextIOWrapper(
        sys.stdout.buffer, encoding="utf-8", errors="replace", newline=""
    )
    out.write(
        "  %-36s %-9s %-9s %-9s %s\n"
        % ("paper", "in paper", "extracted", "missing", "covered")
    )

    worst = []
    for entry in PAIRS:
        stem, name, repairs = entry[:3]
        marks = entry[3] if len(entry) > 3 else MARKS
        source = os.path.join(
            PAPERS, ("%s.page.txt" if "page" in repairs else "%s.txt") % stem
        )
        target = os.path.join(CORPORA, name)
        if not os.path.isfile(source) or not os.path.isfile(target):
            out.write("  %-36s missing a file\n" % stem[:36])
            continue

        held, where = source_tokens(source, repairs, vocabulary_beside(target), marks)
        got = extracted_tokens(target, marks)
        missing = {token: count for token, count in held.items() if token not in got}
        covered = (100.0 * (len(held) - len(missing)) / len(held)) if held else 0.0
        out.write(
            "  %-36s %-9d %-9d %-9d %.1f%%\n"
            % (stem[:36], len(held), len(got), len(missing), covered)
        )
        worst.append((len(missing), stem, missing, where))

    out.write("\n  where the missing tokens sit, for the papers that have any\n")
    for count, stem, missing, where in sorted(worst, reverse=True):
        if not count:
            continue
        by_page = {}
        for token in missing:
            by_page.setdefault(where.get(token, 0), []).append(token)
        out.write("\n  %s, %d missing on %d page(s)\n" % (stem, count, len(by_page)))
        for page in sorted(by_page)[:6]:
            displayed = by_page[page][:5]
            out.write(
                "    page %-4d %-3d  %s\n"
                % (page, len(by_page[page]), "  ".join(displayed))
            )
        if len(by_page) > 6:
            out.write("    and %d more page(s)\n" % (len(by_page) - 6))

    clean = [one for one in worst if not one[0]]
    out.write(
        "\n  %d of %d papers have every token of the language accounted for\n"
        % (len(clean), len(worst))
    )
    out.write(
        "  both sides are put through the same repair first, and a correctly repaired\n"
    )
    out.write("  word is not reported as a hole\n")

    out.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
