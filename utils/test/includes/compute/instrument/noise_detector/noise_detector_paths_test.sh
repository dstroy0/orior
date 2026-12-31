#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# The paths of the noise detector on the device, with the engine linked into the program. The script builds the
# engine into the folder of the test, and links its objects into the program with the process stage of the platform.
# The program holds the answers of each path of the noise detector to the signum of each.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../../.." && pwd)"
source "$TOP/utils/maint/engine/build_stamp.sh"
build_stamp noise_detector_paths_test

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/noise_detector_paths_test.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/noise_detector_paths_test"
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

# the engine, built into a folder of the test. Its list of objects names what the program links
BUILD_OUT="$OUT/engine" bash "$TOP/src/build_engine.sh" $ARCHES > "$OUT/engine_build.txt" 2>&1 ||
    { tail -20 "$OUT/engine_build.txt"; echo "  build failed: the engine did not build"; exit 1; }
OBJECTS_LIST="$OUT/engine/orior_engine.objects"
[ -f "$OBJECTS_LIST" ] || { echo "  build failed: the engine wrote no list of objects"; exit 1; }
ENGINE_OBJECTS=()
while IFS= read -r object; do
    [ -n "$object" ] && ENGINE_OBJECTS+=("$object")
done < "$OBJECTS_LIST"
# The width of the exact integer of the engine. The records of the noise detector hold exact integers, and the program
# must hold them at the size that the engine writes them
EXACT_LIST="$OUT/engine/orior_engine.exact"
[ -f "$EXACT_LIST" ] || { echo "  build failed: the engine wrote no width of its exact integer"; exit 1; }
EXACT_WIDTH=()
while IFS= read -r flag; do
    [ -n "$flag" ] && EXACT_WIDTH+=("$flag")
done < "$EXACT_LIST"

source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# the device objects of the engine, which the device link of the program takes with its objects
exact_types_split_devices_read "${OBJECTS_LIST%.objects}.devices" || { echo "  build failed: the engine wrote no list of device objects"; exit 1; }
# The process stage of the platform: main, which calls program_main. On Linux it is also the start of a program with no
# C library (PLATFORM_LINUX_PROGRAM). The engine holds the rest of the platform
exact_types_compile "$TOP/deps/export/includes/platform/platform_process.c" \
    "${PLATFORM_LINUX_PROGRAM[@]+"${PLATFORM_LINUX_PROGRAM[@]}"}" || exit 1
PROCESS_OBJECTS=("${EXACT_TYPES_OBJECTS[@]}")
INCLUDES=(-I "$TOP/src/cu/engine" -I "$TOP/deps/base/includes/codecs/crc" "${EXACT_WIDTH[@]}" "${FILE_DEFS_MMGR_FLAGS[@]}")
rm -f "$BINARY"
EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}")
exact_types_split_link "$BINARY" "$TEST/noise_detector_paths_test.cu" "${ENGINE_OBJECTS[@]}" "${PROCESS_OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build the test"; exit 1; }
# the --build-only of the harness ends here, with the program built and not started
[ -z "${HARNESS_BUILD_ONLY:-}" ] || { echo "  built $BINARY"; exit 0; }


"$BINARY"
STATUS=$?
echo "  noise detector paths test exit $STATUS"
exit "$STATUS"
