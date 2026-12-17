#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Write a first draft of what the page says, for a paper whose text is the font's encoding.
#
#   Usage:  python maint/data/salishan/draft_page_text.py <stem>
#
# Writes build/papers/<stem>.page.txt, line for line with the extraction, and a page of one is a page
# of the other. Every rule it applies is in lyon_encoding.py, and the file it writes is a draft: it
# is not the paper until a person read the rendered page beside it.
#
# closed_spaces is not applied here, although these papers do break words. Its rule is that a space
# after a stacked mark is inserted, and in these two the space lands in front of the mark instead:
# the extraction writes c ’kaPít@t for ck̓aʔítət. Running it after the map welds the wrong pairs,
# turning sti ’m uì into stim̓uɬ, because the mark now sits at the end of a token. Which of these
# spaces is a word boundary is what the page settles: iP ’kl is two words and i ’klíP is one.

import io
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "corpus_script_extraction"))

from lyon_encoding import drafted  # noqa: E402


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
PAPERS = os.path.join(ROOT, "build", "papers")


def draft(stem):
    """One paper's extraction as a draft of the page, written beside it, and the line count."""
    source = os.path.join(PAPERS, "%s.txt" % stem)
    target = os.path.join(PAPERS, "%s.page.txt" % stem)
    with open(source, encoding="utf-8") as handle:
        lines = handle.read().split("\n")
    out = [drafted(one) for one in lines]
    with open(target, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(out))
    return target, len(lines)


def main():
    out = io.TextIOWrapper(
        sys.stdout.buffer, encoding="utf-8", errors="replace", newline=""
    )
    for stem in sys.argv[1:]:
        target, count = draft(stem)
        out.write("  %s  %d lines\n" % (os.path.basename(target), count))
    out.write(
        "\n  a draft instead of the paper. read the rendered page beside it before trusting a line.\n"
    )
    out.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
