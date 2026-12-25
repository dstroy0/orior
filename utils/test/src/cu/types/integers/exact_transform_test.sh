#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds and runs the ladder test at three widths: the default 128 limbs, 4096 limbs on the stack, and 4194304 bits,
# past any stack, from the heap. The script passes extra arguments to nvcc as defines of the library and of the test
# (for example -DORIOR_EXACT_TRANSFORM_LIMBS=512u).
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../../.." && pwd)"
source "$TOP/utils/maint/engine/build_stamp.sh"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
build_stamp exact_transform_test

HOST_FLAGS=()
SUFFIX=""
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        SUFFIX=".exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        HOST_FLAGS=(-Xcompiler -fPIC)
        ;;
esac

CAP="$(nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2>/dev/null | head -1 | tr -d ' .')"
GENCODE=(-gencode "arch=compute_${CAP:-86},code=sm_${CAP:-86}")

# The test reaches the tables of MMgr from its .cu. The line of MMgr, the cellblock and the hooks of the device then
# compile as CUDA (exact_types_device_platform_link). nvcc links the test with its device link
STATUS=0
for WIDTH in ${EXACT_TEST_WIDTHS:-"-DORIOR_EXACT_LIMBS=128u" "-DORIOR_EXACT_LIMBS=4096u" \
             "-DORIOR_EXACT_BITS=4194304ull"}; do
    NAME="$(echo "$WIDTH" | tr -cd '0-9')"
    BINARY="$OUT/exact_transform_test_$NAME$SUFFIX"
    rm -f "$BINARY"
    EXACT_TYPES_EXTRA=("$WIDTH" "$@")
    exact_types_compile "${EXACT_TYPES_INTEGERS[@]}" > "$OUT/build_$NAME.log" 2>&1 &&
        INTEGER_OBJECTS=("${EXACT_TYPES_OBJECTS[@]}") &&
        exact_types_device_platform_link >> "$OUT/build_$NAME.log" 2>&1 &&
        # the test's .cu compiles at the library's width. exact_types_split_link gives the link each word that is no
        # .cu. A test of one width over a library of another writes the library's integers past the test's cells
        EXACT_TYPES_PROGRAM_FLAGS=("${EXACT_TYPES_FLAGS[@]}" "$WIDTH" "$@") &&
        exact_types_split_link "$BINARY" "$TEST/exact_transform_test.cu" "${INTEGER_OBJECTS[@]}" "${PLATFORM_LINK[@]}" >> "$OUT/build_$NAME.log" 2>&1
    [ -f "$BINARY" ] || { echo "  build failed at $WIDTH:"; cat "$OUT/build_$NAME.log"; exit 1; }
    "$BINARY"
    RESULT=$?
    [ "$RESULT" -eq 0 ] || STATUS=$RESULT
done
echo "  exact transform test exit $STATUS"
exit "$STATUS"
