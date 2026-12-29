#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Fetch several works by each of several writers, for Section 4.13 of theory/workbooks/orior.
#
#   Usage:  python maint/data/fetch/fetch_authors.py
#
# Each other English text of the corpus is one book by one person. A comparison between two of them is a
# comparison between two writers as much as anything else, and a language reading taken across them carries
# whoever wrote them inside it.
#
# That matters because it would explain a result already recorded. One language read from two places sits
# 0.0867 apart and two languages read from one place sit 0.0936 apart, a margin of seven percent, and part
# of what fills the first of those numbers may be that the two places were written by different people.
#
# Separating them needs a set where the language is fixed and the writer changes. This fetches one:
# several works by each of several writers, all in English, all prose, mostly one century apart
# at the widest. Whether a writer can be told from another writer at all is a settled question in the
# literature and the answer is yes. This is a check on the instrument as much as on the claim: a
# reading that cannot separate writers is not reading everything a text holds.

import io
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gutenberg_catalog import CORPORA, folded, search, text_of  # noqa: E402

# author_test.c reads 300000 characters of each work, past the notes that its gate takes out
LEAST = 330000
PER_AUTHOR = 5
PAUSE = 0.4

WRITERS = (
    ("austen", "Austen, Jane"),
    ("dickens", "Dickens, Charles"),
    ("twain", "Twain, Mark"),
    ("conrad", "Conrad, Joseph"),
    ("melville", "Melville, Herman"),
    ("doyle", "Doyle, Arthur Conan"),
    ("wells", "Wells, H. G."),
    ("eliot", "Eliot, George"),
    ("hardy", "Hardy, Thomas"),
    ("stevenson", "Stevenson, Robert Louis"),
)


def named(title):
    """The words of a title up to its first stop. Two editions of a book have the same ones."""
    return tuple(re.findall(r"\w+", re.split(r"[;:,]", folded(title))[0]))


def main():
    out = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8", errors="replace", newline="")
    os.makedirs(CORPORA, exist_ok=True)
    out.write("  %-12s %-46s %s\n" % ("writer", "title", "chars"))

    landed = 0
    for short, full in WRITERS:
        retained = 0
        works = set()
        for book in search(full, "en"):
            if retained >= PER_AUTHOR:
                break
            # The search reads every name of a book. Only the first one is its author here
            if not folded(book.author).startswith(folded(full)):
                continue
            # Two copies of one book are one work
            if named(book.title) in works:
                continue
            target = os.path.join(CORPORA, "author_%s_%d.txt" % (short, book.number))
            if os.path.isfile(target):
                works.add(named(book.title))
                retained += 1
                landed += 1
                continue
            try:
                text = text_of(book)
                time.sleep(PAUSE)
            except OSError as trouble:
                out.write("  %d failed: %s\n" % (book.number, str(trouble)[:50]))
                continue
            if (text is None) or (len(text) < LEAST):
                continue

            with open(target, "w", encoding="utf-8", newline="") as handle:
                handle.write(text)
            out.write("  %-12s %-46s %d\n" % (short, book.title[:46], len(text)))
            out.flush()
            works.add(named(book.title))
            retained += 1
            landed += 1

    out.write("\n  %d works landed\n" % landed)
    out.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
