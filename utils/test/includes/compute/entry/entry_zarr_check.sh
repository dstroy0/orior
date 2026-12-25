#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Puts the zarr v2 stores of entry_zarr_stores.py through arto: each into a shard, through -t, and back through -d.
#
#     utils/test/includes/compute/entry/entry_zarr_check.sh <arto> <python of zarr-python 2>
#
# A store that stores.txt marks "bridge" must come back file for file and byte for byte. A store marked "none" has no
# bridge, and -d must refuse it and write no file. The stores come from zarr-python and its c-blosc, outside this tree.
set -u

if [ "$#" -ne 2 ]; then
    echo "usage: entry_zarr_check.sh <arto> <python of zarr-python 2>"
    exit 2
fi
ARTO="$1"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/entry_zarr_check"
rm -rf "$OUT"
mkdir -p "$OUT/stores" "$OUT/shards"
"$2" -I "$HERE/entry_zarr_stores.py" "$OUT/stores" || { echo "  stores failed: entry_zarr_stores.py wrote none"; exit 2; }
passed=0
failed=0
say() {
    if [ "$2" = pass ]; then
        passed=$((passed + 1))
    else
        failed=$((failed + 1))
        echo "  FAIL  $1: $3"
    fi
}
while read -r name answer; do
    store="$OUT/stores/$name.zarr"
    shard="$OUT/shards/$name.ksh"
    back="$OUT/shards/$name.back"
    "$ARTO" -o "$shard" "$store" > "$OUT/shards/$name.said" 2>&1
    made=$?
    if [ "$answer" = bridge ]; then
        [ "$made" -eq 0 ] && [ -s "$shard" ] && say "$name" pass || say "$name" fail "arto wrote no shard"
        "$ARTO" -t "$shard" > /dev/null 2>&1 && say "$name" pass || say "$name" fail "-t refuses the shard"
        "$ARTO" -d -o "$back" "$shard" > /dev/null 2>&1 && say "$name" pass || say "$name" fail "-d refuses the shard"
        diff -r -q "$store" "$back" > /dev/null 2>&1 && say "$name" pass ||
            say "$name" fail "the files back differ from the store's"
    else
        written="$OUT/shards/$name.written"
        crystal="$(ls "$OUT/shards/$name".k* 2>/dev/null | head -1)"
        if [ -n "$crystal" ] && "$ARTO" -d -o "$written" "$crystal" > /dev/null 2>&1; then
            say "$name" fail "-d wrote a store with no bridge"
        else
            say "$name" pass
        fi
        [ ! -e "$written" ] || [ -z "$(find "$written" -type f)" ] && say "$name" pass ||
            say "$name" fail "-d left files of a store with no bridge"
    fi
done < "$OUT/stores/stores.txt"
echo "  entry_zarr_check: $((passed + failed)) checks, $failed failed"
[ "$failed" -eq 0 ]
