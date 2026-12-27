#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds the device arto into build/arto_device/arto. It links the sources of the host arto (build_arto.sh). In it,
# entry_device.cu takes the place of entry_no_device.c, and arto_device.cu holds the jobs of the device. The device
# arto is no job of tessera. Its link takes no part of tessera, and it reads no header and links no file of the engine.
#
# Where the host reaches a device, the crystal's pieces lift, lower and seal on it. Where the host reaches none, they
# run on the host, as they do in the host arto. The architectures are the words of the call, or the part's own where
# there are none.
#
#     ui/arto/build_arto_device.sh [sm_86 ...]
#
# A bench links the parts of arto in place of its command line. It names its C in ARTO_PROGRAM and its program in
# ARTO_NAME, and the build then writes build/<ARTO_NAME>/<ARTO_NAME>.
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
source "$TOP/utils/maint/engine/build_stamp.sh"
NAME="${ARTO_NAME:-arto}"
PROGRAM=("$HERE/arto.c" "$HERE/arto_sieve.c")
if [ -n "${ARTO_PROGRAM:-}" ]; then
    # the paths split at each space, and so no path of the bench holds a space
    PROGRAM=($ARTO_PROGRAM)
fi
BUILD_OUT="$TOP/build/${ARTO_NAME:-arto_device}"
build_stamp "${ARTO_NAME:-arto_device}"

# the words of the host compiler and of the link. On Windows the link writes the program's symbols beside it
HOST_FLAGS=()
LINK_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/$NAME.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor -Xcompiler -Z7)
        LINK_FLAGS=(-Xlinker -DEBUG -Xlinker -OPT:REF -Xlinker -OPT:ICF)
        ;;
    *)
        BINARY="$OUT/$NAME"
        HOST_FLAGS=(-Xcompiler -fPIC)
        ;;
esac

ARCHES="${*:-}"
if [ -z "$ARCHES" ]; then
    CAP="$(nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2>/dev/null | head -1 | tr -d ' .')"
    ARCHES="sm_${CAP:-86}"
fi
GENCODE=()
for one in $ARCHES; do
    GENCODE+=(-gencode "arch=compute_${one#sm_},code=${one}")
done

source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/file_defs/file_defs.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"

# the folders whose C arto links, as build_arto.sh names them
PORTABLE=(../includes/codecs/tower ../includes/file_defs/kcr ../includes/codecs/kcr ../includes/file_defs/krep ../includes/formats/stack
          ../includes/formats/cfg_json ../includes/formats/zarr ../includes/codecs/zstd ../includes/codecs/inflate
          ../includes/codecs/deflate ../includes/codecs/lz4 ../includes/codecs/snappy ../includes/codecs/blosc
          ../includes/formats/tiff ../includes/formats/hdf5 ../includes/codecs/zip ../includes/formats/dicom ../includes/codecs/ljpeg
          ../includes/formats/npy ../includes/formats/nrrd ../includes/formats/nifti ../includes/formats/parquet
          ../includes/formats/fits ../includes/codecs/rice ../includes/codecs/plio ../includes/codecs/hcompress
          ../includes/compute/instrument/noise_catalog)
INCLUDES=(-I "$TOP/includes/codecs/crc" -I "$TOP/includes/formats/stack" -I "$TOP")
SOURCES=("${PROGRAM[@]}" "$TOP/includes/compute/entry"/entry_{files,zarr,source,listing,seal,crystal,error}.c)
for portable in "${PORTABLE[@]}"; do
    INCLUDES+=(-I "$TOP/src/$portable")
    for source in "$TOP/src/$portable"/*.c; do
        [ -f "$source" ] && SOURCES+=("$source")
    done
done
# krep keeps its k-files on the disk through krep_disk.c, with no part of qry. With -s, ksg_writing.c writes each
# file's seal beside it
SOURCES+=("$TOP/includes/file_defs/krep/disk/krep_disk.c" "$TOP/includes/file_defs/ksg/ksg_seal.c"
          "$TOP/includes/file_defs/ksg/ksg_writing.c" "${EXACT_TYPES_INTEGERS[@]}" "${PLATFORM_MOUNT[@]}")
# the shared C of the period that the reader of periodic interference reads. Its device body is among the .cu sources
SOURCES+=("$TOP/includes/compute/period/period.c")

# the process stage, the pool and the system calls of the platform, with no run of tessera
PLATFORM_SOURCES=()
for source in "${EXACT_TYPES_PLATFORM[@]}"; do
    [[ "$source" == *tessera* ]] || PLATFORM_SOURCES+=("$source")
done
CU_SOURCES=("$TOP/includes/compute/entry/entry_device.cu" "$HERE/arto_device.cu"
            "$TOP/includes/codecs/obsignatio/obsignatio_hash.cu"
            "$TOP/includes/codecs/kcr/compression_floors.cu" "$TOP/includes/compute/period/period_device.cu")
EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}" "${FILE_DEFS_MMGR_FLAGS[@]}")
rm -f "$BINARY"

case "$(uname -s)" in
MINGW* | MSYS* | CYGWIN*)
    # On Windows the C of arto and of the platform compiles with clang to bitcode. Then lld optimizes it whole through
    # thin LTO at the link. nvcc accepts MSVC alone as its host compiler. Thus the host pass of each .cu stays
    # MSVC's, as plain objects that lld links beside the bitcode
    CC=clang
    source "$TOP/includes/program/build_parts/lto_words.sh"
    TARGET=x86_64-pc-windows-msvc
    EXACT_TYPES_COMPILE_WORDS=(clang "--target=$TARGET" -std=c11 -O2 -g "${LTO_WORDS[@]}")
    EXACT_TYPES_EXTRA=("${INCLUDES[@]}" "${FILE_DEFS_MMGR_FLAGS[@]}")
    exact_types_compile "${SOURCES[@]}" "${PLATFORM_SOURCES[@]}" || exit 1
    C_OBJECTS=("${EXACT_TYPES_OBJECTS[@]}")
    EXACT_TYPES_EXTRA=()
    # the line of MMgr, the cellblock and the device hooks of the platform, with no job of tessera
    exact_types_device_platform || exit 1
    DEVICE_OBJECTS=("${EXACT_TYPES_DEVICE_LINE[@]}")
    CU_WORDS=(nvcc "${EXACT_TYPES_PROGRAM_FLAGS[@]}" "${EXACT_TYPES_FLAGS[@]}")
    exact_types_split_built CU_WORDS "${CU_SOURCES[@]}" || exit 1
    CU_OBJECTS=("${SHARED_OBJECTS[@]}")
    # the cubin of each architecture, from the device objects of the line and of the .cu sources
    exact_types_split_arches
    stem="${BINARY%.*}"
    for arch in "${EXACT_TYPES_ARCHES[@]}"; do
        cubins=()
        for object in "${DEVICE_OBJECTS[@]}" "${CU_OBJECTS[@]}"; do
            key="$arch|$object"
            [ -n "${EXACT_TYPES_SPLIT_DEVICE_OF["$key"]+set}" ] && cubins+=("${EXACT_TYPES_SPLIT_DEVICE_OF["$key"]}")
        done
        nvcc "${HOST_FLAGS[@]}" -dlink -dlto -cubin "-arch=sm_$arch" -o "$stem.sm_$arch.cubin" "${cubins[@]}" || exit 1
    done
    clang "--target=$TARGET" -g "${LINK_WORDS[@]}" -Wl,/OPT:REF -Wl,/OPT:ICF -o "$BINARY" "${C_OBJECTS[@]}" \
        "${DEVICE_OBJECTS[@]}" "${CU_OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}" || exit 1
    ;;
*)
    EXACT_TYPES_EXTRA=("${INCLUDES[@]}" "${FILE_DEFS_MMGR_FLAGS[@]}")
    exact_types_compile "${SOURCES[@]}" || exit 1
    ARTO_OBJECTS=("${EXACT_TYPES_OBJECTS[@]}")
    exact_types_compile "${PLATFORM_SOURCES[@]}" || exit 1
    PLATFORM_OBJECTS=("${EXACT_TYPES_OBJECTS[@]}")
    EXACT_TYPES_EXTRA=()
    # the line of MMgr, the cellblock and the device hooks of the platform, with no job of tessera
    exact_types_device_platform || exit 1
    DEVICE_OBJECTS=("${EXACT_TYPES_DEVICE_LINE[@]}")
    exact_types_split_link "$BINARY" "${LINK_FLAGS[@]+"${LINK_FLAGS[@]}"}" "${ARTO_OBJECTS[@]}" \
        "${PLATFORM_OBJECTS[@]}" "${DEVICE_OBJECTS[@]}" "${CU_SOURCES[@]}" "${EXACT_TYPES_LIBRARIES[@]}"
    ;;
esac
[ -f "$BINARY" ] || { echo "  build failed: the device arto did not link"; exit 1; }
echo "  built $BINARY"
