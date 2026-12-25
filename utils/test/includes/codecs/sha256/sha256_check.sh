#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds sha256_check and holds the tree's SHA-256 (includes/codecs/sha256) to NIST's published vectors, the
# byte and bit message files and the Monte chain, vendored under utils/test/src/cu/transpiler/qasm/vectors.
#
#     utils/test/includes/codecs/sha256/sha256_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
VECTORS="$TOP/utils/test/src/cu/transpiler/qasm/vectors"
OUT="$TOP/build/sha256"
mkdir -p "$OUT"
# the codec copies and fills through MMgr, whose sources the check compiles beside it
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/file_defs/file_defs.sh"

source "$TOP/includes/base/exact_types/exact_types.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra "${FILE_DEFS_MMGR_FLAGS[@]}" -o "$OUT/sha256_check" "$HERE/sha256_check.c" \
    "$TOP/includes/codecs/sha256/sha256.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/sha256_check" "$VECTORS/nist_cavp_sha256shortmsg.rsp" "$VECTORS/nist_cavp_sha256longmsg.rsp" \
    "$VECTORS/nist_cavp_bit_sha256shortmsg.rsp" "$VECTORS/nist_cavp_bit_sha256longmsg.rsp" \
    --monte "$VECTORS/nist_cavp_sha256monte.rsp"
