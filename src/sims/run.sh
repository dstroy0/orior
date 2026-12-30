#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
set -u

SIMS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SIMS_CU="$SIMS/cu"
TOP="$(cd "$SIMS/.." && pwd)"
# The harness gives the place of the run first. Each sim measures the device, and a run on the host leaves it out
case "${1:-}" in
    --host)
        echo "  not run: a sim measures the device, and this run is on the host"
        exit 0
        ;;
    --device) shift ;;
    *) ;;
esac
# the sim is the first word, or SIM_NAME where a suite of the harness names it
SIM="${1:-${SIM_NAME:-}}"
shift || true
case "$SIM" in
    nbody_lattice|knf_identity|noise_floor|noise_terms|noise_root|period_power|root_universal|povm_state|ka_psi|chaitin_omega|goodstein|pi_tower|pi_plane|omega_computer|floor_match|floor_track|fixed_pattern|classify_reject_recover) ;;
    *)
        echo "  usage: run.sh nbody_lattice|knf_identity|noise_floor|noise_terms|noise_root|period_power|root_universal|povm_state|ka_psi|chaitin_omega|goodstein|pi_tower|pi_plane|omega_computer|floor_match|floor_track|fixed_pattern|classify_reject_recover [-- sim arguments]"
        exit 2
        ;;
esac
SIM_ARGUMENTS=()
if [ "${1:-}" = "--" ]; then
    shift
    SIM_ARGUMENTS=("$@")
fi

source "$TOP/../utils/tools/toolchain_where.sh"
source "$TOP/../includes/build_sources.sh"

source "$TOP/../includes/build_sources.sh"
NO_ROUNDING_EXPORT="$TOP/../deps/export/includes/base/exact_types/integers"
NO_ROUNDING="$TOP/../deps/base/includes/base/exact_types/integers"
PERIOD="$TOP/../deps/arto/includes/compute/period"
PERIOD_CU="$TOP/../deps/arto/includes/compute/period"
TOWER="$TOP/cu/engine/analysis/tower"
TOWER_CU="$TOP/cu/engine/analysis/tower"
TOWER_HOST="$TOP/../deps/base/includes/codecs/tower"
COMPRESSION="$TOP/../deps/base/includes/codecs/kcr"
DEFLATE="$TOP/../deps/export/includes/codecs/deflate"
CYCLE="$TOP/../src/cu/engine/analysis/cycle"
CYCLE_CU="$TOP/../src/cu/engine/analysis/cycle"
CODEGEN="$TOP/../src/cu/transpiler/rmc"
CODEGEN_CU="$TOP/../src/cu/transpiler/rmc"
CODEGEN_CU_2="$TOP/../deps/base/includes/text/parsers"
KEYMATH="$TOP/../src/cu/engine/analysis/keymath"
KEYMATH_CU="$TOP/../src/cu/engine/analysis/keymath"
KEY_SCHEDULE="$TOP/../src/cu/engine/analysis/key_schedule"
KEY_SCHEDULE_CU="$TOP/../src/cu/engine/analysis/key_schedule"
ENTROPY_HISTORY="$TOP/../includes/compute/instrument/entropy_history"
ENTROPY_HISTORY_CU="$TOP/../includes/compute/instrument/entropy_history"
NOISE_DETECTOR="$TOP/../includes/compute/instrument/noise_detector"
NOISE_DETECTOR_CU="$TOP/../includes/compute/instrument/noise_detector"
# utils/maint/ is at the repository's root, one above src/
source "$(cd "$TOP/.." && pwd)/utils/maint/engine/build_stamp.sh"
build_stamp "sim_$SIM"

# every sim's folder lies under cu/, at the place in the tree its subject has, and carries the sim's name
case "$SIM" in
    fixed_pattern|classify_reject_recover) SOURCES=("$SIMS/cu/engine/analysis/art/$SIM.cu") ;;
    *)
        FOLDER="$(find "$SIMS_CU" -type d -name "$SIM" | head -1)"
        [ -n "$FOLDER" ] || { echo "  no folder named $SIM under $SIMS_CU"; exit 2; }
        SOURCES=("$FOLDER"/*.cu)
        ;;
    *) ;;
esac
NOISE_DETECTOR_SOURCES=("$NOISE_DETECTOR_CU"/noise_detector_{flicker,lines,lines_summary,neighbors,clips,pixels}.cu
                        "$NOISE_DETECTOR_CU"/noise_detector_{moments,ladder,crosstalk,structure,halves,root}.cu)
MODULE_SOURCES=()
if [ "$SIM" = "period_power" ]; then
    MODULE_SOURCES+=("$PERIOD_CU/period_device.cu")
fi
if [ "$SIM" = "root_universal" ]; then
    MODULE_SOURCES+=("$TOWER_CU/tower.cu" "$TOWER_CU/tower_record.cu")
fi
if [ "$SIM" = "knf_identity" ]; then
    MODULE_SOURCES+=("$ENTROPY_HISTORY_CU/entropy_history_device.cu")
fi
# noise_terms reads each planted volume back through the noise detector's volume readings, and noise_floor fits its
# transfer curves by the detector's line over the level
if [ "$SIM" = "noise_terms" ] || [ "$SIM" = "noise_floor" ]; then
    MODULE_SOURCES+=("${NOISE_DETECTOR_SOURCES[@]}")
fi
# noise_root finds each planted term as a box's root noise, and prices it through the tower and the crystal's code
case "$SIM" in
    noise_root)
        MODULE_SOURCES+=("${NOISE_DETECTOR_SOURCES[@]}" "$TOWER_CU/tower.cu" "$TOWER_CU/tower_record.cu") ;;
    *) ;;
esac
if [ "$SIM" = "floor_match" ] || [ "$SIM" = "floor_track" ]; then
    MODULE_SOURCES+=("$TOWER_CU/tower.cu" "$TOWER_CU/tower_record.cu")
fi
# chaitin_omega runs its reduction and pi_tower its BBP terms, as programs on the engine's record machine
HOST_SOURCES=()
# the shared C of the period, beside its device body
if [ "$SIM" = "period_power" ]; then
    HOST_SOURCES+=("$PERIOD/period.c")
fi
# the shared C of the entropy history, beside its device body
if [ "$SIM" = "knf_identity" ]; then
    HOST_SOURCES+=("$ENTROPY_HISTORY/entropy_history.c")
fi
if [ "$SIM" = "chaitin_omega" ] || [ "$SIM" = "pi_tower" ]; then
    MODULE_SOURCES+=("$CYCLE_CU/cycle_compile_cache.cu" "$CYCLE_CU/cycle_compile.cu" "$CYCLE_CU/cycle_compile_route.cu" "$CYCLE_CU/cycle_compile_toolchain.cu" "$CYCLE_CU/cycle_launch.cu" "$CYCLE_CU/cycle_prelude.cu" "$CYCLE_CU/cycle_record.cu" "$CYCLE_CU/cycle_record_launch.cu" "$CYCLE_CU/cycle_sweep.cu" "$CODEGEN_CU/asm_printer_layout.cu" "$CODEGEN_CU/asm_printer_program.cu" "$CODEGEN_CU/code_generator.cu" "$CODEGEN_CU/code_generator_entries.cu" "$CODEGEN_CU/codegen.cu" "$CODEGEN_CU/codegen_lowering.cu" "$CODEGEN_CU/codegen_output.cu" "$CODEGEN_CU/codegen_reader.cu" "$CODEGEN_CU/codegen_rules.cu" "$TOP/../deps/base/includes/file_defs/krs/ruleset_flat"/*.cu "$CODEGEN_CU/target_parse.cu" "$CODEGEN_CU/target_rulesets.cu" "$KEYMATH_CU/keymath.cu" "$KEY_SCHEDULE_CU/key_schedule.cu")
    HOST_SOURCES+=("$CYCLE/cycle.c")
fi
# The tower's plan of its floors is C (tower_host.c), and so are the crystal's code and its coder. The host compiles
# them beside the sims that lift or price a lattice
case "$SIM" in
    root_universal|noise_root|floor_match|floor_track) HOST_SOURCES+=("$TOWER_HOST/tower_host.c") ;;
    *) ;;
esac
case "$SIM" in
    root_universal|noise_root)
        HOST_SOURCES+=("$COMPRESSION/compression_context.c" "$COMPRESSION"/kcr_*.c "$DEFLATE/deflate_tokens.c") ;;
    *) ;;
esac
# the noise detector's static voxels are C, which the host compiles beside the sim
case "$SIM" in
    noise_terms|noise_floor|noise_root) HOST_SOURCES+=("$NOISE_DETECTOR_CU/noise_detector_static.c") ;;
    *) ;;
esac

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/$SIM.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        LONG_PATHS=(-Xlinker /MANIFEST:EMBED -Xlinker "/MANIFESTINPUT:$(cygpath -m "$TOP/cu/long_paths.manifest")")
        ;;
    *)
        BINARY="$OUT/$SIM"
        HOST_FLAGS=(-Xcompiler -fPIC)
        LONG_PATHS=()
        ;;
esac

ARCHES="${SIM_ARCHES:-}"
if [ -z "$ARCHES" ]; then
    CAP="$(nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2>/dev/null | head -1 | tr -d ' .')"
    ARCHES="sm_${CAP:-86}"
fi
GENCODE=()
for one in $ARCHES; do
    GENCODE+=(-gencode "arch=compute_${one#sm_},code=${one}")
done

DAEMON_DIRECTORY="$TOP/../deps/tessera/includes/compute/tessera"
OBSIGNATIO="$TOP/../deps/base/includes/codecs/obsignatio"
OBSIGNATIO_CU="$TOP/../deps/base/includes/codecs/obsignatio"
INCLUDES=(-I "$TOP/cu/engine" -I "$SIMS" -I "$SIMS_CU" "${FILE_DEFS_MMGR_FLAGS[@]}" -I "$NO_ROUNDING_EXPORT" -I "$NO_ROUNDING" -I "$PERIOD" -I "$PERIOD_CU" -I "$TOWER" -I "$TOWER_CU"
          -I "$COMPRESSION" -I "$CYCLE" -I "$CYCLE_CU" -I "$KEYMATH" -I "$KEYMATH_CU" -I "$KEY_SCHEDULE" -I "$KEY_SCHEDULE_CU" -I "$DAEMON_DIRECTORY" -I "$OBSIGNATIO" -I "$OBSIGNATIO_CU")
if [ "$SIM" = "knf_identity" ]; then
    INCLUDES+=(-I "$TOP/../deps/base/includes/codecs/crc" -I "$TOP/../deps/base/includes/codecs/crc" -I "$ENTROPY_HISTORY")
fi
case "$SIM" in
    noise_terms|noise_root|noise_floor) INCLUDES+=(-I "$NOISE_DETECTOR" -I "$NOISE_DETECTOR_CU") ;;
    *) ;;
esac
# SIM_EXACT_LIMBS sets the exact integer's width in 32-bit limbs, a power of two, for every object the sim links
WIDTH=()
if [ -n "${SIM_EXACT_LIMBS:-}" ]; then
    WIDTH=(-DORIOR_EXACT_LIMBS="${SIM_EXACT_LIMBS}u")
fi
rm -f "$BINARY"
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        SIM_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics" "${WIDTH[@]}" "${INCLUDES[@]}") ;;
    *)
        SIM_WORDS=(cc -std=c11 -O2 -fPIC "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" "${WIDTH[@]}" "${INCLUDES[@]}") ;;
esac
# Each source compiles one time for its words (shared_objects.sh). The line of MMgr, the cellblock and the device hooks
# compile as CUDA (exact_types_device_line). The sim links them with nvcc's device link
exact_types_device_line || exit 1
LINEA_OBJECTS=("${EXACT_TYPES_DEVICE_LINE[@]}")
shared_objects_built SIM_WORDS "${EXACT_TYPES_PLATFORM[@]}" || exit 1
PLATFORM_OBJECTS=("${SHARED_OBJECTS[@]}")
shared_objects_built SIM_WORDS "${FILE_DEFS_FORMATS[@]}" "${EXACT_TYPES_INTEGERS[@]}" "${HOST_SOURCES[@]}" || exit 1
OBJECTS=("${LINEA_OBJECTS[@]}" "${PLATFORM_OBJECTS[@]}" "${SHARED_OBJECTS[@]}")

# A sim that uses the device is a job on the system's tessera daemon, which its service starts. The client goes into
# the sim: its two sources, then the three that it shares with the daemon
shared_objects_built SIM_WORDS "$DAEMON_DIRECTORY"/tessera_client_{socket,jobs}.c "${PLATFORM_TESSERA_LINK[@]}" \
    "$DAEMON_DIRECTORY"/tessera_{paths,frame,self}.c || exit 1
OBJECTS+=("${SHARED_OBJECTS[@]}")
# The record machine of chaitin_omega and pi_tower compiles its programs with the toolchain, which it starts through
# the programs of the platform
if [ "$SIM" = "chaitin_omega" ] || [ "$SIM" = "pi_tower" ]; then
    shared_objects_built SIM_WORDS "${PLATFORM_PROGRAMS[@]}" || exit 1
    OBJECTS+=("${SHARED_OBJECTS[@]}")
fi
SEAL_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" -std=c++20 -O2 -rdc=true "${GENCODE[@]}" "${WIDTH[@]}" "${INCLUDES[@]}")
exact_types_split_built SEAL_WORDS "$TOP/../deps/base/includes/codecs/obsignatio/obsignatio_hash.cu" "$TOP/../deps/tessera/includes/compute/tessera/obsignatio_seal.cu" || exit 1
SEAL_OBJECTS=("${SHARED_OBJECTS[@]}")

EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}")
exact_types_split_link "$BINARY" "${WIDTH[@]}" "${LONG_PATHS[@]}" "${SOURCES[@]}" "$SIMS/cu/sim_job.cu" "$SIMS/cu/sim_camera_render.cu" "${MODULE_SOURCES[@]}" "${OBJECTS[@]}" "${SEAL_OBJECTS[@]}" "${PLATFORM_LINUX_LINK[@]+"${PLATFORM_LINUX_LINK[@]}"}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build $SIM"; exit 1; }
# the --build-only of the harness ends here, with the program built and not started
[ -z "${HARNESS_BUILD_ONLY:-}" ] || { echo "  built $BINARY"; exit 0; }

"$BINARY" "${SIM_ARGUMENTS[@]}"
STATUS=$?
echo "  $SIM exit $STATUS"
exit "$STATUS"
