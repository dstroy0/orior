#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Searches the part for a writing of each ladder relation and each precept in one instruction
# (interface_sass_writings.c).
#
# The search takes each form of the machine file that writes a register from registers, predicates and numbers
# alone. It writes each into cubins of its own, and checks each cubin with cubin_safe. It runs each on the part
# through interface_sass_run over every case at once. It then reads the answers back against each relation into
# interface_sass_writings.md.
#
# The search then writes each arrangement of the .kdm of the part node by node from the writings that it found. It
# runs each, and reads it back into interface_sass_chains.md.
#
# Last, the descent (gate_descent) places cases for each relation. The search puts them to the part over every
# arrangement that the descent ran over. It compares the verdicts of the part with those of the descent in
# interface_sass_descent.md. It compares the forms of sass.krs for the words of the word web with the writings that
# it found, in interface_sass_krs.md.
#
#     src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_writings.sh [<earlier run folder>]
#
# The earlier run, for its pattern cubin and kernel, defaults to the newest under build/ and the harness's build. With
# WRITINGS_SEARCHED set, the script keeps the search and the chains already in build/writings, and puts only the
# descent's cases.
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/includes/file_defs/file_defs.sh"
source "$TOP/includes/exact_types/exact_types.sh"
CUB="$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding"
INT="$TOP/src/cu/transpiler/lstar/interface"
KRS="$TOP/includes/parsers"
BOOT="$TOP/src/cu/transpiler/lstar/protocol"
SIFT="$TOP/src/cu/engine/nbody/orior"
EXACT="$TOP/includes/exact_types/integers"
OUT="$TOP/build/writings"
# the CUDA toolkit's disassembler, as this tree's imp finds it
NVDISASM="$(toolchain_where cuda nvdisasm)" || exit 1
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) PYTHON=python ;;
    *) PYTHON=python3 ;;
esac
# The cubins that a runner pass runs at max, and the seconds that a pass has before the cap ends it. The pass is short
# enough that only a cubin that never ends reaches the cap
MAX=100
CAP=60
mkdir -p "$OUT"

RUN="${1:-}"
if [ -z "$RUN" ]; then
    RUN="$(ls -d "$TOP"/build/*/sass/form_0.text "$TOP"/build/harness/*/sass/form_0.text 2>/dev/null | sort | tail -1)"
    RUN="${RUN%/sass/form_0.text}"
fi
[ -f "$RUN/sass/form_0.cubin" ] && [ -f "$RUN/sass/form_0.text" ] || { echo "  no earlier run with sass/form_0"; exit 1; }

INCLUDES=(-I "$TOP/src/cu/engine" -I "$CUB" -I "$INT" -I "$KRS" -I "$BOOT")
"${CC:-cc}" -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O1 -Wall "${INCLUDES[@]}" -o "$OUT/interface_sass_writings" "$HERE/interface_sass_writings.c" "$HERE"/interface_sass_writings/*.c \
    "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_write.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_pattern.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_layout.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/*.c "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/tables/read.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c "${FILE_DEFS_FORMATS[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
# the runner checks every cubin with cubin_safe on the host first. Only then does it pass the cubin to the part,
# through the platform of the device (platform_device.h)
EXACT_TYPES_PROGRAM_FLAGS=("${FILE_DEFS_MMGR_FLAGS[@]}" -I "$PLATFORM_TOP")
exact_types_device_program "$OUT/interface_sass_run" "$HERE/interface_sass_run.c" \
    "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/*.c "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/tables/read.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_write.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_pattern.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_layout.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c "${FILE_DEFS_FORMATS[@]}" \
    || { echo "  the runner did not link against the platform of the device"; exit 1; }
# the descent is orior's own, and orior reads exact integers
"${CC:-cc}" -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -I "$SIFT" "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/gate_descent" \
    "$TOP/utils/test/src/cu/transpiler/lstar/protocol/gate_descent.c" "$BOOT/gate/chain_build.c" \
    "$SIFT/orior_core.c" "$SIFT/orior_field.c" "$SIFT/orior_steer.c" "$SIFT/orior_steer_count.c" \
    "$SIFT/orior_steer_plan.c" "$SIFT/scan.c" "${FILE_DEFS_FORMATS[@]}" "${EXACT_TYPES_ARITHMETIC[@]}" \
    "${EXACT_TYPES_LIBRARIES[@]}" || exit 1

MACHINE="$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.khw"
WIN_OUT="$(cygpath -m "$OUT")"
PATTERN="$(cygpath -m "$RUN")/sass/form_0.cubin"
KERNEL_TEXT="$(cygpath -m "$RUN")/sass/form_0.text"

# Every cubin of the list in `$1` run over the cases in `$3`, or over the search's cases where `$3` names none. Its
# answers go into `$2`, and the runner starts again past each refusal
run_list() {
    local list="$1" answers="$2" cases="${3:-$WIN_OUT/cases.txt}"
    local held="${answers%.txt}.gated.txt" first=0 guard=0 status last hung crossed
    # The airlock: the vendor reads every cubin of the list before any reaches the part. The runner always gets that
    # verdict. Without it, the runner holds every cubin off the part
    "$PYTHON" "$HERE/interface_sass_withheld.py" "$list" "$NVDISASM" SM86 "$WIN_OUT/cross" "$held"
    crossed=$?
    [ "$crossed" = 2 ] && { echo "  cross: the vendor's reader was not reached; nothing goes to the part"; return 1; }
    while :; do
        timeout "$CAP" "$OUT/interface_sass_run" --gated "$held" "$(cygpath -m "$MACHINE")" "$list" "$first" "$answers" \
            "$cases" "$MAX"
        status=$?
        last="$(tail -1 "$answers" 2>/dev/null | cut -d' ' -f1)"
        case "$status" in
            0) return 0 ;;
            3 | 4) first=$(( last + 1 )) ;;
            124) hung=$(( ${last:--1} + 1 )); echo "$hung hung timeout" >> "$answers"; first=$(( hung + 1 )) ;;
            *) echo "  the runner exited $status"; return 1 ;;
        esac
        guard=$(( guard + 1 ))
        [ "$guard" -gt 2000 ] && { echo "  the runner was started 2000 times"; return 1; }
    done
}

if [ -z "${WRITINGS_SEARCHED:-}" ]; then
    rm -f "$OUT"/form_*.cubin "$OUT/answers.txt"
    "$OUT/interface_sass_writings" "$PATTERN" "$KERNEL_TEXT" "$(cygpath -m "$MACHINE")" "$WIN_OUT" || exit 1
    run_list "$WIN_OUT/list.txt" "$WIN_OUT/answers.txt" || exit 1
    "$OUT/interface_sass_writings" read "$WIN_OUT" "$(cygpath -m "$HERE")/interface_sass_writings.md" || exit 1

    # every arrangement of the .kdm written from the writings found, run and read back
    mkdir -p "$OUT/chains"
    rm -f "$OUT"/chains/chain_*.cubin "$OUT/chains/answers.txt"
    "$OUT/interface_sass_writings" chains "$PATTERN" "$KERNEL_TEXT" "$(cygpath -m "$MACHINE")" "$WIN_OUT" \
        "$(cygpath -m "$MACHINE").kdm" || exit 1
    run_list "$WIN_OUT/chains/list.txt" "$WIN_OUT/chains/answers.txt" || exit 1
    "$OUT/interface_sass_writings" chains-read "$WIN_OUT" "$(cygpath -m "$HERE")/interface_sass_chains.md" || exit 1
fi

# The descent's cases for each relation, put to every arrangement it ran over. The writer of the run that this script
# joins or starts in <out>/qry (qry_run.sh) writes its .kdm and its cases
DESCENT="$OUT/descent"
rm -rf "$DESCENT"
mkdir -p "$DESCENT"
source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
qry_writer_built "$OUT"
run_started "$OUT/qry"
"$OUT/gate_descent" "$(cygpath -m "$DESCENT")" > "$DESCENT/gate_descent.out" || exit 1
PAIRS=()
# each relation whose half the descent wrote, as it says: the run holds the halves, and the disk only once it ends
for name in $(sed -n "s/^  \([a-z]*\) *the target's half written to .*/\1/p" "$DESCENT/gate_descent.out"); do
    rows="$DESCENT/$name.kdm"
    into="$DESCENT/$name"
    mkdir -p "$into"
    "$OUT/interface_sass_writings" chains "$PATTERN" "$KERNEL_TEXT" "$(cygpath -m "$MACHINE")" "$WIN_OUT" \
        "$(cygpath -m "$rows")" "$(cygpath -m "$into")" || exit 1
    run_list "$(cygpath -m "$into")/list.txt" "$(cygpath -m "$into")/answers.txt" \
        "$(cygpath -m "$DESCENT")/${name}_cases.txt" || exit 1
    PAIRS+=("$(cygpath -m "$into")" "$(cygpath -m "$DESCENT")/${name}_cases.txt")
done
"$OUT/interface_sass_writings" descent-read "$(cygpath -m "$HERE")/interface_sass_descent.md" "${PAIRS[@]}" || exit 1

# The ruleset's forms for the word web's words, checked against the writings found. The check reports a form that does
# not hold, and the form ends nothing
"$OUT/interface_sass_writings" krs-read "$WIN_OUT" "$(cygpath -m "$TOP")/src/cu/transpiler/lstar/protocol/table/sass.krs" \
    "$(cygpath -m "$HERE")/interface_sass_krs.md"
exit 0
