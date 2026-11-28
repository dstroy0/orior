#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds the interface (compiler/interface) and its PTX probe. The probe writes its kernels from ptx.krs through the
# ruleset reader of the code generator (compiler/codegen). The script then runs the PTX test of the interface. It has
# the membership queries and the illegal operations, and each question runs as a process of its own
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TEST_CU="$TEST"
TOP="$(cd "$TEST/../../../../../.." && pwd)"
INTERFACE="$TOP/src/cu/transpiler/lstar/interface"
CODEGEN="$TOP/src/cu/engine/rmc"
CODEGEN_CU="$TOP/src/cu/engine/rmc"
CODEGEN_CU_2="$TOP/includes/parsers"
source "$TOP/utils/maint/engine/build_stamp.sh"
source "$TOP/includes/file_defs/file_defs.sh"
build_stamp interface_ptx_test

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/interface_ptx_test.exe"
        PROBE="$OUT/interface_ptx_probe.exe"
        EXTENSION=obj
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
        BINARY="$OUT/interface_ptx_test"
        PROBE="$OUT/interface_ptx_probe"
        EXTENSION=o
        HOST_FLAGS=(-Xcompiler -fPIC)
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

INCLUDES=(-I "$TOP/src/cu/engine" -I "$INTERFACE" "${FILE_DEFS_MMGR_FLAGS[@]}")
rm -f "$BINARY" "$PROBE"
# the test and the probe are programs of the platform, and link MMgr's line with the platform
# (exact_types_platform_link)
source "$TOP/includes/exact_types/exact_types.sh"
exact_types_device_platform_link || exit 1
OBJECTS=()
# the interface compares and copies through MMgr, whose line comes in PLATFORM_LINK
for source in "$INTERFACE/interface.c" "${PLATFORM_PROBE[@]}" "$INTERFACE/interface_names.c" "$TEST/interface_ptx_test.c"; do
    object="$OUT/$(basename "$source" .c).$EXTENSION"
    rm -f "$object"
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*)
            nvcc "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2" "${INCLUDES[@]}" -c "$source" -o "$object" ;;
        *)
            cc "${FILE_DEFS_LTO_CC[@]}" -std=c11 -O2 "${INCLUDES[@]}" -c "$source" -o "$object" ;;
    esac
    [ -f "$object" ] || { echo "  build failed: $(basename "$source") did not compile"; exit 1; }
    OBJECTS+=("$object")
done
nvcc "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC_LINK[@]}" -rdc=true "${GENCODE[@]}" -o "$BINARY" "${OBJECTS[@]}" "${PLATFORM_LINK[@]}"
[ -f "$BINARY" ] || { echo "  build failed: the interface's PTX test did not link"; exit 1; }
# The probe reads rulesets and writes forms. The record machine runs the code generator's assembly printer
# (asm_printer_*.cu) and the code generator on the device (codegen*.cu). The probe does not link the record machine
CODEGEN_SOURCES=()
for source in "$CODEGEN_CU"/*.cu "$CODEGEN_CU_2"/*.cu "$CODEGEN_CU_2"/../file_defs/krs/ruleset_flat/*.cu; do
    case "$(basename "$source")" in
        asm_printer_*.cu|codegen*.cu) ;;
        *) CODEGEN_SOURCES+=("$source") ;;
    esac
done
# the formats, as C: the ruleset reader reads a ruleset's .ksc as the run stores it (qry_member.h)
FORMAT_OBJECTS=()
for source in "${FILE_DEFS_FORMATS[@]}"; do
    object="$OUT/$(basename "$source" .c)_probe.$EXTENSION"
    rm -f "$object"
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*)
            nvcc "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics" "${FILE_DEFS_MMGR_FLAGS[@]}" -c "$source" \
                -o "$object" ;;
        *)
            cc "${FILE_DEFS_LTO_CC[@]}" -std=c11 -O2 "${FILE_DEFS_MMGR_FLAGS[@]}" -c "$source" -o "$object" ;;
    esac
    [ -f "$object" ] || { echo "  build failed: $(basename "$source") did not compile"; exit 1; }
    FORMAT_OBJECTS+=("$object")
done
nvcc "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC_LINK[@]}" -rdc=true -std=c++20 -O2 "${GENCODE[@]}" -I "$TOP/src/cu/engine" -I "$TOP/src/cu/engine" "${FILE_DEFS_MMGR_FLAGS[@]}" \
    -o "$PROBE" "$TEST_CU"/interface_ptx_probe_{questions,runs,main}.cu "$TEST_CU/ptx_target.cu" \
    "${CODEGEN_SOURCES[@]}" "${FORMAT_OBJECTS[@]}" "${PLATFORM_LINK[@]}"
[ -f "$PROBE" ] || { echo "  build failed: the PTX probe did not build"; exit 1; }

mkdir -p "$OUT/probes" "$OUT/probes_flagless"
"$BINARY" "$PROBE" "$OUT/probes"
STATUS=$?
echo "  interface ptx test exit $STATUS"

# Again, in a ruleset whose carry chains and product are constructs of more basic forms. No instruction of it sets or
# reads the condition code (utils/test/src/cu/engine/rmc/rulesets/flagless)
FLAGLESS="$TEST/../../../../../../utils/test/src/cu/engine/rmc/rulesets/flagless"
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) FLAGLESS="$(cygpath -m "$FLAGLESS")" ;;
esac
CYCLE_RULESETS="$FLAGLESS" "$BINARY" "$PROBE" "$OUT/probes_flagless"
FLAGLESS_STATUS=$?
echo "  interface ptx test in the flagless ruleset exit $FLAGLESS_STATUS"
[ "$FLAGLESS_STATUS" -eq 0 ] || STATUS=1
exit "$STATUS"
