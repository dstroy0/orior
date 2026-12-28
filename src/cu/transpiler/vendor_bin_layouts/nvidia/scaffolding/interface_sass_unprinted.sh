#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Asks the part what the bits the disassembler does not print do (interface_sass_probe_unprinted.c), and writes
# interface_sass_unprinted.md beside this script whole.
#
# The runner, the pattern cubin and the kernel's text are an earlier SASS probe run's. That run is the newest folder
# under build/ whose sass/ holds form_0.cubin and form_0.text, and the PTX probe that run built beside it. The script
# compiles nothing for the device and runs no disassembler.
#
#     src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_unprinted.sh [--forms] [<earlier run folder>]
#
# With --forms, the script asks every form that holds an operand it does not print instead. It then writes
# interface_sass_unprinted_forms.md.
set -u

# The probe turns bits that no vendor text names, and it starts its runner with no verdict of the vendor and no bound.
# The run channel carries two answer words of a case, and a question of this probe reads four. Nothing goes to the part
# until the probe puts its questions through the run channel (run_channel.h)
echo "  not run: the questions of this probe do not go through the run channel"
exit 1

FORMS=""
RECORD="src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_unprinted.md"
if [ "${1:-}" = "--forms" ]; then
    FORMS="forms"
    RECORD="src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_unprinted_forms.md"
    shift
fi

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# the program is a program of the platform: it links the process stage, the pool, the system calls and the carcer
source "$TOP/includes/build_sources.sh"
CUBIN="$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding"
INTERFACE="$TOP/src/cu/transpiler/lstar/interface"
KRS_C_EXPORT="$TOP/deps/export/includes/text/parsers"
KRS_C="$TOP/deps/base/includes/text/parsers"
OUT="$TOP/build/unprinted"
mkdir -p "$OUT"

RUN="${1:-}"
if [ -z "$RUN" ]; then
    RUN="$(ls -d "$TOP"/build/*/sass/form_0.text 2>/dev/null | sort | tail -1)"
    RUN="${RUN%/sass/form_0.text}"
fi
[ -f "$RUN/sass/form_0.cubin" ] && [ -f "$RUN/sass/form_0.text" ] || { echo "  no earlier run with sass/form_0.cubin and sass/form_0.text"; exit 1; }
RUNNER="$(ls "$RUN"/*_ptx_probe.exe "$RUN"/*_ptx_probe 2>/dev/null | head -1)"
[ -n "$RUNNER" ] || { echo "  no PTX probe in $RUN"; exit 1; }

OBJECTS=()
for source in "$INTERFACE/lstar_interface.c" "${PLATFORM_PROBE[@]}" "$INTERFACE/interface_names.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c "${FILE_DEFS_FORMATS[@]}" "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c \
              "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/*.c "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_write.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_pattern.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_layout.c" "$HERE/interface_sass_probe_unprinted.c"; do
    object="$OUT/$(printf '%s' "${source#"$TOP"/}" | tr '/' '_')"
    object="${object%.c}.o"
    cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O1 -Wall -I "$TOP/src/cu/engine" -I "$TOP/src/cu/engine" -I "$CUBIN" -I "$INTERFACE" -I "$KRS_C_EXPORT" -I "$KRS_C" \
        "${FILE_DEFS_MMGR_FLAGS[@]}" -c "$source" -o "$object" || exit 1
    OBJECTS+=("$object")
done
cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -o "$OUT/interface_sass_probe_unprinted" "${OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}" || exit 1

cd "$TOP" || exit 1
"$OUT/interface_sass_probe_unprinted" "$RUNNER" "$RUN/sass/form_0.cubin" "$RUN/sass/form_0.text" \
    "$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.khw" "$OUT" "$RECORD" $FORMS
