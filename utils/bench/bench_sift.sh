#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds bench_sift against orior and the tree's SHA-256, and runs it: candidates, skip distance and anchor
# independence over five corpora, the anchor picked by orior's census magnitude, by a shuffled order and by none.
#
#     utils/bench/bench_sift.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
SIFT="$TOP/includes/compute/instrument/orior"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/bench"
mkdir -p "$OUT"

cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra -I "$SIFT" "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/bench_sift" "$HERE/bench_sift.c" \
    "$TOP/deps/base/includes/codecs/sha256/sha256.c" "$SIFT/orior_core.c" "$SIFT/orior_field.c" "$SIFT/orior_steer.c" \
    "$SIFT/orior_steer_count.c" "$SIFT/orior_steer_plan.c" "$SIFT/scan.c" "$TOP/deps/export/includes/base/arith/arith.c" "${EXACT_TYPES_ARITHMETIC[@]}" \
    "${EXACT_TYPES_LIBRARIES[@]}" || exit 1
"$OUT/bench_sift"
