#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODULE="$(cd "$TEST/../../../../../../../src/cu/engine/nbody/max_tree" && pwd)"
MODULE_CU="$(cd "$TEST/../../../../../../../src/cu/engine/nbody/max_tree" && pwd)"
TOP="$(cd "$MODULE/../../../../.." && pwd)"
source "$TOP/utils/maint/engine/build_stamp.sh"
source "$TOP/includes/exact_types/exact_types.sh"
build_stamp max_tree_test

EXACT_ROOT="${ORIOR_EXACT_ROOT:-$TOP/includes/exact_types/integers}"
RESIDUAL_LIMBS="$(sed -n 's/^#define ENGINE_RESIDUAL_LIMBS \([0-9]*\)u.*/\1/p' "$TOP/src/cu/engine"/engine_config_*.h)"
[ -n "$RESIDUAL_LIMBS" ] || { echo "  build failed: no ENGINE_RESIDUAL_LIMBS in engine_config_*.h"; exit 1; }
FITTED_LIMBS=1
while [ "$FITTED_LIMBS" -lt $((RESIDUAL_LIMBS + 1)) ]; do
    FITTED_LIMBS=$((FITTED_LIMBS * 2))
done
EXACT_LIMBS="${ORIOR_EXACT_LIMBS:-$FITTED_LIMBS}"
EXACT_DIGITS=$(( (EXACT_LIMBS * 32 * 1000 - 1) / 3322 ))
if [ "$EXACT_DIGITS" -gt 1024 ]; then
    EXACT_DIGITS=1024
fi
INCLUDES=(-I "$TOP/src/cu/engine" -I "$MODULE" -I "$MODULE_CU" -I "$EXACT_ROOT"
          "-DORIOR_EXACT_LIMBS=${EXACT_LIMBS}u" "-DORIOR_EXACT_DIGITS=${EXACT_DIGITS}u" "${EXACT_TYPES_FLAGS[@]}")

case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/max_tree_levels_test.exe"
        MSVC_BIN="$(ls -d "/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC"/*/bin/Hostx64/x64 2>/dev/null | tail -1)"
        if [ -z "$MSVC_BIN" ]; then
            MSVC_BIN="$(ls -d "/c/Program Files/Microsoft Visual Studio"/*/*/VC/Tools/MSVC/*/bin/Hostx64/x64 2>/dev/null | tail -1)"
        fi
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/max_tree_levels_test"
        HOST_FLAGS=()
        ;;
esac

rm -f "$BINARY"
# each source compiled one time for its words (shared_objects.sh)
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        C_WORDS=(nvcc "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2" "${INCLUDES[@]}") ;;
    *)
        C_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]}" -O2 "${INCLUDES[@]}") ;;
esac
shared_objects_built C_WORDS "$MODULE"/max_tree_{build,nodes,pairs}.c \
    "${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}" "${FILE_DEFS_LINEA[@]}" \
    "$TEST"/max_tree_levels_test_{draw,agree}.c || exit 1
OBJECTS=("${SHARED_OBJECTS[@]}")
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        EXACT_TYPES_PROGRAM_FLAGS=()
        exact_types_split_link "$BINARY" "${OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}" ;;
    *)
        cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]}" -o "$BINARY" "${OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}" ;;
esac
[ -f "$BINARY" ] || { echo "  build failed: the test did not link"; exit 1; }

"$BINARY"
STATUS=$?
echo "  max_tree levels test exit $STATUS"
exit "$STATUS"
