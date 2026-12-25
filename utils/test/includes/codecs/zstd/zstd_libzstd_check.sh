#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds zstd_libzstd_check and holds zstd_libzstd_encode to the frames of libzstd 1.5.2 to 1.5.6
# (zstd_libzstd_check.c).
#
#     utils/test/includes/codecs/zstd/zstd_libzstd_check.sh <libzstd.so>
#
# zstd_libzstd_vectors.py writes the expected frames with the libzstd at <libzstd.so>, which must be a release from
# 1.5.2 to 1.5.6. The check links no libzstd, and so its expected frames come from outside the code it tests. The text
# input is the source of the writer under test.
set -u

if [ "$#" -ne 1 ]; then
    echo "usage: zstd_libzstd_check.sh <libzstd.so>"
    exit 2
fi
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/zstd_libzstd_check"
rm -rf "$OUT/vectors"
mkdir -p "$OUT/vectors"
python3 -I "$HERE/zstd_libzstd_vectors.py" "$OUT/vectors" "$1" "$TOP/includes/codecs/zstd/zstd_libzstd.c" ||
    { echo "  vectors failed: zstd_libzstd_vectors.py wrote no frames"; exit 2; }
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/zstd_libzstd_check" "$HERE/zstd_libzstd_check.c" \
    "$TOP"/includes/codecs/zstd/zstd_*.c "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: zstd_libzstd_check did not compile"; exit 2; }
inputs=()
for index in $(seq 0 16); do
    inputs+=("$OUT/vectors/in_$index")
done
"$OUT/zstd_libzstd_check" "$OUT/vectors/frames.bin" "${inputs[@]}"
