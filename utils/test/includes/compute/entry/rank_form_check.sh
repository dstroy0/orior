#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds rank_form_check and holds the rank form of entry_listing.c to the rows of
# theory/noise_catalog/NoiseCatalog/RankForm.lean (rank_form_check.c). The check takes entry_listing.c whole. The
# linker then drops the parts that the rows do not reach, and the coder and the tower with them.
#
#     utils/test/includes/compute/entry/rank_form_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/rank_form_check"
mkdir -p "$OUT"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    -ffunction-sections -fdata-sections -Wl,--gc-sections "${EXACT_TYPES_FLAGS[@]}" \
    -I "$TOP/includes/embedded_types/include" -I "$TOP" -o "$OUT/rank_form_check" "$HERE/rank_form_check.c" \
    "$TOP/includes/compute/entry"/entry_{error,files,source}.c "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: rank_form_check did not compile"; exit 2; }
"$OUT/rank_form_check"
