#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# The device arm of the renderer against the host arm. The script compiles the host arm as C11 with the device arm
# marked present, and the device arm and the test as CUDA. It links them with the line of MMgr, the platform and the
# job interface of tessera through the device link of nvcc. The program holds each render of the device to the host.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../../.." && pwd)"
RENDER="$TOP/src/cu/engine/render"
source "$TOP/utils/maint/engine/build_stamp.sh"
build_stamp raster_device_test

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/raster_device_test.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/raster_device_test"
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
source "$TOP/includes/build_sources.sh"
# the host arm, its device stubs left out as the device arm is present
EXACT_TYPES_EXTRA=(-I "$RENDER" -DORIOR_RASTER_HAVE_CUDA=1)
exact_types_device_platform_link || exit 1
exact_types_compile "$RENDER/orior_raster.c" "$RENDER/orior_raster_output.c" "$TOP/deps/base/includes/file_defs/qry/writer"/*.c "$TOP/deps/base/includes/file_defs/ksg/ksg_seal.c" "$TOP/deps/base/includes/file_defs/ksg/ksg_writing.c" \
    "${PLATFORM_QRY_RUN[@]}" "$TOP/deps/base/includes/file_defs/qry/qry_read.c" || exit 1
HOST_OBJECTS=("${EXACT_TYPES_OBJECTS[@]}")
rm -f "$BINARY"
EXACT_TYPES_PROGRAM_FLAGS=(-I "$RENDER" -DORIOR_RASTER_HAVE_CUDA=1 "${EXACT_TYPES_FLAGS[@]}")
exact_types_split_link "$BINARY" "$TEST/raster_device_test.cu" "$RENDER/raster.cu" "$RENDER/raster_entry.cu" "${HOST_OBJECTS[@]}" "${PLATFORM_LINK[@]}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build the test"; exit 1; }

"$BINARY"
STATUS=$?
echo "  raster device test exit $STATUS"
exit "$STATUS"
