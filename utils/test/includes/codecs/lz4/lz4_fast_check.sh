#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds lz4_fast_check and holds lz4_block_fast to the blocks of liblz4 1.9.3 to 1.10.0, and each block's parse to
# its replay (lz4_fast_check.c).
#
#     utils/test/includes/codecs/lz4/lz4_fast_check.sh <liblz4.so>
#
# lz4_fast_vectors.py writes the expected blocks with the liblz4 at <liblz4.so>. The check links no liblz4, and so its
# expected blocks come from outside the code it tests. The text input is the source of the code under test.
set -u

if [ "$#" -ne 1 ]; then
    echo "usage: lz4_fast_check.sh <liblz4.so>"
    exit 2
fi
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/lz4_fast_check"
rm -rf "$OUT/vectors"
mkdir -p "$OUT/vectors"
python3 -I "$HERE/lz4_fast_vectors.py" "$OUT/vectors" "$1" "$TOP/deps/base/includes/codecs/lz4/lz4.c" ||
    { echo "  vectors failed: lz4_fast_vectors.py wrote no blocks"; exit 2; }
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/lz4_fast_check" "$HERE/lz4_fast_check.c" "$TOP/deps/base/includes/codecs/lz4/lz4.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: lz4_fast_check did not compile"; exit 2; }
"$OUT/lz4_fast_check" "$OUT/vectors"
