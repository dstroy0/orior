#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0)
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Gets the languages of the GNOME collection of OPUS, the translations of one set of programs.
#
#   Usage:  python -I utils/test/harness.py corpora fetch gnome
#
# The examples malagasy_test and what_carries_it read these files as gn_<language>.txt. Each language translates the
# same programs, which holds the content still. Swahili has 1195 characters there, too few for a file.

import gzip
import io
import json
import os
import sys
import time
import urllib.request

ROOT = os.path.dirname(os.path.abspath(__file__))
while (ROOT != os.path.dirname(ROOT)) and not os.path.isdir(os.path.join(ROOT, "src", "cu", "engine")):
    ROOT = os.path.dirname(ROOT)
CORPORA = os.path.join(ROOT, "build", "corpora")

API = "https://opus.nlpl.eu/opusapi/?corpus=GNOME&source=%s&preprocessing=mono&version=latest"
# the most characters of a file, and the fewest that make one
CAP = 4000000
LEAST = 5000
PAUSE = 0.5

WANTED = (("am", "amharic"), ("fr", "french"), ("id", "indonesian"), ("mg", "malagasy"), ("mi", "maori"),
          ("ms", "malay"), ("pt", "portuguese"), ("sw", "swahili"), ("tl", "tagalog"))


def get(url):
    with urllib.request.urlopen(urllib.request.Request(url), timeout=300) as response:
        return response.read()


def largest(code):
    """The address of the largest file that OPUS has of one language, the first where two are as large."""
    entries = json.loads(get(API % code).decode("utf-8"))["corpora"]
    return max(entries, key=lambda entry: int(entry.get("size", 0) or 0))["url"]


def main():
    out = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8", errors="replace", newline="")
    os.makedirs(CORPORA, exist_ok=True)
    landed = 0
    for code, name in WANTED:
        # malagasy_test reads Malagasy under the prefix of the Austronesian texts
        target = os.path.join(CORPORA, "%s_%s.txt" % ("aus" if code == "mg" else "gn", name))
        if os.path.isfile(target):
            out.write("  %-12s already present\n" % name)
            landed += 1
            continue
        try:
            text = gzip.decompress(get(largest(code))).decode("utf-8", errors="replace")[:CAP]
        except (OSError, LookupError) as trouble:
            out.write("  %-12s %s\n" % (name, str(trouble)[:60]))
            continue
        time.sleep(PAUSE)
        if len(text) < LEAST:
            out.write("  %-12s %d characters, too few\n" % (name, len(text)))
            continue
        with open(target, "w", encoding="utf-8", newline="") as handle:
            handle.write(text)
        out.write("  %-12s %d characters\n" % (name, len(text)))
        landed += 1
    out.write("\n  %d of %d languages landed\n" % (landed, len(WANTED)))
    out.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
