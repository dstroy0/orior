#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds bench_cycles against orior and the tree's SHA-256, and runs it: each of orior's engines timed over three
# corpora and seven needle lengths, every engine's count held against the naive one's, and the engine orior_choose
# picks read against the fastest. Exit 0 where every engine agrees.
#
#     utils/bench/bench_cycles.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
SIFT="$TOP/includes/compute/instrument/orior"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/bench"
mkdir -p "$OUT"

cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra -I "$SIFT" "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/bench_cycles" "$HERE/bench_cycles.c" \
    "$TOP/deps/base/includes/codecs/sha256/sha256.c" "$SIFT/orior_core.c" "$SIFT/orior_field.c" "$SIFT/orior_steer.c" \
    "$SIFT/orior_steer_count.c" "$SIFT/orior_steer_plan.c" "$SIFT/scan.c" "$TOP/deps/export/includes/base/arith/arith.c" "${EXACT_TYPES_ARITHMETIC[@]}" \
    "${EXACT_TYPES_LIBRARIES[@]}" || exit 1
"$OUT/bench_cycles"
