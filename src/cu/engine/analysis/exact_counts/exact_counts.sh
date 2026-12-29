#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# exact_counts.sh: builds exact_counts (exact_counts_frames.c) into build/exact_counts where its sources are newer, then
# runs it with the words given. It links apart from the engine library, and it links no C library.
#
#     src/cu/engine/analysis/exact_counts/exact_counts.sh <frames.u16le> <width> <height> <first frame> <frames>
#
#     src/cu/engine/analysis/exact_counts/exact_counts.sh transfer <frames.u16le> <width> <height> <first frame> <frames>
#
#     src/cu/engine/analysis/exact_counts/exact_counts.sh code <frames.u16le> <width> <height> <first frame> <frames> <out>
#
#     src/cu/engine/analysis/exact_counts/exact_counts.sh arith <frames.u16le> <width> <height> <first frame> <frames> <out>
#
#     src/cu/engine/analysis/exact_counts/exact_counts.sh bylevel <frames.u16le> <width> <height> <first frame> <frames>
#
#     src/cu/engine/analysis/exact_counts/exact_counts.sh fixed <frames.u16le> <width> <height> <first frame> <frames>
#
#     src/cu/engine/analysis/exact_counts/exact_counts.sh bylevelcode <frames.u16le> <width> <height> <first frame>
#         <frames> <out>
#
#     src/cu/engine/analysis/exact_counts/exact_counts.sh dicom <archive.zip> <series list>
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/exact_counts"
mkdir -p "$OUT"
BINARY="$OUT/exact_counts"
# the engine's context coder and its tower on the host
KCR="$TOP/deps/base/includes/codecs/kcr"
TOWER="$TOP/src/cu/engine/analysis/tower"
# the DICOM series of a zip go through the tree's own zip, inflate and DICOM modules
INGEST=("$TOP/deps/base/includes/formats/dicom"/dicom_*.c "$TOP/deps/base/includes/codecs/ljpeg/ljpeg.c" "$TOP/deps/base/includes/codecs/zip"/zip_*.c
    "$TOP/deps/export/includes/codecs/inflate"/inflate_*.c "$TOP/deps/export/includes/codecs/zip/zip_crc.c")
# the static voxels are the noise detector's, in C
STATIC="$TOP/includes/compute/instrument/noise_detector/noise_detector_static"
SOURCES=("$HERE/exact_counts_frames.c" "$HERE/exact_counts.c" "$HERE/exact_counts_transfer.c"
    "$HERE/exact_counts_code.c" "$HERE/exact_counts_arith.c" "$STATIC.c" "$KCR"/kcr_*.c "$TOP/deps/base/includes/codecs/tower/tower_host.c"
    "${INGEST[@]}"
    "${EXACT_TYPES_INTEGERS[@]}"
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}")
built="$BINARY"
[ -f "$built.exe" ] && built="$built.exe"
stale=0
[ -f "$built" ] || stale=1
for source in "${SOURCES[@]}" "$HERE/exact_counts.h" "$STATIC.h" "$KCR/kcr_codec.h" "$KCR/kcr_internal.h" \
    "$TOWER/tower.h" "$TOP/deps/base/includes/codecs/tower/tower_lifting.h" "$TOP/deps/base/includes/file_defs/kcr/tower_format.h"; do
    [ "$source" -nt "$built" ] && stale=1
done
if [ "$stale" -eq 1 ]; then
    cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra \
        "${EXACT_TYPES_FLAGS[@]}" -o "$BINARY" "${SOURCES[@]}" ||
        { echo "  build failed: exact_counts did not compile"; exit 2; }
fi
"$BINARY" "$@"
