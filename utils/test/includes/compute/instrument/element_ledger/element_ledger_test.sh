#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds element_ledger_test on the host with the table of the elements, and runs it
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/element_ledger"
mkdir -p "$OUT"

"${CC:-cc}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/element_ledger_test" \
    "$HERE/element_ledger_test.c" "$TOP/includes/compute/instrument/element_ledger/element_ledger.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/element_ledger_test"
