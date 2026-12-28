#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds zarr_shard_check and holds a zarr store's construction set and writer to the store written back byte for
# byte (zarr_shard_check.c). The check writes its own store under build/zarr_shard_check.
#
#     utils/test/includes/formats/zarr/zarr_shard_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/zarr_shard_check"
rm -rf "$OUT/files"
mkdir -p "$OUT/files"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/zarr_shard_check" "$HERE/zarr_shard_check.c" \
    "$TOP/deps/base/includes/formats/zarr/zarr_shard.c" "$TOP/deps/base/includes/formats/zarr/zarr_chunks.c" \
    "$TOP"/includes/codecs/zstd/zstd_*.c "$TOP/deps/base/includes/codecs/zip/zip_crc.c" "$TOP/deps/base/includes/codecs/blosc/blosc.c" \
    "$TOP/deps/base/includes/codecs/lz4/lz4.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: zarr_shard_check did not compile"; exit 2; }
"$OUT/zarr_shard_check" "$OUT/files"
