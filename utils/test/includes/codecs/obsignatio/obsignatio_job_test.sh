#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# The seals of the lanes and of a stream of bits as jobs of the device, held to obsignatio_lanes and obsignatio_bits
# byte for byte, and an offset past the stream refused both ways.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../.." && pwd)"
OBSIGNATIO="$TOP/includes/codecs/obsignatio"
source "$TOP/utils/maint/engine/build_stamp.sh"
build_stamp obsignatio_job_test

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/obsignatio_job_test.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/obsignatio_job_test"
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
source "$TOP/includes/base/exact_types/exact_types.sh"
# the program is a program of the platform, and links what exact_types_platform_link compiles
exact_types_device_platform_link || exit 1
INCLUDES=(-I "$TOP/src/cu/engine" -I "$TOP/src/c/engine" -I "$OBSIGNATIO" "${FILE_DEFS_MMGR_FLAGS[@]}")
rm -f "$BINARY"
EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}")
exact_types_split_link "$BINARY" "$TEST/obsignatio_job_test.cu" "$OBSIGNATIO/obsignatio_hash.cu" \
    "$OBSIGNATIO"/obsignatio_{seal,job}.cu "${PLATFORM_LINK[@]}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build the test"; exit 1; }

"$BINARY"
STATUS=$?
echo "  obsignatio job test exit $STATUS"
exit "$STATUS"
