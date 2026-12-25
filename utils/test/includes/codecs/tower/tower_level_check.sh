#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds tower_level_check and holds each rule of tower_level.c to levels by hand and to a reference by units. It
# holds each floor that assembles to the rule's level and back (tower_level_check.c).
#
#     utils/test/includes/codecs/tower/tower_level_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/tower_level_check"
mkdir -p "$OUT"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -I "$TOP/includes/embedded_types/include" -o "$OUT/tower_level_check" \
    "$HERE/tower_level_check.c" "$TOP/includes/codecs/tower/tower_level.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: tower_level_check did not compile"; exit 2; }
"$OUT/tower_level_check"
