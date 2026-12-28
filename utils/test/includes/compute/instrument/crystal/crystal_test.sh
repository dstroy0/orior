#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds crystal_test on the host with the exact decimals, the exact period and the readers of a crystal, and runs it.
# The test writes its deposits into build/crystal
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/crystal"
INSTRUMENT="$TOP/includes/compute/instrument"
mkdir -p "$OUT"

"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Wno-missing-field-initializers "${EXACT_TYPES_FLAGS[@]}" \
    -o "$OUT/crystal_test" "$HERE/crystal_test.c" "$INSTRUMENT"/crystal_deposit/crystal_{deposit,text}.c \
    "$INSTRUMENT/crystal_symmetry/crystal_symmetry.c" "$INSTRUMENT/crystal_grid/crystal_grid.c" \
    "$INSTRUMENT/exact_decimal/exact_decimal.c" "$INSTRUMENT/exact_period/exact_period.c" \
    "$INSTRUMENT/exact_rational/exact_rational.c" "$TOP/deps/export/includes/base/arith/arith.c" \
    "${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
cd "$TOP" || exit 1
"$OUT/crystal_test"
