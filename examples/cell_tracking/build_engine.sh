#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$ROOT/.." && pwd)"
source "$ROOT/maint/build_stamp.sh"
build_stamp engine

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        LIBRARY="$OUT/orior_engine.dll"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor -Xcompiler -Z7)
        LINK_FLAGS=(-Xlinker -DEBUG -Xlinker -OPT:REF -Xlinker -OPT:ICF)
        ;;
    *)
        LIBRARY="$OUT/liborior_engine.so"
        HOST_FLAGS=(-Xcompiler -fPIC -g)
        LINK_FLAGS=()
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
echo "  architectures: $ARCHES"

rm -f "$LIBRARY"

EXACT_ROOT_EXPORT="$ENGINE/../../../deps/export/includes/base/exact_types/integers"
EXACT_ROOT="$ENGINE/../../../deps/base/includes/base/exact_types/integers"
RESIDUAL_LIMBS="$(sed -n 's/^#define ENGINE_RESIDUAL_LIMBS \([0-9]*\)u.*/\1/p' "$ENGINE"/engine_config_*.h)"
[ -n "$RESIDUAL_LIMBS" ] || { echo "  build failed: no ENGINE_RESIDUAL_LIMBS in engine_config_*.h"; exit 1; }
QUESTION_LIMBS=$((RESIDUAL_LIMBS + 1))
RECORD_LIMBS="$(sed -n 's/^#define ENGINE_RECORD_LIMBS_MAX \([0-9]*\)u.*/\1/p' "$ENGINE"/../../../deps/base/includes/base/exact_types/integers/record/record.h)"
[ -n "$RECORD_LIMBS" ] || { echo "  build failed: no ENGINE_RECORD_LIMBS_MAX in deps/base/includes/base/exact_types/integers/record/record.h"; exit 1; }
[ "$RECORD_LIMBS" -gt "$QUESTION_LIMBS" ] && QUESTION_LIMBS="$RECORD_LIMBS"
FITTED_LIMBS=1
while [ "$FITTED_LIMBS" -lt "$QUESTION_LIMBS" ]; do
    FITTED_LIMBS=$((FITTED_LIMBS * 2))
done
EXACT_LIMBS="${ORIOR_EXACT_LIMBS:-$FITTED_LIMBS}"
EXACT_DIGITS=$(( (EXACT_LIMBS * 32 * 1000 - 1) / 3322 ))
if [ "$EXACT_DIGITS" -gt 1024 ]; then
    EXACT_DIGITS=1024
fi
[ -f "$EXACT_ROOT_EXPORT/exact_integer.h" ] || { echo "  build failed: no exact_integer.h under $EXACT_ROOT_EXPORT"; exit 1; }
EXACT_FLAGS=(-I "$EXACT_ROOT_EXPORT" -I "$EXACT_ROOT" "-DORIOR_EXACT_LIMBS=${EXACT_LIMBS}u" "-DORIOR_EXACT_DIGITS=${EXACT_DIGITS}u")

DEFINES=(-DBODY_OVERLAP_BUILD_DLL=1 -DHEAVIEST_MATCHING_BUILD_DLL=1
         -DSHIFT_AGREEMENT_BUILD_DLL=1)
MODULES=(../deps/base/includes/formats/stack ../deps/base/includes/file_defs/krep
         ../deps/base/includes/codecs/kcr cu/engine/analysis/tower
         ../includes/compute/instrument/entropy_history ../src/cu/engine/analysis/keymath
         ../src/cu/engine/analysis/key_schedule
         ../src/cu/engine/analysis/cycle ../src/cu/transpiler/rmc ../deps/export/includes/text/parsers ../deps/base/includes/text/parsers ../deps/base/includes/file_defs/krs/ruleset_flat
         cu/engine/runtime/radix_keys cu/engine/analysis/unit_sweep
         ../deps/base/includes/codecs/obsignatio ../deps/arto/includes/compute/entry
         cu/engine/analysis/residual cu/engine/nbody/max_tree
         cu/engine/nbody/flatten cu/engine/nbody/grow
         ../deps/base/includes/base/exact_types/integerfloats/double_fields ../deps/base/includes/base/exact_types/integerfloats/decimal_double
         cu/engine/nbody/body_overlap cu/engine/nbody/heaviest_matching
         cu/engine/analysis/shift_agreement ../deps/arto/includes/compute/period cu/engine/analysis/period
         )
INGEST=(../deps/export/includes/formats/cfg_json ../deps/base/includes/formats/zarr ../deps/export/includes/codecs/zstd ../deps/base/includes/codecs/zstd ../deps/export/includes/codecs/inflate ../deps/export/includes/codecs/deflate
        ../deps/base/includes/codecs/lz4 ../deps/base/includes/codecs/snappy ../deps/base/includes/codecs/blosc ../deps/base/includes/formats/tiff ../deps/base/includes/formats/hdf5 ../deps/base/includes/formats/splice
        ../deps/export/includes/codecs/zip ../deps/base/includes/codecs/zip ../deps/base/includes/formats/dicom ../deps/base/includes/codecs/ljpeg ../deps/base/includes/formats/npy ../deps/base/includes/formats/nrrd ../deps/base/includes/formats/nifti
        ../deps/base/includes/formats/parquet ../deps/base/includes/formats/fits
        ../deps/base/includes/codecs/rice ../deps/base/includes/codecs/plio ../deps/base/includes/codecs/hcompress)
MODULES+=("${INGEST[@]}")
MODULE_INCLUDES=(-I "$ENGINE" -I "$ENGINE/../../cu/engine" -I "$ENGINE/../../../deps/base/includes/codecs/crc")
MODULE_SOURCES=("$ENGINE/../../cu/engine"/engine_{record,residual,report,history}.cu)
for module in "${MODULES[@]}"; do
    folder="$(build_path "$module")"
    MODULE_INCLUDES+=(-I "$folder")
    for source in "$folder"/*.cu; do
        [ -f "$source" ] && MODULE_SOURCES+=("$source")
    done
done
# MMgr's line, which the engine writes its text through: its flags for every source, its sources among the portable ones
source "$ENGINE/../../../utils/tools/toolchain_where.sh"
source "$ENGINE/../../../includes/build_sources.sh"
# A library of Linux takes the start of the platform for a library, and no C library (platform.sh). Its thread storage has
# the model of such a library in each object. The split link below gives -shared itself. A coverage build keeps the link of
# the system, since the counters have names of the C library, and no program loads its library
LIBRARY_C_WORDS=("${PLATFORM_LINUX_LIBRARY_WORDS[@]+"${PLATFORM_LINUX_LIBRARY_WORDS[@]}"}")
if [ "${#LIBRARY_C_WORDS[@]}" -gt 0 ]; then
    HOST_FLAGS+=(-Xcompiler -ftls-model=initial-exec)
    for word in "${PLATFORM_LINUX_LIBRARY_LINK[@]}"; do
        [ "$word" = -shared ] || [ -n "${ORIOR_COVERAGE:-}" ] || LINK_FLAGS+=("$word")
    done
fi
# the seal of the device and its job, which are in tessera
MODULE_SOURCES+=("${TESSERA_SEAL_SOURCES[@]}")
# every device compile of the program, the device line among them, compiles with no fused multiply-add
EXACT_TYPES_DEVICE_EXTRA=(-fmad=false)
# the exact sources reach MMgr and embedded_types through their own headers
EXACT_FLAGS+=("${FILE_DEFS_MMGR_FLAGS[@]}")
MODULE_INCLUDES+=("${FILE_DEFS_MMGR_FLAGS[@]}")
PORTABLE_SOURCES=()
for portable in cu/engine/nbody/body_overlap cu/engine/nbody/heaviest_matching cu/engine/analysis/shift_agreement \
                cu/engine/nbody/max_tree ../src/cu/engine/analysis/cycle ../includes/compute/instrument/noise_detector ../deps/base/includes/codecs/tower ../deps/base/includes/file_defs/kcr \
                ../deps/base/includes/codecs/kcr ../deps/base/includes/file_defs/krep ../deps/base/includes/formats/stack \
                ../deps/base/includes/base/exact_types/integerfloats/double_fields \
                ../deps/base/includes/base/exact_types/integerfloats/decimal_double ../deps/base/includes/base/exact_types/integers/exact_record \
                "${INGEST[@]}"; do
    PORTABLE_SOURCES+=("$(build_path "$portable")"/*.c)
done
# the member reader of a query file, which the ruleset reader reads the blob of a ruleset through
PORTABLE_SOURCES+=("$ENGINE/../../../deps/arto/includes/compute/entry"/entry_{files,zarr,source,listing,seal,change,crystal,error}.c)
PORTABLE_SOURCES+=("$ENGINE/../../../includes/compute/instrument/entropy_history/entropy_history.c")
PORTABLE_SOURCES+=("$ENGINE/../../../deps/arto/includes/compute/period/period.c")
PORTABLE_SOURCES+=("$ENGINE/../../../deps/base/includes/file_defs/qry/writer"/*.c "$ENGINE/../../../deps/base/includes/file_defs/ksg/ksg_seal.c" "$ENGINE/../../../deps/export/includes/base/whole_file/whole_file.c"
    "${PLATFORM_QRY_RUN[@]}" "$ENGINE/../../../deps/base/includes/file_defs/qry/qry_read.c"
    "${EXACT_TYPES_PLATFORM_LIBRARY[@]}")
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        PORTABLE_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics" "${DEFINES[@]}"
                        "${MODULE_INCLUDES[@]}" "${EXACT_FLAGS[@]}")
        EXACT_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2" "${EXACT_FLAGS[@]}")
        ;;
    *)
        PORTABLE_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -g -fPIC "${LIBRARY_C_WORDS[@]}" "${MODULE_INCLUDES[@]}" "${EXACT_FLAGS[@]}")
        EXACT_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -g -fPIC "${LIBRARY_C_WORDS[@]}" "${EXACT_FLAGS[@]}")
        ;;
esac
CU_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" -std=c++20 -O2 -fmad=false -rdc=true "${GENCODE[@]}" "${DEFINES[@]}"
          "${MODULE_INCLUDES[@]}" "${EXACT_FLAGS[@]}")
# Each source compiles one time for its words (shared_objects.sh). The .cu sources reach the tables of MMgr in each pass
# of nvcc, and they compile with -rdc=true. The line of MMgr, the cellblock and the device hooks compile as CUDA
# (exact_types_device_line). The library links them all with the device link.
#
# The library gives the process that loads it the call that declares the bytes of the pool of the device
EXACT_TYPES_EXTRA=(-DPLATFORM_DEVICE_BUILD_DLL=1)
exact_types_device_line || exit 1
OBJECTS=("${EXACT_TYPES_DEVICE_LINE[@]}")
shared_objects_built PORTABLE_WORDS "${PORTABLE_SOURCES[@]}" || exit 1
OBJECTS+=("${SHARED_OBJECTS[@]}")
shared_objects_built EXACT_WORDS "$EXACT_ROOT_EXPORT"/exact_integer_{add,limbs,multiply,divide,gcd}.c "$EXACT_ROOT"/exact_integer_{decimal,hash,line}.c || exit 1
OBJECTS+=("${SHARED_OBJECTS[@]}")
exact_types_split_built CU_WORDS "${MODULE_SOURCES[@]}" || exit 1
OBJECTS+=("${SHARED_OBJECTS[@]}")

EXACT_TYPES_PROGRAM_FLAGS=()
exact_types_split_link "$LIBRARY" -shared "${LINK_FLAGS[@]}" "${OBJECTS[@]}"
NVCC_STATUS=$?

if [ "$NVCC_STATUS" -ne 0 ] || [ ! -f "$LIBRARY" ]; then
    echo "  build failed: nvcc exited $NVCC_STATUS"
    exit 1
fi
echo "  built $LIBRARY"
build_publish "$LIBRARY" || exit 1
