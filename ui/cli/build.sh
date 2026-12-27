#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# build.sh: builds impero from the tree's C for the target given, or the machine's own where the call names none, into
# build/cli/<target>/imp. First it builds the bundlers for this machine. One writes library_bundled.c from the
# toolchains, the commands and the messages, and one writes plugins_bundled.c from the plugins.
#
# Then it compiles every source for the target, JOBS at once. Where JOBS has no
# value, that is one for each processor. It compiles a source only where the source, or a header that it includes, is
# newer than its object. Where build.sh is newer than the objects' folder, it compiles every source.
#
# The compiler is CC where CC has a value, else clang. The link of a musl target is whole, with no library left to load.
#
# `build.sh library [target]` archives all the same objects except the program's entry into
# build/cli/<target>/lib$CLI_NAME.a, for the checks to link. For an MSVC target, it also writes $CLI_NAME.lib beside it.
# `build.sh window [target]` builds the window, ui/gui/src, with the same objects into build/cli/<target>/$GUI_NAME.
# `build.sh window-library [target]` archives the window's objects, without its entry, into
# build/cli/<target>/lib$GUI_NAME.a. A suite of ui/gui links it ahead of the library. The CMake of orior builds MMgr for
# each target into build/mmgr/<target>, and the objects of its modules join the CLI's.
set -u
# A build is a guest of the machine: it runs niced, below the window and the host's own work. Those take the processor
# back from it the moment they want it.
if [[ -z "${ORIOR_GUEST:-}" ]]; then
    ORIOR_GUEST=1 exec nice -n 9 "$0" "$@"
fi

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"

source "$TOP/includes/program/build_parts/library.sh"
source "$TOP/ui/program_sources.sh"
# the rulesets of reddo2d, which each program that links reddo bundles
LIBRARY_FILES=(--files rulesets .rrs "$TOP/includes/reddo/reddo2d/rulesets")
CLI_NAME="$(bin_named cli)"
BUNDLE_NAME="$(bin_named plugins_bundle)"
LIBRARY_BUNDLE_NAME="$(bin_named library_bundle)"
CC="${CC:-clang}"
# the copier of objects that splits off the debug information of a program. It is LLVM's where the machine has it.
# Else it is the objcopy of the system, which takes the same words
OBJCOPY="${OBJCOPY:-$(command -v llvm-objcopy > /dev/null 2>&1 && echo llvm-objcopy || echo objcopy)}"
# the compiles that run at once, one for each processor
JOBS="${JOBS:-$(nproc 2> /dev/null || echo 4)}"
# every object bitcode and every program optimized whole at its link; the archive left is bitcode, for an LTO link
source "$TOP/includes/program/build_parts/lto_words.sh"
source "$TOP/includes/program/build_parts/compile_objects.sh"
# the folder a build's objects and programs go in, beside the target's name
BUILD_SUFFIX=""
# ORIOR_SANITIZE=address, thread, undefined, memory, leak or hwaddress builds every object and link under that
# sanitizer, into build/cli/<target>-<sanitizer> beside the plain build. It keeps frame pointers for its stacks, and builds
# position-independent code. That is because the sanitizer's constructors keep every object's sections in the window's
# shared library. The window's build links the same. Every report is recoverable: a program run with halting off tells
# each one and goes on, and the bundler here runs with halting off
SANITIZE="${ORIOR_SANITIZE:-}"
SANITIZE_WORDS=()
if [[ -n "$SANITIZE" ]]; then
    BUILD_SUFFIX="-$SANITIZE"
    SANITIZE_WORDS=("-fsanitize=$SANITIZE" "-fsanitize-recover=$SANITIZE" -fno-omit-frame-pointer)
    LINK_WORDS+=("-fsanitize=$SANITIZE")
    # the address and memory sanitizers leave MMgr's whole-word string scans alone: the list says why
    if [[ "$SANITIZE" = "address" ]] || [[ "$SANITIZE" = "memory" ]]; then
        IGNORED="$HERE/sanitize_ignore.txt"
        case "$(uname -s)" in
            MINGW*|MSYS*|CYGWIN*) IGNORED="$(cygpath -m "$IGNORED")" ;;
            *) ;;
        esac
        SANITIZE_WORDS+=("-fsanitize-ignorelist=$IGNORED")
    fi
    # clang refuses -fPIC for the Windows target, whose code is position-independent without it. There, every object and
    # link names the C runtime's DLL, because the runtime's thunk for the static one collides with what MMgr's objects
    # link. Also nothing is bitcode, because thin LTO on Windows reads the sanitizer's unused calls as undefined at the
    # link
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*) SANITIZE_WORDS+=(-fms-runtime-lib=dll)
                              LTO_WORDS=()
                              LINK_WORDS=(-fuse-ld=lld "-fsanitize=$SANITIZE" -fms-runtime-lib=dll -D_DLL) ;;
        *) SANITIZE_WORDS+=(-fPIC) ;;
    esac
    export ASAN_OPTIONS="halt_on_error=0${ASAN_OPTIONS:+:$ASAN_OPTIONS}"
    export TSAN_OPTIONS="halt_on_error=0${TSAN_OPTIONS:+:$TSAN_OPTIONS}"
    export MSAN_OPTIONS="halt_on_error=0${MSAN_OPTIONS:+:$MSAN_OPTIONS}"
    export HWASAN_OPTIONS="halt_on_error=0${HWASAN_OPTIONS:+:$HWASAN_OPTIONS}"
    export UBSAN_OPTIONS="halt_on_error=0:print_stacktrace=1${UBSAN_OPTIONS:+:$UBSAN_OPTIONS}"
fi
# ORIOR_COVERAGE=1 builds the tree's own objects at -O0 with gcov's counters, updated atomically across threads, into
# build/cli/<target>-coverage beside the plain build. The compiler writes each object's .gcno beside it, and a program
# that links it writes its .gcda when it ends. The gcovr program reads both. Nothing is bitcode, because gcov reads the
# objects as the compiler made them. MMgr's objects carry no counters: MMgr's own suites and scan measure it
OPTIMIZE_WORD=-O2
COVERAGE_WORDS=()
if [[ -n "${ORIOR_COVERAGE:-}" ]]; then
    BUILD_SUFFIX="-coverage"
    OPTIMIZE_WORD=-O0
    COVERAGE_WORDS=(--coverage -fprofile-update=atomic)
    LTO_WORDS=()
    LINK_WORDS=(--coverage)
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*) LINK_WORDS+=(-fuse-ld=lld) ;;
        *) ;;
    esac
fi

# the temporary tier at the top of the pool: sixteen regions of 4 MiB, one for each thread's place, which no other
# thread shares. Also one large region of 65 MiB that a take over 4 MiB goes to, sized for the print page of 64 MiB. A
# region's depth never passes its size. 159 MiB of the pool stay with the persistent tier
MMGR_REGION_WORDS=(-DMMGR_CARCER_REGIONS=16u -DMMGR_CARCER_REGION_BYTES=4194304u -DMMGR_CARCER_LARGE_REGION_BYTES=68157440u)
MMGR_WORDS=("${MMGR_LIBRARY_WORDS[@]}" "${MMGR_REGION_WORDS[@]}" -include "$TOP/ui/cli/src/cli_owners.h")
# the window block's parts of the program's own, after the toolkit's: the tab beads, Preferences' tabs' and the
# editor's tabs', a segment each. Then the chosen theme's image behind the editor, one segment
WINDOW_WORDS=('-DBLOCK_PARTS_OWN(part_)=part_(TAB_BEADS,2u)part_(THEME_IMAGE,1u)part_(PREFERENCES,1u)part_(PREFERENCES_GROUND,2u)part_(DIALOG,1u)part_(DIALOG_GROUND,2u)part_(FLOATED,1u)part_(WORDMARK_UNDER,1u)part_(WORDMARK_NAME,1u)part_(WORDMARK_FLIGHT,1u)part_(WORDMARK_WORK,1u)')

case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) HOST="x86_64-pc-windows-msvc" ;;
    Darwin) HOST="$(uname -m)-apple-darwin" ;;
    *) HOST="$(uname -m)-unknown-linux-gnu" ;;
esac
LIBRARY=0
WINDOW=0
WINDOW_LIBRARY=0
if [[ "${1:-}" = "library" ]]; then
    LIBRARY=1
    shift
elif [[ "${1:-}" = "window" ]]; then
    WINDOW=1
    shift
elif [[ "${1:-}" = "window-library" ]]; then
    WINDOW=1
    WINDOW_LIBRARY=1
    shift
fi
TARGET="${1:-$HOST}"
GUI_NAME="$(bin_named gui)"

# The check stops the build before the first compile when the machine does not have a program, a header or a
# submodule. It tells the developer what to install. The window's archive links no icon, and so it needs no more than
# the library
source "$HERE/build_needs.sh"
build_needs_met "$((WINDOW && !WINDOW_LIBRARY))" "$TARGET" || exit 1

# the sources of includes, then those of impero and of its queries
library_sources_found
SOURCES=("${LIBRARY_SOURCES[@]}")
while IFS= read -r source; do
    # the code compiles the program's own source apart, for the program alone, not into the library
    case "$source" in
        */command_line/impero.c) ;;
        *) SOURCES+=("$source") ;;
    esac
done < <(find "$TOP/ui/cli/src" "$TOP/ui/query/src" -name '*.c' -not -path '*/bundle/*' | sort)

# The libraries that a target's program links, into LIBRARIES, and the end of its program's name, into SUFFIX. Also
# the words that compile for the target, into WORDS. LIBRARY_WORDS holds the words that the libraries ask for
words_of() {
    local target="$1"
    LIBRARY_WORDS=()
    case "$target" in
        # A program of Windows embeds the manifest that makes it aware of long paths. Without it, Windows refuses a
        # path of more than MAX_PATH units, and a path of the command line can be PATH_MAX_LEN bytes
        *windows*) SUFFIX=".exe"; LIBRARIES=(-lws2_32 -lsynchronization -lsecur32 -lcrypt32 -lshell32 -ladvapi32 -luser32 -lole32 -luuid
                                             -Xlinker /MANIFEST:EMBED -Xlinker "/MANIFESTINPUT:$(cygpath -m "$TOP/src/cu/long_paths.manifest")") ;;
        # the watch of the tree on macOS reads FSEvents, which CoreServices gives
        *darwin*) SUFFIX=""; LIBRARIES=(-lpthread -lm -framework CoreServices -framework Security) ;;
        # A program of Linux is static with no C library: linux_runtime.c gives its entry and its thread storage. No
        # math call sets errno. Thus a square root is the instruction of the processor at each level of optimization
        *) SUFFIX=""; LIBRARIES=(-nostdlib -static); LIBRARY_WORDS=(-fno-math-errno) ;;
    esac
    vector_words_of "$target"
    atomic_words_of "$target"
    WORDS=("$CC" "--target=$target" -std=c11 "$OPTIMIZE_WORD" -g -c "${MMGR_WORDS[@]}" "${WINDOW_WORDS[@]}" ${VECTOR_WORDS[@]+"${VECTOR_WORDS[@]}"} "${LTO_WORDS[@]}"
           ${ATOMIC_WORDS[@]+"${ATOMIC_WORDS[@]}"} ${LIBRARY_WORDS[@]+"${LIBRARY_WORDS[@]}"}
           ${SANITIZE_WORDS[@]+"${SANITIZE_WORDS[@]}"} ${COVERAGE_WORDS[@]+"${COVERAGE_WORDS[@]}"})
    # A sanitizer's runtime needs the C library, and the sanitized program of Linux links it. The C library's start
    # takes the place of the platform's _start, and sanitize_main.c enters the program as that _start does. Its
    # object goes ahead of the archive, so that its thread calls come first. The production link stays as it is
    ENTRY_WORDS=()
    if [[ -n "$SANITIZE" ]] && [[ "$target" == *linux* ]]; then
        local entry="$TOP/build/cli/$target$BUILD_SUFFIX/sanitize_main.o"
        mkdir -p "${entry%/*}"
        "${WORDS[@]}" -o "$entry" "$HERE/sanitize_main.c" || exit 1
        LIBRARIES=()
        ENTRY_WORDS=("$entry" -Wl,--allow-multiple-definition)
    fi
}

# each source compiled for `target` into `objects`, where its object there is not current (compile_objects.sh)
compiled() {
    local target="$1" objects="$2"
    shift 2
    words_of "$target"
    compile_objects "$objects" "$@" || exit 1
}

# The runtime of gcov's counters for a coverage build of Linux, into GCOV_OBJECTS, and none for another build. Clang's
# own runtime needs the C library (linux_gcov.c). The runtime compiles with no counters of its own, as compiler-rt's
# does
GCOV_OBJECTS=()
gcov_built() {
    local target="$1"
    GCOV_OBJECTS=()
    if [[ -z "${ORIOR_COVERAGE:-}" ]]; then
        return
    fi
    case "$target" in
        *linux*) ;;
        *) return ;;
    esac
    local counted=("${COVERAGE_WORDS[@]}")
    COVERAGE_WORDS=()
    compiled "$target" "$TOP/build/cli/$target$BUILD_SUFFIX/gcov_objects" "$TOP/includes/platform/posix/linux/linux_gcov.c"
    COVERAGE_WORDS=("${counted[@]}")
    GCOV_OBJECTS=("${OBJECTS[@]}")
}

# The debug information of the program `program` kept in a file next to it, as the linker writes a PDB next to a
# program on Windows. On Linux the file is `<program>.debug`, and the program keeps a link to it by name and checksum,
# which a debugger follows. On macOS the file is the bundle `<program>.dSYM`. The program itself then holds its code
# and data alone. On Windows the PDB is there already, and the function does nothing
debug_split() {
    local program="$1"
    case "$TARGET" in
        *windows*) ;;
        *darwin*)
            dsymutil "$program" -o "$program.dSYM" && strip -S "$program" \
                || { echo "  build failed: the debug information of $(basename "$program") was not kept apart"; exit 1; } ;;
        *)
            "$OBJCOPY" --only-keep-debug "$program" "$program.debug" &&
                "$OBJCOPY" --strip-debug --add-gnu-debuglink="$program.debug" "$program" \
                || { echo "  build failed: the debug information of $(basename "$program") was not kept apart"; exit 1; } ;;
    esac
}

OUT="$TOP/build/cli/$TARGET$BUILD_SUFFIX"
mkdir -p "$OUT"

# the bundlers, built for this machine from the library that they share, which write what comes with orior
BUNDLE="$TOP/build/cli/$HOST$BUILD_SUFFIX/bundle"
compiled "$HOST" "$TOP/build/cli/$HOST$BUILD_SUFFIX/objects" "${SOURCES[@]}"
mmgr_built "$HOST"
HOST_OBJECTS=("${OBJECTS[@]}" "${MMGR_OBJECTS[@]}")
gcov_built "$HOST"
HOST_OBJECTS+=(${GCOV_OBJECTS[@]+"${GCOV_OBJECTS[@]}"})
words_of "$HOST"
mkdir -p "$BUNDLE"
archived "$BUNDLE/library.a" "${HOST_OBJECTS[@]}" || { echo "  build failed: the library was not archived"; exit 1; }
# the bundler of what the code of includes reads, and the bundler of the plugins and of the host of their scripts
LIBRARY_BUNDLER="$BUNDLE/$LIBRARY_BUNDLE_NAME$SUFFIX"
BUNDLER="$BUNDLE/$BUNDLE_NAME$SUFFIX"
bundler_linked "$LIBRARY_BUNDLER" "$BUNDLE/library.a" "$TOP/includes/program/bundle/library_bundle.c" &&
    bundler_linked "$BUNDLER" "$BUNDLE/library.a" "$HERE/src/bundle/plugins_bundle.c" ||
    { echo "  build failed: a bundler did not link"; exit 1; }
library_bundled "$LIBRARY_BUNDLER" "$OUT/library_bundled.c" "$HERE/commands.json" "$TOP/ui/release_notes.md" "$HERE/messages" ||
    { echo "  build failed: the bundler did not write library_bundled.c"; exit 1; }
bundled_into "$BUNDLER" "$OUT/plugins_bundled.c" "$TOP/ui/plugins" "$HERE/src/scripts/host.js" ||
    { echo "  build failed: the bundler did not write plugins_bundled.c"; exit 1; }

# the program, for the target
if [[ "$TARGET" = "$HOST" ]]; then
    TARGET_OBJECTS=("${HOST_OBJECTS[@]}")
else
    compiled "$TARGET" "$OUT/objects" "${SOURCES[@]}"
    mmgr_built "$TARGET"
    TARGET_OBJECTS=("${OBJECTS[@]}" "${MMGR_OBJECTS[@]}")
    gcov_built "$TARGET"
    TARGET_OBJECTS+=(${GCOV_OBJECTS[@]+"${GCOV_OBJECTS[@]}"})
fi
FOLDER_WORDS=(-I "$TOP/ui/cli/src" -I "$TOP/includes")
compiled "$TARGET" "$OUT/program_objects" "$OUT/library_bundled.c" "$OUT/plugins_bundled.c" \
    "$TOP/ui/cli/src/command_line/impero.c"
FOLDER_WORDS=()
BUNDLED_OBJECTS=("${OBJECTS[0]}" "${OBJECTS[1]}")
ENTRY_OBJECT="${OBJECTS[2]}"
# the library comes with the program too, from the same objects
if [[ "$LIBRARY" = 1 ]] || [[ "$WINDOW" != 1 ]]; then
    archived "$OUT/lib$CLI_NAME.a" "${BUNDLED_OBJECTS[@]}" "${TARGET_OBJECTS[@]}" \
        || { echo "  build failed: the library was not archived"; exit 1; }
    case "$TARGET" in
        *msvc*) [[ ! "$OUT/lib$CLI_NAME.a" -nt "$OUT/$CLI_NAME.lib" ]] || cp "$OUT/lib$CLI_NAME.a" "$OUT/$CLI_NAME.lib" ;;
        *) ;;
    esac
    echo "  built ${OUT#"$TOP/"}/lib$CLI_NAME.a"
    [[ "$LIBRARY" != 1 ]] || exit 0
fi
# the window: its own sources, with the system's body for the target among them. The code compiles them as it compiles
# the command line's, and links them with the same objects and the system's own libraries. On Windows, it is a program
# of the windows subsystem that enters at main, which opens no console with it. The body holds the pads and the sound
# device of the system, for the game of the preview
if [[ "$WINDOW" = 1 ]]; then
    case "$TARGET" in
        *windows*) BODY=("windows/windows_window.c" "windows/windows_pad.c" "../reddo/audio/windows_audio.c")
                   GUI_LIBRARIES=(-lgdi32 -ldwmapi -ld3d12 -ldxgi -ldxguid -lhid -Wl,/SUBSYSTEM:WINDOWS,/ENTRY:mainCRTStartup) ;;
        # the window of macOS reaches AppKit through the runtime of Objective-C, and links the frameworks it calls
        *darwin*) BODY=("posix/macos/macos_window.c" "posix/macos/macos_pad.c" "../reddo/audio/macos_audio.c")
                  GUI_LIBRARIES=(-lobjc -framework AppKit -framework QuartzCore -framework CoreGraphics -framework CoreFoundation
                                 -framework IOKit -framework AudioToolbox -framework CoreAudio) ;;
        # the window of Linux speaks the X protocol through its own client, and links no library of X
        *) BODY=("posix/linux/x11_window.c" "posix/linux/x11_wire.c" "posix/linux/x11_wire_requests.c" "posix/linux/linux_pad.c"
                 "../reddo/audio/linux_audio.c")
           GUI_LIBRARIES=() ;;
    esac
    GUI_SOURCES=()
    for part in "${BODY[@]}"; do
        GUI_SOURCES+=("$TOP/includes/platform/$part")
    done
    # the archive leaves out the window's entry, since a suite that links it has an entry of its own
    while IFS= read -r source; do
        case "$source" in
            */ui/gui/src/main.c) [[ "$WINDOW_LIBRARY" = 1 ]] || GUI_SOURCES+=("$source") ;;
            *) GUI_SOURCES+=("$source") ;;
        esac
    done < <(find "$TOP/ui/gui/src" -name '*.c' | sort)
    compiled "$TARGET" "$OUT/window_objects" "${GUI_SOURCES[@]}"
    if [[ "$WINDOW_LIBRARY" = 1 ]]; then
        archived "$OUT/lib$GUI_NAME.a" "${OBJECTS[@]}" || { echo "  build failed: the window was not archived"; exit 1; }
        echo "  built ${OUT#"$TOP/"}/lib$GUI_NAME.a"
        exit 0
    fi
    # on Windows the program's resources, its icon, compiled from ui/gui/src/orior.rc and linked with the objects
    RESOURCES=()
    case "$TARGET" in
        *windows*)
            ( cd "$TOP/ui/gui/src" && llvm-rc -no-preprocess -fo "$OUT/$GUI_NAME.res" orior.rc ) \
                || { echo "  build failed: the window's resources did not compile"; exit 1; }
            RESOURCES=("$OUT/$GUI_NAME.res") ;;
        *) ;;
    esac
    listed_into "$OUT/$GUI_NAME.objects" "${OBJECTS[@]}" "${BUNDLED_OBJECTS[@]}" "${TARGET_OBJECTS[@]}" ${RESOURCES[@]+"${RESOURCES[@]}"}
    ( cd "$TOP" && "$CC" "--target=$TARGET" -g "${LINK_WORDS[@]}" ${ENTRY_WORDS[@]+"${ENTRY_WORDS[@]}"} \
        -o "${OUT#"$TOP/"}/$GUI_NAME$SUFFIX" \
        "@${OUT#"$TOP/"}/$GUI_NAME.objects" "${LIBRARIES[@]}" ${GUI_LIBRARIES[@]+"${GUI_LIBRARIES[@]}"} ) \
        || { echo "  build failed: $GUI_NAME did not link"; exit 1; }
    debug_split "$OUT/$GUI_NAME$SUFFIX"
    echo "  built ${OUT#"$TOP/"}/$GUI_NAME$SUFFIX"
    exit 0
fi
listed_into "$OUT/$CLI_NAME.objects" "$ENTRY_OBJECT" "${BUNDLED_OBJECTS[@]}" "${TARGET_OBJECTS[@]}"
( cd "$TOP" && "$CC" "--target=$TARGET" -g "${LINK_WORDS[@]}" ${ENTRY_WORDS[@]+"${ENTRY_WORDS[@]}"} \
    -o "${OUT#"$TOP/"}/$CLI_NAME$SUFFIX" "@${OUT#"$TOP/"}/$CLI_NAME.objects" \
    "${LIBRARIES[@]}" ) || { echo "  build failed: $CLI_NAME did not link"; exit 1; }
debug_split "$OUT/$CLI_NAME$SUFFIX"
echo "  built ${OUT#"$TOP/"}/$CLI_NAME$SUFFIX"
