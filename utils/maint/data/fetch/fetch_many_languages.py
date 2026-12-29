#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Widen the language corpus enough to test convergence, for Section 4.13 of theory/workbooks/orior.
#
#   Usage:  python maint/data/fetch/fetch_many_languages.py
#
# Under the tightest numbering four languages landed between 4.76 and 7.84 where they spanned 15.61 to
# 31.44 as given, and Greek at 141 symbols sat on the same value as German at 73. Four languages cannot
# carry that, and all four use the same alphabet. What looks like convergence could be one writing
# system measured four times.
#
# Widening it has to vary the writing system and the family separately, since they travel together in
# western Europe and neither can be blamed while they do. What is fetched here covers Cyrillic, Greek,
# Hebrew, Arabic and Japanese script alongside the Latin alphabet, and Slavic, Uralic, Turkic, Semitic,
# Japonic and Sino-Tibetan alongside Romance and Germanic. Chinese is already stored and is the case that
# decides it, carrying thousands of symbols where the rest carry under two hundred.
#
# Texts come from a catalog that states its own language. Nothing here guesses at what a file is. They
# are fetched several at a time because each one waits on a distant server and the waiting is the whole
# cost.

import concurrent.futures
import io
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gutenberg_catalog import CORPORA, books, search, text_of  # noqa: E402

WANTED_PER_LANGUAGE = 4
LEAST = 80000
WORKERS = 4
PAUSE = 0.4

LANGUAGES = (
    ("ru", "russian"), ("pl", "polish"), ("cs", "czech"), ("hu", "hungarian"),
    ("el", "greek"), ("la", "latin"), ("da", "danish"), ("sv", "swedish"),
    ("no", "norwegian"), ("ca", "catalan"), ("eo", "esperanto"), ("tl", "tagalog"),
    ("is", "icelandic"), ("cy", "welsh"), ("he", "hebrew"), ("ar", "arabic"),
    ("ro", "romanian"), ("bg", "bulgarian"), ("sr", "serbian"), ("et", "estonian"),
    ("ja", "japanese"), ("lt", "lithuanian"), ("sl", "slovenian"), ("af", "afrikaans"),
    # Vietnamese is isolating like Chinese and written in a Latin alphabet, the one pairing
    # that separates what a language does from what it is written in. Urdu is a second abjad beside
    # Hebrew. That script family stops resting on one language.
    ("vi", "vietnamese"), ("ur", "urdu"), ("fa", "persian"), ("hi", "hindi"),
    ("bn", "bengali"), ("ta", "tamil"), ("ko", "korean"), ("id", "indonesian"),
    ("uk", "ukrainian"), ("ga", "irish"), ("br", "breton"), ("mi", "maori"),
)


def gather(code, name):
    """Store up to the wanted count for one language, skipping anything too short to measure."""
    retained = 0
    notes = []
    for book in search("", code):
        if retained >= WANTED_PER_LANGUAGE:
            break
        target = os.path.join(CORPORA, "lang_%s_%d.txt" % (name, book.number))
        if os.path.isfile(target):
            retained += 1
            continue
        try:
            text = text_of(book)
            time.sleep(PAUSE)
        except OSError as trouble:
            notes.append("%d failed: %s" % (book.number, trouble))
            continue
        if (text is None) or (len(text) < LEAST):
            continue
        with open(target, "w", encoding="utf-8", newline="") as handle:
            handle.write(text)
        retained += 1
    return name, retained, notes


def main():
    out = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8", errors="replace", newline="")
    os.makedirs(CORPORA, exist_ok=True)

    # The workers share the catalog, and it is there before they start
    books()
    landed = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=WORKERS) as pool:
        running = [pool.submit(gather, code, name) for code, name in LANGUAGES]
        for done in concurrent.futures.as_completed(running):
            try:
                name, retained, notes = done.result()
            except Exception as trouble:
                out.write("  a language failed outright: %s\n" % trouble)
                continue
            landed[name] = retained
            out.write("  %-14s %d\n" % (name, retained))
            out.flush()

    have = sum(1 for count in landed.values() if count >= 2)
    out.write("\n  %d languages landed with at least two texts, %d texts in all\n"
              % (have, sum(landed.values())))
    out.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
