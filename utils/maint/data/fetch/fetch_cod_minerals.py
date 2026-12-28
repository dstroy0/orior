#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0)
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The published crystals of a list of minerals, from the Crystallography Open Database into build/cod.

    harness.py corpora fetch cod_minerals

examples/crystallography reads them. The cell edge that a deposit publishes is the answer key of its oracle.

Each name of cod_minerals.txt gives one search, and the call takes its first PER_NAME deposits. It keeps the answer of
the archive as search_NAME.json, and each deposit as ID.cif. A file that is there already takes no
request. The archive is a public service, and PAUSE seconds pass between two requests.

COD gives its entries to the public domain, and it asks for these two citations:

    Grazulis et al. (2012), Nucleic Acids Research 40(D1), D420-D427, doi:10.1093/nar/gkr900
    Grazulis et al. (2009), Journal of Applied Crystallography 42(4), 726-729, doi:10.1107/S0021889809016690
"""

import http.client
import io
import json
import os
import sys
import time
import urllib.parse
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.abspath(__file__)))))))

from utils.tools import findroot  # noqa: E402

ROOT = findroot.root()
CACHE = os.path.join(ROOT, "build", "cod")
NAMES = os.path.join(ROOT, "examples", "crystallography", "cod_minerals.txt")

SEARCH = "https://www.crystallography.net/cod/result?format=json&text=%s&count=%d"
CIF = "https://www.crystallography.net/cod/%s.cif"

# The deposits of each name that the call takes. The archive can give more than the search asks for
PER_NAME = 8
# seconds between two requests, and the attempts at one before the call gives it up
PAUSE = 2.0
TRIES = 3


def cached(name, url):
    """The text at a URL, from build/cod where it is there already. None where the archive does not give it."""
    path = os.path.join(CACHE, name)
    if os.path.isfile(path):
        with io.open(path, encoding="utf-8", errors="replace") as handle:
            return handle.read()
    for attempt in range(TRIES):
        time.sleep(PAUSE * (attempt + 1))
        try:
            with urllib.request.urlopen(urllib.request.Request(url), timeout=60) as response:
                body = response.read()
        except (http.client.HTTPException, OSError) as trouble:
            print("  %s: %s" % (name, str(trouble)[:80]), flush=True)
            continue
        with io.open(path, "wb") as handle:
            handle.write(body)
        return body.decode("utf-8", "replace")
    return None


def main():
    os.makedirs(CACHE, exist_ok=True)
    with io.open(NAMES, encoding="utf-8") as handle:
        names = handle.read().split()
    held = set()
    lost = 0
    for name in names:
        found = cached("search_%s.json" % name, SEARCH % (urllib.parse.quote(name), PER_NAME))
        try:
            entries = json.loads(found) if found is not None else []
        except ValueError:
            entries = []
        for entry in entries[:PER_NAME]:
            identifier = str(entry.get("file", ""))
            if not identifier.isdigit() or identifier in held:
                continue
            if cached("%s.cif" % identifier, CIF % identifier) is None:
                lost += 1
                continue
            held.add(identifier)
        print("  %-16s %d deposits so far" % (name, len(held)), flush=True)
    print("  %d deposits of %d names in build/cod, %d not given" % (len(held), len(names), lost))
    return 0 if held and not lost else 1


if __name__ == "__main__":
    raise SystemExit(main())
