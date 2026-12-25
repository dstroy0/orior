#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# The host body of the period, with no device. The program links the shared C and the host body, as arto links them.
# Where the call names a file of the device test's output, each line that period_print wrote there must equal the
# host's.
#   Usage:  utils/test/includes/compute/period/period_host_test.sh [<output of period_test.sh>]
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
OUT="$TOP/build/period"
mkdir -p "$OUT"
PERIOD="$TOP/includes/compute/period"

cc "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" \
    -o "$OUT/period_host_test" "$TEST/period_host_test.c" "$PERIOD/period.c" "$PERIOD/period_host.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/period_host_test" > "$OUT/period_host_test.txt"
STATUS=$?
cat "$OUT/period_host_test.txt"
if [ "$STATUS" -eq 0 ] && [ -n "${1:-}" ]; then
    # the device test prints the three volumes first and in this order: 10 lines of measurement in all
    grep -E '^ +(period over|axis [0-9])' "$1" | head -10 > "$OUT/device_lines.txt"
    grep -E '^ +(period over|axis [0-9])' "$OUT/period_host_test.txt" > "$OUT/host_lines.txt"
    if cmp -s "$OUT/device_lines.txt" "$OUT/host_lines.txt"; then
        echo "  the host's $(wc -l < "$OUT/host_lines.txt") measurement lines equal the device's"
    else
        echo "  the host's measurement lines differ from the device's"
        diff "$OUT/device_lines.txt" "$OUT/host_lines.txt" | head -10
        STATUS=1
    fi
fi
echo "  period host test exit $STATUS"
exit "$STATUS"
