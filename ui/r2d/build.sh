#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# build.sh: r2d, `build.sh [target]`, into build/cli/<target>/ under its name in bin_names.tsv. It links its own
# sources with the system's body of the window and with the archive of ui/cli/build.sh window-library. It links the
# library of ui/cli/build.sh library too. The shape copies the build of the game compositor
# (ui/reddo2d/build.sh). The compiler is CC where the caller sets it, else clang.
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
CC="${CC:-clang}"

# the system's body for this machine, with the libraries it links, as utils/test/src/ui/gui/gui_test.sh gives them
BODY_CLIENT=""
BODY_REQUESTS=""
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) HOST="x86_64-pc-windows-msvc"; SUFFIX=".exe"; BODY="$TOP/includes/platform/windows/windows_window.c"
                          LIBRARIES=(-lws2_32 -lsynchronization -lsecur32 -lcrypt32 -lshell32 -ladvapi32 -luser32 -lole32 -luuid -lgdi32 -ldwmapi -ld3d12 -ldxgi -ldxguid -lhid) ;;
    Darwin) HOST="$(uname -m)-apple-darwin"; SUFFIX=""; BODY="$TOP/includes/platform/posix/macos/macos_window.c"
            LIBRARIES=(-lpthread -lm -lobjc -framework AppKit -framework QuartzCore -framework CoreGraphics -framework CoreFoundation
                       -framework CoreServices -framework Security -framework IOKit -framework AudioToolbox -framework CoreAudio) ;;
    *) HOST="$(uname -m)-unknown-linux-gnu"; SUFFIX=""; BODY="$TOP/includes/platform/posix/linux/x11_window.c"
       BODY_CLIENT="$TOP/includes/platform/posix/linux/x11_wire.c"
       BODY_REQUESTS="$TOP/includes/platform/posix/linux/x11_wire_requests.c"; LIBRARIES=(-nostdlib -static) ;;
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
# r2d on Windows embeds its own manifest of long paths, as each program of ui/cli/build.sh embeds one. Without it,
# Windows refuses a path of more than MAX_PATH units, and the path of the file can be PATH_MAX_LEN bytes
case "$TARGET" in
    *windows*) LIBRARIES+=(-Xlinker /MANIFEST:EMBED -Xlinker "/MANIFESTINPUT:$(cygpath -m "$HERE/long_paths.manifest")") ;;
    *) ;;
esac

# MMgr's include roots and capabilities, and the window block's own parts, as ui/cli/build.sh gives them. The regions
# of the pool are those of reddo
MMGR="$TOP/includes/mmgr"
source "$TOP/includes/reddo/reddo2d/pool_words.sh"
MMGR_WORDS=(-I "$MMGR/include" -I "$MMGR/src" -I "$TOP/includes/embedded_types/include" -DMMGR_ENABLE_DMA=0
    -DMMGR_ENABLE_EXTRAM=0 -DMMGR_ALIGN_BYTES=32 -DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1
    -DMMGR_CARCER_OWNERS=1024u -include "$TOP/ui/cli/src/cli_owners.h" -include "$TOP/ui/r2d/r2d_owners.h"
    "${REDDO_REGION_WORDS[@]}")
WINDOW_WORDS=('-DBLOCK_PARTS_OWN(part_)=part_(TAB_BEADS,2u)part_(THEME_IMAGE,1u)part_(PREFERENCES,1u)part_(PREFERENCES_GROUND,2u)part_(DIALOG,1u)part_(DIALOG_GROUND,2u)part_(FLOATED,1u)part_(WORDMARK_UNDER,1u)part_(WORDMARK_NAME,1u)part_(WORDMARK_FLIGHT,1u)part_(WORDMARK_WORK,1u)')
source "$TOP/includes/program/build_parts/lto_words.sh"
source "$TOP/includes/program/build_parts/compile_objects.sh"

bash "$TOP/ui/cli/build.sh" library "$TARGET" || exit 1
bash "$TOP/ui/cli/build.sh" window-library "$TARGET" || exit 1
CLI_NAME="$(awk -F'\t' '$1 == "cli" { print $2 }' "$TOP/bin_names.tsv")"
GUI_NAME="$(awk -F'\t' '$1 == "gui" { print $2 }' "$TOP/bin_names.tsv")"
NAME="$(awk -F'\t' '$1 == "r2d" { print $2 }' "$TOP/bin_names.tsv")"
BUNDLE_NAME="$(awk -F'\t' '$1 == "plugins_bundle" { print $2 }' "$TOP/bin_names.tsv")"
OUT="$TOP/build/cli/$TARGET"
# What comes with r2d, which the bundler of ui/cli/build.sh for this machine writes. It holds the catalog of the
# commands of r2d, and the messages of the library joined with those of r2d. Its object links before the library, and
# thus the catalog of the library stays out of r2d
HOST_SUFFIX=""
case "$HOST" in *windows*) HOST_SUFFIX=".exe" ;; *) ;; esac
CLI="$TOP/ui/cli"
"$TOP/build/cli/$HOST/bundle/$BUNDLE_NAME$HOST_SUFFIX" "$TOP/ui/plugins" "$CLI/toolchains.json" "$HERE/commands.json" \
    "$CLI/src/scripts/host.js" "$CLI/release_notes.md" "$TOP/includes/reddo/reddo2d/rulesets" "$CLI/messages" \
    "$HERE/messages" "$OUT/r2d_bundled.now" ||
    { echo "  build failed: the bundler did not write r2d_bundled.c"; exit 1; }
# the file keeps its time where the bundler writes the same bytes again
cmp -s "$OUT/r2d_bundled.now" "$OUT/r2d_bundled.c" || cp "$OUT/r2d_bundled.now" "$OUT/r2d_bundled.c" || exit 1
# on Windows the program holds the icon of reddo, which the shell shows for its file and in the taskbar
case "$TARGET" in
    *windows*)
        ( cd "$TOP/ui/reddo2d" && llvm-rc -no-preprocess -fo "$OUT/$NAME.res" reddo.rc ) ||
            { echo "  build failed: the resources of $NAME did not compile"; exit 1; }
        LIBRARIES+=("$OUT/$NAME.res") ;;
    *) ;;
esac
# every source of r2d, in each of its folders, with the system's body, what comes with it, and its pool
SOURCES=("$BODY" "$OUT/r2d_bundled.c" "${REDDO_POOL_SOURCES[@]}")
[ -n "$BODY_CLIENT" ] && SOURCES+=("$BODY_CLIENT" "$BODY_REQUESTS")
while IFS= read -r source; do
    SOURCES+=("$source")
done < <(find "$HERE" -name '*.c' | sort)
JOBS="${JOBS:-$(nproc 2> /dev/null || echo 4)}"
WORDS=("$CC" "--target=$TARGET" -std=c11 -O2 -g -c -I "$CLI/src" -I "$TOP/includes" "${LTO_WORDS[@]}" "${MMGR_WORDS[@]}"
    "${WINDOW_WORDS[@]}" ${LIBRARY_WORDS[@]+"${LIBRARY_WORDS[@]}"})
compile_objects "$OUT/r2d_objects" "${SOURCES[@]}" || exit 1
# each path from the top of the tree, in a file of words, which keeps the command line inside what Windows takes
printf '%s\n' "${OBJECTS[@]#"$TOP/"}" > "$OUT/r2d.objects"
( cd "$TOP" && "$CC" "--target=$TARGET" -g ${LINK_WORDS[@]+"${LINK_WORDS[@]}"} -o "${OUT#"$TOP/"}/$NAME$SUFFIX" \
    "@${OUT#"$TOP/"}/r2d.objects" "$OUT/lib$GUI_NAME.a" "$OUT/lib$CLI_NAME.a" "${LIBRARIES[@]}" ) || exit 1
echo "$OUT/$NAME$SUFFIX"
