#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds tiff_shard_check and holds a TIFF's grid of tiles to the file written back byte for byte
# (tiff_shard_check.c). Its cases are the files tiff_bridge_check writes, and so it runs that check first.
#
#     utils/test/includes/formats/tiff/tiff_shard_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/tiff_shard_check"
mkdir -p "$OUT/files"
bash "$HERE/tiff_bridge_check.sh" > /dev/null ||
    { echo "  tiff_bridge_check failed, and its files are this check's cases"; exit 2; }
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/tiff_shard_check" "$HERE/tiff_shard_check.c" \
    "$TOP/deps/base/includes/formats/tiff"/tiff_*.c "$TOP/deps/base/includes/codecs/ljpeg/ljpeg.c" "$TOP/deps/base/includes/codecs/zip/zip_crc.c" \
    "$TOP/deps/base/includes/codecs/deflate/deflate_zlib.c" "$TOP/deps/base/includes/codecs/inflate"/inflate_*.c \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: tiff_shard_check did not compile"; exit 2; }
"$OUT/tiff_shard_check" "$TOP/build/tiff_bridge_check/files" "$OUT/files"
