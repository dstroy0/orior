#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds kcr_tokens_check and holds the tokens of kcr_bytes.c to the rows of
# theory/noise_catalog/NoiseCatalog/Bytes.lean (kcr_tokens_check.c). The check takes kcr_bytes.c whole.
#
#     utils/test/includes/codecs/kcr/kcr_tokens_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/kcr_tokens_check"
mkdir -p "$OUT"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -I "$TOP/includes/embedded_types/include" -o "$OUT/kcr_tokens_check" \
    "$HERE/kcr_tokens_check.c" "$TOP/includes/codecs/kcr/kcr_range.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: kcr_tokens_check did not compile"; exit 2; }
"$OUT/kcr_tokens_check"
