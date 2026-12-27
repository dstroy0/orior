# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# program_parts.sh: sourced by the build of each program of reddo, with TOP and CC set. It holds what the programs share.
# That is the body of the system for the window, the pads and the sound, with the libraries that it links. Then come the
# library of includes, and the link.
#
# A program calls reddo_target first, then reddo_library, then reddo_bundled, and reddo_linked last. The library goes into
# build/cli/<target>/reddo/library.a, and the programs of reddo share it. An owner of a program comes after the owners of
# includes, and thus each object of the library serves each program (platform_places.h).
source "$TOP/includes/program/build_parts/library.sh"
source "$TOP/ui/program_sources.sh"
# the rulesets of reddo2d, which each program that links reddo bundles
LIBRARY_FILES=(--files rulesets .rrs "$TOP/includes/reddo/reddo2d/rulesets")
source "$TOP/includes/program/build_parts/lto_words.sh"
source "$TOP/includes/program/build_parts/compile_objects.sh"
source "$TOP/includes/reddo/reddo2d/pool_words.sh"
JOBS="${JOBS:-$(nproc 2> /dev/null || echo 4)}"

# The parts of the window block that a program of reddo adds to those of the toolkit. A source that reads the block sees
# the same parts in the library and in the program
REDDO_WINDOW_WORDS=('-DBLOCK_PARTS_OWN(part_)=part_(TAB_BEADS,2u)part_(PREFERENCES,1u)part_(PREFERENCES_GROUND,2u)part_(DIALOG,1u)')

# This machine as HOST, the target $1 or this machine as TARGET, and the folder of its programs as OUT. Then come the
# sources of the body of the system as BODY_SOURCES, and the libraries that they link as LIBRARIES. Last come the end of
# the name of a program as SUFFIX, and the words of a compile as WORDS
reddo_target() {
    local platform="$TOP/includes/platform"
    local target_words=()
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*)
            HOST="x86_64-pc-windows-msvc"; SUFFIX=".exe"
            BODY_SOURCES=("$platform/windows/windows_window.c" "$platform/windows/windows_pad.c" "$TOP/includes/reddo/audio/windows_audio.c")
            LIBRARIES=(-lws2_32 -lsynchronization -lsecur32 -lcrypt32 -lshell32 -ladvapi32 -luser32 -lole32 -luuid -lgdi32 -ldwmapi -ld3d12 -ldxgi -ldxguid -lhid) ;;
        Darwin)
            HOST="$(uname -m)-apple-darwin"; SUFFIX=""
            BODY_SOURCES=("$platform/posix/macos/macos_window.c" "$platform/posix/macos/macos_pad.c" "$TOP/includes/reddo/audio/macos_audio.c")
            LIBRARIES=(-lpthread -lm -lobjc -framework AppKit -framework QuartzCore -framework CoreGraphics -framework CoreFoundation
                       -framework CoreServices -framework Security -framework IOKit -framework AudioToolbox -framework CoreAudio) ;;
        # the window of Linux speaks the X protocol through its own client, and links no library of X
        *)
            HOST="$(uname -m)-unknown-linux-gnu"; SUFFIX=""
            if ldd --version 2>&1 | grep -qi musl; then
                HOST="$(uname -m)-alpine-linux-musl"
            fi
            BODY_SOURCES=("$platform/posix/linux/x11_window.c" "$platform/posix/linux/x11_wire.c" "$platform/posix/linux/x11_wire_requests.c"
                          "$platform/posix/linux/linux_pad.c" "$TOP/includes/reddo/audio/linux_audio.c")
            LIBRARIES=(-nostdlib -static) ;;
    esac
    TARGET="${1:-$HOST}"
    OUT="$TOP/build/cli/$TARGET"
    # a program of Linux links no C library, and thus no math call sets errno
    case "$TARGET" in *linux*) target_words=(-fno-math-errno) ;; *) ;; esac
    vector_words_of "$TARGET"
    atomic_words_of "$TARGET"
    WORDS=("$CC" "--target=$TARGET" -std=c11 -O2 -g -c "${MMGR_LIBRARY_WORDS[@]}" "${REDDO_LIBRARY_REGION_WORDS[@]}"
           "${REDDO_WINDOW_WORDS[@]}" "${LTO_WORDS[@]}" ${VECTOR_WORDS[@]+"${VECTOR_WORDS[@]}"}
           ${ATOMIC_WORDS[@]+"${ATOMIC_WORDS[@]}"} ${target_words[@]+"${target_words[@]}"})
    mkdir -p "$OUT/reddo"
}

# the library of includes with MMgr for the target, and the bundler of what the code of includes reads from a program
reddo_library() {
    library_sources_found
    compile_objects "$OUT/reddo/objects" "${LIBRARY_SOURCES[@]}" || return 1
    mmgr_built "$TARGET"
    archived "$OUT/reddo/library.a" "${OBJECTS[@]}" "${MMGR_OBJECTS[@]}" ||
        { echo "  build failed: the library of reddo was not archived"; return 1; }
    # a program of reddo builds on the machine that runs it, and so its bundler runs here
    BUNDLER="$OUT/reddo/$(bin_named library_bundle)$SUFFIX"
    ENTRY_WORDS=()
    bundler_linked "$BUNDLER" "$OUT/reddo/library.a" "$TOP/includes/program/bundle/library_bundle.c" ||
        { echo "  build failed: the bundler of reddo did not link"; return 1; }
}

# What the program $1 gives the code of includes, into the C file BUNDLED: the catalog $2 of its commands, the notes $3 of
# its release, and the messages of each folder after them
reddo_bundled() {
    local name="$1"
    shift
    BUNDLED="$OUT/${name}_bundled.c"
    library_bundled "$BUNDLER" "$BUNDLED" "$@" ||
        { echo "  build failed: the bundler did not write ${name}_bundled.c"; return 1; }
}

# The program $1 linked into OUT from the sources after $2, the body of the system and its pool, ahead of the library. $2
# is the header of its own owners, or empty for none. On Windows the program holds the icon of reddo, which the shell
# shows for its file and in the taskbar
reddo_linked() {
    local name="$1" owners="$2"
    shift 2
    local library_words=("${WORDS[@]}") link=(${LINK_WORDS[@]+"${LINK_WORDS[@]}"}) libraries=("${LIBRARIES[@]}")
    local word defined
    [ -n "$owners" ] && WORDS+=(-include "$owners")
    # the regions of reddo take the place of those of the library, in the pool and in the cellblock of MMgr alone
    for word in "${REDDO_REGION_WORDS[@]}"; do
        defined="${word%%=*}"
        WORDS+=("-U${defined#-D}" "$word")
    done
    compile_objects "$OUT/${name}_objects" "$@" "${BODY_SOURCES[@]}" "${REDDO_POOL_SOURCES[@]}" || return 1
    WORDS=("${library_words[@]}")
    case "$TARGET" in
        *windows*)
            ( cd "$TOP/includes/reddo/icon" && llvm-rc -no-preprocess -fo "$OUT/$name.res" reddo.rc ) ||
                { echo "  build failed: the resources of $name did not compile"; return 1; }
            libraries+=("$OUT/$name.res") ;;
        *) ;;
    esac
    listed_into "$OUT/$name.objects" "${OBJECTS[@]}"
    ( cd "$TOP" && "$CC" "--target=$TARGET" -g ${link[@]+"${link[@]}"} -o "${OUT#"$TOP/"}/$name$SUFFIX" \
        "@${OUT#"$TOP/"}/$name.objects" "${OUT#"$TOP/"}/reddo/library.a" "${libraries[@]}" ) || return 1
    echo "$OUT/$name$SUFFIX"
}
