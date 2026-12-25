#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# The pool of the device (platform_device.h) on the GPU. A grid writes a temporary cell, and one thread reads it back. A
# movable cell goes through its handle. The pool refuses a take past its bytes.
#
# Then a program of its own declares a short bound for its waits. It sends a crossing past that bound. A last program
# ends while its kernel still runs, and the close must wait for that kernel. With BUILD_ONLY=1 the script runs none.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../.." && pwd)"
source "$TOP/utils/maint/engine/build_stamp.sh"
build_stamp platform_device_test

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/platform_device_test.exe"
        BOUND_BINARY="$OUT/platform_device_bound_test.exe"
        CLOSE_BINARY="$OUT/platform_device_close_test.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/platform_device_test"
        BOUND_BINARY="$OUT/platform_device_bound_test"
        CLOSE_BINARY="$OUT/platform_device_close_test"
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

rm -f "$BINARY" "$BOUND_BINARY" "$CLOSE_BINARY"
# the test is a program of the platform. Its kernels take their cells from the pool of the device, which the device
# line of the platform holds (exact_types_device_platform_link)
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
exact_types_device_platform_link || exit 1
EXACT_TYPES_PROGRAM_FLAGS=("${EXACT_TYPES_FLAGS[@]}")
exact_types_split_link "$BINARY" "$TEST/platform_device_test.cu" "${PLATFORM_LINK[@]}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build the test"; exit 1; }
exact_types_split_link "$BOUND_BINARY" "$TEST/platform_device_bound_test.cu" "${PLATFORM_LINK[@]}"
[ -f "$BOUND_BINARY" ] || { echo "  build failed: nvcc could not build the test of the bound"; exit 1; }
exact_types_split_link "$CLOSE_BINARY" "$TEST/platform_device_close_test.cu" "${PLATFORM_LINK[@]}"
[ -f "$CLOSE_BINARY" ] || { echo "  build failed: nvcc could not build the test of the close"; exit 1; }
[ "${BUILD_ONLY:-0}" = 1 ] && { echo "  built in $OUT"; exit 0; }

"$BINARY"
STATUS=$?
echo "  platform device test exit $STATUS"
"$BOUND_BINARY"
BOUND_STATUS=$?
echo "  platform device bound test exit $BOUND_STATUS"
"$CLOSE_BINARY"
CLOSE_STATUS=$?
echo "  platform device close test exit $CLOSE_STATUS"
[ "$STATUS" -eq 0 ] && [ "$BOUND_STATUS" -eq 0 ] && [ "$CLOSE_STATUS" -eq 0 ]
