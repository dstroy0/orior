#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# The tool measures the construction set of the register lane's VHDL where GHDL and Yosys are on the path
# (vhdl_construction_set.cpp). It synthesizes each form alone, and the cost of a form is its longest path. It writes
# the set as vhdl.kcs under the build's output. The C++ compiler compiles the code generator, keymath, key_schedule,
# krep and the tool, with no platform of the device (PLATFORM_DEVICE_ABSENT). The C compiler compiles cycle.c, the
# exact integer's pieces and MMgr's line.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../.." && pwd)"
CYCLE="$TOP/src/cu/engine/analysis/cycle"
CYCLE_CU="$TOP/src/cu/engine/analysis/cycle"
CODEGEN="$TOP/src/cu/transpiler/rmc"
CODEGEN_CU="$TOP/src/cu/transpiler/rmc"
CODEGEN_CU_2_EXPORT="$TOP/deps/export/includes/text/parsers"
CODEGEN_CU_2="$TOP/deps/base/includes/text/parsers"
KEYMATH="$TOP/src/cu/engine/analysis/keymath"
KEYMATH_CU="$TOP/src/cu/engine/analysis/keymath"
KEY_SCHEDULE="$TOP/src/cu/engine/analysis/key_schedule"
KEY_SCHEDULE_CU="$TOP/src/cu/engine/analysis/key_schedule"
KREP="$TOP/deps/base/includes/file_defs/krep"
KREP_CU="$TOP/deps/base/includes/file_defs/krep"
NO_ROUNDING_EXPORT="$TOP/deps/export/includes/base/exact_types/integers"
NO_ROUNDING="$TOP/deps/base/includes/base/exact_types/integers"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
source "$TOP/utils/maint/engine/build_stamp.sh"
build_stamp vhdl_construction_set

command -v ghdl > /dev/null 2>&1 || { echo "  not run: GHDL is not on the path"; exit 0; }
command -v yosys > /dev/null 2>&1 || { echo "  not run: Yosys is not on the path"; exit 0; }
INCLUDES=(-I "$TOP/src/cu/engine" -I "$TOP/deps/base/includes/codecs/crc" -I "$CYCLE" -I "$CYCLE_CU" -I "$CODEGEN" -I "$CODEGEN_CU" -I "$CODEGEN_CU_2_EXPORT" -I "$CODEGEN_CU_2" -I "$KEYMATH" -I "$KEYMATH_CU"
          -I "$KEY_SCHEDULE" -I "$KEY_SCHEDULE_CU" -I "$KREP" -I "$KREP_CU" -I "$NO_ROUNDING_EXPORT" -I "$NO_ROUNDING" "${FILE_DEFS_MMGR_FLAGS[@]}")
BINARY="$OUT/vhdl_construction_set"
rm -f "$BINARY"
OBJECTS=()
for source in "${FILE_DEFS_FORMATS[@]}" "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}" \
              "$CYCLE/cycle.c" "$KREP"/krep_{io,sections}.c; do
    object="$OUT/$(basename "$source" .c)_kcs.o"
    rm -f "$object"
    cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra "${INCLUDES[@]}" -c "$source" -o "$object"
    [ -f "$object" ] || { echo "  build failed: $(basename "$source") did not compile"; exit 1; }
    OBJECTS+=("$object")
done
for source in "$KEYMATH_CU/keymath.cu" "$KEY_SCHEDULE_CU/key_schedule.cu" "$CODEGEN_CU"/*.cu "$TOP/includes/file_defs/krs/ruleset_flat"/*.cu \
              "$TEST/vhdl_target.cu" "$TEST/yosys_script.cu" "$TEST/vhdl_construction_set.cpp"; do
    object="$OUT/$(basename "$source")_kcs.o"
    rm -f "$object"
    "$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c++20 -O2 -Wall -Wextra "${INCLUDES[@]}" -DPLATFORM_DEVICE_ABSENT -x c++ -c "$source" -o "$object"
    [ -f "$object" ] || { echo "  build failed: $(basename "$source") did not compile"; exit 1; }
    OBJECTS+=("$object")
done
"$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -o "$BINARY" "${OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}"
[ -f "$BINARY" ] || { echo "  build failed: the tool did not link"; exit 1; }

# the work folder is the system's own temporary folder, as record_vhdl_test.sh's is
WORK="$(mktemp -d "${TMPDIR:-/tmp}/vhdl_construction_set.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT
"$BINARY" "$WORK" "$TOP/src/cu/transpiler/lstar/protocol/table/vhdl.krs" "$OUT/vhdl.kcs"
STATUS=$?
echo "  vhdl construction set exit $STATUS"
exit "$STATUS"
