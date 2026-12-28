#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0)
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The proteins of examples/proteins: the models, their published outlier rates, and the rules they answer to.

    harness.py corpora fetch proteins                    the first COUNT entries of the draw
    python utils/maint/data/fetch/fetch_proteins.py 1000  more of them

A model of the Protein Data Bank goes to build/corpora/pdb_CODE.txt, by the mirror of RCSB. The record of its entry goes
to build/rama/entry_CODE.json, with the outlier rate that wwPDB published. The codes of the draw go to
build/rama/draw.txt in their order.

The Top8000 contours of the Richardson laboratory go to build/rama too. They are CC BY 4.0, from
https://github.com/rlabduke/reference_data.

The draw is every X-ray entry with a protein, in an order from one seed. A larger count goes on from a smaller one. An
entry with no rate, or with no file in the format of PDB, is not in the count. The six named models come first of all.

The archive is open and asks for no key. PAUSE seconds pass between two requests, and a file that is there already takes
none.
"""

import http.client
import io
import json
import os
import random
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.abspath(__file__)))))))

from utils.tools import findroot  # noqa: E402

ROOT = findroot.root()
CORPORA = os.path.join(ROOT, "build", "corpora")
RULES = os.path.join(ROOT, "build", "rama")

SEARCH = "https://search.rcsb.org/rcsbsearch/v2/query?json=%s"
ENTRY = "https://data.rcsb.org/rest/v1/core/entry/%s"
MODEL = "https://files.rcsb.org/download/%s.pdb"
CONTOURS = ("https://raw.githubusercontent.com/rlabduke/reference_data/master/"
            "Top8000/Top8000_ramachandran_pct_contour_grids/%s")

# the models that the examples name, which differ in size, in the count of their chains and in shape
NAMED = ("1UBQ", "4HHB", "1AON", "1BNA", "6VXX", "1CRN")
GRIDS = ("rama8000-general-noGPIVpreP.data", "rama8000-gly-sym.data", "rama8000-cispro.data",
         "rama8000-transpro.data", "rama8000-prepro-noGP.data", "rama8000-ileval-nopreP.data")

COUNT = 40
SEED = 0x51F7
PAUSE = 0.5
TRIES = 3

# every X-ray entry with a protein. The least count of residues leaves out fragments with too little backbone
QUERY = {
    "query": {"type": "group", "logical_operator": "and", "nodes": [
        {"type": "terminal", "service": "text", "parameters": {
            "attribute": "exptl.method", "operator": "exact_match", "value": "X-RAY DIFFRACTION"}},
        {"type": "terminal", "service": "text", "parameters": {
            "attribute": "rcsb_entry_info.polymer_entity_count_protein",
            "operator": "greater_or_equal", "value": 1}},
        {"type": "terminal", "service": "text", "parameters": {
            "attribute": "rcsb_entry_info.deposited_polymer_monomer_count",
            "operator": "greater_or_equal", "value": 30}},
    ]},
    "return_type": "entry",
    "request_options": {"return_all_hits": True, "results_content_type": ["experimental"]},
}


def cached(folder, name, url):
    """The text at a URL, from its folder where it is there already. None where the archive does not give it."""
    path = os.path.join(folder, name)
    if os.path.isfile(path):
        with io.open(path, encoding="utf-8", errors="replace") as handle:
            return handle.read()
    for attempt in range(TRIES):
        time.sleep(PAUSE * (attempt + 1))
        try:
            with urllib.request.urlopen(urllib.request.Request(url), timeout=300) as response:
                body = response.read()
        except urllib.error.HTTPError as trouble:
            # an answer of the archive, and a second request would get the same one
            print("  %s: %s" % (name, trouble), flush=True)
            return None
        except (http.client.HTTPException, OSError) as trouble:
            print("  %s: %s" % (name, str(trouble)[:80]), flush=True)
            continue
        with io.open(path, "wb") as handle:
            handle.write(body)
        return body.decode("utf-8", "replace")
    return None


def drawn():
    """Every matching code in the order of the draw, from build/rama/draw.txt after the first call."""
    path = os.path.join(RULES, "draw.txt")
    if os.path.isfile(path):
        with io.open(path, encoding="utf-8") as handle:
            return handle.read().split()
    found = cached(RULES, "all_xray_protein_ids.json", SEARCH % urllib.parse.quote(json.dumps(QUERY)))
    codes = [row["identifier"] for row in json.loads(found)["result_set"]] if found else []
    random.Random(SEED).shuffle(codes)
    if codes:
        with io.open(path, "w", encoding="utf-8", newline="\n") as handle:
            handle.write("\n".join(codes) + "\n")
    return codes


def has_rate(record):
    """1 where the record of an entry has an outlier rate."""
    body = json.loads(record)
    geometry = body.get("pdbx_vrpt_summary_geometry")
    geometry = geometry[0] if isinstance(geometry, list) and geometry else geometry
    return isinstance(geometry, dict) and geometry.get("percent_ramachandran_outliers") is not None


def main():
    wanted = int(sys.argv[1]) if len(sys.argv) > 1 and sys.argv[1].isdigit() else COUNT
    os.makedirs(CORPORA, exist_ok=True)
    os.makedirs(RULES, exist_ok=True)
    lost = [name for name in GRIDS if cached(RULES, name, CONTOURS % name) is None]
    lost += [code for code in NAMED if cached(CORPORA, "pdb_%s.txt" % code, MODEL % code) is None]
    held = 0
    for code in drawn():
        if held >= wanted:
            break
        record = cached(RULES, "entry_%s.json" % code, ENTRY % code)
        if record is None or not has_rate(record):
            continue
        held += 1 if cached(CORPORA, "pdb_%s.txt" % code, MODEL % code) is not None else 0
    print("  %d proteins of the draw, %d of the named files not given%s"
          % (held, len(lost), ": " + ", ".join(lost) if lost else ""))
    return 0 if held >= wanted and not lost else 1


if __name__ == "__main__":
    raise SystemExit(main())
