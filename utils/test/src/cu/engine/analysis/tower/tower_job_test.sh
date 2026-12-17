#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# The lift as one job of the device (tower_lift_job), held to tower_lift coefficient for coefficient on seeded lattices,
# with and without edges, and a value at the limit refused both ways. The lower as one job (tower_lower_job) gives the
# lanes back after the lift job, and lowers a changed crystal as tower_lower lowers it.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../../../.." && pwd)"
TOWER="$TOP/src/cu/engine/analysis/tower"
TOWER_CU="$TOP/src/cu/engine/analysis/tower"
DEVICE_POOL="$TOP/src/cu/engine/runtime/device_pool"
DEVICE_POOL_CU="$TOP/src/cu/engine/runtime/device_pool"
source "$TOP/utils/maint/engine/build_stamp.sh"
build_stamp tower_job_test

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/tower_job_test.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/tower_job_test"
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

source "$TOP/includes/exact_types/exact_types.sh"
# the program is a program of the platform, and links what exact_types_platform_link compiles
exact_types_device_platform_link || exit 1
# the plan of the tower's floors, which its launches read, is the host tower's C
exact_types_compile "$TOWER/tower_host.c" || exit 1
TOWER_HOST=("${EXACT_TYPES_OBJECTS[@]}")
INCLUDES=(-I "$TOP/src/cu/engine" -I "$TOWER" -I "$TOWER_CU" -I "$DEVICE_POOL" "${FILE_DEFS_MMGR_FLAGS[@]}")
rm -f "$BINARY"
EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}")
exact_types_split_link "$BINARY" "$TEST/tower_job_test.cu" "$TOWER_CU/tower.cu" "$TOWER_CU/tower_record.cu" "$TOWER_CU/tower_run.cu" "$TOWER_CU/tower_job.cu" "$DEVICE_POOL_CU/device_pool.cu" "${TOWER_HOST[@]}" "${PLATFORM_LINK[@]}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build the test"; exit 1; }

"$BINARY"
STATUS=$?
echo "  tower job test exit $STATUS"
exit "$STATUS"
