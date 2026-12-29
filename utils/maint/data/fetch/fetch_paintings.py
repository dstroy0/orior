#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0)
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The seven paintings of examples/art, from Wikimedia Commons.

    harness.py corpora fetch paintings

Each picture goes to build/corpora/art_NAME.jpg at the width of WANTED. Its painter died more than 70 years ago, and
Commons holds the photograph as public domain.

The examples read art_NAME.sym, one byte of gray for each pixel. examples/art/1_represent/picture_to_corpus.c makes that
file from the picture.

The archive is open and asks for no key. PAUSE seconds pass between two requests, and a file that is there already takes
none.
"""

import http.client
import os
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.abspath(__file__)))))))

from utils.tools import findroot  # noqa: E402

CORPORA = os.path.join(findroot.root(), "build", "corpora")
PICTURE = "https://commons.wikimedia.org/wiki/Special:FilePath/%s?width=%d"
AGENT = "corpus-fetch/1.0"

WANTED = (
    ("art_hokusai", 960, "The Great Wave off Kanagawa.jpg"),
    ("art_mondrian", 960, "Piet Mondriaan, 1930 - Mondrian Composition II in Red, Blue, and Yellow.jpg"),
    ("art_seurat", 960, "A Sunday on La Grande Jatte, Georges Seurat, 1884.jpg"),
    ("art_starry", 960, "Van Gogh - Starry Night - Google Art Project.jpg"),
    ("art_turner", 960, "The Fighting Temeraire, JMW Turner, National Gallery.jpg"),
    ("art_vermeer", 960, "Johannes Vermeer (1632-1675) - The Girl With The Pearl Earring (1665).jpg"),
    ("art_whistler", 960, "Whistlers Mother high res.jpg"),
)

PAUSE = 3.0
TRIES = 4


def fetched(name, width, title):
    """1 where the picture is in its folder after the call."""
    path = os.path.join(CORPORA, name + ".jpg")
    if os.path.isfile(path):
        return 1
    url = PICTURE % (urllib.parse.quote(title), width)
    for attempt in range(TRIES):
        time.sleep(PAUSE * (attempt + 1))
        try:
            request = urllib.request.Request(url, headers={"User-Agent": AGENT})
            with urllib.request.urlopen(request, timeout=180) as response:
                body = response.read()
        except (urllib.error.URLError, http.client.HTTPException, OSError) as trouble:
            print("  %s: %s" % (name, str(trouble)[:80]), flush=True)
            continue
        if body[:2] != b"\xff\xd8":
            print("  %s: the answer is no JPEG" % name, flush=True)
            continue
        with open(path, "wb") as handle:
            handle.write(body)
        return 1
    return 0


def main():
    os.makedirs(CORPORA, exist_ok=True)
    held = sum(fetched(*one) for one in WANTED)
    print("  %d of %d paintings" % (held, len(WANTED)))
    return 0 if held == len(WANTED) else 1


if __name__ == "__main__":
    raise SystemExit(main())
