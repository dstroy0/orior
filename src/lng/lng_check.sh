#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# lng_check.sh: builds lng_check (lng_check.c) into build/lng where its sources are newer, then runs it from the top of
# the tree. It checks the three language tables against the tree and against each other. Its exit is lng_check's.
#
#     src/lng/lng_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/file_defs/file_defs.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
OUT="$TOP/build/lng"
mkdir -p "$OUT"
BINARY="$OUT/lng_check"
SOURCES=("$HERE/lng_check.c" "$HERE/lng.c" "${FILE_DEFS_FORMATS[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}")
built="$BINARY"
[ -f "$built.exe" ] && built="$built.exe"
stale=0
[ -f "$built" ] || stale=1
for source in "${SOURCES[@]}" "$HERE/lng.h" "$HERE/lng_internal.h" "$TOP/includes/file_defs/klang/klang.h" \
    "$TOP/includes/file_defs/kfile_lines/kfile_lines.h" "$TOP/includes/file_defs/qry/writer/qry_member.h"; do
    [ "$source" -nt "$built" ] && stale=1
done
if [ "$stale" -eq 1 ]; then
    cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra -o "$BINARY" "${SOURCES[@]}" || { echo "  build failed: lng_check did not compile"; exit 2; }
fi
cd "$TOP" || exit 2
"$BINARY"
