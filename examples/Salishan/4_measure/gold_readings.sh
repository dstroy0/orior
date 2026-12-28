#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Builds gold_readings, the gold standard corpora's record programs, with the record compiler and the tessera client
# beside it. It writes its input from the corpora and runs it. It writes its records beside this file, and its
# figures, the TeX macros the Salishan research paper reads, to build/salishan_gold/gold_figures.tex. It then reads
# the papers again from their tool extractions: the lines that sift_extract.py sorts nearer the pure corpus than
# English. It writes those records to records/gold_readings_sifted.txt, and their figures to
# build/salishan_gold/gold_figures_sifted.tex.
#
#   Usage:  bash examples/Salishan/4_measure/gold_readings.sh [sm_NN ...]
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../.." && pwd)"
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
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
SIMS_CU="$TOP/src/sims/cu"
source "$TOP/utils/maint/engine/build_stamp.sh"
source "$TOP/utils/maint/engine/tessera_build.sh"
build_stamp gold_readings

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/gold_readings.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/gold_readings"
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

INCLUDES=(-I "$TOP/src/cu/engine" -I "$CYCLE" -I "$CYCLE_CU" -I "$CODEGEN" -I "$CODEGEN_CU" -I "$CODEGEN_CU_2_EXPORT" -I "$CODEGEN_CU_2" -I "$KEYMATH"
          -I "$KEYMATH_CU" -I "$KEY_SCHEDULE" -I "$KEY_SCHEDULE_CU" -I "$NO_ROUNDING_EXPORT" -I "$NO_ROUNDING" "${FILE_DEFS_MMGR_FLAGS[@]}" -I "$SIMS_CU"
          "${TESSERA_INCLUDES[@]}")
rm -f "$BINARY"
# The sources that the program links, each compiled one time for these words (shared_objects.sh). The line of
# MMgr, the cellblock and the device hooks compile as CUDA (exact_types_device_line), and the tessera daemon
# links them too
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        SHARED_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics" "${INCLUDES[@]}") ;;
    *)
        SHARED_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -fPIC "${INCLUDES[@]}") ;;
esac
exact_types_device_line || exit 1
LINEA_OBJECTS=("${EXACT_TYPES_DEVICE_LINE[@]}")
shared_objects_built SHARED_WORDS "${FILE_DEFS_FORMATS[@]}" "${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_PLATFORM[@]}" "$CYCLE/cycle.c" || exit 1
OBJECTS=("${LINEA_OBJECTS[@]}" "${SHARED_OBJECTS[@]}")
tessera_build "${LINEA_OBJECTS[@]}" || exit 1

EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}")
exact_types_split_link "$BINARY" "$HERE/gold_readings.cu" "$SIMS_CU/sim_job.cu" "$CYCLE_CU"/cycle*.cu "$CODEGEN_CU"/*.cu "$TOP/deps/base/includes/file_defs/krs/ruleset_flat"/*.cu "$KEYMATH_CU/keymath.cu" "$KEY_SCHEDULE_CU/key_schedule.cu" "${OBJECTS[@]}" "${TESSERA_OBJECTS[@]}" "${TESSERA_SEAL[@]}" "${PLATFORM_LINUX_LINK[@]+"${PLATFORM_LINUX_LINK[@]}"}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build gold_readings"; exit 1; }
if [ "${BUILD_ONLY:-0}" = "1" ]; then
    echo "  built $BINARY"
    exit 0
fi

case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) PYTHON=python ;;
    *) PYTHON=python3 ;;
esac
INPUT="$TOP/build/salishan_gold/gold_readings.in"
mkdir -p "$HERE/records"
"$PYTHON" "$HERE/gold_readings.py" "$INPUT" || exit 1
"$BINARY" "$INPUT" "$HERE/records/gold_readings.txt" "$TOP/build/salishan_gold/gold_figures.tex" || exit 1
SIFTED="$TOP/build/salishan_gold/gold_readings_sifted.in"
"$PYTHON" "$HERE/gold_readings.py" "$SIFTED" sifted || exit 1
"$BINARY" "$SIFTED" "$HERE/records/gold_readings_sifted.txt" "$TOP/build/salishan_gold/gold_figures_sifted.tex"
