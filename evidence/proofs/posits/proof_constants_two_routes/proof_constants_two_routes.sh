#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds proof_constants_two_routes on the exact integers, into build/proof_constants_two_routes, then runs it. The
# compiler is CC where CC has a value, else cc.
#
# Run evidence/proofs/posits/proof_constants_two_routes/proof_constants_two_routes.sh with no arguments.
#
# The integers are 16384 bits wide, 512 limbs. The square of 10 to the 2020 fits that width, and no larger number is in
# the proof.
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# One folder for each platform. A Linux shell and a Windows shell can share this tree, and neither runs the binary of
# the other
OUT="$TOP/build/proof_constants_two_routes/$(uname -s | tr "[:upper:]" "[:lower:]")"
mkdir -p "$OUT"

"${CC:-cc}" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall \
    -Wextra -DORIOR_EXACT_LIMBS=512u "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/proof_constants_two_routes" \
    "$HERE/proof_constants_two_routes.c" "${EXACT_TYPES_ARITHMETIC[@]}" "${EXACT_TYPES_LIBRARIES[@]}" || exit 1
"$OUT/proof_constants_two_routes"
STATUS=$?
echo "  proof_constants_two_routes test exit $STATUS"
exit "$STATUS"
