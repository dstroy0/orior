#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds exact_rational_test on the host with the exact fractions and the exact integers under them, and runs it
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/exact_rational"
mkdir -p "$OUT"

"${CC:-cc}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/exact_rational_test" \
    "$HERE/exact_rational_test.c" "$TOP/includes/compute/instrument/exact_rational/exact_rational.c" \
    "$TOP/deps/export/includes/base/arith/arith.c" "${EXACT_TYPES_INTEGERS[@]}" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/exact_rational_test"
