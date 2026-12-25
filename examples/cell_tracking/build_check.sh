#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# the checkers of cell_tracking/src/check, each one C file read apart from the program: points_check (S0 and S1's
# .readings and .points) and output_check (S11's nodes file and submission against the .points and .links). Host work
# alone, with no engine and no device
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$ROOT/.." && pwd)"
source "$ROOT/maint/build_stamp.sh"
build_stamp check
CHECK="$ROOT/src/check"
TOOLS=(points_check output_check)

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        SUFFIX=.exe
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        SUFFIX=
        ;;
esac

# Each checker is a program of the platform. It takes MMgr's headers and links the platform: the process stage, the
# pool and the system calls
source "$TOP/../ui/cli/toolchain_where.sh"
source "$TOP/../includes/base/exact_types/exact_types.sh"
exact_types_platform_link || exit 1
for tool in "${TOOLS[@]}"; do
    BINARY="$OUT/$tool$SUFFIX"
    rm -f "$BINARY"
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*)
            # The split link compiles its .cu items alone. Each checker compiles first as C11 with MMgr's folders
            # (exact_types_device_program), and its object goes to the link. The options of cl take their dash form,
            # which the shell of MSYS does not read as a path
            EXACT_TYPES_EXTRA=(-Xcompiler "-W4 -D_CRT_SECURE_NO_WARNINGS")
            exact_types_compile "$CHECK/$tool.c" &&
                exact_types_split_link "$BINARY" "${EXACT_TYPES_OBJECTS[@]}" "${PLATFORM_LINK[@]}" ;;
        *)
            cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra "${FILE_DEFS_MMGR_FLAGS[@]}" -o "$BINARY" \
                "$CHECK/$tool.c" "${PLATFORM_LINK[@]}" ;;
    esac
    STATUS=$?
    if [ "$STATUS" -ne 0 ] || [ ! -f "$BINARY" ]; then
        echo "  build failed: $tool.c did not build (exit $STATUS)"
        exit 1
    fi
    echo "  built $BINARY"
done
for tool in "${TOOLS[@]}"; do
    build_publish "$OUT/$tool$SUFFIX" || exit 1
done
