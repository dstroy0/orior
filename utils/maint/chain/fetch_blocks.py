"""Fetch recent block headers from a public explorer and write them as a KAT corpus.

Read only. Hits mempool.space's public API, which needs no key and carries no account data. Each
response gives the fields of a header. A test checks the corpus offline afterwards, and does not
trust the explorer's own hash. The test hashes the 80 byte header that this script builds, and
compares the result against the id the explorer reported. A disagreement means either our algorithm
or their record is wrong, and the test says which.

Output: one JSON array at utils/maint/chain/blocks.json, newest first. Beside it, utils/maint/chain/blocks.bin holds the
same blocks as fixed records for the benches, which read no JSON. A record is 116 bytes: the height as four bytes,
least significant first, then the 80 bytes of the header as the chain holds them. Then the 32 bytes of the block hash
that the explorer reports, in the order that SHA256d gives them.

    python utils/maint/chain/fetch_blocks.py
    python utils/maint/chain/fetch_blocks.py --records

The first fetches, and writes both files. The second writes blocks.bin again from blocks.json, and fetches nothing.
"""
import json
import os
import struct
import sys
import time
import urllib.error
import urllib.request

API = "https://mempool.space/api"
WANTED = 1000
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "blocks.json")
RECORDS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "blocks.bin")


def record_of(block):
    """The 116 bytes of one block's record: its height, its header, and its hash in the order SHA256d gives it.

    The explorer prints each hash most significant byte first. The header and the record hold them least significant
    byte first. Thus each hash goes in reversed.
    """
    header = (struct.pack("<I", block["version"]) + bytes.fromhex(block["previousblockhash"])[::-1] +
              bytes.fromhex(block["merkle_root"])[::-1] +
              struct.pack("<III", block["timestamp"], block["bits"], block["nonce"]))
    return struct.pack("<I", block["height"]) + header + bytes.fromhex(block["id"])[::-1]


def records_written(blocks):
    """Each block's record, in the order of `blocks`, written to blocks.bin."""
    with open(RECORDS, "wb") as handle:
        for block in blocks:
            handle.write(record_of(block))


def get(path, attempts=4):
    """GET a path. A transient failure tries again after a pause, and each pause is longer than the one before."""
    for attempt in range(attempts):
        try:
            request = urllib.request.Request(
                API + path, headers={"User-Agent": "BTC-kat/0.1"})
            with urllib.request.urlopen(request, timeout=30) as response:
                return json.loads(response.read().decode())
        except (urllib.error.URLError, urllib.error.HTTPError, TimeoutError) as error:
            if attempt == attempts - 1:
                raise
            time.sleep(2 * (attempt + 1))
    return None


def main():
    if "--records" in sys.argv[1:]:
        with open(OUT) as handle:
            ordered = json.load(handle)
        records_written(ordered)
        print(f"[+] wrote {len(ordered)} records to {RECORDS}", flush=True)
        return

    tip = get("/blocks/tip/height")
    print(f"[*] chain tip height {tip}", flush=True)

    collected = {}
    height = tip

    # /v1/blocks/:height returns that block and the 14 below it. This walks down in strides.
    while len(collected) < WANTED and height > 0:
        try:
            batch = get(f"/v1/blocks/{height}")
        except Exception as error:
            print(f"[!] failed at height {height}: {error}", flush=True)
            break
        if not batch:
            break

        for block in batch:
            collected[block["height"]] = {
                "height": block["height"],
                "id": block["id"],
                "version": block["version"],
                "previousblockhash": block.get("previousblockhash"),
                "merkle_root": block["merkle_root"],
                "timestamp": block["timestamp"],
                "bits": block["bits"],
                "nonce": block["nonce"],
                "difficulty": block.get("difficulty"),
            }

        lowest = min(block["height"] for block in batch)
        height = lowest - 1
        if len(collected) % 150 < 15:
            print(f"[*] {len(collected)} blocks, down to height {lowest}", flush=True)
        time.sleep(0.12)

    ordered = [collected[key] for key in sorted(collected, reverse=True)][:WANTED]
    # The verifier cannot link a block that has no parent hash to the chain. Drop it here. Otherwise it
    # looks like a failure of the hash later.
    ordered = [block for block in ordered if block["previousblockhash"]]

    with open(OUT, "w") as handle:
        json.dump(ordered, handle, indent=1)
    records_written(ordered)

    if ordered:
        print(f"[+] wrote {len(ordered)} blocks to {OUT}", flush=True)
        print(f"    heights {ordered[-1]['height']} .. {ordered[0]['height']}", flush=True)
    else:
        print("[!] nothing collected", flush=True)
        sys.exit(1)


if __name__ == "__main__":
    main()
