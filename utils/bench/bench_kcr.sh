#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds bench_kcr against the engine's context coder and tower into build/bench/kcr, and runs it with the
# words given. With no words it builds the program and prints its use. The program is one of the platform: it links no
# C library, and its files, cells and copies are the platform's and MMgr's.
#
#     utils/bench/bench_kcr.sh enc <in.pgm> <out.kcr> <coders>
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/bench"
mkdir -p "$OUT"

cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -I "$TOP" -o "$OUT/kcr" "$HERE/bench_kcr.c" "$TOP/deps/base/includes/codecs/kcr"/kcr_*.c \
    "$TOP/deps/base/includes/codecs/tower/tower_host.c" "$TOP/deps/base/includes/codecs/deflate/deflate_tokens.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/kcr" "$@"
