#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Compile every vectorized arm for its target and read the instructions the assembler emitted.
#
#   bash utils/maint/engine/verify_arm_asm.sh
#
# WHAT THIS GRADE IS AND WHAT IT IS NOT
#
# Two of these arms have hardware here and are run against the portable arm on real data. AVX-512
# and SVE have no hardware here. The strongest available check: build for the
# target, disassemble, and confirm the instructions the arm was written to use are the instructions
# that came out.
#
# That is a real result and not a guess. It rules out a header that silently fell back to scalar
# code, an intrinsic the compiler emulated instead of issuing, and a flag that was accepted and
# ignored. What it does not touch is behavior: no value is computed, nothing is compared against the
# portable arm, and a logic error inside the vector loop would pass this check untouched.
#
# A row here reads "emits" and never "agrees". Only a run against portable earns "agrees", and
# the two words are retained apart.

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
WORK="$ROOT/build/arm_asm"
mkdir -p "$WORK"
# the include folders and the settings that every source of the tree compiles with
source "$ROOT/utils/tools/toolchain_where.sh"
source "$ROOT/includes/build_sources.sh"
TREE_FLAGS="${EXACT_TYPES_FLAGS[*]}"

PASS=0
FAIL=0

# One row: compile a source for a target and require every named instruction in the output.
#
#   check <label> <compiler> <flags> <source> <objdump> <instruction>...
check() {
    local label="$1"; shift
    local compiler="$1"; shift
    local flags="$1"; shift
    local source="$1"; shift
    local dumper="$1"; shift

    printf "  %-22s " "$label"

    if ! command -v "$compiler" >/dev/null 2>&1; then
        echo "SKIPPED, no $compiler"
        return
    fi

    local object="$WORK/${label//[^A-Za-z0-9_]/_}.o"
    if ! $compiler $flags -c "$source" -o "$object" 2>"$WORK/${label//[^A-Za-z0-9_]/_}.log"; then
        echo "FAILED to compile"
        sed 's/^/      /' "$WORK/${label//[^A-Za-z0-9_]/_}.log" | head -6
        FAIL=$((FAIL + 1))
        return
    fi

    local text
    text="$($dumper -d "$object" 2>/dev/null)"
    local missing=""
    for want in "$@"; do
        if ! printf '%s' "$text" | grep -qi -- "$want"; then
            missing="$missing $want"
        fi
    done

    if [ -n "$missing" ]; then
        echo "COMPILED but did not emit:$missing"
        FAIL=$((FAIL + 1))
    else
        echo "emits $*"
        PASS=$((PASS + 1))
    fi
}

echo
echo "  Instruction selection, read off the object file. This grades emission, never behavior."
echo



echo
echo "  The steering scan arms, includes/compute/instrument/orior/. Same grade and the same two words: emits, never agrees."
echo

ENGINE="$ROOT/includes/compute/instrument/orior"

SCAN_INC="-I$ENGINE $TREE_FLAGS"

# AVX2 and NEON have hardware here and are run against portable by bench_steer_arms. Graded for
# emission too. The row is comparable with the arms that have no hardware.
check "scan avx2 x86-64" gcc \
    "-O2 -mavx2 $SCAN_INC -DORIOR_STEER_HAVE_AVX2=1" \
    "$ENGINE/scan_avx2.c" objdump \
    vpcmpeqb ymm

# AVX-512: emission is the grade. The byte compare writes a mask register. The
# instruction is vpcmpeqb against a zmm operand and not the vpcmpeqd the exact arm emits.
check "scan avx512 xeon" gcc \
    "-O2 -mavx512f -mavx512bw $SCAN_INC -DORIOR_STEER_HAVE_AVX512=1" \
    "$ENGINE/scan_avx512.c" objdump \
    vpcmpeqb zmm

check "scan neon aarch64" aarch64-linux-gnu-gcc \
    "-O2 $SCAN_INC -DORIOR_STEER_HAVE_NEON=1" \
    "$ENGINE/scan_neon.c" aarch64-linux-gnu-objdump \
    cmeq addv

# SVE: emission is the grade. whilelo for the unsigned predicate, cmpeq for the byte
# compare, cntp for the population count that replaces a movemask, ld1b for the predicated load.
check "scan sve neoverse" aarch64-linux-gnu-gcc \
    "-O2 -march=armv8.2-a+sve $SCAN_INC -DORIOR_STEER_HAVE_SVE=1" \
    "$ENGINE/scan_sve.c" aarch64-linux-gnu-objdump \
    whilelo cmpeq cntp ld1b

echo
echo "  $PASS emitted as written, $FAIL did not"
echo
[ "$FAIL" -eq 0 ]
