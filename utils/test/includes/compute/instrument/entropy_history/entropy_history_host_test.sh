#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# The host body of the entropy history, with no device. The program links the shared C and the host body, as arto
# links them. It holds the history and the cloud to the count of the host.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
OUT="$TOP/build/entropy_history"
mkdir -p "$OUT"
HISTORY="$TOP/includes/compute/instrument/entropy_history"

cc "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" \
    -o "$OUT/entropy_history_host_test" "$TEST/entropy_history_host_test.c" "$HISTORY/entropy_history.c" \
    "$HISTORY/entropy_history_host.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/entropy_history_host_test"
STATUS=$?
echo "  entropy history host test exit $STATUS"
exit "$STATUS"
