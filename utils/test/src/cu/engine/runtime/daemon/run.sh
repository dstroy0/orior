#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODULE="$(cd "$TEST/../../../../../../../src/cu/engine/runtime/daemon" && pwd)"
TOP="$(cd "$MODULE/../../../.." && pwd)"
# utils/maint/ and build/ are at the repository's root, one above src/
REPOSITORY="$(cd "$TOP/.." && pwd)"
source "$REPOSITORY/utils/maint/engine/build_stamp.sh"
TOP="$REPOSITORY" build_stamp tessera_test

source "$TOP/../includes/file_defs/file_defs.sh"
source "$TOP/../includes/exact_types/exact_types.sh"
# where the run goes, --host or --device; a host run leaves out the two tests that measure the device
platform_device_choice "$@"
# The run's daemon answers at an endpoint of the run, which a header of the run names to the build, apart from the
# system's daemon. The endpoint's folder and the folder above it are the user's alone, as the client's check of the
# daemon asks. The daemon keeps its lock, history and tickets in a folder of the run. The user's own folder of
# tessera, where a lost job saves its work, is a folder of the run too
export XDG_STATE_HOME="$OUT/state"
mkdir -p -m 700 "$XDG_STATE_HOME" "$OUT/runtime" "$OUT/runtime/tessera" "$OUT/daemon_state"
case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*) ENDPOINT='\\\\.\\pipe\\tessera-test-'"$(basename "$OUT")" ;;
    *) ENDPOINT="$OUT/runtime/tessera/tessera.sock" ;;
esac
printf '#define TESSERA_ENDPOINT "%s"\n' "$ENDPOINT" > "$OUT/tessera_test_endpoint.h"
DAEMON_STATE="$(cygpath -w "$OUT/daemon_state" 2>/dev/null || echo "$OUT/daemon_state")"
# the run's daemon, which the run starts once the daemon links, and stops as it ends
DAEMON_PID=""
# The run's daemon ends with the run. On Windows the shell's kill does not end the program behind its process. The
# system then ends it by its own pid
daemon_stopped()
{
    [ -n "$DAEMON_PID" ] || return 0
    case "$(uname -s)" in
        MINGW* | MSYS* | CYGWIN*)
            local windows_pid
            windows_pid="$(cat "/proc/$DAEMON_PID/winpid" 2> /dev/null)"
            [ -z "$windows_pid" ] || taskkill //F //PID "$windows_pid" > /dev/null 2>&1 ;;
    esac
    kill "$DAEMON_PID" 2> /dev/null
    return 0
}
trap daemon_stopped EXIT
daemon_started()
{
    [ -n "$DAEMON_PID" ] && return 0
    # an idle time past the run's length: the run stops it
    "$OUT/tessera_daemon$SUFFIX" --idle 3600000000 --state "$DAEMON_STATE" &
    DAEMON_PID=$!
    local tries=0
    while [ "$tries" -lt 100 ]; do
        case "$(uname -s)" in
            # A daemon that another process already answers for cannot take the pipe, and it ends. The run then
            # stops, so that no test talks to the other daemon
            MINGW* | MSYS* | CYGWIN*)
                sleep 1
                kill -0 "$DAEMON_PID" 2> /dev/null && return 0
                echo "  the run's daemon ended: another daemon may hold $ENDPOINT"
                DAEMON_PID=""
                return 1 ;;
            *) [ -S "$ENDPOINT" ] && return 0 ;;
        esac
        sleep 0.1
        tries=$((tries + 1))
    done
    echo "  the run's daemon made no endpoint at $ENDPOINT"
    return 1
}
# a program of Linux links no C library, and macOS keeps its loader and its threads
SYSTEM_LIBRARIES=()
[ "$(uname -s)" = Linux ] || SYSTEM_LIBRARIES=(-ldl -lpthread)
OBSIGNATIO="$TOP/cu/engine/runtime/obsignatio"
OBSIGNATIO_CU="$TOP/cu/engine/runtime/obsignatio"
INCLUDES=(-I "$TOP/cu/engine" -I "$MODULE" "${FILE_DEFS_MMGR_FLAGS[@]}" -I "$OBSIGNATIO" -I "$OBSIGNATIO_CU"
    -DTESSERA_TEST_ENDPOINT -I "$OUT")
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        MSVC_BIN="$(toolchain_folder msvc cl)"
        [ -n "$MSVC_BIN" ] || { echo "  no host compiler nvcc accepts on this platform was found."; exit 1; }
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        SUFFIX=.exe
        OBJECT=obj
        build_host()
        {
            nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" -ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /W4" "${INCLUDES[@]}" "$@"
        }
        build_device()
        {
            daemon_split_linked "$@" -lpdh -ladvapi32
        }
        build_seal()
        {
            daemon_split_sealed "$@"
        }
        DEVICE_TOOLCHAIN=1
        LONG_PATHS=(-Xlinker /MANIFEST:EMBED -Xlinker "/MANIFESTINPUT:$(cygpath -m "$TOP/cu/long_paths.manifest")")
        ;;
    *)
        SUFFIX=
        OBJECT=o
        build_host()
        {
            cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra "${INCLUDES[@]}" "$@"
        }
        if command -v nvcc > /dev/null 2>&1; then
            build_device()
            {
                daemon_split_linked "$@" "${SYSTEM_LIBRARIES[@]}"
            }
            build_seal()
            {
                daemon_split_sealed "$@"
            }
            DEVICE_TOOLCHAIN=1
        else
            # A part with no CUDA toolchain builds the seal as C++ and links with c++. The script builds and tests
            # the daemon and tessera_run, and leaves out the two tests that take device memory
            build_device()
            {
                "$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c++20 -O2 -Wall -Wextra "${INCLUDES[@]}" "$@" "${SYSTEM_LIBRARIES[@]}"
            }
            build_seal()
            {
                "$FILE_DEFS_CXX" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c++20 -O2 -Wall -Wextra "${INCLUDES[@]}" -c -x c++ "$@"
            }
            DEVICE_TOOLCHAIN=0
        fi
        LONG_PATHS=()
        ;;
esac

# each program of the suite that links daemon code is a program of the platform. It links the MMgr sources, the process
# stage, the pool and the system calls of the platform, and the carcer of the pool
exact_types_compile "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}" || exit 1
PLATFORM_LINK=("${EXACT_TYPES_OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}")
# A program that build_device links takes DEVICE_LINK. Where the toolchain has nvcc, the seal and the .cu tests reach the
# tables of MMgr in each pass. The device link of nvcc then joins them (exact_types_device_platform_link). A part with
# no CUDA toolchain links the C objects
DEVICE_LINK=("${PLATFORM_LINK[@]}")
if [ "$DEVICE_TOOLCHAIN" = "1" ]; then
    HOST_LINK=("${PLATFORM_LINK[@]}")
    exact_types_device_platform_link || exit 1
    DEVICE_LINK=("${PLATFORM_LINK[@]}")
    PLATFORM_LINK=("${HOST_LINK[@]}")
fi

# A program with device code links in the split build. Each of its .cu compiles in both passes, and the cubin of its
# device code goes beside it (exact_types_split_link)
daemon_split_linked()
{
    local program=""
    local items=()
    while [ "$#" -gt 0 ]; do
        if [ "$1" = "-o" ]; then
            program="$2"
            shift 2
        else
            items+=("$1")
            shift
        fi
    done
    EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}")
    exact_types_split_link "$program" "${items[@]}" "${PLATFORM_LINUX_LINK[@]+"${PLATFORM_LINUX_LINK[@]}"}"
}

# The seal: the source $1 compiled in both passes. SEAL_OBJECT names its host object, which carries its cubins
daemon_split_sealed()
{
    local words=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${INCLUDES[@]}")
    exact_types_split_built words "$1" || return 1
    SEAL_OBJECT="${SHARED_OBJECTS[0]}"
}

FAILED=0
run_one()
{
    local name="$1"
    local binary="$OUT/$name$SUFFIX"
    [ -f "$binary" ] || { echo "  build failed: $name did not compile"; FAILED=1; return; }
    "$binary"
    local status=$?
    echo "  $name exit $status"
    [ "$status" -eq 0 ] || FAILED=1
}

rm -f "$OUT/tessera_ledger_test$SUFFIX" "$OUT/tessera_frame_test$SUFFIX" "$OUT/tessera_measure_test$SUFFIX"
build_host "$TEST"/tessera_ledger_test_{heap,scenarios}.c "$MODULE/tessera_ledger.c" "${PLATFORM_LINK[@]}" \
    -o "$OUT/tessera_ledger_test$SUFFIX"
run_one tessera_ledger_test
build_host "$TEST/tessera_frame_test.c" "$MODULE/tessera_frame.c" "${PLATFORM_LINK[@]}" -o "$OUT/tessera_frame_test$SUFFIX"
run_one tessera_frame_test
if [ "${TESSERA_DEVICE:-1}" = "1" ]; then
    if [ "$PLATFORM_RUN_HOST" = 1 ]; then
        echo "  tessera_measure_test: it measures the device, which a host run leaves out"
    elif [ "$DEVICE_TOOLCHAIN" = "1" ]; then
        MEASURE_OBJECT="$OUT/tessera_measure_host.$OBJECT"
        SELF_OBJECT="$OUT/tessera_self_host.$OBJECT"
        PATHS_OBJECT="$OUT/tessera_paths_host.$OBJECT"
        rm -f "$MEASURE_OBJECT" "$SELF_OBJECT" "$PATHS_OBJECT"
        build_host -c "$MODULE/tessera_measure.c" -o "$MEASURE_OBJECT"
        build_host -c "$MODULE/tessera_self.c" -o "$SELF_OBJECT"
        # measure writes and reads its hex through tessera_paths
        build_host -c "$MODULE/tessera_paths.c" -o "$PATHS_OBJECT"
        # the measure's calls into the system, from the platform
        MEASURE_PLATFORM=()
        for source in "${PLATFORM_TESSERA_MEASURE[@]}"; do
            MEASURE_PLATFORM+=("$OUT/$(basename "$source" .c)_host.$OBJECT")
            rm -f "${MEASURE_PLATFORM[-1]}"
            build_host -c "$source" -o "${MEASURE_PLATFORM[-1]}"
        done
        build_device "${FILE_DEFS_LTO_NVCC_LINK[@]}" "$TEST/tessera_measure_test.cu" "$MEASURE_OBJECT" "$SELF_OBJECT" "$PATHS_OBJECT" "${MEASURE_PLATFORM[@]}" "${DEVICE_LINK[@]}" \
            "${LONG_PATHS[@]}" \
            -o "$OUT/tessera_measure_test$SUFFIX"
        run_one tessera_measure_test
    else
        echo "  tessera_measure_test not built: no CUDA toolchain"
    fi

    # the daemon, and the client against the system's daemon end to end. The client starts the daemon built here where
    # the system has none
    rm -f "$OUT/tessera_daemon$SUFFIX" "$OUT/tessera_job_test$SUFFIX"
    OBJECTS=()
    for source in "$MODULE"/tessera_ledger.c "$MODULE"/tessera_measure.c "$MODULE"/tessera_paths.c \
                  "$MODULE"/tessera_frame.c "$MODULE"/tessera_self.c "$MODULE"/tessera_client_{socket,jobs}.c \
                  "$MODULE"/tessera_daemon_{state,admission,peers,main}.c "${PLATFORM_PROGRAMS[@]}" \
                  "${PLATFORM_TESSERA_MEASURE[@]}" "${PLATFORM_TESSERA_LINK[@]}" "${PLATFORM_TESSERA_SERVE[@]}"; do
        object="$OUT/$(basename "$source" .c)_tessera.$OBJECT"
        rm -f "$object"
        build_host -c "$source" -o "$object"
        OBJECTS+=("$object")
    done
    SEAL_OBJECTS=()
    for seal in "$TOP/../includes/codecs/obsignatio/obsignatio_hash.cu" "$OBSIGNATIO_CU/obsignatio_seal.cu"; do
        name="$(basename "$seal" .cu)"
        object="$OUT/${name}_tessera.$OBJECT"
        rm -f "$object"
        SEAL_OBJECT=""
        build_seal "$seal" -o "$object"
        SEAL_OBJECTS+=("${SEAL_OBJECT:-$object}")
    done
    # the client starts the system's daemon through the programs of the platform, and joins it through its link. The
    # daemon links neither. The history test links the daemon's state, its ledger and its paths
    DAEMON_OBJECTS=()
    CLIENT_OBJECTS=()
    HISTORY_OBJECTS=()
    for object in "${OBJECTS[@]}"; do
        case "$object" in
            *tessera_client_*_tessera.$OBJECT|*platform_*_programs_tessera.$OBJECT|*_tessera_link_tessera.$OBJECT)
                CLIENT_OBJECTS+=("$object") ;;
            *tessera_daemon_state_tessera.$OBJECT) DAEMON_OBJECTS+=("$object"); HISTORY_OBJECTS+=("$object") ;;
            *tessera_daemon_*_tessera.$OBJECT) DAEMON_OBJECTS+=("$object") ;;
            *tessera_ledger_tessera.$OBJECT) DAEMON_OBJECTS+=("$object"); HISTORY_OBJECTS+=("$object") ;;
            # the daemon's measure, and its calls into the system from the platform
            *tessera_measure_tessera.$OBJECT) DAEMON_OBJECTS+=("$object") ;;
            # the calls of the daemon's endpoint into the system, from the platform
            *_tessera_serve_tessera.$OBJECT) DAEMON_OBJECTS+=("$object") ;;
            *tessera_paths_tessera.$OBJECT) DAEMON_OBJECTS+=("$object"); CLIENT_OBJECTS+=("$object")
                HISTORY_OBJECTS+=("$object") ;;
            *) DAEMON_OBJECTS+=("$object"); CLIENT_OBJECTS+=("$object") ;;
        esac
    done
    build_device "${FILE_DEFS_LTO_NVCC_LINK[@]}" "${DAEMON_OBJECTS[@]}" "${SEAL_OBJECTS[@]}" "${DEVICE_LINK[@]}" "${LONG_PATHS[@]}" -o "$OUT/tessera_daemon$SUFFIX"
    [ -f "$OUT/tessera_daemon$SUFFIX" ] || { echo "  build failed: the daemon did not link"; FAILED=1; }
    rm -f "$OUT/tessera_history_test$SUFFIX" "$OUT/tessera_history_test.$OBJECT"
    build_host -c "$TEST/tessera_history_test.c" -o "$OUT/tessera_history_test.$OBJECT"
    build_device "${FILE_DEFS_LTO_NVCC_LINK[@]}" "$OUT/tessera_history_test.$OBJECT" "${HISTORY_OBJECTS[@]}" \
        "${SEAL_OBJECTS[@]}" "${DEVICE_LINK[@]}" "${LONG_PATHS[@]}" -o "$OUT/tessera_history_test$SUFFIX"
    if [ -f "$OUT/tessera_history_test$SUFFIX" ]; then
        rm -rf "$OUT/tessera_history_scratch"
        "$OUT/tessera_history_test$SUFFIX" "$(cygpath -w "$OUT/tessera_history_scratch" 2>/dev/null || echo "$OUT/tessera_history_scratch")"
        STATUS=$?
        echo "  tessera_history_test exit $STATUS"
        [ "$STATUS" -eq 0 ] || FAILED=1
    else
        echo "  build failed: tessera_history_test did not compile"
        FAILED=1
    fi
    if [ "$PLATFORM_RUN_HOST" != 1 ] && [ "$DEVICE_TOOLCHAIN" = "1" ]; then
        build_device "${FILE_DEFS_LTO_NVCC_LINK[@]}" "$TEST/tessera_job_test.cu" "${CLIENT_OBJECTS[@]}" "${SEAL_OBJECTS[@]}" "${DEVICE_LINK[@]}" \
            "${LONG_PATHS[@]}" \
            -o "$OUT/tessera_job_test$SUFFIX"
    fi
    if [ "$PLATFORM_RUN_HOST" = 1 ]; then
        echo "  tessera_job_test: it measures the device, which a host run leaves out"
    elif [ "$DEVICE_TOOLCHAIN" != "1" ]; then
        echo "  tessera_job_test not built: no CUDA toolchain"
    elif [ -f "$OUT/tessera_job_test$SUFFIX" ] && daemon_started; then
        "$OUT/tessera_job_test$SUFFIX" "$DAEMON_STATE"
        STATUS=$?
        echo "  tessera_job_test exit $STATUS"
        [ "$STATUS" -eq 0 ] || FAILED=1
    else
        echo "  build failed: tessera_job_test did not compile"
        FAILED=1
    fi

    # the host's processors: tessera_run holds a host ticket around its command, beside the daemon it starts
    rm -f "$OUT/tessera_run$SUFFIX" "$OUT/tessera_burn$SUFFIX"
    RUN_OBJECTS=()
    for source in "$MODULE"/tessera_run_{common,child,main}.c "${PLATFORM_TESSERA_RUN_OWN[@]}"; do
        object="$OUT/$(basename "$source" .c)_tessera.$OBJECT"
        rm -f "$object"
        build_host -c "$source" -o "$object"
        RUN_OBJECTS+=("$object")
    done
    build_device "${FILE_DEFS_LTO_NVCC_LINK[@]}" "${RUN_OBJECTS[@]}" "${CLIENT_OBJECTS[@]}" "${SEAL_OBJECTS[@]}" "${DEVICE_LINK[@]}" \
        "${LONG_PATHS[@]}" \
        -o "$OUT/tessera_run$SUFFIX"
    build_host "$TEST/tessera_burn.c" "${PLATFORM_LINK[@]}" -o "$OUT/tessera_burn$SUFFIX"
    if [ -f "$OUT/tessera_run$SUFFIX" ] && [ -f "$OUT/tessera_burn$SUFFIX" ] && daemon_started; then
        rm -rf "$OUT/tessera_run_scratch"
        bash "$TEST/tessera_run_test.sh" "$OUT/tessera_run$SUFFIX" "$OUT/tessera_burn$SUFFIX" "$OUT/tessera_run_scratch"
        STATUS=$?
        echo "  tessera_run_test exit $STATUS"
        [ "$STATUS" -eq 0 ] || FAILED=1
        # the client's check of the daemon reads the folders of a socket, which Windows has not
        case "$(uname -s)" in
            MINGW* | MSYS* | CYGWIN*) echo "  tessera_trust_test: the pipe of Windows has no folder to check" ;;
            *)
                bash "$TEST/tessera_trust_test.sh" "$OUT/tessera_run$SUFFIX" "$(dirname "$ENDPOINT")" "$OUT/trust_records"
                STATUS=$?
                echo "  tessera_trust_test exit $STATUS"
                [ "$STATUS" -eq 0 ] || FAILED=1
                ;;
        esac
    else
        echo "  build failed: tessera_run or tessera_burn did not compile"
        FAILED=1
    fi
fi
echo "  tessera tests exit $FAILED"
exit "$FAILED"
