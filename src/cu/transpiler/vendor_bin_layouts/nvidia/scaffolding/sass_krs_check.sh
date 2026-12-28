#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds and runs the two checks for a hand edit of sass.krs. Neither of them needs a device or a CUDA toolchain:
#
#   sass_krs_assemble   every form sass.krs writes, assembled against the part's machine file
#   ruleset_read_one    one form written, to read what a construct puts out
#
#     src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/sass_krs_check.sh
#     src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/sass_krs_check.sh predicate_bitxor P0 P1 P2
#
# With arguments it writes that one form and stops; with none it assembles them all. The code generator is host code
# in .cu files compiled as C++, and the cubin writer is C
set -u

TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# the program is a program of the platform: it links the process stage, the pool, the system calls and the carcer
source "$TOP/includes/build_sources.sh"
CODEGEN="$TOP/src/cu/transpiler/rmc"
CODEGEN_CU="$TOP/src/cu/transpiler/rmc"
CODEGEN_CU_2_EXPORT="$TOP/deps/export/includes/text/parsers"
CODEGEN_CU_2="$TOP/deps/base/includes/text/parsers"
CUBIN="$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding"
OUT="$TOP/build/sass_krs_check"
mkdir -p "$OUT"

OBJECTS=()
for source in "$CODEGEN_CU"/*.cu "$TOP/includes/file_defs/krs/ruleset_flat"/*.cu "$CUBIN/sass_target.cu"; do
    case "$(basename "$source")" in
        asm_printer_*.cu | codegen*.cu) continue ;;
        *) ;;
    esac
    object="$OUT/$(basename "$source").o"
    "$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c++20 -O1 -Wall -Wextra -I "$TOP/src/cu/engine" -I "$TOP/src/cu/engine" "${FILE_DEFS_MMGR_FLAGS[@]}" -I "$CODEGEN" -I "$CODEGEN_CU" -I "$CODEGEN_CU_2_EXPORT" -I "$CODEGEN_CU_2" -I "$CUBIN" -DPLATFORM_DEVICE_ABSENT -x c++ -c "$source" -o "$object" || exit 1
    OBJECTS+=("$object")
done
for source in "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c "${FILE_DEFS_FORMATS[@]}" "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c; do
    object="$OUT/$(printf '%s' "${source#"$TOP"/}" | tr '/' '_').o"
    cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O1 -Wall -Wextra -I "$TOP/src/cu/engine" -I "$TOP/src/cu/engine" -I "$CUBIN" "${FILE_DEFS_MMGR_FLAGS[@]}" \
        -c "$source" -o "$object" || exit 1
    OBJECTS+=("$object")
done

for one in sass_krs_assemble ruleset_read_one; do
    "$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c++20 -O1 -Wall -I "$TOP/src/cu/engine" -I "$TOP/src/cu/engine" "${FILE_DEFS_MMGR_FLAGS[@]}" -I "$CODEGEN" -I "$CODEGEN_CU" -I "$CODEGEN_CU_2_EXPORT" -I "$CODEGEN_CU_2" -I "$CUBIN" -c "$CUBIN/$one.cpp" \
        -o "$OUT/$one.o" || exit 1
    "$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -o "$OUT/$one" "$OUT/$one.o" "${OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}" || exit 1
done

# the path of the ruleset starts at the top of the tree, which is where both read it from
cd "$TOP" || exit 1
if [ "$#" -gt 0 ]; then
    "$OUT/ruleset_read_one" "$@"
    exit "$?"
fi
"$OUT/sass_krs_assemble"
