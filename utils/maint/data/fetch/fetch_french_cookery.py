#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Fetch French cookery, which is where the old material actually is, for Section 4.13 of
# theory/workbooks/orior.
#
#   Usage:  python maint/data/fetch/fetch_french_cookery.py
#
# The books of fetch_recipes.py are in English. Their authors lived from 1588 to 1858, and most of them in
# the nineteenth century. A test of how the record of a procedure changes over centuries needs older books.
#
# The old material is French. Le Viandier is around 1300, the Menagier de Paris around 1393, and Chiquart
# around 1420, all of them written down when nothing about recording a procedure was settled, and all of
# them documented at length. English cookery of that period survives mostly through later editors, and
# the one medieval English book here arrives dated to its eighteenth century editor instead of to
# itself.
#
# These books are apart from the English ones. A difference between the two sets is a difference between
# languages too, and not between periods alone.

import io
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gutenberg_catalog import CORPORA, search, text_of  # noqa: E402

LEAST = 60000
PAUSE = 0.4

SEARCHES = (
    "viandier", "menagier", "cuisine", "cuisinier", "cuisiniere",
    "gastronomie", "patissier", "office cuisine", "art culinaire",
)


def main():
    out = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8", errors="replace", newline="")
    os.makedirs(CORPORA, exist_ok=True)
    out.write("  %-8s %-44s %-8s %s\n" % ("number", "title", "chars", "author born"))

    seen = set()
    landed = 0
    for term in SEARCHES:
        for book in search(term, "fr"):
            if book.number in seen:
                continue
            seen.add(book.number)
            target = os.path.join(CORPORA, "frecipe_%d.txt" % book.number)
            if os.path.isfile(target):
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
            out.write("  %-8d %-44s %-8d %s\n"
                      % (book.number, book.title[:44], len(text), book.born if book.born else "unknown"))
            out.flush()
            landed += 1

    out.write("\n  %d French cookery books landed\n" % landed)
    out.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
