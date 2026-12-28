#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Puts each form that a listing has and the machine file lacks into the machine file, with its fields
# (interface_sass_probe_take.c). The probe turns the bits of each form over, and nvdisasm reads them.
#
#     src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_take.sh <listing> [machine file] [architecture]
#     src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_take.sh --fields [machine file] [architecture]
#
# The second form gives every form the machine file holds its fields again and writes the file. It is one query run,
# query<n>-<datetime>.qry in build/interface_sass_take/qry (qry_run.sh). Its writer writes the machine file in its
# place, which is in the tree.
set -u

TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../../../.." && pwd)"
LISTING="${1:?a listing, as cuobjdump -sass or nvdisasm prints it, or --fields}"
MACHINE="${2:-$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.khw}"
ARCH="${3:-SM86}"
TEST="$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding"
INTERFACE="$TOP/src/cu/transpiler/lstar/interface"
OUT="$TOP/build/interface_sass_take"
mkdir -p "$OUT/decode"
source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
# the program is a program of the platform: it links the process stage, the pool, the system calls and the carcer
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
qry_writer_built "$OUT"
# the CUDA toolkit's disassembler names the fields, as this tree's imp finds it
toolchain_where cuda nvdisasm > /dev/null || exit 1

INCLUDES=(-I "$TOP/src/cu/engine" -I "$INTERFACE" -I "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding"
          -I "$TOP/deps/export/includes/text/parsers" -I "$TOP/deps/base/includes/text/parsers" -I "$TEST" "${FILE_DEFS_MMGR_FLAGS[@]}")
OBJECTS=()
for source in "$INTERFACE/lstar_interface.c" "${PLATFORM_PROBE[@]}" "$INTERFACE/interface_names.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c "${FILE_DEFS_FORMATS[@]}" "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}" \
              "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_probe_class.c" \
              "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_probe_machine.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_probe_read.c" \
              "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_probe_take.c"; do
    object="$OUT/$(printf '%s' "${source#"$TOP"/}" | tr '/' '_')"
    object="${object%.c}.o"
    cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -w "${INCLUDES[@]}" -c "$source" -o "$object" || exit 1
    OBJECTS+=("$object")
done
cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -o "$OUT/interface_sass_probe_take" "${OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}" || exit 1
run_started "$OUT/qry"
if [ "$LISTING" = "--fields" ]; then
    "$OUT/interface_sass_probe_take" --fields "$MACHINE" "$ARCH" "$OUT/decode"
else
    "$OUT/interface_sass_probe_take" "$LISTING" "$MACHINE" "$ARCH" "$OUT/decode"
fi
