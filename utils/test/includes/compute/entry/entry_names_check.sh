#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds entry_names_check twice, with the Windows map of entry_names.h and without it, and runs both
# (entry_names_check.c).
#
#     utils/test/includes/compute/entry/entry_names_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/entry_names_check"
mkdir -p "$OUT"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
failed=0
for windows in 0 1; do
    cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
        "${EXACT_TYPES_FLAGS[@]}" -DENGINE_NAMES_WINDOWS="$windows" -o "$OUT/entry_names_check_$windows" \
        "$HERE/entry_names_check.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
        { echo "  build failed: entry_names_check did not compile"; exit 2; }
    "$OUT/entry_names_check_$windows" || failed=1
done
exit "$failed"
