#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds fourier_test on the host with the transform and the measurements that stand on it, and runs it
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/fourier"
mkdir -p "$OUT"

INSTRUMENT="$TOP/includes/compute/instrument"
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/fourier_test" "$HERE/fourier_test.c" \
    "$INSTRUMENT/fourier/fourier.c" "$INSTRUMENT/space_curve/space_curve.c" "$INSTRUMENT/pcg64/pcg64.c" \
    "$INSTRUMENT/spectral_exponent/spectral_exponent.c" "$INSTRUMENT/shaped_field/shaped_field.c" \
    "$INSTRUMENT/value_levels/value_levels.c" \
    "$INSTRUMENT/dimension_count/dimension_count.c" "$INSTRUMENT/symbol_entropy/symbol_entropy.c" \
    "$TOP/deps/export/includes/base/arith/arith.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/fourier_test"
