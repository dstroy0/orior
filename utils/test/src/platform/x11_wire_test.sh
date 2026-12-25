#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds x11_wire_test and the two references of Xlib. Then it holds the X11 client of
# includes/platform/posix/linux/x11_wire.c to a headless Xvfb of its own and to Xlib through x11_wire_test.py.
#
#     utils/test/src/platform/x11_wire_test.sh
#
# x11_wire_test links no C library, as every program of the tree. The references link Xlib, whose own runtime needs
# the C library. The check runs on Linux alone, as the client is Linux's.
#
# The script ucs_case_tables.py writes the case tables again from their two sources. It fetches each source once, by
# its SHA-256. The tables must equal the tree's x11_case_tables.h but for its layout. The case check reads the
# keysymdef.h of that fetch.
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../.." && pwd)"
OUT="$TOP/build/x11_wire_test"
LINUX="$TOP/includes/platform/posix/linux"
if [ "$(uname -s)" != "Linux" ]; then
    echo "x11_wire_test: the X11 client is Linux's, and this system is $(uname -s)"
    exit 1
fi
mkdir -p "$OUT"
python3 -I "$TOP/utils/maint/engine/ucs_case_tables.py" --out "$OUT/x11_case_tables.h" || exit 1
# clang-format lays the tree's copy out again, and so the two compare with no space, tab or line end
if ! cmp -s <(tr -d ' \t\n' < "$OUT/x11_case_tables.h") <(tr -d ' \t\n' < "$LINUX/x11_case_tables.h"); then
    echo "x11_wire_test: the case tables written from their sources differ from $LINUX/x11_case_tables.h"
    exit 1
fi
COMMIT="$(sed -n 's/^KEYSYMS_COMMIT = "\([0-9a-f]*\)"$/\1/p' "$TOP/utils/maint/engine/ucs_case_tables.py")"
KEYSYMS="$TOP/build/xorgproto/$COMMIT/keysymdef.h"

source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/file_defs/file_defs.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${FILE_DEFS_MMGR_FLAGS[@]}" -o "$OUT/x11_wire_test" "$HERE/x11_wire_test.c" "$LINUX/x11_wire.c" \
    "$LINUX/x11_wire_requests.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
for reference in x11_xlib_keys x11_xlib_case; do
    cc -std=c11 -O2 -Wall -Wextra -o "$OUT/$reference" "$HERE/$reference.c" -lX11 || exit 1
done
python3 -I "$HERE/x11_wire_test.py" "$OUT/x11_wire_test" "$OUT/x11_xlib_keys" "$OUT/x11_xlib_case" "$KEYSYMS"
