#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds sound_code_test on the host with the code of a recording and its transform, and runs it
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/sound_code"
INSTRUMENT="$TOP/includes/compute/instrument"
mkdir -p "$OUT"

"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Wno-missing-field-initializers "${EXACT_TYPES_FLAGS[@]}" \
    -o "$OUT/sound_code_test" "$HERE/sound_code_test.c" "$INSTRUMENT/sound_code/sound_code.c" \
    "$INSTRUMENT/fourier/fourier.c" "$INSTRUMENT/symmetric_eigen/symmetric_eigen.c" \
    "$TOP/deps/export/includes/base/arith/arith.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/sound_code_test"
