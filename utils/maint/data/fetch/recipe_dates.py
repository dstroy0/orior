#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Get real dates for the cookery books, for Section 4.13 of theory/workbooks/orior.
#
#   Usage:  python maint/data/fetch/recipe_dates.py
#
# The first four digits in a file can be a street address, a count of pages or a year in a preface. They
# are no date of the book.
#
# The files have the numbers of the catalog in their names, and the catalog gives the years of the author.
# Those are not the year of the book. But the life of an author bounds when a book can be from, and no number
# in a preface changes it. The output says that these are the years of the author.

import io
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gutenberg_catalog import CORPORA, ROOT, numbered  # noqa: E402

TARGET = os.path.join(ROOT, "build", "recipe_dates.csv")


def main():
    out = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8", errors="replace", newline="")

    numbers = []
    for name in sorted(os.listdir(CORPORA)):
        if name.startswith("recipe_") and name.endswith(".txt"):
            try:
                numbers.append(int(name[7:-4]))
            except ValueError:
                continue

    out.write("  %-8s %-46s %-12s %s\n" % ("number", "title", "author born", "author died"))
    rows = []
    for number in numbers:
        book = numbered(number)
        if book is None:
            out.write("  %-8d is not in the catalog\n" % number)
            continue
        title = book.title.replace(",", ";")
        rows.append((number, title, book.born, book.died))
        out.write("  %-8d %-46s %-12s %s\n" % (number, title[:46], book.born if book.born else "unknown",
                                               book.died if book.died else "unknown"))

    with open(TARGET, "w", encoding="utf-8", newline="") as handle:
        handle.write("number,title,born,died\n")
        for number, title, born, died in rows:
            handle.write("%d,%s,%s,%s\n" % (number, title[:80], born if born else "", died if died else ""))

    dated = [row for row in rows if row[2] is not None]
    out.write("\n  %d of %d books have an author with dates\n" % (len(dated), len(rows)))
    out.write("  wrote %s\n" % TARGET)
    out.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
