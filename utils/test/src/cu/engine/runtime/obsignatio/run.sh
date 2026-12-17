#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODULE="$(cd "$TEST/../../../../../../../src/cu/engine/runtime/obsignatio" && pwd)"
MODULE_CU="$(cd "$TEST/../../../../../../../src/cu/engine/runtime/obsignatio" && pwd)"
TOP="$(cd "$MODULE/../../../.." && pwd)"
source "$TOP/../includes/file_defs/file_defs.sh"
source "$TOP/../includes/exact_types/exact_types.sh"
# utils/maint/ is at the repository's root, one above src/
source "$(cd "$TOP/.." && pwd)/utils/maint/engine/build_stamp.sh"
build_stamp obsignatio_test

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/obsignatio_test.exe"
        EXTENSION=obj
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/obsignatio_test"
        EXTENSION=o
        HOST_FLAGS=(-Xcompiler -fPIC)
        ;;
esac

INCLUDES=(-I "$TOP/c/engine" -I "$TOP/cu/engine" -I "$MODULE" -I "$MODULE_CU" "${FILE_DEFS_MMGR_FLAGS[@]}")

# a part with no CUDA toolchain (the Pi) builds the seal and the test as C++, and the test asks the host's questions
if ! command -v nvcc > /dev/null 2>&1; then
    rm -f "$BINARY"
    OBJECTS=()
    for source in "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}"; do
        object="$OUT/$(basename "$source" .c)_test.$EXTENSION"
        rm -f "$object"
        cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra "${INCLUDES[@]}" -c "$source" -o "$object"
        [ -f "$object" ] || { echo "  build failed: $(basename "$source") did not compile"; exit 1; }
        OBJECTS+=("$object")
    done
    "$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c++20 -O2 -Wall -Wextra "${INCLUDES[@]}" -o "$BINARY" \
        -x c++ "$TEST"/obsignatio_test_{vectors,properties,streams,main}.cu "$MODULE_CU/../../../../../includes/codecs/obsignatio/obsignatio_hash.cu" "$MODULE_CU/obsignatio_seal.cu" \
        -x none "${OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}"
    [ -f "$BINARY" ] || { echo "  build failed: c++ could not build the test"; exit 1; }
    "$BINARY" "$TEST/test_vectors.json"
    STATUS=$?
    echo "  obsignatio test exit $STATUS (host only: no CUDA toolchain)"
    exit "$STATUS"
fi

ARCHES="${*:-}"
if [ -z "$ARCHES" ]; then
    CAP="$(nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2>/dev/null | head -1 | tr -d ' .')"
    ARCHES="sm_${CAP:-86}"
fi
GENCODE=()
for one in $ARCHES; do
    GENCODE+=(-gencode "arch=compute_${one#sm_},code=${one}")
done

rm -f "$BINARY"
# The test is a program of the platform: it links MMgr's line, the platform and the carcer. Its .cu sources reach the
# tables of MMgr in each pass. The line, the carcer and the device hooks thus compile as CUDA
# (exact_types_device_platform_link). nvcc links the test with its device link
exact_types_device_platform_link || exit 1
EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}")
exact_types_split_link "$BINARY" "$TEST"/obsignatio_test_{vectors,properties,streams,main}.cu "$MODULE_CU/../../../../../includes/codecs/obsignatio/obsignatio_hash.cu" "$MODULE_CU/obsignatio_seal.cu" "${PLATFORM_LINK[@]}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build the test"; exit 1; }

"$BINARY" "$TEST/test_vectors.json"
STATUS=$?
echo "  obsignatio test exit $STATUS"
exit "$STATUS"
