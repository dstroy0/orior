#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds blosc_replay_check and holds blosc_parse and blosc_replay to the chunks of c-blosc 1.17 to 1.21
# (blosc_replay_check.c).
#
#     utils/test/includes/codecs/blosc/blosc_replay_check.sh <libblosc.so>
#
# blosc_replay_vectors.py writes the chunks with the libblosc at <libblosc.so>. The check links no libblosc, and so its
# chunks come from outside the code it tests.
set -u

if [ "$#" -ne 1 ]; then
    echo "usage: blosc_replay_check.sh <libblosc.so>"
    exit 2
fi
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/blosc_replay_check"
rm -rf "$OUT/vectors"
mkdir -p "$OUT/vectors"
python3 -I "$HERE/blosc_replay_vectors.py" "$OUT/vectors" "$1" ||
    { echo "  vectors failed: blosc_replay_vectors.py wrote no chunks"; exit 2; }
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/blosc_replay_check" "$HERE/blosc_replay_check.c" \
    "$TOP/deps/base/includes/codecs/blosc/blosc.c" "$TOP/deps/base/includes/codecs/lz4/lz4.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: blosc_replay_check did not compile"; exit 2; }
"$OUT/blosc_replay_check" "$OUT/vectors"
