#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Writes monolith_scheduler.md: the scheduler's bits NVIDIA's compiler writes over every CUDA source of the tree,
# gathered by operation (monolith_scheduler.c). NVIDIA's compiler builds each source to a cubin for one part. The
# script counts a source that does not build, and goes on. Nothing runs on the part.
#
#     src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/monolith_scheduler.sh [arch]
set -u

TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
HERE="$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding"
CUBIN_EXPORT="$TOP/deps/export/includes/text/parsers"
CUBIN="$TOP/deps/base/includes/text/parsers"
KRS_C_EXPORT="$TOP/deps/export/includes/text/parsers"
KRS_C="$TOP/deps/base/includes/text/parsers"
INT="$TOP/src/cu/transpiler/lstar/interface"
OUT="$TOP/build/monolith/scheduler"
mkdir -p "$OUT/cubins"

ARCH="${1:-}"
if [ -z "$ARCH" ]; then
    CAP="$(nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2>/dev/null | head -1 | tr -d ' .')"
    ARCH="sm_${CAP:-86}"
fi
MACHINE="$TOP/src/cu/transpiler/lstar/protocol/table/$ARCH.khw"
[ -f "$MACHINE" ] || { echo "  no machine file for $ARCH"; exit 1; }

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *) ;;
esac

# every source built to a cubin, each named for its path. A cubin already newer than its source stays
built=0
passed=0
CUBINS=()
while IFS= read -r source; do
    name="$(printf '%s' "${source#"$TOP"/}" | tr '/' '_')"
    cubin="$OUT/cubins/${name%.cu}.cubin"
    if [ ! -f "$cubin" ] || [ "$source" -nt "$cubin" ]; then
        if ! nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" -cubin -arch="$ARCH" -O3 -I "$TOP/src/cu/engine" -I "$TOP/src/cu/engine" \
            -I "$(dirname "$source")" -o "$cubin" "$source" > /dev/null 2>&1; then
            rm -f "$cubin"
            passed=$(( passed + 1 ))
            continue
        fi
    fi
    built=$(( built + 1 ))
    CUBINS+=("$cubin")
done < <(find "$TOP/src/cu" -name '*.cu' | sort)

cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O1 -Wall -I "$TOP/src/cu/engine" -I "$TOP/src/cu/engine" -I "$CUBIN_EXPORT" -I "$CUBIN" -I "$KRS_C_EXPORT" -I "$KRS_C" -I "$INT" \
    -o "$OUT/monolith_scheduler" "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/monolith_scheduler.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c "${FILE_DEFS_FORMATS[@]}" \
    "$INT/lstar_interface.c" "${PLATFORM_PROBE[@]}" "$INT/interface_names.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1

echo "  sources built $built, passed over $passed"
"$OUT/monolith_scheduler" "$MACHINE" "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/monolith_scheduler.md" "${CUBINS[@]}"
