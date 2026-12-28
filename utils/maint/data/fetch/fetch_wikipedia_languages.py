#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Reach the languages the book catalog does not carry, for Section 4.13 of theory/workbooks/orior.
#
#   Usage:  python maint/data/fetch/fetch_wikipedia_languages.py
#
# Vietnamese and Urdu have no plain text holdings in the book catalog, and neither do Hindi, Bengali,
# Tamil, Korean or Indonesian. Vietnamese is worth the max here: it is isolating the way
# Chinese is and it is written in a Latin alphabet. It is the only case on hand that separates what a
# language does from what it is written in. Every other pairing available has those two traveling
# together.
#
# An encyclopedia carries all of them. It is ala different type of writing from a novel, and comparing
# encyclopedia text in one language against a novel in another would put that difference inside every
# comparison without it being visible. So languages already stored from the book catalog are fetched here as
# well, and the gap between a language's two readings is the size of the genre effect, measured instead of
# assumed. Anything fetched here is named so its source is never in doubt.

import concurrent.futures
import io
import json
import os
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

ROOT = os.path.dirname(os.path.abspath(__file__))
# Walks up to the repository instead of counting directories to it. Counting is what broke
# every path in this tree the last time anything moved.
while (ROOT != os.path.dirname(ROOT)) and not os.path.isdir(os.path.join(ROOT, "src", "cu", "engine")):
    ROOT = os.path.dirname(ROOT)
CORPORA = os.path.join(ROOT, "build", "corpora")
AGENT = {"User-Agent": "orior-research/1.0 (linguistic invariance study)"}

WANTED_CHARACTERS = 220000
# The interface gives the whole text of one article in a request, whatever limit a request asks for
PER_REQUEST = 1
MAX_REQUESTS = 60
# the size in bytes from which an article is long prose and not a stub
LEAST_BYTES = 40000
# One language at a time with a pause between requests. Six at once with no pacing errored outright
# for every language, and a public interface that answers 429 is asking to be asked more slowly. The
# waits are retained short: quadrupling four times means a language whose requests are all errored takes
# hours to report that it failed. The first attempt spent its time exactly that way.
WORKERS = 1
PAUSE = 1.1
RETRIES = 4

MISSING = ("vi", "ur", "hi", "bn", "ta", "ko", "id", "uk", "ar", "fa", "th", "sw", "tr", "ms")
# Stored from the book catalog as well. The difference between an encyclopedia and a novel is a number
CONTROLS = ("de", "es", "zh", "ja", "fi", "el")

NAMES = {
    "vi": "vietnamese", "ur": "urdu", "hi": "hindi", "bn": "bengali", "ta": "tamil",
    "ko": "korean", "id": "indonesian", "uk": "ukrainian", "ar": "arabic", "fa": "persian",
    "th": "thai", "sw": "swahili", "tr": "turkish", "ms": "malay",
    "de": "german", "es": "spanish", "zh": "chinese", "ja": "japanese",
    "fi": "finnish", "el": "greek",
}


def pull(code, seen, offset):
    """The text of the next long article of one encyclopedia, and where its list goes on.

    The list holds the articles of at least LEAST_BYTES, in the order of their names. A search finds the articles that
    have its word, and one letter of Latin finds almost none in a script that is not Latin. `offset` is the place in the
    list, empty at its start, and the place that comes back is empty at its end.
    """
    query = {
        "action": "query", "format": "json", "generator": "allpages",
        "gaplimit": str(PER_REQUEST), "gapminsize": str(LEAST_BYTES), "gapnamespace": "0",
        "gapfilterredir": "nonredirects",
        "prop": "extracts", "explaintext": "1", "exlimit": "max",
    }
    if offset:
        query["gapcontinue"] = offset
    url = "https://%s.wikipedia.org/w/api.php?%s" % (code, urllib.parse.urlencode(query))
    request = urllib.request.Request(url, headers=AGENT)

    payload = None
    for attempt in range(RETRIES):
        try:
            with urllib.request.urlopen(request, timeout=120) as response:
                payload = json.loads(response.read().decode("utf-8"))
            break
        except urllib.error.HTTPError as error:
            if error.code != 429:
                raise
            # The server names the wait that it wants, and without one each wait is three times the last
            asked = error.headers.get("Retry-After", "")
            time.sleep(min(int(asked), 120) if asked.isdigit() else PAUSE * (3 ** (attempt + 1)))
    if payload is None:
        raise RuntimeError("errored after %d attempts" % RETRIES)
    time.sleep(PAUSE)

    found = []
    pages = payload.get("query", {}).get("pages", {})
    for page in pages.values():
        text = page.get("extract", "")
        title = page.get("title", "")
        if (len(text) > 600) and (title not in seen):
            seen.add(title)
            found.append(text)
    return found, payload.get("continue", {}).get("gapcontinue", "")


def gather(code):
    """Enough text in one language to measure, written to a file naming its source."""
    name = NAMES.get(code, code)
    target = os.path.join(CORPORA, "wiki_%s_1.txt" % name)
    if os.path.isfile(target) and (os.path.getsize(target) >= WANTED_CHARACTERS):
        return name, os.path.getsize(target), "already held"

    pieces = []
    total = 0
    seen = set()
    trouble = ""
    offset = ""
    for _ in range(MAX_REQUESTS):
        if total >= WANTED_CHARACTERS:
            break
        try:
            found, offset = pull(code, seen, offset)
        except Exception as failure:
            trouble = str(failure)
            break
        for text in found:
            pieces.append(text)
            total += len(text)
        if not offset:
            break
    if total < 40000:
        return name, total, trouble or "too little text"

    with open(target, "w", encoding="utf-8", newline="") as handle:
        handle.write("\n".join(pieces))
    return name, total, ""


def main():
    out = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8", errors="replace", newline="")
    os.makedirs(CORPORA, exist_ok=True)

    codes = list(MISSING) + list(CONTROLS)
    with concurrent.futures.ThreadPoolExecutor(max_workers=WORKERS) as pool:
        running = {pool.submit(gather, code): code for code in codes}
        for done in concurrent.futures.as_completed(running):
            try:
                name, total, note = done.result()
            except Exception as failure:
                out.write("  %-14s failed outright: %s\n" % (running[done], failure))
                continue
            out.write("  %-14s %-9d %s\n" % (name, total, note))
            out.flush()

    out.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
