#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# The test checks the record machine's lane as VHDL against the host oracle where GHDL is on the path. The C++ compiler
# compiles the code generator, keymath, key_schedule, krep and the test, with no platform of the device
# (PLATFORM_DEVICE_ABSENT). The C compiler compiles cycle.c, the exact integer's pieces and MMgr's line. GHDL analyzes
# and runs each schedule of each program's lane at once, each in a folder of its own under the build's output. Where
# the build's output holds vhdl.kcs (vhdl_construction_set.sh), that construction set cuts the lane as well. GHDL's
# LLVM backend runs the benches where the system has it.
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
build_stamp record_vhdl_test

command -v ghdl > /dev/null 2>&1 || { echo "  not run: GHDL is not on the path"; exit 0; }
# The LLVM and GCC backends compile each bench to code of the machine, which runs it far faster than the mcode backend
if [ -x "$(command -v ghdl-llvm)" ]; then
    export GHDL_BACKEND=llvm
elif [ -x "$(command -v ghdl-gcc)" ]; then
    export GHDL_BACKEND=gcc
fi
INCLUDES=(-I "$TOP/src/cu/engine" -I "$TOP/deps/base/includes/codecs/crc" -I "$CYCLE" -I "$CYCLE_CU" -I "$CODEGEN" -I "$CODEGEN_CU" -I "$CODEGEN_CU_2_EXPORT" -I "$CODEGEN_CU_2" -I "$KEYMATH" -I "$KEYMATH_CU"
          -I "$KEY_SCHEDULE" -I "$KEY_SCHEDULE_CU" -I "$KREP" -I "$KREP_CU" -I "$NO_ROUNDING_EXPORT" -I "$NO_ROUNDING" "${FILE_DEFS_MMGR_FLAGS[@]}")
BINARY="$OUT/record_vhdl_test"
rm -f "$BINARY"
OBJECTS=()
for source in "${FILE_DEFS_FORMATS[@]}" "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}" \
              "$CYCLE/cycle.c" "$KREP"/krep_{io,sections}.c; do
    object="$OUT/$(basename "$source" .c)_vhdl.o"
    rm -f "$object"
    cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra "${INCLUDES[@]}" -c "$source" -o "$object"
    [ -f "$object" ] || { echo "  build failed: $(basename "$source") did not compile"; exit 1; }
    OBJECTS+=("$object")
done
for source in "$KEYMATH_CU/keymath.cu" "$KEY_SCHEDULE_CU/key_schedule.cu" "$CODEGEN_CU"/*.cu "$TOP/includes/file_defs/krs/ruleset_flat"/*.cu \
              "$TEST/vhdl_target.cu" "$TEST/yosys_script.cu" "$TEST/record_vhdl_test.cpp"; do
    object="$OUT/$(basename "$source")_vhdl.o"
    rm -f "$object"
    "$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c++20 -O2 -Wall -Wextra "${INCLUDES[@]}" -DPLATFORM_DEVICE_ABSENT -x c++ -c "$source" -o "$object"
    [ -f "$object" ] || { echo "  build failed: $(basename "$source") did not compile"; exit 1; }
    OBJECTS+=("$object")
done
"$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -o "$BINARY" "${OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}"
[ -f "$BINARY" ] || { echo "  build failed: the test did not link"; exit 1; }

# The work folder holds a folder for each job, made new for each run, in the build folder of the test
WORK="$OUT/record_vhdl_work"
rm -rf "$WORK"
mkdir -p "$WORK"
# where Yosys is on the path too, the test synthesizes each lane as well
SYNTHESIS=()
if command -v yosys > /dev/null 2>&1; then
    SYNTHESIS=(--synthesis)
fi
CONSTRUCTION=()
if [ -f "$OUT/vhdl.kcs" ]; then
    CONSTRUCTION=(--construction "$OUT/vhdl.kcs")
fi
"$BINARY" "$WORK" "$TEST/record_vhdl_bench.vhd" "${SYNTHESIS[@]}" "${CONSTRUCTION[@]}"
STATUS=$?
echo "  record vhdl test exit $STATUS"
exit "$STATUS"
