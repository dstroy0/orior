#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds deflate_zlib_check and holds deflate_zlib_encode to the streams of zlib 1.3.1 (deflate_zlib_check.c).
#
#     utils/test/includes/codecs/deflate/deflate_zlib_check.sh
#
# deflate_zlib_vectors.py writes the expected streams with the zlib that Python links, which must be 1.3.1. The check
# links no zlib, and so its expected streams come from outside the code it tests. The text input is the source of
# the writer under test.
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/deflate_zlib_check"
rm -rf "$OUT/vectors"
mkdir -p "$OUT/vectors"
python3 -I "$HERE/deflate_zlib_vectors.py" "$OUT/vectors" "$TOP/deps/base/includes/codecs/deflate/deflate_zlib.c" ||
    { echo "  vectors failed: deflate_zlib_vectors.py wrote no streams"; exit 2; }
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/deflate_zlib_check" "$HERE/deflate_zlib_check.c" \
    "$TOP/deps/base/includes/codecs/deflate/deflate_zlib.c" "$TOP/deps/base/includes/codecs/zip/zip_crc.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: deflate_zlib_check did not compile"; exit 2; }
inputs=()
for index in $(seq 0 12); do
    inputs+=("$OUT/vectors/in_$index")
done
"$OUT/deflate_zlib_check" "$OUT/vectors/streams.bin" "${inputs[@]}"
