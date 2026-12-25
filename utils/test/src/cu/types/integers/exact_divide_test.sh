#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../../.." && pwd)"
source "$TOP/utils/maint/engine/build_stamp.sh"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
build_stamp exact_divide_test

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/exact_divide_test.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/exact_divide_test"
        HOST_FLAGS=(-Xcompiler -fPIC)
        ;;
esac

rm -f "$BINARY"
exact_types_compile "${EXACT_TYPES_ARITHMETIC[@]}" || exit 1
EXACT_TYPES_PROGRAM_FLAGS=("${EXACT_TYPES_FLAGS[@]}")
exact_types_split_link "$BINARY" "$TEST/exact_divide_test.cu" "${EXACT_TYPES_OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build the test"; exit 1; }

"$BINARY"
STATUS=$?
echo "  exact divide test exit $STATUS"
exit "$STATUS"
