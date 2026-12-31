#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds bench_entropy against the tree's SHA-256 and runs it: each collision entropy estimator's bias and error
# over nine sources and four lengths, then the Renyi ladder to order five.
#
#     utils/bench/bench_entropy.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/bench"
mkdir -p "$OUT"

cc "${FILE_DEFS_LTO_CC[@]}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/bench_entropy" "$HERE/bench_entropy.c" \
    "$TOP/deps/base/includes/codecs/sha256/sha256.c" "$TOP/deps/export/includes/base/arith/arith.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/bench_entropy"
