#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds one zeta example of this directory on deps/base/includes/base/exact_types into build/exact_zeta. Then it runs
# the example with the arguments that follow its name. The compiler is CC where the environment names one, else cc.
#
# Run examples/0_experimental/exact_zeta/build_exact_zeta.sh zeros [height] [bits] for the zeros.
#
# Each program has its own width. The tail of Euler-Maclaurin carries rationals near 9700 bits, and a product of two
# of them before its reduction near twice that. Thus a program that sums zeta by Euler-Maclaurin uses 32768 bits,
# 1024 limbs. A value that does not fit stops the program with a message, and the program prints no wrong value.
#
# Riemann-Siegel reads theta at small t, where the series of Stirling needs N = 64 at 64 places. Its terms carry
# |w|^(2j-1) for j up to 2N, near 180000 bits. That program uses 262144 bits, 8192 limbs. Each value then holds
# 32 KiB, and the program asks for a stack of 512 MiB.
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# One folder per platform. A Linux shell and a Windows shell can share this tree, and neither runs the
# binary of the other.
OUT="$TOP/build/exact_zeta/$(uname -s | tr "[:upper:]" "[:lower:]")"
mkdir -p "$OUT"

USAGE="usage: build_exact_zeta.sh zeros|gram|phase|certificate|arrival|spherical|riemann_siegel|turing|lobes|carrier|tension|form_factor|demon|miss_map [arguments]"
if [ $# -lt 1 ]; then
    echo "$USAGE"
    exit 2
fi
NAME="$1"
shift
STACK=0
# the files of a program past its first, each named for the program and its part
PARTS=()
case "$NAME" in
    zeros) PROGRAM=exact_zeta_zeros LIMBS=1024u ;;
    gram) PROGRAM=exact_zeta_gram LIMBS=1024u ;;
    phase) PROGRAM=exact_zeta_phase LIMBS=1024u ;;
    certificate) PROGRAM=zeta_zero_certificate LIMBS=1024u ;;
    arrival) PROGRAM=exact_zeta_arrival LIMBS=32u ;;
    spherical) PROGRAM=exact_zeta_spherical LIMBS=256u ;;
    riemann_siegel) PROGRAM=exact_zeta_riemann_siegel LIMBS=8192u STACK=536870912 PARTS=(modes) ;;
    turing) PROGRAM=exact_zeta_turing LIMBS=16384u STACK=1073741824 ;;
    lobes) PROGRAM=exact_zeta_lobes LIMBS=1024u ;;
    carrier) PROGRAM=exact_zeta_carrier LIMBS=1024u STACK=268435456 ;;
    tension) PROGRAM=exact_zeta_tension LIMBS=1024u STACK=268435456 ;;
    form_factor) PROGRAM=exact_zeta_form_factor LIMBS=1024u STACK=268435456 ;;
    demon) PROGRAM=exact_zeta_demon LIMBS=1024u STACK=268435456 ;;
    miss_map) PROGRAM=exact_zeta_miss_map LIMBS=2048u STACK=536870912 PARTS=(modes) ;;
    *) echo "$USAGE"; exit 2 ;;
esac

SOURCES=("$HERE/zeta_exact.c" "$HERE/zeta_gram_walk.c" "$HERE/zeta_riemann_siegel.c" "$HERE/zeta_search.c"
    "$HERE/zeta_shuffle.c" "$HERE/zeta_tension.c" "$HERE/zeta_theta.c" "$HERE/zeta_machine.c"
    "$TOP/deps/base/includes/base/arith/arith.c" "${EXACT_TYPES_ARITHMETIC[@]}" "${PLATFORM_PROGRAMS[@]}")
for part in ${PARTS[@]+"${PARTS[@]}"}; do
    SOURCES=("$HERE/${PROGRAM}_$part.c" "${SOURCES[@]}")
done
# A width below 4096 bits declares its own floor of decimal digits, as exact_integer_widths.h asks.
DIGITS=()
if [ "${LIMBS%u}" -lt 128 ]; then
    DIGITS=(-DORIOR_EXACT_DIGITS=$(( ${LIMBS%u} * 8 ))u)
fi
# A Windows linker sets the stack of the program. Elsewhere the shell sets it, up to its hard limit.
LINK=()
if [ "$STACK" -gt 0 ]; then
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*) LINK=(-Wl,--stack,"$STACK") ;;
        *) ulimit -s unlimited 2>/dev/null || ulimit -s "$(ulimit -H -s)" ;;
    esac
fi
"${CC:-cc}" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra -DORIOR_EXACT_LIMBS="$LIMBS" "${DIGITS[@]}" "${EXACT_TYPES_FLAGS[@]}" \
    -o "$OUT/$PROGRAM" "$HERE/$PROGRAM.c" "${SOURCES[@]}" "${LINK[@]}" "${EXACT_TYPES_LIBRARIES[@]}" -lm || exit 1
if [ "${BUILD_ONLY:-0}" = "1" ]; then
    echo "  built $OUT/$PROGRAM"
    exit 0
fi
# The programs read and write paths from the top of the tree.
cd "$TOP" || exit 1
"$OUT/$PROGRAM" "$@"
