#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds bench_kcr against the tree's lossless coder (includes/codecs/kcr) into build/bench/kcr, and runs it with the
# words given. With no words it builds the program and prints its use.
#
#     utils/bench/bench_kcr.sh enc <in.pgm> <out.kcr> <coders>
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
OUT="$TOP/build/bench"
mkdir -p "$OUT"

cc -std=c11 -O2 -Wall -Wextra -Wconversion -I "$TOP" -o "$OUT/kcr" "$HERE/bench_kcr.c" "$TOP/includes/codecs/kcr"/*.c ||
    exit 1
"$OUT/kcr" "$@"
