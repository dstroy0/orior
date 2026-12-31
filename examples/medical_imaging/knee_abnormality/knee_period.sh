#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Builds knee_period, the knee's period pass on the record machine, with the engine it calls and the tessera daemon
# beside it. It prints the binary's path on its last line.
#
#   Usage:  bash examples/medical_imaging/knee_abnormality/knee_period.sh [sm_NN ...]
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../.." && pwd)"
source "$TOP/utils/maint/engine/build_stamp.sh"
source "$TOP/utils/maint/engine/tessera_build.sh"
build_stamp knee_period

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/knee_period.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        LINK_FLAGS=(-Xlinker /MANIFEST:EMBED -Xlinker "/MANIFESTINPUT:$(cygpath -m "$ENGINE/../../cu/long_paths.manifest")")
        ;;
    *)
        BINARY="$OUT/knee_period"
        HOST_FLAGS=(-Xcompiler -fPIC)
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

# the exact integer's width, fitted to the engine's widest question as the driver builds fit it
EXACT_ROOT_EXPORT="$ENGINE/../../../deps/export/includes/base/exact_types/integers"
EXACT_ROOT="$ENGINE/../../../deps/base/includes/base/exact_types/integers"
RESIDUAL_LIMBS="$(sed -n 's/^#define ENGINE_RESIDUAL_LIMBS \([0-9]*\)u.*/\1/p' "$ENGINE"/engine_config_*.h)"
RECORD_LIMBS="$(sed -n 's/^#define ENGINE_RECORD_LIMBS_MAX \([0-9]*\)u.*/\1/p' "$ENGINE"/../../../deps/base/includes/base/exact_types/integers/record/record.h)"
[ -n "$RESIDUAL_LIMBS" ] && [ -n "$RECORD_LIMBS" ] || { echo "  build failed: engine_config_*.h widths"; exit 1; }
QUESTION_LIMBS=$((RESIDUAL_LIMBS + 1))
[ "$RECORD_LIMBS" -gt "$QUESTION_LIMBS" ] && QUESTION_LIMBS="$RECORD_LIMBS"
EXACT_LIMBS=1
while [ "$EXACT_LIMBS" -lt "$QUESTION_LIMBS" ]; do
    EXACT_LIMBS=$((EXACT_LIMBS * 2))
done
EXACT_DIGITS=$(( (EXACT_LIMBS * 32 * 1000 - 1) / 3322 ))
[ "$EXACT_DIGITS" -gt 1024 ] && EXACT_DIGITS=1024
EXACT_FLAGS=(-I "$EXACT_ROOT_EXPORT" -I "$EXACT_ROOT" "-DORIOR_EXACT_LIMBS=${EXACT_LIMBS}u" "-DORIOR_EXACT_DIGITS=${EXACT_DIGITS}u")

MODULES=(../deps/base/includes/formats/stack ../deps/base/includes/file_defs/krep ../deps/base/includes/codecs/kcr ../deps/arto/includes/compute/entry
         cu/engine/analysis/tower
         ../includes/compute/instrument/entropy_history ../includes/compute/instrument/noise_detector
         cu/engine/runtime/schedule ../src/cu/engine/analysis/keymath ../src/cu/engine/analysis/key_schedule
         ../src/cu/engine/analysis/cycle ../src/cu/transpiler/rmc ../deps/export/includes/text/parsers ../deps/base/includes/text/parsers ../deps/base/includes/file_defs/krs/ruleset_flat
         cu/engine/runtime/radix_keys
         cu/engine/analysis/unit_sweep ../deps/base/includes/codecs/obsignatio cu/engine/analysis/residual
         cu/engine/nbody/max_tree cu/engine/nbody/flatten cu/engine/analysis/golden_bands
         cu/engine/analysis/residual_survey cu/engine/nbody/grow cu/engine/analysis/shift_agreement
         cu/engine/nbody/climb_machine cu/engine/nbody/body_overlap cu/engine/nbody/fingerprint
         cu/engine/nbody/print_pair cu/engine/nbody/velocity cu/engine/nbody/division cu/engine/nbody/marginal
         cu/engine/nbody/contact_side cu/engine/nbody/box_history cu/engine/nbody/heaviest_matching
         ../deps/base/includes/base/exact_types/integerfloats/double_fields ../deps/base/includes/base/exact_types/integerfloats/decimal_double
         ../deps/arto/includes/compute/period cu/engine/analysis/period ../deps/base/includes/base/exact_types/integers/exact_record)
INGEST=(../deps/export/includes/formats/cfg_json ../deps/base/includes/formats/zarr ../deps/export/includes/codecs/zstd ../deps/base/includes/codecs/zstd ../deps/export/includes/codecs/inflate
        ../deps/export/includes/codecs/deflate ../deps/base/includes/codecs/lz4 ../deps/base/includes/codecs/snappy ../deps/base/includes/codecs/blosc
        ../deps/base/includes/formats/tiff ../deps/base/includes/formats/hdf5 ../deps/base/includes/formats/splice ../deps/export/includes/codecs/zip ../deps/base/includes/codecs/zip ../deps/base/includes/formats/dicom ../deps/base/includes/codecs/ljpeg
        ../deps/base/includes/formats/npy ../deps/base/includes/formats/nrrd ../deps/base/includes/formats/nifti
        ../deps/base/includes/formats/parquet ../deps/base/includes/formats/fits
        ../deps/base/includes/codecs/rice ../deps/base/includes/codecs/plio ../deps/base/includes/codecs/hcompress)
MODULES+=("${INGEST[@]}")
INCLUDES=(-I "$ENGINE" -I "$ENGINE/../../../deps/base/includes/codecs/crc" -I "$ENGINE/../../../deps/tessera/includes/compute/tessera")
SOURCES=("$HERE/knee_period.cu" "$ENGINE"/engine_{record,residual,report,history}.cu)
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

PORTABLE_SOURCES=()
for portable in cu/engine/nbody/body_overlap cu/engine/analysis/shift_agreement cu/engine/nbody/max_tree \
                ../src/cu/engine/analysis/cycle cu/engine/nbody/heaviest_matching cu/engine/nbody/marginal \
                ../includes/compute/instrument/noise_detector ../deps/base/includes/codecs/tower ../deps/base/includes/file_defs/kcr \
                ../deps/base/includes/codecs/kcr ../deps/base/includes/file_defs/krep ../deps/base/includes/formats/stack \
                ../deps/base/includes/base/exact_types/integerfloats/double_fields ../deps/base/includes/base/exact_types/integerfloats/decimal_double \
                ../deps/base/includes/base/exact_types/integers/exact_record "${INGEST[@]}"; do
    PORTABLE_SOURCES+=("$(build_path "$portable")"/*.c)
done
# the member reader of a query file, which the ruleset reader reads the blob of a ruleset through
PORTABLE_SOURCES+=("$ENGINE/../../../deps/arto/includes/compute/entry"/entry_{files,zarr,source,listing,seal,change,crystal,error}.c)
PORTABLE_SOURCES+=("$ENGINE/../../../includes/compute/instrument/entropy_history/entropy_history.c")
PORTABLE_SOURCES+=("$ENGINE/../../../deps/arto/includes/compute/period/period.c")
PORTABLE_SOURCES+=("$TOP/deps/base/includes/file_defs/qry/writer"/*.c "$TOP/deps/base/includes/file_defs/ksg/ksg_seal.c" "$TOP/deps/export/includes/base/whole_file/whole_file.c" "${PLATFORM_QRY_RUN[@]}"
    "$TOP/deps/base/includes/file_defs/qry/qry_read.c" "${EXACT_TYPES_PLATFORM[@]}")
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        PORTABLE_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics" "${INCLUDES[@]}" "${EXACT_FLAGS[@]}")
        EXACT_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2" "${EXACT_FLAGS[@]}")
        ;;
    *)
        PORTABLE_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -fPIC "${INCLUDES[@]}" "${EXACT_FLAGS[@]}")
        EXACT_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -fPIC "${EXACT_FLAGS[@]}")
        ;;
esac
# Each source compiles one time for its words (shared_objects.sh). The line of MMgr, the cellblock and the device hooks
# compile as CUDA (exact_types_device_line). The program and the tessera daemon link them with nvcc's device link
exact_types_device_line || exit 1
LINEA_OBJECTS=("${EXACT_TYPES_DEVICE_LINE[@]}")
shared_objects_built PORTABLE_WORDS "${PORTABLE_SOURCES[@]}" || exit 1
OBJECTS=("${LINEA_OBJECTS[@]}" "${SHARED_OBJECTS[@]}")
shared_objects_built EXACT_WORDS "$EXACT_ROOT_EXPORT"/exact_integer_{add,limbs,multiply,divide,gcd}.c "$EXACT_ROOT"/exact_integer_{decimal,hash,line}.c || exit 1
OBJECTS+=("${SHARED_OBJECTS[@]}")
# every load, draw and read is a job on the device's tessera daemon, built beside the binary
tessera_build "${LINEA_OBJECTS[@]}" || exit 1

rm -f "$BINARY"
EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}" "${EXACT_FLAGS[@]}")
exact_types_split_link "$BINARY" -fmad=false "${LINK_FLAGS[@]}" "${SOURCES[@]}" "${OBJECTS[@]}" "${TESSERA_OBJECTS[@]}" "${PLATFORM_LINUX_LINK[@]+"${PLATFORM_LINUX_LINK[@]}"}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build knee_period"; exit 1; }
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) cygpath -m "$BINARY" ;;
    *) echo "$BINARY" ;;
esac
