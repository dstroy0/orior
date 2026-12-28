#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds dicom_write_check and holds the bridge from a crystal to its DICOM parent to the bytes that went in. The check
# reads each series that it writes with its side bytes. It then writes every member again, byte for byte (dicom_read.c).
#
#     utils/test/includes/formats/dicom/dicom_write_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/dicom_write_check"
mkdir -p "$OUT/series"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# the series' zips go through the tree's own zip and DICOM modules, as an ingest reads them
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/dicom_write_check" "$HERE/dicom_write_check.c" \
    "$TOP/deps/base/includes/formats/dicom"/dicom_*.c "$TOP/deps/base/includes/codecs/ljpeg/ljpeg.c" "$TOP/deps/base/includes/codecs/zip"/zip_*.c \
    "${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: dicom_write_check did not compile"; exit 2; }
"$OUT/dicom_write_check" "$OUT/series"
