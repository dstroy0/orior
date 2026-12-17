#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds arto into build/arto/arto with cc alone. arto links the engine's crystal pieces, which are C. It also links
# the readers of every source format the engine reads, krep, the coder and the host's tower. In place of the device it
# links engine_no_device.c, since arto reaches none. It lifts, lowers and seals on the host, and links no C library.
#
#     ui/arto/build_arto.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
source "$TOP/includes/file_defs/file_defs.sh"
source "$TOP/includes/exact_types/exact_types.sh"
OUT="$TOP/build/arto"
mkdir -p "$OUT"

# the folders whose C arto links: the coder and the tower, krep, and the readers of the sources and their codecs
PORTABLE=(cu/engine/analysis/tower cu/engine/analysis/compression ../includes/file_defs/krep ../includes/formats/stack
          ../includes/formats/cfg_json ../includes/formats/zarr ../includes/codecs/zstd ../includes/codecs/inflate
          ../includes/codecs/deflate ../includes/codecs/lz4 ../includes/codecs/snappy ../includes/codecs/blosc
          ../includes/formats/tiff ../includes/formats/hdf5 ../includes/codecs/zip ../includes/formats/dicom ../includes/codecs/ljpeg
          ../includes/formats/npy ../includes/formats/nrrd ../includes/formats/nifti ../includes/formats/parquet
          ../includes/formats/fits ../includes/codecs/rice ../includes/codecs/plio ../includes/codecs/hcompress)
INCLUDES=(-I "$TOP/src/cu/engine" -I "$TOP/includes/codecs/crc")
SOURCES=("$HERE/arto.c" "$TOP/src/cu/engine"/engine_{files,zarr,source,listing,seal,crystal,error,no_device}.c)
for portable in "${PORTABLE[@]}"; do
    INCLUDES+=(-I "$TOP/src/$portable")
    for source in "$TOP/src/$portable"/*.c; do
        [ -f "$source" ] && SOURCES+=("$source")
    done
done
# krep keeps its sections as members of a query file, and DICOM reads its decimals as exact integers. A k-file that
# goes to the disk takes its seal beside it (ksg_writing.h)
SOURCES+=("$TOP/includes/file_defs/qry/writer/qry_member.c" "$TOP/includes/file_defs/qry/qry_read.c"
          "$TOP/includes/file_defs/ksg/ksg_seal.c" "$TOP/includes/file_defs/ksg/ksg_writing.c"
          "${PLATFORM_QRY_RUN[@]}" "${EXACT_TYPES_INTEGERS[@]}" "${PLATFORM_MOUNT[@]}")
# the engine's runtime folders whose headers the crystal's pieces read
for header in cu/engine/runtime/obsignatio engine/runtime/obsignatio engine/analysis/tower engine/analysis/compression \
              ../includes/formats/stack; do
    INCLUDES+=(-I "$TOP/src/$header")
done

case "$(uname -s)" in
MINGW* | MSYS* | CYGWIN*)
    # On Windows arto compiles with clang for the target of MSVC. Then lld optimizes it whole through thin LTO, as it
    # does for the device arto of build_arto_device.sh
    CC=clang
    source "$TOP/ui/cli/lto_words.sh"
    clang --target=x86_64-pc-windows-msvc "${LTO_WORDS[@]}" "${LINK_WORDS[@]}" -std=c11 -O2 -g -Wall -Wextra \
        -Wl,/OPT:REF -Wl,/OPT:ICF "${EXACT_TYPES_FLAGS[@]}" "${INCLUDES[@]}" -I "$TOP" \
        -o "$OUT/arto.exe" "${SOURCES[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
    ;;
*)
    cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra \
        -ffunction-sections -fdata-sections -Wl,--gc-sections "${EXACT_TYPES_FLAGS[@]}" "${INCLUDES[@]}" -I "$TOP" \
        -o "$OUT/arto" "${SOURCES[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
    ;;
esac
echo "  built $OUT/arto"
