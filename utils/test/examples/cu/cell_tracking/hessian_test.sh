#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../../examples" && pwd)"
source "$TOP/cell_tracking/maint/build_stamp.sh"
source "$TOP/cell_tracking/maint/tessera_build.sh"
PEAKS="$TOP/cell_tracking/src/peaks"
SCAN="$TOP/cell_tracking/src/scan"
SHIFT="$ENGINE/analysis/shift_agreement"
SHIFT_CU="$ENGINE/../../cu/engine/analysis/shift_agreement"
NO_ROUNDING_EXPORT="$ENGINE/../../../deps/export/includes/base/exact_types/integers"
NO_ROUNDING="$ENGINE/../../../deps/base/includes/base/exact_types/integers"
source "$ENGINE/../../../utils/tools/toolchain_where.sh"
source "$ENGINE/../../../includes/build_sources.sh"
build_stamp hessian_test

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/hessian_test.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/hessian_test"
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

INCLUDES=(-I "$ENGINE" -I "$PEAKS" -I "$SCAN" -I "$SHIFT" -I "$SHIFT_CU" -I "$NO_ROUNDING_EXPORT" -I "$NO_ROUNDING" "${FILE_DEFS_MMGR_FLAGS[@]}"
          "${TESSERA_INCLUDES[@]}")
rm -f "$BINARY"
# The sources that the program links, each compiled one time for these words (shared_objects.sh). The line of
# MMgr, the cellblock and the device hooks compile as CUDA (exact_types_device_line), and the tessera daemon
# links them too
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        SHARED_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2" "${INCLUDES[@]}") ;;
    *)
        SHARED_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -fPIC "${INCLUDES[@]}") ;;
esac
exact_types_device_line || exit 1
LINEA_OBJECTS=("${EXACT_TYPES_DEVICE_LINE[@]}")
shared_objects_built SHARED_WORDS "${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_PLATFORM[@]}" \
    "$SHIFT/shift_agreement.c" || exit 1
OBJECTS=("${LINEA_OBJECTS[@]}" "${SHARED_OBJECTS[@]}")
# the test is a job on the device's tessera daemon, built beside it
tessera_build "${LINEA_OBJECTS[@]}" || exit 1

EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}")
exact_types_split_link "$BINARY" "$TEST/hessian_test.cu" "$ENGINE/../../sims/cu/sim_job.cu" "$PEAKS/hessian.cu" "$SCAN/drift.cu" "$SHIFT_CU/shift_agreement.cu" "$SHIFT_CU/shift_agreement_run.cu" "${OBJECTS[@]}" "${TESSERA_OBJECTS[@]}" "${TESSERA_SEAL[@]}" "${PLATFORM_LINUX_LINK[@]+"${PLATFORM_LINUX_LINK[@]}"}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build the test"; exit 1; }
# BUILD_ONLY=1, or the --build-only of the harness, builds and stops. The device run can be its own launch
if [ "${BUILD_ONLY:-}" = "1" ] || [ -n "${HARNESS_BUILD_ONLY:-}" ]; then
    echo "  built $BINARY"
    exit 0
fi

"$BINARY"
STATUS=$?
echo "  hessian test exit $STATUS"
exit "$STATUS"
