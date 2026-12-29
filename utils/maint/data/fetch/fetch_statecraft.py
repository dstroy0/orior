#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Fetch instruction written for rulers, for Section 4.13 of theory/workbooks/orior.
#
#   Usage:  python maint/data/fetch/fetch_statecraft.py
#
# A recipe is procedure written informally for a reader whose assumed knowledge has been lost. Instruction
# written for a ruler is the same register at another scale: how to hold a province, what a campaign
# needs, how many days of grain a march carries, what an army is fed on and by whom. Vegetius counts
# rations, Xenophon arranges the running of an estate, and the advice books written for princes across
# several centuries teach government as a practice with the reasons left unstated because the reader was
# assumed to hold them.
#
# It matters here for the same reason the cookery does and covers a gap the cookery leaves. Between source
# code, which is procedure written to be executed exactly, and narrative, which is not procedure at all,
# there was one band and it was a domestic one written mostly in the nineteenth century. This is the same
# band at the scale of logistics and it reaches back much further, because a manual on feeding an army was
# worth copying for a thousand years and a cookbook usually was not.
#
# Stored apart from the cookery, since these differ from it in subject as well as in period and the two
# should not be able to be in for each other in any reading.

import io
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gutenberg_catalog import CORPORA, search, text_of  # noqa: E402

LEAST = 90000
WANTED = 16
# The most books of one search
PER_SEARCH = 4
PAUSE = 0.4

SEARCHES = (
    "military institutions romans", "art of war", "the prince machiavelli",
    "cyropaedia", "oeconomicus xenophon", "arthashastra", "deeds of arms chivalry",
    "government of princes", "statecraft", "commentaries caesar",
    "anabasis xenophon", "strategemata",
)


def main():
    out = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8", errors="replace", newline="")
    os.makedirs(CORPORA, exist_ok=True)
    out.write("  %-8s %-46s %-8s %s\n" % ("number", "title", "chars", "author born"))

    seen = set()
    landed = 0
    for term in SEARCHES:
        for book in search(term, "en")[:PER_SEARCH]:
            if landed >= WANTED:
                break
            if book.number in seen:
                continue
            seen.add(book.number)
            target = os.path.join(CORPORA, "rule_%d.txt" % book.number)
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
            out.write("  %-8d %-46s %-8d %s\n"
                      % (book.number, book.title[:46], len(text), book.born if book.born else "unknown"))
            out.flush()
            landed += 1

    out.write("\n  %d books of instruction for rulers landed\n" % landed)
    out.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
