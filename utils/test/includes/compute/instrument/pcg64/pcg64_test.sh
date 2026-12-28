#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds pcg64_test on the host with the draws of numpy and the measurements that take them, and runs it
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/pcg64"
mkdir -p "$OUT"

INSTRUMENT="$TOP/includes/compute/instrument"
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/pcg64_test" "$HERE/pcg64_test.c" \
    "$INSTRUMENT/pcg64/pcg64.c" "$INSTRUMENT/match_rate/match_rate.c" "$INSTRUMENT/bit_volume/bit_volume.c" \
    "$INSTRUMENT/symmetric_eigen/symmetric_eigen.c" "$INSTRUMENT/dispersion/dispersion.c" \
    "$TOP/deps/export/includes/base/arith/arith.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/pcg64_test"
