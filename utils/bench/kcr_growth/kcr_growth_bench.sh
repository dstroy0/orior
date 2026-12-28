#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds the bench of the growth of a crystal with the parts of the host arto, then runs it once for each source. The
# output of each run goes to build/kcr_growth_bench_host/runs/<source name>.txt.
#
#     utils/bench/kcr_growth/kcr_growth_bench.sh <source>...
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../.." && pwd)"
NAME=kcr_growth_bench
mkdir -p "$TOP/build/${NAME}_host"
ARTO_NAME="$NAME" ARTO_PROGRAM="$HERE/$NAME.c" bash "$TOP/deps/arto/ui/arto/build_arto.sh" > "$TOP/build/${NAME}_host/build.txt" 2>&1 ||
    { tail -20 "$TOP/build/${NAME}_host/build.txt"; echo "  build failed: the bench did not build"; exit 1; }
BINARY="$TOP/build/${NAME}_host/$NAME.exe"
[ -f "$BINARY" ] || BINARY="$TOP/build/${NAME}_host/$NAME"
OUT="$TOP/build/${NAME}_host/runs"
mkdir -p "$OUT"
FAILED=0
for source in "$@"; do
    name="$(basename "$source")"
    "$BINARY" "$source" > "$OUT/$name.txt" 2>&1 || FAILED=$((FAILED + 1))
    cat "$OUT/$name.txt"
done
echo "  kcr growth bench: $# sources, $FAILED failed"
[ "$FAILED" -eq 0 ]
