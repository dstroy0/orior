#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds krep_shard_check and holds the shard of krep_io.c to the rows of
# theory/noise_catalog/NoiseCatalog/Shard.lean (krep_shard_check.c). The check takes krep_io.c and krep_sections.c
# whole. The linker then drops the parts that the rows do not reach.
#
#     utils/test/includes/file_defs/krep/krep_shard_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/krep_shard_check"
mkdir -p "$OUT"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    -ffunction-sections -fdata-sections -Wl,--gc-sections "${EXACT_TYPES_FLAGS[@]}" \
    -I "$TOP/includes/embedded_types/include" -I "$TOP" -o "$OUT/krep_shard_check" "$HERE/krep_shard_check.c" \
    "$TOP/includes/compute/entry/entry_error.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: krep_shard_check did not compile"; exit 2; }
"$OUT/krep_shard_check"
