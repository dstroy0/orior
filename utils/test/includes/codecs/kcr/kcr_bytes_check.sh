#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds kcr_bytes_check and codes each file named with kcr's byte coder, in the blocks of the byte form of a crystal
# (kcr_bytes_check.c).
#
#     utils/test/includes/codecs/kcr/kcr_bytes_check.sh <file>...
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/kcr_bytes_check"
mkdir -p "$OUT"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -I "$TOP/deps/embedded_types/include" -o "$OUT/kcr_bytes_check" \
    "$HERE/kcr_bytes_check.c" "$TOP/deps/base/includes/codecs/kcr/kcr_bytes.c" "$TOP/deps/base/includes/codecs/kcr/kcr_range.c" \
    "$TOP/deps/base/includes/codecs/deflate/deflate_tokens.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: kcr_bytes_check did not compile"; exit 2; }
status=0
for file in "$@"; do
    "$OUT/kcr_bytes_check" "$file" || status=1
done
exit $status
