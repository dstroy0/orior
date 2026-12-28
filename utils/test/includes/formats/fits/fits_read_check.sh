#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds fits_read_check and holds the FITS reader to files of known elements (fits_read_check.c).
#
#     utils/test/includes/formats/fits/fits_read_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/fits_read_check"
mkdir -p "$OUT/files"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/fits_read_check" "$HERE/fits_read_check.c" "$TOP/deps/base/includes/formats/fits/fits.c" \
    "$TOP/deps/base/includes/formats/fits/fits_tiles.c" "$TOP/deps/base/includes/codecs/rice/rice.c" "$TOP/deps/base/includes/codecs/plio/plio.c" \
    "$TOP/deps/base/includes/codecs/hcompress/hcompress.c" \
    "$TOP/deps/base/includes/codecs/inflate/inflate_blocks.c" "$TOP/deps/base/includes/codecs/inflate/inflate_huffman.c" \
    "$TOP/deps/base/includes/codecs/zip/zip_crc.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: fits_read_check did not compile"; exit 2; }
"$OUT/fits_read_check" "$OUT/files"
