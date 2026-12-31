#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds casmi_driver (src/casmi_driver) with the engine it runs on, its core and the modules it reaches beside it.
# It builds the tessera daemon of the device beside it too. Arguments are architectures, sm_86 and the like
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$ROOT/../../.." && pwd)"
source "$TOP/utils/maint/engine/build_stamp.sh"
source "$TOP/utils/maint/engine/tessera_build.sh"
build_stamp casmi_driver

HOST_FLAGS=()
LINK_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/casmi_driver.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        LINK_FLAGS=(-Xlinker /MANIFEST:EMBED -Xlinker "/MANIFESTINPUT:$(cygpath -m "$ENGINE/../../cu/long_paths.manifest")")
        ;;
    *)
        BINARY="$OUT/casmi_driver"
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
EXACT_DIGITS=$(( (FITTED_LIMBS * 32 * 1000 - 1) / 3322 ))
[ "$EXACT_DIGITS" -gt 1024 ] && EXACT_DIGITS=1024
EXACT_FLAGS=(-I "$EXACT_ROOT_EXPORT" -I "$EXACT_ROOT" "-DORIOR_EXACT_LIMBS=${FITTED_LIMBS}u" "-DORIOR_EXACT_DIGITS=${EXACT_DIGITS}u")

# the engine's core reaches every module here; the reader formats are its sources
MODULES=(../deps/export/includes/formats/cfg_json ../deps/base/includes/formats/stack ../deps/base/includes/file_defs/krep
         ../deps/base/includes/codecs/kcr cu/engine/analysis/tower
         ../includes/compute/instrument/entropy_history ../includes/compute/instrument/noise_detector cu/engine/runtime/schedule
         ../src/cu/engine/analysis/keymath ../src/cu/engine/analysis/key_schedule ../src/cu/engine/analysis/cycle
         ../src/cu/transpiler/rmc ../deps/export/includes/text/parsers ../deps/base/includes/text/parsers ../deps/base/includes/file_defs/krs/ruleset_flat
         cu/engine/runtime/radix_keys cu/engine/analysis/unit_sweep
         ../deps/base/includes/codecs/obsignatio ../deps/arto/includes/compute/entry
         cu/engine/analysis/residual cu/engine/nbody/max_tree cu/engine/nbody/flatten cu/engine/analysis/golden_bands
         cu/engine/analysis/residual_survey cu/engine/nbody/grow cu/engine/analysis/shift_agreement
         cu/engine/nbody/climb_machine cu/engine/nbody/body_overlap cu/engine/nbody/fingerprint
         cu/engine/nbody/print_pair cu/engine/nbody/velocity cu/engine/nbody/division cu/engine/nbody/marginal
         cu/engine/nbody/contact_side cu/engine/nbody/box_history cu/engine/nbody/heaviest_matching
         ../deps/base/includes/base/exact_types/integerfloats/double_fields ../deps/base/includes/base/exact_types/integerfloats/decimal_double ../deps/base/includes/base/exact_types/integerfloats/edouble
         ../deps/base/includes/base/exact_types/integers/exact_record)
INGEST=(../deps/base/includes/formats/zarr ../deps/export/includes/codecs/zstd ../deps/base/includes/codecs/zstd ../deps/export/includes/codecs/inflate ../deps/export/includes/codecs/deflate
        ../deps/base/includes/codecs/lz4 ../deps/base/includes/codecs/snappy ../deps/base/includes/codecs/blosc ../deps/base/includes/formats/tiff
        ../deps/base/includes/formats/hdf5 ../deps/base/includes/formats/splice ../deps/export/includes/codecs/zip ../deps/base/includes/codecs/zip ../deps/base/includes/formats/dicom ../deps/base/includes/codecs/ljpeg ../deps/base/includes/formats/npy
        ../deps/base/includes/formats/nrrd ../deps/base/includes/formats/nifti ../deps/base/includes/formats/parquet ../deps/base/includes/formats/fits
        ../deps/base/includes/codecs/rice ../deps/base/includes/codecs/plio ../deps/base/includes/codecs/hcompress)
MODULES+=("${INGEST[@]}")
INCLUDES=(-I "$ENGINE" -I "$ENGINE/../../../deps/base/includes/codecs/crc" -I "$TOP/src/sims/cu" -I "$ROOT/src")
SOURCES=("$ENGINE"/engine_{record,residual,report,history}.cu)
for module in "${MODULES[@]}"; do
    folder="$(build_path "$module")"
    [ -d "$folder" ] || { echo "  build failed: no $module"; exit 1; }
    INCLUDES+=(-I "$folder")
    for source in "$folder"/*.cu; do
        [ -f "$source" ] && SOURCES+=("$source")
    done
done
INCLUDES+=("${TESSERA_INCLUDES[@]}")
# MMgr's line, which the engine writes its text through: its flags for every source, its sources among the portable ones
source "$ENGINE/../../../utils/tools/toolchain_where.sh"
source "$ENGINE/../../../includes/build_sources.sh"
# the seal of the device and its job, which are in tessera
SOURCES+=("${TESSERA_SEAL_SOURCES[@]}")
# every device compile of the program, the device line among them, compiles with no fused multiply-add
EXACT_TYPES_DEVICE_EXTRA=(-fmad=false)
# the exact sources reach MMgr and embedded_types through their own headers
EXACT_FLAGS+=("${FILE_DEFS_MMGR_FLAGS[@]}")
INCLUDES+=("${FILE_DEFS_MMGR_FLAGS[@]}")

PORTABLE=()
for module in cu/engine/nbody/body_overlap cu/engine/analysis/shift_agreement ../deps/export/includes/formats/cfg_json \
              cu/engine/nbody/max_tree ../src/cu/engine/analysis/cycle cu/engine/nbody/heaviest_matching cu/engine/nbody/marginal \
              ../includes/compute/instrument/noise_detector ../deps/base/includes/codecs/tower ../deps/base/includes/file_defs/kcr \
              ../deps/base/includes/codecs/kcr ../deps/base/includes/file_defs/krep ../deps/base/includes/formats/stack \
              ../deps/base/includes/base/exact_types/integerfloats/double_fields ../deps/base/includes/base/exact_types/integerfloats/decimal_double ../deps/base/includes/base/exact_types/integerfloats/edouble \
              ../deps/base/includes/base/exact_types/integers/exact_record "${INGEST[@]}"; do
    for source in "$(build_path "$module")"/*.c; do
        [ -f "$source" ] && PORTABLE+=("$source")
    done
done
PORTABLE+=("${EXACT_TYPES_INTEGERS[@]}")
# the member reader of a query file, which the ruleset reader reads the blob of a ruleset through
PORTABLE+=("$ENGINE/../../../deps/arto/includes/compute/entry"/entry_{files,zarr,source,listing,seal,change,crystal,error}.c)
PORTABLE+=("$ENGINE/../../../includes/compute/instrument/entropy_history/entropy_history.c")
PORTABLE+=("$ROOT/src/parquet/parquet.c" "$ROOT/src/mass/mass.c" "$TOP/deps/base/includes/file_defs/qry/writer"/*.c "$TOP/deps/base/includes/file_defs/ksg/ksg_seal.c" "$TOP/deps/export/includes/base/whole_file/whole_file.c"
    "${PLATFORM_QRY_RUN[@]}" "$TOP/deps/base/includes/file_defs/qry/qry_read.c"
    "${EXACT_TYPES_PLATFORM[@]}")
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        PORTABLE_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics" "${INCLUDES[@]}" "${EXACT_FLAGS[@]}") ;;
    *)
        PORTABLE_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -fPIC "${INCLUDES[@]}" "${EXACT_FLAGS[@]}") ;;
esac
# Each source compiles one time for its words (shared_objects.sh). The line of MMgr, the cellblock and the device hooks
# compile as CUDA (exact_types_device_line). The driver and the tessera daemon link them with nvcc's device link
exact_types_device_line || exit 1
LINEA_OBJECTS=("${EXACT_TYPES_DEVICE_LINE[@]}")
shared_objects_built PORTABLE_WORDS "${PORTABLE[@]}" || exit 1
OBJECTS=("${LINEA_OBJECTS[@]}" "${SHARED_OBJECTS[@]}")
tessera_build "${LINEA_OBJECTS[@]}" || exit 1

# The engine's sources, each compiled one time for these words. They reach the tables of MMgr in each pass, and they
# compile with -rdc=true
COMPILE_FLAGS=("${HOST_FLAGS[@]}" -std=c++20 -O2 -fmad=false -rdc=true "${GENCODE[@]}" "${INCLUDES[@]}" "${EXACT_FLAGS[@]}")
ENGINE_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${COMPILE_FLAGS[@]}")
exact_types_split_built ENGINE_WORDS "${SOURCES[@]}" "$TOP/src/sims/cu/sim_job.cu" || exit 1
ENGINE_OBJECTS=("${SHARED_OBJECTS[@]}")

rm -f "$BINARY"
EXACT_TYPES_PROGRAM_FLAGS=("${COMPILE_FLAGS[@]}")
exact_types_split_link "$BINARY" "${LINK_FLAGS[@]}" "$ROOT/src/casmi_driver/casmi_driver.cu" "$ROOT/src/ingest/ingest.cu" "$ROOT"/src/rank/rank*.cu "${ENGINE_OBJECTS[@]}" "${OBJECTS[@]}" "${TESSERA_OBJECTS[@]}" "${PLATFORM_LINUX_LINK[@]+"${PLATFORM_LINUX_LINK[@]}"}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build casmi_driver"; exit 1; }
echo "  built $BINARY"
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) DAEMON="$OUT/tessera_daemon.exe" ;; *) DAEMON="$OUT/tessera_daemon" ;; esac
build_publish "$DAEMON" || exit 1
build_publish "$BINARY" || exit 1
