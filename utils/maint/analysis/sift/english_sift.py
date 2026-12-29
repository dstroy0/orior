# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The sift of the lines of a paper against English, for a Python script. The C program takes every measurement.

A reference is three things: a body of counts (orior.py), its pairs and its lines. english_sift.h gives the tests.
"""
import glob
import os
import re

from orior import FILE, MARKED, SIDE, SURPRISE, TOP, WRITING, Body, asked, squash

ROOT = TOP
PAPERS = os.path.join(ROOT, "build", "papers")
CORPORA = os.path.join(ROOT, "build", "corpora")

# The papers that a person read by hand
READ = {
    "ICSNL59_Garcia_Hannon_Stacey_final",
    "HallPhillipsICSNL60",
    "ICSNL59_LaFontaine_Janzen_final",
    "Matthewson_Redan_ICSNL61",
    "AlexanderDavis_ICSNL61",
    "ICSNL56_DavisJ_2_final-1",
    "22-Nater-Bella-Coola-tale-10",
    "19-Lyon_ICSNL50_final-78",
    "2013_Lindley_Lyon",
}

MARKED_SPAN = re.compile(r"([TN])\.([^:{}\s]*):\{([^}]*)\}")
PAGE = re.compile(r"^===== page \d+ =====$")
SIDES = ("residue", "english", "language")


def paper_texts():
    """One text for each paper, in the order of the names. A STEM.page.txt is out where STEM.txt is there."""
    held = []
    for path in sorted(glob.glob(os.path.join(PAPERS, "*.txt"))):
        if path.endswith(".page.txt") and os.path.isfile(path[: -len(".page.txt")] + ".txt"):
            continue
        held.append(path)
    return held


def _marked_files():
    return sorted(glob.glob(os.path.join(CORPORA, "*_mixed.txt"))
                  + glob.glob(os.path.join(CORPORA, "*_nomixed.txt")))


def english_reference():
    """Ordinary English and the English spans of the papers: the body, its pairs and its lines."""
    body = Body()
    lines = 0
    bulk = os.path.join(CORPORA, "cc_english.txt")
    if os.path.isfile(bulk):
        lines += body.add(FILE, bulk.encode("utf-8"))
    for path in _marked_files():
        lines += body.add(MARKED, path.encode("utf-8"))
    return body, body.total, lines


def language_reference():
    """The corpus that is only the language: the body, its pairs and its lines."""
    body = Body()
    lines = 0
    for path in sorted(glob.glob(os.path.join(CORPORA, "*.pure.txt"))):
        lines += body.add(FILE, path.encode("utf-8"))
    return body, body.total, lines


def counts_of(texts):
    """A body of texts and its pairs."""
    return squash(texts)


def looks_like_writing(text):
    """True where at least half of the marks of a line are letters of any script."""
    return asked(WRITING, data=text.encode("utf-8"))[3] == 1


def surprise(text, body, total):
    """The mean bits for each pair of a line by the counts of a reference."""
    if total != body.total:
        raise ValueError("the reference has %d pairs, and not %d" % (body.total, total))
    return asked(SURPRISE, body.at, data=text.encode("utf-8"))[5]


def sorted_into(text, english, language):
    """The reference that a line is nearer to: english, language, or residue for neither."""
    return SIDES[asked(SIDE, english[0].at, language[0].at, data=text.encode("utf-8"))[3]]


def calibrated_cut(body, total, keep=0.99):
    """The surprise that `keep` of the lines of the pure corpus are at or above. None where no line is there."""
    pure = []
    for path in sorted(glob.glob(os.path.join(CORPORA, "*.pure.txt"))):
        with open(path, encoding="utf-8", errors="replace") as handle:
            for line in handle:
                trimmed = line.strip()
                if trimmed and looks_like_writing(trimmed):
                    pure.append(surprise(trimmed, body, total))
    if not pure:
        return None
    pure.sort()
    return pure[int((1.0 - keep) * len(pure))]
