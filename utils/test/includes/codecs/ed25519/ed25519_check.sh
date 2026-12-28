#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds ed25519_check. It holds the tree's SHA-512 (deps/base/includes/codecs/sha512) to FIPS 180-4's examples. It holds
# the tree's Ed25519 (deps/base/includes/codecs/ed25519) to RFC 8032's test vectors. The compiler is CC where it is set, else cc.
#
#     utils/test/includes/codecs/ed25519/ed25519_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/ed25519"
mkdir -p "$OUT"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# the script would otherwise run a program that an earlier build made under the other name, with or without .exe
rm -f "$OUT/ed25519_check" "$OUT/ed25519_check.exe"

"${CC:-cc}" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra -o "$OUT/ed25519_check" "$HERE/ed25519_check.c" \
    "$TOP/deps/base/includes/codecs/ed25519/ed25519.c" "$TOP/deps/base/includes/codecs/sha512/sha512.c" \
    "${FILE_DEFS_MMGR_FLAGS[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/ed25519_check"
