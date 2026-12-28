#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds kcr_values_check and holds the coder of a plane to the rows of theory/noise_catalog/NoiseCatalog/Values.lean
# (kcr_values_check.c). The check takes compression_context.c whole.
#
#     utils/test/includes/codecs/kcr/kcr_values_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/kcr_values_check"
KCR="$TOP/deps/base/includes/codecs/kcr"
mkdir -p "$OUT"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -I "$TOP/deps/embedded_types/include" -o "$OUT/kcr_values_check" \
    "$HERE/kcr_values_check.c" "$KCR/kcr_range.c" "$KCR/kcr_context.c" "$KCR/kcr_strip.c" "$KCR/kcr_bytes.c" \
    "$TOP/deps/base/includes/codecs/tower/tower_host.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: kcr_values_check did not compile"; exit 2; }
"$OUT/kcr_values_check"
