#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# build.sh: the game compositor, `build.sh [target]`, into build/cli/<target>/ under its name in bin_names.tsv. It
# links its own sources with the system's body of the window, of the pads and of the sound, and with the library of
# ui/cli/build.sh. A system with no body of the sound links the defaults of includes/reddo/audio, which play nothing.
# The compiler is CC where the caller sets it, else clang.
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
CC="${CC:-clang}"

# the system's body for this machine, with the libraries it links
BODY_CLIENT=""
BODY_REQUESTS=""
BODY_AUDIO=""
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) HOST="x86_64-pc-windows-msvc"; SUFFIX=".exe"; BODY="$TOP/includes/platform/windows/windows_window.c"
                          BODY_PADS="$TOP/includes/platform/windows/windows_pad.c"
                          BODY_AUDIO="$TOP/includes/platform/windows/windows_audio.c"
                          LIBRARIES=(-lws2_32 -lsynchronization -lsecur32 -lcrypt32 -lshell32 -ladvapi32 -luser32 -lole32 -luuid -lgdi32 -ldwmapi -ld3d12 -ldxgi -ldxguid -lhid) ;;
    Darwin) HOST="$(uname -m)-apple-darwin"; SUFFIX=""; BODY="$TOP/includes/platform/posix/macos/macos_window.c"
            BODY_PADS="$TOP/includes/platform/posix/macos/macos_pad.c"
            BODY_AUDIO="$TOP/includes/platform/posix/macos/macos_audio.c"
            LIBRARIES=(-lpthread -lm -lobjc -framework AppKit -framework QuartzCore -framework CoreGraphics -framework CoreFoundation
                       -framework CoreServices -framework Security -framework IOKit -framework AudioToolbox -framework CoreAudio) ;;
    *) HOST="$(uname -m)-unknown-linux-gnu"; SUFFIX=""; BODY="$TOP/includes/platform/posix/linux/x11_window.c"
       BODY_CLIENT="$TOP/includes/platform/posix/linux/x11_wire.c"
       BODY_REQUESTS="$TOP/includes/platform/posix/linux/x11_wire_requests.c"
       BODY_PADS="$TOP/includes/platform/posix/linux/linux_pad.c"
       BODY_AUDIO="$TOP/includes/platform/posix/linux/linux_audio.c"; LIBRARIES=(-nostdlib -static) ;;
esac
if [ "$(uname -s)" = "Linux" ] && ldd --version 2>&1 | grep -qi musl; then
    HOST="$(uname -m)-alpine-linux-musl"
fi
TARGET="${1:-$HOST}"
LIBRARY_WORDS=()
case "$TARGET" in
    aarch64*linux*) LIBRARY_WORDS=(-fno-math-errno -mno-outline-atomics) ;;
    *linux*) LIBRARY_WORDS=(-fno-math-errno) ;;
    *) ;;
esac

# MMgr's include roots and capabilities, and the window block's own parts, as ui/cli/build.sh gives them. The regions
# of the pool are those of reddo
MMGR="$TOP/includes/mmgr"
source "$TOP/includes/reddo/reddo2d/pool_words.sh"
MMGR_WORDS=(-I "$MMGR/include" -I "$MMGR/src" -I "$TOP/includes/embedded_types/include" -DMMGR_ENABLE_DMA=0
    -DMMGR_ENABLE_EXTRAM=0 -DMMGR_ALIGN_BYTES=32 -DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1
    -DMMGR_CARCER_OWNERS=1024u -include "$TOP/ui/cli/src/cli_owners.h"
    "${REDDO_REGION_WORDS[@]}")
WINDOW_WORDS=('-DBLOCK_PARTS_OWN(part_)=part_(TAB_BEADS,2u)part_(THEME_IMAGE,1u)part_(PREFERENCES,1u)part_(PREFERENCES_GROUND,2u)part_(DIALOG,1u)part_(DIALOG_GROUND,2u)part_(FLOATED,1u)part_(WORDMARK_UNDER,1u)part_(WORDMARK_NAME,1u)part_(WORDMARK_FLIGHT,1u)part_(WORDMARK_WORK,1u)')
source "$TOP/includes/program/build_parts/lto_words.sh"

bash "$TOP/ui/cli/build.sh" library "$TARGET" || exit 1
LIBRARY_NAME="$(awk -F'\t' '$1 == "cli" { print $2 }' "$TOP/bin_names.tsv")"
NAME="$(awk -F'\t' '$1 == "game_compositor" { print $2 }' "$TOP/bin_names.tsv")"
OUT="$TOP/build/cli/$TARGET"
# on Windows the program holds the icon of reddo, which the shell shows for its file and in the taskbar
case "$TARGET" in
    *windows*)
        ( cd "$HERE" && llvm-rc -no-preprocess -fo "$OUT/$NAME.res" reddo.rc ) ||
            { echo "  build failed: the resources of $NAME did not compile"; exit 1; }
        LIBRARIES+=("$OUT/$NAME.res") ;;
    *) ;;
esac
SOURCES=("$HERE"/*.c "$BODY" "$BODY_PADS" "${REDDO_POOL_SOURCES[@]}")
[ -n "$BODY_CLIENT" ] && SOURCES+=("$BODY_CLIENT" "$BODY_REQUESTS")
[ -n "$BODY_AUDIO" ] && SOURCES+=("$BODY_AUDIO")
"$CC" "--target=$TARGET" -std=c11 -O2 -g "${LTO_WORDS[@]}" "${MMGR_WORDS[@]}" "${WINDOW_WORDS[@]}" \
    ${LIBRARY_WORDS[@]+"${LIBRARY_WORDS[@]}"} ${LINK_WORDS[@]+"${LINK_WORDS[@]}"} -o "$OUT/$NAME$SUFFIX" \
    "${SOURCES[@]}" "$OUT/lib$LIBRARY_NAME.a" "${LIBRARIES[@]}" || exit 1
echo "$OUT/$NAME$SUFFIX"
