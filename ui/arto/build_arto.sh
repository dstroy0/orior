#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds arto into build/arto/arto with cc alone. arto links the crystal's bridges in includes/compute/entry, which are C. It
# also links the readers of every source format, krep, the coder and the host's tower. It reads no header and links no
# file of the engine. In place of the device it links entry_no_device.c, since arto reaches none. It lifts, lowers and
# seals on the host, and links no C library.
#
#     ui/arto/build_arto.sh
#
# A bench links the parts of arto in place of its command line. It names its C in ARTO_PROGRAM and its program in
# ARTO_NAME, and the build then writes build/<ARTO_NAME>_host/<ARTO_NAME>.
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/file_defs/file_defs.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
NAME="${ARTO_NAME:-arto}"
PROGRAM=("$HERE/arto.c" "$HERE/arto_sieve.c")
if [ -n "${ARTO_PROGRAM:-}" ]; then
    # the paths split at each space, and so no path of the bench holds a space
    PROGRAM=($ARTO_PROGRAM)
fi
OUT="$TOP/build/arto"
[ -n "${ARTO_NAME:-}" ] && OUT="$TOP/build/${ARTO_NAME}_host"
mkdir -p "$OUT"

# The folders whose C arto links. They hold the coder and the tower, krep, and the readers of the sources and their
# codecs. The noise catalog that -N sieves by is the last
PORTABLE=(../includes/codecs/tower ../includes/file_defs/kcr ../includes/codecs/kcr ../includes/file_defs/krep ../includes/formats/stack
          ../includes/formats/cfg_json ../includes/formats/zarr ../includes/codecs/zstd ../includes/codecs/inflate
          ../includes/codecs/deflate ../includes/codecs/lz4 ../includes/codecs/snappy ../includes/codecs/blosc
          ../includes/formats/tiff ../includes/formats/hdf5 ../includes/codecs/zip ../includes/formats/dicom ../includes/codecs/ljpeg
          ../includes/formats/npy ../includes/formats/nrrd ../includes/formats/nifti ../includes/formats/parquet
          ../includes/formats/fits ../includes/codecs/rice ../includes/codecs/plio ../includes/codecs/hcompress
          ../includes/compute/instrument/noise_catalog)
INCLUDES=(-I "$TOP/includes/codecs/crc" -I "$TOP/includes/formats/stack")
SOURCES=("${PROGRAM[@]}" "$TOP/includes/compute/entry"/entry_{files,zarr,source,listing,seal,crystal,error,no_device}.c)
for portable in "${PORTABLE[@]}"; do
    INCLUDES+=(-I "$TOP/src/$portable")
    for source in "$TOP/src/$portable"/*.c; do
        [ -f "$source" ] && SOURCES+=("$source")
    done
done
# krep keeps its k-files on the disk through krep_disk.c, with no part of qry. With -s, ksg_writing.c writes each
# file's seal beside it. DICOM reads its decimals as exact integers
SOURCES+=("$TOP/includes/file_defs/krep/disk/krep_disk.c" "$TOP/includes/file_defs/ksg/ksg_seal.c"
          "$TOP/includes/file_defs/ksg/ksg_writing.c" "${EXACT_TYPES_INTEGERS[@]}" "${PLATFORM_MOUNT[@]}")
# The period that the reader of periodic interference reads: the shared C and the host body
SOURCES+=("$TOP/includes/compute/period/period.c" "$TOP/includes/compute/period/period_host.c")
case "$(uname -s)" in
MINGW* | MSYS* | CYGWIN*)
    # On Windows arto compiles with clang for the target of MSVC. Then lld optimizes it whole through thin LTO, as it
    # does for the device arto of build_arto_device.sh
    CC=clang
    source "$TOP/includes/program/build_parts/lto_words.sh"
    clang --target=x86_64-pc-windows-msvc "${LTO_WORDS[@]}" "${LINK_WORDS[@]}" -std=c11 -O2 -g -Wall -Wextra \
        -Wl,/OPT:REF -Wl,/OPT:ICF "${EXACT_TYPES_FLAGS[@]}" "${INCLUDES[@]}" -I "$TOP" \
        -o "$OUT/$NAME.exe" "${SOURCES[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
    ;;
*)
    cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra \
        -ffunction-sections -fdata-sections -Wl,--gc-sections "${EXACT_TYPES_FLAGS[@]}" "${INCLUDES[@]}" -I "$TOP" \
        -o "$OUT/$NAME" "${SOURCES[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
    ;;
esac
echo "  built $OUT/$NAME"
