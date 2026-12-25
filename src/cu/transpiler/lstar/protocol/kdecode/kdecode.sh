#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# kdecode.sh: orior_kdecode (kdecode.c), which this script builds into build/engine where its sources are newer. It then
# runs over the files of the command line. It writes each k-file of records for a person to read, and names each who
# through the who table. With --table, it writes the rows of a table of each run, raw or through the oracle of the table.
#
#     `src/cu/transpiler/lstar/protocol/kdecode/kdecode.sh [--raw] [--from <record>] [--count <records>] <file>...`
#     `src/cu/transpiler/lstar/protocol/kdecode/kdecode.sh [--raw] [--from <key>] [--to <key>] [--count <rows>] --table <table> <run.qry>...`
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/file_defs/file_defs.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
OUT="$TOP/build/engine"
mkdir -p "$OUT"
BINARY="$OUT/orior_kdecode"
SOURCES=("$HERE/kdecode.c" "${FILE_DEFS_FORMATS[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}")
built="$BINARY"
[ -f "$built.exe" ] && built="$built.exe"
stale=0
[ -f "$built" ] || stale=1
for source in "${SOURCES[@]}" "$TOP/includes/file_defs/kqr/kqr.h" \
    "$TOP/includes/file_defs/krep/krep_records.h" "$TOP/includes/file_defs/qry/qry.h" \
    "$TOP/includes/file_defs/qry/qry_read.h" "$HERE/../writer/qry_member.h"; do
    [ "$source" -nt "$built" ] && stale=1
done
if [ "$stale" -eq 1 ]; then
    cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra -o "$BINARY" "${SOURCES[@]}" || { echo "  build failed: orior_kdecode did not compile"; exit 2; }
fi
"$BINARY" "$@"
