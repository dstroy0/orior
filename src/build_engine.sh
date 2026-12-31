#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$ROOT/.." && pwd)"
source "$TOP/utils/maint/engine/build_stamp.sh"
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
        # a process that loads the library opens the pool of the host through it (platform_device.h). The platform does not
        # mark these two calls for export
        LINK_FLAGS=(-Xlinker -DEBUG -Xlinker -OPT:REF -Xlinker -OPT:ICF -Xlinker -EXPORT:platform_open
                    -Xlinker -EXPORT:platform_close)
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

EXACT_ROOT_EXPORT="$TOP/deps/export/includes/base/exact_types/integers"
EXACT_ROOT="$TOP/deps/base/includes/base/exact_types/integers"
RESIDUAL_LIMBS="$(sed -n 's/^#define ENGINE_RESIDUAL_LIMBS \([0-9]*\)u.*/\1/p' "$TOP/src/cu/engine"/engine_config_*.h)"
[ -n "$RESIDUAL_LIMBS" ] || { echo "  build failed: no ENGINE_RESIDUAL_LIMBS in engine_config_*.h"; exit 1; }
QUESTION_LIMBS=$((RESIDUAL_LIMBS + 1))
RECORD_LIMBS="$(sed -n 's/^#define ENGINE_RECORD_LIMBS_MAX \([0-9]*\)u.*/\1/p' "$TOP/deps/base/includes/base/exact_types/integers/record/record.h")"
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

DEFINES=(-DENGINE_BUILD_DLL=1 -DBODY_OVERLAP_BUILD_DLL=1 -DHEAVIEST_MATCHING_BUILD_DLL=1
         -DSHIFT_AGREEMENT_BUILD_DLL=1)
MODULES=(../deps/base/includes/formats/stack ../deps/base/includes/file_defs/krep ../deps/base/includes/codecs/kcr
         cu/engine/analysis/tower ../includes/compute/instrument/entropy_history
         ../includes/compute/instrument/noise_detector cu/engine/runtime/schedule cu/engine/analysis/keymath
         cu/engine/analysis/key_schedule cu/engine/analysis/cycle cu/transpiler/rmc
         ../deps/export/includes/text/parsers ../deps/base/includes/text/parsers
         ../deps/base/includes/file_defs/krs/ruleset_flat cu/engine/analysis/unit_sweep
         ../deps/base/includes/codecs/obsignatio ../deps/arto/includes/compute/entry cu/engine/analysis/residual
         cu/engine/nbody/max_tree cu/engine/nbody/flatten cu/engine/analysis/golden_bands
         cu/engine/analysis/residual_survey cu/engine/nbody/grow cu/engine/analysis/shift_agreement
         cu/engine/nbody/climb_machine cu/engine/nbody/body_overlap cu/engine/nbody/fingerprint
         cu/engine/nbody/print_pair cu/engine/nbody/velocity cu/engine/nbody/division cu/engine/nbody/marginal
         cu/engine/nbody/contact_side cu/engine/nbody/box_history
         ../deps/base/includes/base/exact_types/integerfloats/double_fields ../deps/arto/includes/compute/period
         cu/engine/analysis/period)
INGEST=(../deps/export/includes/formats/cfg_json ../deps/base/includes/formats/zarr ../deps/export/includes/codecs/zstd ../deps/base/includes/codecs/zstd ../deps/export/includes/codecs/inflate
        ../deps/export/includes/codecs/deflate ../deps/base/includes/codecs/lz4 ../deps/base/includes/codecs/snappy ../deps/base/includes/codecs/blosc
        ../deps/base/includes/formats/tiff ../deps/base/includes/formats/hdf5 ../deps/base/includes/formats/splice ../deps/export/includes/codecs/zip ../deps/base/includes/codecs/zip ../deps/base/includes/formats/dicom ../deps/base/includes/codecs/ljpeg
        ../deps/base/includes/formats/npy ../deps/base/includes/formats/nrrd ../deps/base/includes/formats/nifti
        ../deps/base/includes/formats/parquet ../deps/base/includes/formats/fits ../deps/base/includes/codecs/rice ../deps/base/includes/codecs/plio
        ../deps/base/includes/codecs/hcompress)
MODULES+=("${INGEST[@]}")
MODULE_INCLUDES=(-I "$TOP/src/cu/engine" -I "$TOP/deps/base/includes/codecs/crc")
# MMgr's line, which the engine writes its text through: its flags for every source, its sources built with the C ones
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# every device compile of the program, the device line among them, compiles with no fused multiply-add
EXACT_TYPES_DEVICE_EXTRA=(-fmad=false)
# the exact sources reach MMgr and embedded_types through their own headers
EXACT_FLAGS+=("${FILE_DEFS_MMGR_FLAGS[@]}")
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
MODULE_INCLUDES+=("${FILE_DEFS_MMGR_FLAGS[@]}")
MODULE_SOURCES=("$TOP/src/cu/engine"/engine_{record,residual,report,history}.cu)
for module in "${MODULES[@]}"; do
    # a module that is not there is an error, and the build names it. Its sources would leave the library with no word said
    [ -d "$TOP/src/$module" ] || { echo "  build failed: no module folder src/$module"; exit 1; }
    MODULE_INCLUDES+=(-I "$TOP/src/$module")
    for source in "$TOP/src/$module"/*.cu; do
        [ -f "$source" ] && MODULE_SOURCES+=("$source")
    done
done
# the seal of the device and its job, which are in tessera
MODULE_SOURCES+=("${TESSERA_SEAL_SOURCES[@]}")
# Each source compiles to an object of its own through shared_objects_built, one time for its words. An object compiles
# again only where its source or a header that its last compile read is newer. As many compile at once as the host has
# processors, or COMPILE_CACHE_JOBS where the harness sets it. The build links the library once from the objects.
#
# The .cu sources reach the tables of MMgr in each pass of nvcc. They compile with -rdc=true, and the library links
# with the device link. The line of MMgr, the cellblock and the device hooks of the platform compile as CUDA
# (exact_types_device_line). The library links them in place of their C objects
CU_STANDARD=-std=c++20
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        C_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics" "${DEFINES[@]}" "${MODULE_INCLUDES[@]}" "${EXACT_FLAGS[@]}")
        EXACT_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2" "${EXACT_FLAGS[@]}")
        ;;
    *)
        C_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -g -fPIC "${LIBRARY_C_WORDS[@]}" "${MODULE_INCLUDES[@]}" "${EXACT_FLAGS[@]}")
        EXACT_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -g -fPIC "${LIBRARY_C_WORDS[@]}" "${EXACT_FLAGS[@]}")
        ;;
esac
CU_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "$CU_STANDARD" -O2 -fmad=false -rdc=true "${GENCODE[@]}" "${DEFINES[@]}"
          "${MODULE_INCLUDES[@]}" "${EXACT_FLAGS[@]}")

BEGAN=$(date +%s)
exact_types_split_built CU_WORDS "${MODULE_SOURCES[@]}" || exit 1
OBJECTS=("${SHARED_OBJECTS[@]}")
COMPILED=$SHARED_OBJECTS_COMPILED
# The C sources: the portable C of the engine, the member reader of a query file and the platform of the program. The
# ruleset reader reads the blob of a ruleset through the member reader, and exact_types takes its cells from the
# platform. A folder with no C file leaves the pattern unexpanded, and it names no file to build. A folder that is not
# there is an error
C_SOURCES=()
for portable in cu/engine/nbody/body_overlap cu/engine/nbody/heaviest_matching cu/engine/analysis/shift_agreement \
                cu/engine/nbody/max_tree cu/engine/analysis/cycle cu/engine/nbody/marginal ../includes/compute/instrument/noise_detector \
                ../deps/base/includes/codecs/tower ../deps/base/includes/file_defs/kcr \
                ../deps/base/includes/codecs/kcr ../deps/base/includes/file_defs/krep ../deps/base/includes/formats/stack \
                ../deps/base/includes/base/exact_types/integerfloats/double_fields ../deps/base/includes/base/exact_types/integerfloats/decimal_double \
                ../deps/base/includes/base/exact_types/integers/exact_record "${INGEST[@]}"; do
    [ -d "$TOP/src/$portable" ] || { echo "  build failed: no folder src/$portable"; exit 1; }
    for source in "$TOP/src/$portable"/*.c; do
        [ -f "$source" ] && C_SOURCES+=("$source")
    done
done
# the crystal's bridges, which arto links too (deps/arto/includes/compute/entry). entry_device.cu comes in through MODULES
C_SOURCES+=("$TOP/deps/arto/includes/compute/entry"/entry_{files,zarr,source,listing,seal,change,crystal,error}.c)
# the history's shared C. Its folder is no portable folder, since its host body would collide with the device one
C_SOURCES+=("$TOP/includes/compute/instrument/entropy_history/entropy_history.c")
# the period's shared C, for the same reason: its host body would collide with the device one
C_SOURCES+=("$TOP/deps/arto/includes/compute/period/period.c")
C_SOURCES+=("$TOP/deps/base/includes/file_defs/qry/writer"/*.c "$TOP/deps/base/includes/file_defs/ksg/ksg_seal.c" "$TOP/deps/export/includes/base/whole_file/whole_file.c" "${PLATFORM_QRY_RUN[@]}"
    "$TOP/deps/base/includes/file_defs/qry/qry_read.c" "${EXACT_TYPES_PLATFORM_LIBRARY[@]}" "${PLATFORM_PROGRAMS[@]}")
shared_objects_built C_WORDS "${C_SOURCES[@]}" || exit 1
OBJECTS+=("${SHARED_OBJECTS[@]}")
COMPILED=$((COMPILED + SHARED_OBJECTS_COMPILED))
shared_objects_built EXACT_WORDS "$EXACT_ROOT_EXPORT"/exact_integer_{add,limbs,multiply,divide,gcd}.c "$EXACT_ROOT"/exact_integer_{decimal,hash,line}.c || exit 1
OBJECTS+=("${SHARED_OBJECTS[@]}")
COMPILED=$((COMPILED + SHARED_OBJECTS_COMPILED))
# The library gives the process that loads it the call that declares the bytes of the pool of the device
EXACT_TYPES_EXTRA=(-DPLATFORM_DEVICE_BUILD_DLL=1)
exact_types_device_line || exit 1
OBJECTS+=("${EXACT_TYPES_DEVICE_LINE[@]}")
COMPILED=$((COMPILED + SHARED_OBJECTS_COMPILED))
echo "  compiled $COMPILED of ${#OBJECTS[@]} objects, $SHARED_OBJECTS_JOBS at once, in $(( $(date +%s) - BEGAN )) s; the rest were current"

# The objects of the engine, a line each, for a program that links the engine into itself. On Windows the library gives a
# program only the calls that the engine marks for export. The program has a start of its own. The list thus leaves out the
# start of the library and the string shim beside it
for object in "${OBJECTS[@]}"; do
    case "$object" in
        *linux_library.c.o | *mmgr_string_shim.c.o) ;;
        *) printf '%s\n' "$object" ;;
    esac
done > "$OUT/orior_engine.objects"
# the device object of each of them for each architecture, which the device link of such a program takes
exact_types_split_devices_written "$OUT/orior_engine.devices"
# The width of the exact integer of the engine, a flag a line. A program that links the engine compiles with these
# flags, and its exact integers then have the size of the exact integers of the engine
printf '%s\n' "-DORIOR_EXACT_LIMBS=${EXACT_LIMBS}u" "-DORIOR_EXACT_DIGITS=${EXACT_DIGITS}u" > "$OUT/orior_engine.exact"
# The words that compile each .cu of the engine, a word a line. A program that compiles a source of the engine into
# itself compiles it with these words, as the engine does
printf '%s\n' "${CU_WORDS[@]}" > "$OUT/orior_engine.words"
# A program that links the objects itself has no use for the library. ENGINE_OBJECTS_ONLY=1 ends the build here
if [ -n "${ENGINE_OBJECTS_ONLY:-}" ]; then
    exit 0
fi

BEGAN=$(date +%s)
EXACT_TYPES_PROGRAM_FLAGS=()
exact_types_split_link "$LIBRARY" -shared "${LINK_FLAGS[@]}" "${OBJECTS[@]}"
NVCC_STATUS=$?

if [ "$NVCC_STATUS" -ne 0 ] || [ ! -f "$LIBRARY" ]; then
    echo "  build failed: nvcc exited $NVCC_STATUS"
    exit 1
fi
echo "  linked $LIBRARY in $(( $(date +%s) - BEGAN )) s"
build_publish "$LIBRARY" || exit 1
