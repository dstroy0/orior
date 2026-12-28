#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# The test reads every ruleset against its code generator's schema (ruleset_read_test.cu). It compares the files of
# each ruleset with each other for the relations that no set of them may have. Files that the caller names replace
# them. The C++ compiler compiles the code generator with no platform of the device (PLATFORM_DEVICE_ABSENT). The test
# needs no CUDA toolchain and no device
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../../.." && pwd)"
CODEGEN="$TOP/src/cu/transpiler/rmc"
CODEGEN_CU="$TOP/src/cu/transpiler/rmc"
CODEGEN_CU_2_EXPORT="$TOP/deps/export/includes/text/parsers"
CODEGEN_CU_2="$TOP/deps/base/includes/text/parsers"
source "$TOP/utils/maint/engine/build_stamp.sh"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
build_stamp ruleset_read_test

INCLUDES=(-I "$TOP/src/cu/engine" -I "$CODEGEN" -I "$CODEGEN_CU" -I "$CODEGEN_CU_2_EXPORT" -I "$CODEGEN_CU_2" "${FILE_DEFS_MMGR_FLAGS[@]}")
BINARY="$OUT/ruleset_read_test"
rm -f "$BINARY"
OBJECTS=()
# the formats and MMgr's line, as C: the ruleset reader reads a ruleset's .ksc as the run stores it (qry_member.h).
# The test is a program of the platform. It links the process stage, the pool, the system calls and the carcer
for source in "${FILE_DEFS_FORMATS[@]}" "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}"; do
    object="$OUT/$(basename "$source" .c)_rr.o"
    rm -f "$object"
    cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 "${INCLUDES[@]}" -c "$source" -o "$object"
    [ -f "$object" ] || { echo "  build failed: $(basename "$source") did not compile"; exit 1; }
    OBJECTS+=("$object")
done
for source in "$CODEGEN_CU"/*.cu "$TOP/deps/base/includes/file_defs/krs/ruleset_flat"/*.cu "$TEST/ruleset_read_test.cu"; do
    case "$(basename "$source")" in
        asm_printer_*.cu|codegen*.cu) continue ;;
    esac
    object="$OUT/$(basename "$source")_rr.o"
    rm -f "$object"
    "$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c++20 -O2 -Wall -Wextra "${INCLUDES[@]}" -DPLATFORM_DEVICE_ABSENT -x c++ -c "$source" -o "$object"
    [ -f "$object" ] || { echo "  build failed: $(basename "$source") did not compile"; exit 1; }
    OBJECTS+=("$object")
done
"$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -o "$BINARY" "${OBJECTS[@]}" -static "${EXACT_TYPES_LIBRARIES[@]}"
[ -f "$BINARY" ] || { echo "  build failed: the test did not link"; exit 1; }

platform_device_choice "$@"
"$BINARY" "${PLATFORM_WORDS[@]+"${PLATFORM_WORDS[@]}"}"
STATUS=$?
echo "  ruleset read test exit $STATUS"
exit "$STATUS"
