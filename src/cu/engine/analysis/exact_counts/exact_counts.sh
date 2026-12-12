#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# exact_counts.sh: builds exact_counts (exact_counts_frames.c) into build/exact_counts where its sources are newer, then
# runs it with the words given. It links apart from the engine library. Every source, the exact integers too, compiles
# at the width that exact_counts.h names, and the engine's library is at its own. It links no C library.
#
#     src/cu/engine/analysis/exact_counts/exact_counts.sh <frames.u16le> <width> <height> <first frame> <frames>
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
source "$TOP/includes/exact_types/exact_types.sh"
OUT="$TOP/build/exact_counts"
mkdir -p "$OUT"
BINARY="$OUT/exact_counts"
LIMBS="$(sed -n 's/^#define EXACT_COUNTS_LIMBS \([0-9]*\)u.*/\1/p' "$HERE/exact_counts.h")"
[ -n "$LIMBS" ] || { echo "  build failed: no EXACT_COUNTS_LIMBS in exact_counts.h"; exit 2; }
KCR="$TOP/includes/codecs/kcr"
SOURCES=("$HERE/exact_counts_frames.c" "$HERE/exact_counts.c" "$KCR"/kcr_*.c "${EXACT_TYPES_INTEGERS[@]}"
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}")
built="$BINARY"
[ -f "$built.exe" ] && built="$built.exe"
stale=0
[ -f "$built" ] || stale=1
for source in "${SOURCES[@]}" "$HERE/exact_counts.h" "$KCR/kcr_codec.h" "$KCR/kcr_internal.h"; do
    [ "$source" -nt "$built" ] && stale=1
done
if [ "$stale" -eq 1 ]; then
    cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra \
        "-DORIOR_EXACT_LIMBS=${LIMBS}u" "${EXACT_TYPES_FLAGS[@]}" -o "$BINARY" "${SOURCES[@]}" ||
        { echo "  build failed: exact_counts did not compile"; exit 2; }
fi
"$BINARY" "$@"
