#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Two questions about prior work, for the research papers before they go out.
#
#   python utils/maint/citations/prior_works.py                 report both.
#
#   python utils/maint/citations/prior_works.py --claims        priority claims only.
#
#   python utils/maint/citations/prior_works.py --quotations    quoted passages only.
#
#   python utils/maint/citations/prior_works.py <path> ...      named files or directories.
#
# WHAT THIS ASKS
#
# One question is whether a citation of a named source is correct. This asks the two questions past
# that one.
#
#   1. A PRIORITY CLAIM WITH NOTHING BEHIND IT. A sentence can call something here new, first,
#      unprecedented, or absent from the literature. That is a claim about the work of all others.
#      This tree cannot check such a claim on its own: its evidence sits in journals
#      that nobody here read. Either a reference is near it, or the sentence says plainly that
#      nobody here read it.
#
#   2. A QUOTED PASSAGE WITH NO ATTRIBUTION. The sentences of somebody else, in quotation marks, in a
#      research paper about to go out publicly under a license. With no attribution, it is either a
#      copyright problem or a note in the wrong place. The check docs_check already finds these
#      spans, to EXEMPT them from its own register checks. Nothing asked whether they carry an
#      attribution.
#
# THE MODEL FOR A GOOD PRIORITY CLAIM IS ALREADY IN THE TREE
#
# The file theory/theory/crystallography/chapters/chapter_whose_result.tex says three things. An
# autocorrelation of density in a crystal is very unlikely to be new. The reasonable prior is that it
# has a name and a literature behind it. Nobody here did the reading. That paragraph asserts no
# priority, states its own gap, and needs no citation. Each DISCLAIMER pattern below
# comes from it.
#
# IT REPORTS. A PERSON DECIDES EACH SITE.
#
# No regex can tell a priority claim from a description of the priority of somebody else. The text
# "no narrowed-width formula was found in the literature" is a claim of this work. The text
# "Handschuh and Gilbert show" is a claim about theirs, and the second is the look of a citation. The
# finding names the line, and the reader opens it. The exit status is the count. A pipeline can fail
# on it with no flag, and nothing here errors on a commit on its own.

import io
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def _repository_root():
    """This repository, as git answers it, and not as a marker directory suggests.

    A marker that the repository makes, such as build/, is absent from a linked worktree and from a
    clone that nobody built. A climb to it can pass this root and land in another checkout whose
    paths look valid. A marker infers the root. Git answers it. The climb below serves only an
    exported tree with no git directory. It looks for src/cu/engine, which the repository tracks and
    each checkout of it holds.

    The call clears the own variables of git first. Inside a hook, GIT_DIR is in the environment. A
    rev-parse that inherits it answers about that repository, and not about the directory of the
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

# The research papers and the pages. The check leaves out src/ and utils/maint/. A comment that calls a
# method new is worth a catch too, but the first pass aims at what goes out.
DEFAULT_ROOTS = ("theory", "docs", "README.md")
CHECKED = (".tex", ".md")
SKIP_DIRS = (".git", "build", "site", "deps", "__pycache__", "fixtures")

# How far from a claim a reference may sit and still count as support for it. A citation in the
# sentence before or after is support. One three paragraphs away is not, and a count of it would let
# a single reference clear a whole chapter.
WINDOW = 2

# A claim that nobody did something here before. Each has bounds, and fires on the claim and
# not on the result of somebody else. Thus \"is new\" and never \"renew\", and \"first to\" and
# never \"first, the\".
CLAIMS = (
    (
        r"\b(is|are|was|were) (entirely |completely |genuinely |apparently )?new\b",
        "asserts newness",
    ),
    (r"\b(the )?first (to|known|published|reported|such)\b", "asserts precedence"),
    (
        r"\bno (prior|previous|earlier|existing) (work|result|method|paper|formula|treatment)\b",
        "asserts nothing prior exists",
    ),
    (
        r"\bnot (found|present|reported|described|documented) in the literature\b",
        "asserts absence from the literature",
    ),
    (r"\b(unprecedented|novel|hitherto|heretofore)\b", "asserts novelty"),
    (
        r"\bnobody (has|had) (ever )?(done|tried|measured|published|reported)\b",
        "asserts nobody has done it",
    ),
    (r"\bfor the first time\b", "asserts a first"),
    (r"\bno (one|body) else\b", "asserts exclusivity"),
    (
        r"\bhas never been (done|tried|measured|published|reported|attempted)\b",
        "asserts it has never been done",
    ),
    (
        r"\bno such (formula|method|result|proof|bound|construction) (exists|is known|was found)\b",
        "asserts no such thing exists",
    ),
)

# What makes a priority claim honest with no reference: a statement that nobody here read it.
# These come from the crystallography chapter, the worked example.
DISCLAIMERS = (
    r"\bhas not been done\b",
    r"\bnobody here has\b",
    r"\bno priority is claimed\b",
    r"\bunlikely to be new\b",
    r"\balmost certainly been here first\b",
    r"\bthe reading is (missing|what is missing)\b",
    r"\bnot searched\b",
    r"\bno literature (search|review) (has been|was) (done|made|carried out)\b",
    r"\bis a rediscovery\b",
    r"\bwhere that is known the precedent is named\b",
)

# What a reference looks like in these research papers: a LaTeX citation, a bracketed key, or a surname
# located against a year.
REFERENCES = (
    r"\\(cite|citep|citet|footcite|autocite)\w*\s*[\[{]",
    r"\\ref\s*\{",
    r"\[[A-Z][A-Za-z]+\d{2,4}\]",
    r"\b[A-Z][a-z]+(\s+(and|&)\s+[A-Z][a-z]+)?\s*\(?\b(1[89]\d{2}|20[0-5]\d)\b",
)

# A run of the sentences of somebody else in quotation marks. The floor is high: a quoted word or
# a scare quote is not a passage. The register checks next door use the same shape at the same floor.
PASSAGE = re.compile(r"[\"\u201c][^\"\u201c\u201d]{60,600}[\"\u201d]")

# A quotation mark around a path, an identifier, or a single term, and not a sentence. A passage
# has to read as prose. It needs whitespace and a finite verb somewhere in it.
LOOKS_LIKE_PROSE = re.compile(r"\s\w+\s")


def texts(roots):
    """Each checked file under the given roots, with a file argument as itself."""
    held = []
    for root in roots:
        full = root if os.path.isabs(root) else os.path.join(ROOT, root)
        if os.path.isfile(full):
            if full.endswith(CHECKED):
                held.append(full)
            continue
        for where, dirs, names in os.walk(full):
            dirs[:] = [one for one in dirs if one not in SKIP_DIRS]
            held.extend(
                os.path.join(where, name)
                for name in sorted(names)
                if name.endswith(CHECKED)
            )
    return sorted(held)


def near(lines, at, patterns):
    """Whether any pattern matches within WINDOW lines either side of `at`, inclusive."""
    low = max(0, at - WINDOW)
    high = min(len(lines), at + WINDOW + 1)
    window = " ".join(lines[low:high])
    return any(re.search(one, window) for one in patterns)


def priority_claims(path, lines):
    """Each sentence that asserts precedence with no reference and no disclaimer beside it."""
    found = []
    for at, line in enumerate(lines):
        if line.lstrip().startswith("%"):
            continue
        for pattern, what in CLAIMS:
            hit = re.search(pattern, line, re.IGNORECASE)
            if not hit:
                continue
            if near(lines, at, DISCLAIMERS):
                continue
            if near(lines, at, REFERENCES):
                continue
            found.append(
                (
                    at + 1,
                    "%s, with no reference and no disclaimer: %r"
                    % (what, hit.group(0)),
                )
            )
    return found


def quotations(path, lines):
    """Each quoted passage with no attribution within WINDOW lines."""
    found = []
    for at, line in enumerate(lines):
        if line.lstrip().startswith("%"):
            continue
        for hit in PASSAGE.finditer(line):
            body = hit.group(0)
            if not LOOKS_LIKE_PROSE.search(body):
                continue
            if near(lines, at, REFERENCES):
                continue
            opening = " ".join(body.split())[:56]
            found.append(
                (at + 1, "quoted passage with no attribution nearby: %s..." % opening)
            )
    return found


def main():
    out = io.TextIOWrapper(
        sys.stdout.buffer, encoding="utf-8", errors="replace", newline=""
    )
    wanted = [one for one in sys.argv[1:] if not one.startswith("-")]
    claims_only = "--claims" in sys.argv
    quotes_only = "--quotations" in sys.argv

    roots = wanted or list(DEFAULT_ROOTS)
    held = texts(roots)
    if not held:
        out.write("  no files were read. Nothing was checked. Nothing passed.\n")
        for one in roots:
            out.write("    %s\n" % one)
        out.flush()
        return 2

    claims = 0
    quoted = 0
    for path in held:
        with io.open(path, encoding="utf-8", errors="replace") as handle:
            lines = handle.read().splitlines()
        displayed = os.path.relpath(path, ROOT).replace("\\", "/")

        if not quotes_only:
            for at, what in priority_claims(path, lines):
                out.write("  CLAIM %s:%d: %s\n" % (displayed, at, what))
                claims += 1
        if not claims_only:
            for at, what in quotations(path, lines):
                out.write("  QUOTE %s:%d: %s\n" % (displayed, at, what))
                quoted += 1

    out.write(
        "  %d file(s) read, %d priority claim(s) unsupported, %d quotation(s) unattributed\n"
        % (len(held), claims, quoted)
    )
    out.write(
        "  A person reads these. Neither count is a verdict, and a claim about somebody\n"
    )
    out.write("  else's priority is a citation instead of a finding.\n")
    out.flush()
    return claims + quoted


if __name__ == "__main__":
    raise SystemExit(main())
