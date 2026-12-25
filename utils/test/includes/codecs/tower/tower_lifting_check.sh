#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds tower_lifting_check and holds the 5/3 step of tower_lifting.h and the floor plan of tower_host.c to the rows
# of theory/noise_catalog/NoiseCatalog/Tower.lean (tower_lifting_check.c).
#
#     utils/test/includes/codecs/tower/tower_lifting_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/tower_lifting_check"
mkdir -p "$OUT"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -I "$TOP/includes/embedded_types/include" -o "$OUT/tower_lifting_check" \
    "$HERE/tower_lifting_check.c" "$TOP/includes/codecs/tower/tower_host.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: tower_lifting_check did not compile"; exit 2; }
"$OUT/tower_lifting_check"
