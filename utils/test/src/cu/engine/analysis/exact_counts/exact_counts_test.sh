#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# exact_counts_test.sh: builds exact_counts_test with no C library, and runs it.
# Its exit is the test's.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../../../.." && pwd)"
PART="$TOP/src/cu/engine/analysis/exact_counts"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
source "$TOP/utils/maint/engine/build_stamp.sh"
build_stamp exact_counts_test

BINARY="$OUT/exact_counts_test"
rm -f "$BINARY"
cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -o "$BINARY" "$TEST/exact_counts_test.c" \
    "$PART/exact_counts.c" "$PART/exact_counts_transfer.c" "$PART/exact_counts_code.c" "$PART/exact_counts_arith.c" \
    "${EXACT_TYPES_INTEGERS[@]}" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: exact_counts_test did not compile"; exit 1; }

"$BINARY"
STATUS=$?
echo "  exact counts test exit $STATUS"
exit "$STATUS"
