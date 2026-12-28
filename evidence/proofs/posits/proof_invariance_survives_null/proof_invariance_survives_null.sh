#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds proof_invariance_survives_null on the shuffle of examples/0_experimental/exact_zeta, into
# build/proof_invariance_survives_null, then runs it. The compiler is CC where CC has a value, else cc.
#
# Run evidence/proofs/posits/proof_invariance_survives_null/proof_invariance_survives_null.sh with no arguments.
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# One folder for each platform. A Linux shell and a Windows shell can share this tree, and neither runs the binary of
# the other
OUT="$TOP/build/proof_invariance_survives_null/$(uname -s | tr "[:upper:]" "[:lower:]")"
mkdir -p "$OUT"

"${CC:-cc}" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall \
    -Wextra "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/proof_invariance_survives_null" \
    "$HERE/proof_invariance_survives_null.c" "$TOP/examples/0_experimental/exact_zeta/zeta_shuffle.c" \
    "${EXACT_TYPES_ARITHMETIC[@]}" "${EXACT_TYPES_LIBRARIES[@]}" || exit 1
"$OUT/proof_invariance_survives_null"
STATUS=$?
echo "  proof_invariance_survives_null test exit $STATUS"
exit "$STATUS"
