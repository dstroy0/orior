#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds the bench of the reader of periodic interference with the parts of the device arto. It then runs the bench once
# for each source. The cells that period keeps fit the first read of a process. Thus each source has a process of its
# own. The output of each run goes to build/noise_periodic_bench/runs/<source name>.txt. -M names the budget of each
# run, as it does for arto.
#
#     utils/bench/noise_periodic/noise_periodic_bench.sh [-M bytes] <source>...
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../.." && pwd)"
NAME=noise_periodic_bench
MEMORY=()
if [ "${1:-}" = "-M" ]; then
    MEMORY=(-M "$2")
    shift 2
fi
mkdir -p "$TOP/build/$NAME"
ARTO_NAME="$NAME" ARTO_PROGRAM="$HERE/$NAME.c" bash "$TOP/deps/arto/ui/arto/build_arto_device.sh" > "$TOP/build/$NAME/build.txt" 2>&1 ||
    { tail -20 "$TOP/build/$NAME/build.txt"; echo "  build failed: the bench did not build"; exit 1; }
BINARY="$TOP/build/$NAME/$NAME.exe"
[ -f "$BINARY" ] || BINARY="$TOP/build/$NAME/$NAME"
[ -f "$BINARY" ] || { echo "  build failed: no program under build/$NAME"; exit 1; }
OUT="$TOP/build/$NAME/runs"
mkdir -p "$OUT"
FAILED=0
for source in "$@"; do
    name="$(basename "$source")"
    "$BINARY" "${MEMORY[@]+"${MEMORY[@]}"}" "$source" > "$OUT/$name.txt" 2>&1 || FAILED=$((FAILED + 1))
    grep -v "^noise periodic bench:" "$OUT/$name.txt"
done
echo "  noise periodic bench: $# sources, $FAILED failed"
[ "$FAILED" -eq 0 ]
