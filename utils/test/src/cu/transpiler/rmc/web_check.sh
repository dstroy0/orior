#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# The alphabet web and the word web read once each and held to what a tree is (web_check.c). Both are headers of the
# compiler's own, so this needs no device, no CUDA toolchain and no ruleset
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../../../.." && pwd)"
CODEGEN="$TOP/src/cu/transpiler/rmc"
CODEGEN_CU="$TOP/src/cu/transpiler/rmc"
CODEGEN_CU_2_EXPORT="$TOP/deps/export/includes/text/parsers"
CODEGEN_CU_2="$TOP/deps/base/includes/text/parsers"
source "$TOP/utils/maint/engine/build_stamp.sh"
# the check is a program of the platform, which writes its lines through MMgr's line
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
build_stamp web_check

BINARY="$OUT/web_check"
rm -f "$BINARY"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra -I "$CODEGEN" -I "$CODEGEN_CU" -I "$CODEGEN_CU_2_EXPORT" -I "$CODEGEN_CU_2" -o "$BINARY" "$TEST/web_check.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}"
[ -f "$BINARY" ] || { echo "  build failed: web_check.c did not compile"; exit 1; }

"$BINARY"
STATUS=$?
echo "  web check exit $STATUS"
exit "$STATUS"
