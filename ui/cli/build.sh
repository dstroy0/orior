#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# build.sh: builds impero from the tree's C for the target given, or the machine's own where the call names none, into
# build/cli/<target>/imp. First it builds the bundler for this machine, which writes plugins_bundled.c from the plugins,
# toolchains.json and commands.json. Then it compiles every source for the target, JOBS at once. Where JOBS has no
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
# each target into build/orior_cmake/<target>, and the objects of its modules join the CLI's.
set -u
# A build is a guest of the machine: it runs niced, below the window and the host's own work. Those take the processor
# back from it the moment they want it.
if [[ -z "${ORIOR_GUEST:-}" ]]; then
    ORIOR_GUEST=1 exec nice -n 9 "$0" "$@"
fi

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"

# the name of a program that the tree builds, by its id in bin_names.tsv at the top of the tree. That file holds every
# name
bin_named() {
    local id="$1"
    awk -F'\t' -v id="$id" '$1 == id { print $2 }' "$TOP/bin_names.tsv"
}
CLI_NAME="$(bin_named cli)"
BUNDLE_NAME="$(bin_named plugins_bundle)"
CC="${CC:-clang}"
# the archiver: LLVM's where the machine has it, else the system's ar, which takes the same words
AR="${AR:-$(command -v llvm-ar > /dev/null 2>&1 && echo llvm-ar || echo ar)}"
# the copier of objects that splits off the debug information of a program. It is LLVM's where the machine has it.
# Else it is the objcopy of the system, which takes the same words
OBJCOPY="${OBJCOPY:-$(command -v llvm-objcopy > /dev/null 2>&1 && echo llvm-objcopy || echo objcopy)}"
# the compiles that run at once, one for each processor
JOBS="${JOBS:-$(nproc 2> /dev/null || echo 4)}"
# every object bitcode and every program optimized whole at its link; the archive left is bitcode, for an LTO link
source "$HERE/lto_words.sh"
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

# MMgr's two include roots, embedded_types' headers, and the capabilities that the CMake of orior builds MMgr with. Thus
# a CLI source that reaches a module header sees the layouts that the compiler gave the module. Each cellblock keeps its
# high-water mark, in the CLI's objects and in MMgr's alike, because the mark is a member of every cellblock's state.
# The owner queue and the temporary tier's regions have the room that src/cu/CMakeLists.txt builds MMgr with
MMGR="$TOP/includes/mmgr"
EMBEDDED_TYPES="$TOP/includes/embedded_types"
MMGR_HIGH_WATER=-DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1
# the temporary tier at the top of the pool: sixteen regions of 4 MiB, one for each thread's place, which no other
# thread shares. Also one large region of 65 MiB that a take over 4 MiB goes to, sized for the print page of 64 MiB. A
# region's depth never passes its size. 159 MiB of the pool stay with the persistent tier
MMGR_REGION_WORDS=(-DMMGR_CARCER_REGIONS=16u -DMMGR_CARCER_REGION_BYTES=4194304u -DMMGR_CARCER_LARGE_REGION_BYTES=68157440u)
# the program lays its owner table in pool.c, and MMgr's weak defaults for the table stay out of its build. A compiler
# can fold a read of a weak const object to the default's own value, and that fold refuses every take
MMGR_OWNERS_WORD=-DMMGR_OWNERS_IN_THIS_UNIT=1
MMGR_WORDS=(-I "$MMGR/include" -I "$MMGR/src" -I "$EMBEDDED_TYPES/include" -DMMGR_ENABLE_DMA=0
    -DMMGR_ENABLE_EXTRAM=0 -DMMGR_ALIGN_BYTES=32 "$MMGR_HIGH_WATER"
    -DMMGR_CARCER_OWNERS=1024u "${MMGR_REGION_WORDS[@]}")
# the window block's parts of the program's own, after the toolkit's: the tab beads, Preferences' tabs' and the
# editor's tabs', a segment each. Then the chosen theme's image behind the editor, one segment
WINDOW_WORDS=('-DBLOCK_PARTS_OWN(part_)=part_(TAB_BEADS,2u)part_(THEME_IMAGE,1u)')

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

SOURCES=()
while IFS= read -r source; do
    # the code compiles the program's own source apart, for the program alone, not into the library
    case "$source" in
        */command_line/impero.c) ;;
        # the game compositor is a program of its own, which links the library
        */reddo2d/game_compositor/*) ;;
        *) SOURCES+=("$source") ;;
    esac
done < <(find "$TOP/ui/cli/src" "$TOP/ui/query/src" "$TOP/includes/arith" "$TOP/includes/regexp" "$TOP/includes/utf8" "$TOP/includes/coverage" "$TOP/includes/font" "$TOP/includes/raster" "$TOP/includes/frame_buffer" \
              "$TOP/includes/glass" "$TOP/includes/window" "$TOP/includes/compositor" "$TOP/includes/vector" "$TOP/includes/reddo/physics" "$TOP/includes/reddo/audio" "$TOP/includes/reddo/reddo2d" "$TOP/includes/file_paging" \
              "$TOP/includes/system_calls" "$TOP/includes/job_ring" "$TOP/includes/messages" \
              "$TOP/includes/command_line" "$TOP/includes/container" "$TOP/includes/deploy" "$TOP/includes/executables" \
              "$TOP/includes/install" "$TOP/includes/json_tree" "$TOP/includes/jupyter" "$TOP/includes/learn" \
              "$TOP/includes/machine" "$TOP/includes/runner" "$TOP/includes/runs" "$TOP/includes/sea" \
              "$TOP/includes/servers" "$TOP/includes/tessera_service" "$TOP/includes/text" "$TOP/includes/tls" \
              "$TOP/includes/toolchains" "$TOP/includes/tools" -name '*.c' -not -path '*/bundle/*' -not -path '*/regexp/platform/*' | sort)
# the calls of the command line into the system, from the folders of the platform. They are the files of each
# system, but not those of the probe, tessera_run and the window, which other programs link. The client of X11, the
# pads and the sound of each system are the window's alone
while IFS= read -r source; do
    SOURCES+=("$source")
done < <(find "$TOP/includes/platform/windows" "$TOP/includes/platform/posix" -name '*.c' -not -name '*_probe.c' \
              -not -name '*_tessera_run.c' -not -name '*_tessera_measure.c' -not -name '*_tessera_link.c' -not -name '*_tessera_serve.c' -not -name '*_mmio_read.c' -not -name '*_driver_events.c' -not -name '*_window.c' -not -name 'x11_*.c' -not -name '*_pad.c' \
              -not -name '*_audio.c' -not -name '*_gcov.c' | sort)
SOURCES+=("$TOP/includes/platform/folder_watch.c" "$TOP/includes/platform/platform_shared.c"
          "$TOP/includes/platform/platform_pool.c" "$TOP/includes/platform/platform_file.c"
          "$TOP/includes/platform/platform_process.c")
# the one input's dispatch, which the window and the view's thread share
SOURCES+=("$TOP/ui/gui/src/input_event.c")
for source in "$TOP/includes/file_defs/qry/writer"/*.c; do
    [[ -f "$source" ]] && SOURCES+=("$source")
done
SOURCES+=("$TOP/includes/file_defs/qry/qry_read.c" "$TOP/includes/file_defs/qry/qry_writer_files.c"
          "$TOP/includes/formats/cfg_json/cfg_json.c"
          "$TOP/includes/parsers/line_read.c" "$TOP/includes/file_defs/ksg/ksg_seal.c"
          "$TOP/includes/file_defs/ksg/ksg_writing.c")
# the codecs of the remote link: BLAKE3 names each payload, and zstd packs it and reads it back
SOURCES+=("$TOP/includes/codecs/blake3/blake3.c")
# the codecs of the link's ssh: X25519 and Ed25519 for its keys, ChaCha20 and Poly1305 for its cipher
SOURCES+=("$TOP/includes/codecs/ed25519/ed25519.c" "$TOP/includes/codecs/sha512/sha512.c"
          "$TOP/includes/codecs/chacha20/chacha20.c")
for source in "$TOP/includes/codecs/zstd"/*.c; do
    SOURCES+=("$source")
done
# the engine's context coder and its tower on the host: the suites of the engine's compression and tower link them
# from here
for source in "$TOP/includes/codecs/kcr"/kcr_*.c \
    "$TOP/includes/codecs/kcr/compression_context.c" \
    "$TOP/includes/codecs/tower/tower_host.c"; do
    SOURCES+=("$source")
done
# the read of a PNG image, which a theme shows behind the window's editor. Its data comes through the inflate, and the
# CRC of zip checks each chunk
for source in "$TOP/includes/codecs/inflate"/*.c; do
    SOURCES+=("$source")
done
SOURCES+=("$TOP/includes/formats/png/png.c" "$TOP/includes/codecs/zip/zip_crc.c")
# the base64 of the data url of an SVG image and of the data of a layer of a Tiled map
SOURCES+=("$TOP/includes/codecs/base64/base64.c")
# the deflate that the pages of an atlas of reddo2d go through as PNG files
for source in "$TOP/includes/codecs/deflate"/*.c; do
    SOURCES+=("$source")
done
# the exact integers that the palette places its colors with
for source in "$TOP/includes/exact_types/integers"/exact_integer_{add,limbs,multiply,divide,gcd,decimal,hash,line}.c; do
    SOURCES+=("$source")
done

# the vector unit that the code of the target is for, into VECTOR_WORDS. ORIOR_VECTOR names one, `avx2` on x86_64, or
# `none` for the word walks alone. Unset, it is the target's own baseline, SSE2 on x86_64 and NEON on aarch64, which
# MMgr finds on its own and which needs no word
vector_words_of() {
    local target="$1"
    VECTOR_WORDS=()
    case "${ORIOR_VECTOR:-}" in
        avx2) case "$target" in x86_64*) VECTOR_WORDS=(-mavx2) ;; *) ;; esac ;;
        none) VECTOR_WORDS=(-DMMGR_VECTOR_OFF=1) ;;
        *) ;;
    esac
}

# the atomics of AArch64 on Linux written inline, into ATOMIC_WORDS. Clang's outline atomics call helpers of the
# compiler's runtime. The helpers choose LSE through getauxval of the C library, and a program of Linux links no C
# library
atomic_words_of() {
    local target="$1"
    ATOMIC_WORDS=()
    case "$target" in
        aarch64*linux*) ATOMIC_WORDS=(-mno-outline-atomics) ;;
        *) ;;
    esac
}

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
        *darwin*) SUFFIX=""; LIBRARIES=(-lpthread -lm -framework CoreServices) ;;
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

# MMgr, built for `target` by the CMake of orior, src/cu, into build/orior_cmake/<target>, as orior builds it, with no
# search for CUDA. The build takes only its orior_mmgr target, and puts the objects of its host environment's modules
# into MMGR_OBJECTS. CMake links no program here. Thus its compiler check archives in place of a link, which a
# sanitizer's runtime would need
mmgr_built() {
    local target="$1"
    local into="$TOP/build/orior_cmake/$target$BUILD_SUFFIX"
    mkdir -p "$TOP/build/orior_cmake"
    vector_words_of "$target"
    atomic_words_of "$target"
    # A cache that another compiler configured goes first. CMake runs its configure again when the compiler changes.
    # That run drops the flags of the command line, and MMgr's host entries stay unbuilt. On Windows CMake keeps the
    # compiler's path in the system's form, which cygpath -m writes the shell's path in
    local cached
    cached="$(sed -n 's/^CMAKE_C_COMPILER:[A-Z]*=//p' "$into/CMakeCache.txt" 2>/dev/null)"
    # A program of Linux takes the four calls of memory that the compiler emits from MMgr's string shim, since it links
    # no C library. Another system keeps its C library's
    local targets=(orior_mmgr)
    case "$target" in
        *linux*) targets+=(mmgr_string_shim_host) ;;
        *) ;;
    esac
    local found
    found="$(command -v "$CC" 2>/dev/null)"
    local system_form
    system_form="$(cygpath -m "$found" 2>/dev/null || true)"
    if [[ -n "$cached" ]] && [[ "$cached" != "$CC" ]] && [[ "$cached" != "$found" ]] &&
        [[ "$cached" != "$system_form" ]]; then
        rm -rf "$into"
    fi
    { cmake -S "$TOP/src/cu" -B "$into" -G Ninja -DCMAKE_C_COMPILER="$CC" -DCMAKE_C_COMPILER_TARGET="$target" \
        -DCMAKE_BUILD_TYPE=Release -DORIOR_SKIP_CUDA=ON -DORIOR_MMGR_ONLY=ON -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
        -DCMAKE_C_FLAGS="$MMGR_HIGH_WATER $MMGR_OWNERS_WORD ${VECTOR_WORDS[*]:-} ${ATOMIC_WORDS[*]:-} ${LTO_WORDS[*]:-} ${SANITIZE_WORDS[*]:-}" \
        && cmake --build "$into" --target "${targets[@]}"; } > "$into.log" 2>&1 || {
        echo "  build failed: MMgr did not build for $target"
        tail -20 "$into.log"
        exit 1
    }
    MMGR_OBJECTS=()
    while IFS= read -r object; do
        MMGR_OBJECTS+=("$object")
    done < <(find "$into/includes/mmgr/src" -path '*_host.dir/*' \( -name '*.obj' -o -name '*.o' \) | sort)
}

# Each source compiled for `target` into `objects`. A source compiles where it has no object, or one older than it.
# It also compiles where its object has no list of the headers it read. So it does where a header on that list changed
# since the last build. A change to this script compiles every source, as its words go into each compile. The compiler
# writes each object's header list beside it as `<object>.d`.
#
# One find lists the headers that changed, and one grep finds the lists that name any of them. It matches a header by
# its name alone, whichever slash the compiler wrote before it. A name that ends another header's name compiles that
# header's readers too, and none less. The objects go into OBJECTS
compiled() {
    local target="$1" objects="$2"
    shift 2
    words_of "$target"
    mkdir -p "$objects"
    # The stamp of the last run that compiled every source, with the words of that run. A run that stops before its end
    # writes no stamp, and the time of the folder moves with each object that it writes. Thus the stamp, not the
    # folder, says what is current. Every source compiles again where no stamp is, where build.sh is newer than it, or
    # where the words differ from it. A sanitized build also compiles every source where its ignore list is newer than
    # the stamp. The list changes what each compile does, and it does not change the words
    #
    # The time of the stamp is the start of its run. A header can change while a run compiles its readers, and the next
    # run then compiles those readers again. Thus this file takes its time here, and it becomes the stamp at the end
    local stamp="$objects/compiled.stamp"
    local begun="$objects/compiled.begun.$$"
    local words_now
    words_now="$(printf '%s\n' "${WORDS[@]}")"
    printf '%s\n' "$words_now" > "$begun"
    local every=""
    if [[ ! -f "$stamp" ]] || [[ "${BASH_SOURCE[0]}" -nt "$stamp" ]] || [[ "$(cat "$stamp")" != "$words_now" ]] ||
        { [[ -n "${IGNORED:-}" ]] && [[ "$IGNORED" -nt "$stamp" ]]; }; then
        every=1
    fi
    local changed=""
    if [[ -f "$stamp" ]]; then
        # each name without its folders; sed, since the find of macOS has no -printf
        changed="$(find "$TOP/ui" "$TOP/includes" -name '*.h' -newer "$stamp" 2>/dev/null | sed 's|.*/||')"
    fi
    # the objects whose lists name a changed header, one on each line between newlines, since macOS's bash 3.2 has no
    # associative array
    local stale=$'\n'
    if [[ -n "$changed" ]]; then
        local listed
        while IFS= read -r listed; do
            stale+="${listed%.d}"$'\n'
        done < <(grep -r -l -F --include='*.d' -f <(printf '%s\n' "$changed") "$objects" 2>/dev/null)
    fi
    OBJECTS=()
    local running=()
    local failed="$objects/failed"
    rm -f "$failed"
    for source in "$@"; do
        local relative="${source#"$TOP/"}"
        local object="$objects/${relative//\//__}.o"
        OBJECTS+=("$object")
        if [[ -n "$every" ]] || [[ ! -f "$object" ]] || [[ ! -f "$object.d" ]] || [[ "$source" -nt "$object" ]] ||
            [[ "$source" -nt "$stamp" ]] ||
            [[ "$stale" == *$'\n'"$object"$'\n'* ]]; then
            if [[ "${#running[@]}" -ge "$JOBS" ]]; then
                wait "${running[0]}"
                running=("${running[@]:1}")
            fi
            ( "${WORDS[@]}" -MMD -MF "$object.d" -o "$object" "$source" > "$object.log" 2>&1 ||
                echo "$source $object.log" >> "$failed" ) &
            running+=("$!")
        fi
    done
    wait
    if [[ -f "$failed" ]]; then
        while read -r source log; do
            echo "  build failed: ${source#"$TOP/"} did not compile"
            tail -20 "$log"
        done < "$failed"
        rm -f "$begun"
        exit 1
    fi
    # the move keeps the time of the file
    mv -f "$begun" "$stamp"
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

# the objects after `listed`, each as a path from the tree's top, one to a line, into the file `listed`. A program run
# from the top takes it as @listed, which keeps every command line inside what Windows takes
listed_into() {
    local listed="$1"
    shift
    printf '%s\n' "${@#"$TOP/"}" > "$listed"
}

# the archive `archive` made anew of the objects after it
archived() {
    local archive="$1"
    shift
    rm -f "$archive"
    listed_into "$archive.objects" "$@"
    # Apple's ar takes no list file, and on Windows the words would not fit a command line
    case "$(uname -s)" in
        Darwin) ( cd "$TOP" && xargs "$AR" rcs "${archive#"$TOP/"}" < "${archive#"$TOP/"}.objects" ) ;;
        *) ( cd "$TOP" && "$AR" rcs "${archive#"$TOP/"}" "@${archive#"$TOP/"}.objects" ) ;;
    esac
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

# the bundler, built for this machine from the library it shares, run to write what comes with orior
BUNDLE="$TOP/build/cli/$HOST$BUILD_SUFFIX/bundle"
compiled "$HOST" "$TOP/build/cli/$HOST$BUILD_SUFFIX/objects" "${SOURCES[@]}"
mmgr_built "$HOST"
HOST_OBJECTS=("${OBJECTS[@]}" "${MMGR_OBJECTS[@]}")
gcov_built "$HOST"
HOST_OBJECTS+=(${GCOV_OBJECTS[@]+"${GCOV_OBJECTS[@]}"})
words_of "$HOST"
mkdir -p "$BUNDLE"
archived "$BUNDLE/library.a" "${HOST_OBJECTS[@]}" || { echo "  build failed: the library was not archived"; exit 1; }
"${WORDS[@]}" -o "$BUNDLE/plugins_bundle.o" "$HERE/src/bundle/plugins_bundle.c" || exit 1
"$CC" "--target=$HOST" "${LINK_WORDS[@]}" ${ENTRY_WORDS[@]+"${ENTRY_WORDS[@]}"} -o "$BUNDLE/$BUNDLE_NAME$SUFFIX" \
    "$BUNDLE/plugins_bundle.o" "$BUNDLE/library.a" \
    "${LIBRARIES[@]}" || { echo "  build failed: the bundler did not link"; exit 1; }
"$BUNDLE/$BUNDLE_NAME$SUFFIX" "$TOP/ui/plugins" "$HERE/toolchains.json" "$HERE/commands.json" \
    "$HERE/src/scripts/host.js" "$HERE/release_notes.md" "$HERE/messages" "$OUT/plugins_bundled.c" || { echo "  build failed: the bundler did not write plugins_bundled.c"; exit 1; }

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
words_of "$TARGET"
for source in "$OUT/plugins_bundled.c" "$HERE/src/command_line/impero.c"; do
    name="$(basename "$source" .c)"
    "${WORDS[@]}" -I "$HERE/src" -I "$TOP/includes" -o "$OUT/$name.o" "$source" ||
        { echo "  build failed: $name.c did not compile"; exit 1; }
done
if [[ "$LIBRARY" = 1 ]]; then
    rm -f "$OUT/$CLI_NAME.lib"
    archived "$OUT/lib$CLI_NAME.a" "$OUT/plugins_bundled.o" "${TARGET_OBJECTS[@]}" \
        || { echo "  build failed: the library was not archived"; exit 1; }
    case "$TARGET" in *msvc*) cp "$OUT/lib$CLI_NAME.a" "$OUT/$CLI_NAME.lib" ;; *) ;; esac
    echo "  built ${OUT#"$TOP/"}/lib$CLI_NAME.a"
    exit 0
fi
# the window: its own sources, with the system's body for the target among them. The code compiles them as it compiles
# the command line's, and links them with the same objects and the system's own libraries. On Windows, it is a program
# of the windows subsystem that enters at main, which opens no console with it. The body holds the pads and the sound
# device of the system, for the game of the preview
if [[ "$WINDOW" = 1 ]]; then
    case "$TARGET" in
        *windows*) BODY=("windows/windows_window.c" "windows/windows_pad.c" "windows/windows_audio.c")
                   GUI_LIBRARIES=(-lgdi32 -ldwmapi -ld3d12 -ldxgi -ldxguid -lhid -Wl,/SUBSYSTEM:WINDOWS,/ENTRY:mainCRTStartup) ;;
        # the window of macOS reaches AppKit through the runtime of Objective-C, and links the frameworks it calls
        *darwin*) BODY=("posix/macos/macos_window.c" "posix/macos/macos_pad.c" "posix/macos/macos_audio.c")
                  GUI_LIBRARIES=(-lobjc -framework AppKit -framework QuartzCore -framework CoreGraphics -framework CoreFoundation
                                 -framework IOKit -framework AudioToolbox) ;;
        # the window of Linux speaks the X protocol through its own client, and links no library of X
        *) BODY=("posix/linux/x11_window.c" "posix/linux/x11_wire.c" "posix/linux/x11_wire_requests.c" "posix/linux/linux_pad.c"
                 "posix/linux/linux_audio.c")
           GUI_LIBRARIES=() ;;
    esac
    GUI_SOURCES=()
    for part in "${BODY[@]}"; do
        GUI_SOURCES+=("$TOP/includes/platform/$part")
    done
    # the archive leaves out the window's entry, since a suite that links it has an entry of its own
    while IFS= read -r source; do
        case "$source" in
            */input_event.c) ;;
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
    listed_into "$OUT/$GUI_NAME.objects" "${OBJECTS[@]}" "$OUT/plugins_bundled.o" "${TARGET_OBJECTS[@]}" ${RESOURCES[@]+"${RESOURCES[@]}"}
    ( cd "$TOP" && "$CC" "--target=$TARGET" -g "${LINK_WORDS[@]}" ${ENTRY_WORDS[@]+"${ENTRY_WORDS[@]}"} \
        -o "${OUT#"$TOP/"}/$GUI_NAME$SUFFIX" \
        "@${OUT#"$TOP/"}/$GUI_NAME.objects" "${LIBRARIES[@]}" ${GUI_LIBRARIES[@]+"${GUI_LIBRARIES[@]}"} ) \
        || { echo "  build failed: $GUI_NAME did not link"; exit 1; }
    debug_split "$OUT/$GUI_NAME$SUFFIX"
    echo "  built ${OUT#"$TOP/"}/$GUI_NAME$SUFFIX"
    exit 0
fi
listed_into "$OUT/$CLI_NAME.objects" "$OUT/impero.o" "$OUT/plugins_bundled.o" "${TARGET_OBJECTS[@]}"
( cd "$TOP" && "$CC" "--target=$TARGET" -g "${LINK_WORDS[@]}" ${ENTRY_WORDS[@]+"${ENTRY_WORDS[@]}"} \
    -o "${OUT#"$TOP/"}/$CLI_NAME$SUFFIX" "@${OUT#"$TOP/"}/$CLI_NAME.objects" \
    "${LIBRARIES[@]}" ) || { echo "  build failed: $CLI_NAME did not link"; exit 1; }
debug_split "$OUT/$CLI_NAME$SUFFIX"
echo "  built ${OUT#"$TOP/"}/$CLI_NAME$SUFFIX"
