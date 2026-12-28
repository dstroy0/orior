#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds and runs sass_lane_needs: which forms a real lane asks sass.krs for, and which of those it leaves empty.
# No device and no CUDA toolchain; the record programs are the host oracle's own
#
#     src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/sass_lane_needs.sh
set -u

TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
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
NO_ROUNDING_EXPORT="$TOP/deps/export/includes/base/exact_types/integers"
NO_ROUNDING="$TOP/deps/base/includes/base/exact_types/integers"
source "$TOP/includes/build_sources.sh"
CUBIN="$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding"
OUT="$TOP/build/sass_lane_needs"
mkdir -p "$OUT"

INCLUDES=(-I "$TOP/src/cu/engine" -I "$TOP/deps/base/includes/codecs/crc" -I "$CYCLE" -I "$CYCLE_CU" -I "$CODEGEN" -I "$CODEGEN_CU" -I "$CODEGEN_CU_2_EXPORT" -I "$CODEGEN_CU_2" -I "$KEYMATH" -I "$KEYMATH_CU"
    -I "$KEY_SCHEDULE" -I "$KEY_SCHEDULE_CU" -I "$NO_ROUNDING_EXPORT" -I "$NO_ROUNDING" "${FILE_DEFS_MMGR_FLAGS[@]}" -I "$CUBIN" -I "$TOP/utils/test/src/cu/engine/analysis/cycle")
OBJECTS=()
for source in "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c "${FILE_DEFS_FORMATS[@]}" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c; do
    object="$OUT/$(printf '%s' "${source#"$TOP"/}" | tr '/' '_').o"
    cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra -I "$TOP/src/cu/engine" -I "$CUBIN" -I "$TOP/deps/export/includes/text/parsers" -I "$TOP/deps/base/includes/text/parsers" \
        "${FILE_DEFS_MMGR_FLAGS[@]}" -c "$source" -o "$object" || exit 1
    OBJECTS+=("$object")
done
# cycle.c is the host oracle that runs a lane, which nothing here does. This needs only the encoder and the layout.
# On this host cycle.c wants __ehdr_start, which the linker gives an ELF and not a PE
for source in "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}"; do
    object="$OUT/$(basename "$source" .c).o"
    cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra "${INCLUDES[@]}" -c "$source" -o "$object" || exit 1
    OBJECTS+=("$object")
done
# the assembly printer and the device's code generator run on the record machine and call the host oracle, the
# cycle.c left out above. Nothing here writes a lane, it only decides one
for source in "$KEYMATH_CU/keymath.cu" "$KEY_SCHEDULE_CU/key_schedule.cu" "$CODEGEN_CU"/*.cu "$TOP/includes/file_defs/krs/ruleset_flat"/*.cu \
    "$CUBIN/sass_target.cu" "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/sass_lane_needs.cpp"; do
    case "$(basename "$source")" in
        asm_printer_*.cu | codegen*.cu) continue ;;
        *) ;;
    esac
    object="$OUT/$(basename "$source").o"
    "$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c++20 -O2 -Wall "${INCLUDES[@]}" -DPLATFORM_DEVICE_ABSENT -x c++ -c "$source" -o "$object" || exit 1
    OBJECTS+=("$object")
done
"$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -o "$OUT/sass_lane_needs" "${OBJECTS[@]}" -lpthread || exit 1

# the path of the ruleset starts at the top of the tree, which is where the generator reads it from
cd "$TOP" || exit 1
"$OUT/sass_lane_needs"
