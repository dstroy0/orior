#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$ROOT/.." && pwd)"
source "$ROOT/maint/build_stamp.sh"
build_stamp driver
NAME="${DRIVER_NAME:-track_driver}"
EXTRA_DEFINES=(${DRIVER_DEFINES:-})

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/$NAME.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor -Xcompiler -Z7)
        LINK_FLAGS=(-Xlinker -DEBUG -Xlinker -OPT:REF -Xlinker -OPT:ICF
                    -Xlinker /MANIFEST:EMBED -Xlinker "/MANIFESTINPUT:$(cygpath -m "$ENGINE/../../cu/long_paths.manifest")")
        ;;
    *)
        BINARY="$OUT/$NAME"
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
echo "  exact integer: $((EXACT_LIMBS * 32)) bits, $EXACT_DIGITS digits, for a question of $QUESTION_LIMBS limbs, from $EXACT_ROOT"

FUNCTIONALS=(cell_tracking/src/run_cfg ../deps/export/includes/formats/cfg_json cell_tracking/src/run_log
             ../deps/base/includes/formats/stack ../deps/base/includes/file_defs/krep
             ../deps/base/includes/codecs/kcr cu/engine/analysis/tower
             ../includes/compute/instrument/entropy_history
             ../includes/compute/instrument/noise_detector cu/engine/runtime/schedule
             ../src/cu/engine/analysis/keymath
             ../src/cu/engine/analysis/key_schedule ../src/cu/engine/analysis/cycle
             ../src/cu/transpiler/rmc ../deps/export/includes/text/parsers ../deps/base/includes/text/parsers ../deps/base/includes/file_defs/krs/ruleset_flat
             cu/engine/runtime/radix_keys cu/engine/analysis/unit_sweep
             ../deps/base/includes/codecs/obsignatio ../deps/arto/includes/compute/entry
             cu/engine/analysis/residual
             cu/engine/nbody/max_tree cu/engine/nbody/flatten
             cell_tracking/src/track cu/engine/analysis/golden_bands
             cell_tracking/src/answer_key cu/engine/analysis/residual_survey
             cu/engine/nbody/grow
             cu/engine/analysis/shift_agreement cu/engine/nbody/climb_machine
             cu/engine/nbody/body_overlap
             cu/engine/nbody/fingerprint cu/engine/nbody/print_pair
             cu/engine/nbody/velocity cu/engine/nbody/division
             cu/engine/nbody/marginal
             cu/engine/nbody/contact_side cu/engine/nbody/box_history
             cu/engine/nbody/heaviest_matching ../deps/base/includes/base/exact_types/integerfloats/double_fields
             ../deps/base/includes/base/exact_types/integerfloats/decimal_double cell_tracking/src/relate_frames
             cell_tracking/src/group_objects cell_tracking/src/link_objects cell_tracking/src/bodies
             cell_tracking/src/score_sample cell_tracking/src/coherence cell_tracking/src/peaks
             cell_tracking/src/scan cell_tracking/src/sort cell_tracking/src/divide cell_tracking/src/faces
             cell_tracking/src/output 00_blob_viz_tools/view/vis_png
             cell_tracking/src/track_driver)
INGEST=(../deps/base/includes/formats/zarr ../deps/export/includes/codecs/zstd ../deps/base/includes/codecs/zstd ../deps/export/includes/codecs/inflate ../deps/export/includes/codecs/deflate ../deps/base/includes/codecs/lz4
        ../deps/base/includes/codecs/snappy ../deps/base/includes/codecs/blosc ../deps/base/includes/formats/tiff ../deps/base/includes/formats/hdf5 ../deps/base/includes/formats/splice ../deps/base/includes/codecs/zip
        ../deps/base/includes/formats/dicom ../deps/base/includes/codecs/ljpeg ../deps/base/includes/formats/npy ../deps/base/includes/formats/nrrd ../deps/base/includes/formats/nifti
        ../deps/base/includes/formats/parquet ../deps/base/includes/formats/fits
        ../deps/base/includes/codecs/rice ../deps/base/includes/codecs/plio ../deps/base/includes/codecs/hcompress)
FUNCTIONALS+=("${INGEST[@]}")
FUNCTIONAL_INCLUDES=(-I "$ENGINE" -I "$ENGINE/../../cu/engine" -I "$ENGINE/../../../deps/base/includes/codecs/crc" -I "$ENGINE/../../../deps/tessera/includes/compute/tessera")
# MMgr's line, which the engine writes its text through: its flags for every source, its sources among the portable ones
source "$ENGINE/../../../utils/tools/toolchain_where.sh"
source "$ENGINE/../../../includes/build_sources.sh"
# every device compile of the program, the device line among them, compiles with no fused multiply-add
EXACT_TYPES_DEVICE_EXTRA=(-fmad=false)
# the exact sources reach MMgr and embedded_types through their own headers
EXACT_FLAGS+=("${FILE_DEFS_MMGR_FLAGS[@]}")
FUNCTIONAL_INCLUDES+=("${FILE_DEFS_MMGR_FLAGS[@]}")
FUNCTIONAL_SOURCES=("$ENGINE/../../cu/engine"/engine_{record,residual,report,history}.cu)
for functional in "${FUNCTIONALS[@]}"; do
    folder="$(build_path "$functional")"
    [ -d "$folder" ] || { echo "  build failed: no $functional"; exit 1; }
    FUNCTIONAL_INCLUDES+=(-I "$folder")
    for source in "$folder"/*.cu; do
        [ -f "$source" ] && FUNCTIONAL_SOURCES+=("$source")
    done
done
# the seal of the device and its job, which are in tessera
FUNCTIONAL_SOURCES+=("${TESSERA_SEAL_SOURCES[@]}")

PORTABLE_SOURCES=()
for portable in cu/engine/nbody/body_overlap cu/engine/analysis/shift_agreement ../deps/export/includes/formats/cfg_json \
                cu/engine/nbody/max_tree ../src/cu/engine/analysis/cycle cu/engine/nbody/heaviest_matching cu/engine/nbody/marginal \
                ../includes/compute/instrument/noise_detector ../deps/base/includes/codecs/tower ../deps/base/includes/file_defs/kcr \
                ../deps/base/includes/codecs/kcr ../deps/base/includes/file_defs/krep ../deps/base/includes/formats/stack \
                ../deps/export/includes/codecs/zip ../deps/base/includes/base/exact_types/integerfloats/double_fields ../deps/base/includes/base/exact_types/integerfloats/decimal_double \
                "${INGEST[@]}"; do
    PORTABLE_SOURCES+=("$(build_path "$portable")"/*.c)
done
# the member reader of a query file, which the ruleset reader reads the blob of a ruleset through
PORTABLE_SOURCES+=("$ENGINE/../../../deps/arto/includes/compute/entry"/entry_{files,zarr,source,listing,seal,change,crystal,error}.c)
PORTABLE_SOURCES+=("$ENGINE/../../../includes/compute/instrument/entropy_history/entropy_history.c")
PORTABLE_SOURCES+=("$ENGINE/../../../deps/base/includes/file_defs/qry/writer"/*.c "$ENGINE/../../../deps/base/includes/file_defs/ksg/ksg_seal.c" "$ENGINE/../../../deps/export/includes/base/whole_file/whole_file.c"
    "${PLATFORM_QRY_RUN[@]}" "$ENGINE/../../../deps/base/includes/file_defs/qry/qry_read.c")
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        PORTABLE_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics" "${FUNCTIONAL_INCLUDES[@]}" "${EXACT_FLAGS[@]}")
        EXACT_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2" "${EXACT_FLAGS[@]}")
        DAEMON_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2" "${FUNCTIONAL_INCLUDES[@]}")
        SUFFIX=.exe
        DAEMON_LIBRARIES=(-lpdh)
        ;;
    *)
        PORTABLE_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -g -fPIC "${FUNCTIONAL_INCLUDES[@]}" "${EXACT_FLAGS[@]}")
        EXACT_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -g -fPIC "${EXACT_FLAGS[@]}")
        DAEMON_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -g -fPIC "${FUNCTIONAL_INCLUDES[@]}")
        SUFFIX=
        # a program of Linux links no C library, its static link in EXACT_TYPES_LIBRARIES; macOS keeps its libraries
        if [ "$(uname -s)" = Linux ]; then
            DAEMON_LIBRARIES=()
        else
            DAEMON_LIBRARIES=(-ldl -lpthread)
        fi
        ;;
esac
# Each source compiles one time for its words (shared_objects.sh). The line of MMgr, the cellblock and the device hooks
# compile as CUDA (exact_types_device_line). The driver and the daemon link them with nvcc's device link. The process
# stage, the pool and the system calls of the platform go in the daemon too
exact_types_device_line || exit 1
LINEA_OBJECTS=("${EXACT_TYPES_DEVICE_LINE[@]}")
shared_objects_built PORTABLE_WORDS "${EXACT_TYPES_PLATFORM[@]}" || exit 1
PLATFORM_OBJECTS=("${SHARED_OBJECTS[@]}")
shared_objects_built PORTABLE_WORDS "${PORTABLE_SOURCES[@]}" || exit 1
PORTABLE_OBJECTS=("${LINEA_OBJECTS[@]}" "${PLATFORM_OBJECTS[@]}" "${SHARED_OBJECTS[@]}")
shared_objects_built EXACT_WORDS "$EXACT_ROOT_EXPORT"/exact_integer_{add,limbs,multiply,divide,gcd}.c "$EXACT_ROOT"/exact_integer_{decimal,hash,line}.c || exit 1
PORTABLE_OBJECTS+=("${SHARED_OBJECTS[@]}")

# Every run of the driver is a job on the system's tessera daemon, which its service starts. The client goes into the
# driver. The script builds the daemon and publishes it beside the driver for an install of the service. The sources
# come as the two clients, then the three that the clients and the daemon both link, then the daemon's own
shared_objects_built DAEMON_WORDS "$ENGINE/../../../deps/tessera/includes/compute/tessera"/tessera_client_{socket,jobs}.c \
    "$ENGINE/../../../deps/tessera/includes/compute/tessera"/tessera_{paths,frame,self,ledger,measure}.c \
    "$ENGINE/../../../deps/tessera/includes/compute/tessera"/tessera_daemon_main.c || exit 1
PORTABLE_OBJECTS+=("${SHARED_OBJECTS[@]:0:5}")
TESSERA_DAEMON_OBJECTS=("${SHARED_OBJECTS[@]:2}")
# the daemon takes its calls into the system from the platform: those of its measure, then those of its endpoint
shared_objects_built DAEMON_WORDS "${PLATFORM_TESSERA_MEASURE[@]}" || exit 1
TESSERA_DAEMON_OBJECTS+=("${SHARED_OBJECTS[@]}")
shared_objects_built DAEMON_WORDS "${PLATFORM_TESSERA_SERVE[@]}" || exit 1
TESSERA_DAEMON_OBJECTS+=("${SHARED_OBJECTS[@]}")
# the engine's record compiler starts the C compiler through the programs of the platform (cycle_compile.cu). The
# client joins the daemon through its link
shared_objects_built DAEMON_WORDS "${PLATFORM_PROGRAMS[@]}" "${PLATFORM_TESSERA_LINK[@]}" || exit 1
PORTABLE_OBJECTS+=("${SHARED_OBJECTS[@]}")
DAEMON="$OUT/tessera_daemon$SUFFIX"
rm -f "$DAEMON"
# the seal's device objects link with the line's, and so they take its EXACT_TYPES_DEVICE_EXTRA, as tessera_build's do
SEAL_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" -std=c++20 -O2 -rdc=true "${EXACT_TYPES_DEVICE_EXTRA[@]+"${EXACT_TYPES_DEVICE_EXTRA[@]}"}" "${GENCODE[@]}" "${FUNCTIONAL_INCLUDES[@]}")
exact_types_split_built SEAL_WORDS "$ENGINE/../../../deps/base/includes/codecs/obsignatio/obsignatio_hash.cu" "$ENGINE/../../../deps/tessera/includes/compute/tessera/obsignatio_seal.cu" || exit 1
SEAL_OBJECTS=("${SHARED_OBJECTS[@]}")
EXACT_TYPES_PROGRAM_FLAGS=()
exact_types_split_link "$DAEMON" "${LINK_FLAGS[@]}" "${TESSERA_DAEMON_OBJECTS[@]}" "${LINEA_OBJECTS[@]}" "${PLATFORM_OBJECTS[@]}" "${SEAL_OBJECTS[@]}" "${DAEMON_LIBRARIES[@]}" "${EXACT_TYPES_LIBRARIES[@]}"
[ -f "$DAEMON" ] || { echo "  build failed: the tessera daemon did not link"; exit 1; }
echo "  built $DAEMON"

# the engine's .cu sources, each compiled one time for these words, with -rdc=true for the device link
FUNCTIONAL_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" -std=c++20 -O2 -fmad=false -rdc=true "${GENCODE[@]}" "${EXTRA_DEFINES[@]}"
                  "${FUNCTIONAL_INCLUDES[@]}" "${EXACT_FLAGS[@]}")
exact_types_split_built FUNCTIONAL_WORDS "${FUNCTIONAL_SOURCES[@]}" || exit 1
FUNCTIONAL_OBJECTS=("${SHARED_OBJECTS[@]}")
rm -f "$BINARY"
EXACT_TYPES_PROGRAM_FLAGS=()
exact_types_split_link "$BINARY" "${LINK_FLAGS[@]}" "${FUNCTIONAL_OBJECTS[@]}" "${PORTABLE_OBJECTS[@]}" "${PLATFORM_LINUX_LINK[@]+"${PLATFORM_LINUX_LINK[@]}"}"
STATUS=$?
if [ "$STATUS" -ne 0 ] || [ ! -f "$BINARY" ]; then
    echo "  build failed: nvcc exited $STATUS"
    exit 1
fi
echo "  built $BINARY"
build_publish "$DAEMON" || exit 1
build_publish "$BINARY" || exit 1
