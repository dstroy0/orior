#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds the cubin of the monolith with the compiler of NVIDIA and runs it on the part (monolith_run.c).
#
# The cubin is the own cubin of the vendor, the reference side of the cross-check. The transpiler emits the same
# precepts in its own relational assembly. The sass writer turns that into sass, and the cubin writer packages it.
# A disassembler then reads both cubins, and the order of the query protocol comes again from the two.
#
# The first entry answers every precept for each case against the host. The second times every costed precept,
# alone and interleaved.
#
#     src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/monolith_run.sh [arch]
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
# the CUDA toolkit as this tree's imp finds it, which says how to give its folder where it finds none
source "$TOP/ui/cli/toolchain_where.sh"
toolchain_where cuda > /dev/null || exit 1
OUT="$TOP/build/monolith/run"
mkdir -p "$OUT"

ARCH="${1:-}"
if [ -z "$ARCH" ]; then
    CAP="$(nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2>/dev/null | head -1 | tr -d ' .')"
    ARCH="sm_${CAP:-86}"
fi

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        MSVC_BIN="$(ls -d "/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC"/*/bin/Hostx64/x64 2>/dev/null | tail -1)"
        [ -n "$MSVC_BIN" ] || MSVC_BIN="$(ls -d "/c/Program Files/Microsoft Visual Studio"/*/*/VC/Tools/MSVC/*/bin/Hostx64/x64 2>/dev/null | tail -1)"
        [ -n "$MSVC_BIN" ] || { echo "  no host compiler nvcc accepts on this platform was found."; exit 1; }
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
esac

# NVIDIA's compiler builds the monolith once. Its cubin is the answer key that the part reads back
nvcc "${HOST_FLAGS[@]}" -cubin -arch="$ARCH" -O3 -o "$OUT/monolith.cubin" \
    "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/monolith.cu" || { echo "  the monolith did not build"; exit 1; }

# the runner is host code that loads the cubin and takes its entries from the platform. It is a program of the
# platform, and reaches the part through platform_device.h
source "$TOP/includes/exact_types/exact_types.sh"
GENCODE=(-gencode "arch=compute_${ARCH#sm_},code=${ARCH}")
exact_types_device_program "$OUT/monolith_run" "$HERE/monolith_run.c" || {
    echo "  the runner did not link against the platform of the device"
    exit 1
}

"$OUT/monolith_run" "$(cygpath -m "$OUT/monolith.cubin")"
