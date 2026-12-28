#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds protein_test on the host with the reader of a protein, its shape, the levels and the period of a line, and runs
# it
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/protein"
INSTRUMENT="$TOP/includes/compute/instrument"
mkdir -p "$OUT"

"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Wno-missing-field-initializers "${EXACT_TYPES_FLAGS[@]}" \
    -o "$OUT/protein_test" "$HERE/protein_test.c" "$INSTRUMENT/protein_model/protein_model.c" \
    "$INSTRUMENT/protein_shape/protein_shape.c" "$INSTRUMENT/symmetric_eigen/symmetric_eigen.c" \
    "$INSTRUMENT/value_levels/value_levels.c" "$INSTRUMENT/sequence_period/sequence_period.c" \
    "$INSTRUMENT/exact_decimal/exact_decimal.c" "$INSTRUMENT/exact_rational/exact_rational.c" \
    "$TOP/deps/export/includes/base/arith/arith.c" "${EXACT_TYPES_INTEGERS[@]}" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/protein_test"
