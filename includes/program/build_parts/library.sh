# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# library.sh: sourced by the build of each program, with CC and TOP set. It holds the sources of a library of includes,
# MMgr with the words that each source reads it with, and the archive.
#
# A program compiles LIBRARY_SOURCES with MMGR_LIBRARY_WORDS, its own regions of the pool, and its own owners. A
# program sets BUILD_SUFFIX where its objects stay apart from the plain build, as a sanitized build does.
BUILD_SUFFIX="${BUILD_SUFFIX:-}"

# the name of a program that the tree builds, by its id in bin_names.tsv at the top of the tree. That file holds every
# name
bin_named() {
    local id="$1"
    awk -F'\t' -v id="$id" '$1 == id { print $2 }' "$TOP/bin_names.tsv"
}

# the archiver: LLVM's where the machine has it, else the system's ar, which takes the same words
AR="${AR:-$(command -v llvm-ar > /dev/null 2>&1 && echo llvm-ar || echo ar)}"

# MMgr's two include roots, embedded_types' headers, and the capabilities that the CMake of orior builds MMgr with. Thus
# a source that reaches a module header sees the layouts that the compiler gave the module. Each cellblock keeps its
# high-water mark, in the objects of the program and in MMgr's alike. The mark is a member of the state of every
# cellblock. The owner queue has the room that src/cu/CMakeLists.txt builds MMgr with
MMGR="$TOP/deps/mmgr"
EMBEDDED_TYPES="$TOP/deps/embedded_types"
MMGR_HIGH_WATER=-DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1
# a program lays its owner table in platform_pool.c, and MMgr's weak defaults for the table stay out of its build. A compiler
# can fold a read of a weak const object to the default's own value, and that fold refuses every take
MMGR_OWNERS_WORD=-DMMGR_OWNERS_IN_THIS_UNIT=1
MMGR_LIBRARY_WORDS=(-I "$MMGR/include" -I "$MMGR/src" -I "$EMBEDDED_TYPES/include" -DMMGR_ENABLE_DMA=0
    -DMMGR_ENABLE_EXTRAM=0 -DMMGR_ALIGN_BYTES=32 "$MMGR_HIGH_WATER" -DMMGR_CARCER_OWNERS=1024u)

source "$TOP/includes/program/build_parts/base_sources.sh"
source "$TOP/includes/window/window_sources.sh"

# every source of includes that a program links, into LIBRARY_SOURCES: those of base, those of window, and the folders of
# the programs and of reddo
library_sources_found() {
    local source
    base_sources_found
    window_sources_found
    LIBRARY_SOURCES=("${BASE_SOURCES[@]}" "${WINDOW_SOURCES[@]}")
    while IFS= read -r source; do
        LIBRARY_SOURCES+=("$source")
    done < <(find "$TOP/includes/develop"/{code,compile_db,container,coverage,debug,deploy,editor,executables,install} \
                  "$TOP/includes/develop"/{jupyter,rings,runner,runs,sea,servers,terminal,toolchains,tools} \
                  "$TOP/includes/compute/learn" "$TOP/includes/compute/tessera_service" \
                  "$TOP/includes/reddo/physics" "$TOP/includes/reddo/audio" "$TOP/includes/reddo/reddo2d" \
                  -name '*.c' -not -name '*_audio.c' | sort)
    # the engine's context coder and its tower on the host: the suites of the engine's compression and tower link them
    # from here
    LIBRARY_SOURCES+=("$TOP/includes/codecs/kcr"/kcr_*.c "$TOP/includes/codecs/kcr/compression_context.c"
                      "$TOP/includes/codecs/tower/tower_host.c")
}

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
    done < <(find "$into/deps/mmgr/src" -path '*_host.dir/*' \( -name '*.obj' -o -name '*.o' \) | sort)
}

# the objects after `listed`, each as a path from the tree's top, one to a line, into the file `listed`. A program run
# from the top takes it as @listed, which keeps every command line inside what Windows takes
listed_into() {
    local listed="$1"
    shift
    printf '%s\n' "${@#"$TOP/"}" > "$listed"
}

# The archive `archive` made anew of the objects after it. It stays where it holds the same objects and is newer than each
# of them. A link that reads it then has nothing to do again
archived() {
    local archive="$1" object newer=""
    shift
    if [[ -f "$archive" ]] && [[ -f "$archive.objects" ]] &&
        [[ "$(printf '%s\n' "${@#"$TOP/"}")" == "$(cat "$archive.objects")" ]]; then
        for object in "$@"; do
            [[ ! "$object" -nt "$archive" ]] || newer=1
        done
        [[ -n "$newer" ]] || return 0
    fi
    rm -f "$archive"
    listed_into "$archive.objects" "$@"
    # Apple's ar takes no list file, and on Windows the words would not fit a command line
    case "$(uname -s)" in
        Darwin) ( cd "$TOP" && xargs "$AR" rcs "${archive#"$TOP/"}" < "${archive#"$TOP/"}.objects" ) ;;
        *) ( cd "$TOP" && "$AR" rcs "${archive#"$TOP/"}" "@${archive#"$TOP/"}.objects" ) ;;
    esac
}

# The bundler `bundler` of this machine linked from the sources after `archive`, bundle.c and the library `archive`. It
# stays where it is newer than each of them. The caller sets HOST, WORDS, LINK_WORDS, ENTRY_WORDS and LIBRARIES
bundler_linked() {
    local bundler="$1" archive="$2" source object newer=""
    local objects=()
    shift 2
    for source in "$archive" "$@" "$TOP/includes/program/bundle/bundle.c" "$TOP/includes/program/bundle/bundle.h" \
        "${BASH_SOURCE[0]}"; do
        [[ -f "$bundler" ]] && [[ ! "$source" -nt "$bundler" ]] || newer=1
    done
    [[ -n "$newer" ]] || return 0
    for source in "$@" "$TOP/includes/program/bundle/bundle.c"; do
        object="$(dirname "$bundler")/$(basename "$source" .c).o"
        "${WORDS[@]}" -o "$object" "$source" || return 1
        objects+=("$object")
    done
    "$CC" "--target=$HOST" ${LINK_WORDS[@]+"${LINK_WORDS[@]}"} ${ENTRY_WORDS[@]+"${ENTRY_WORDS[@]}"} -o "$bundler" \
        "${objects[@]}" "$archive" "${LIBRARIES[@]}"
}

# The file `into` that the bundler `bundler` writes from the words after `into`. The file keeps its time where the
# bundler writes the same bytes again
bundled_into() {
    local bundler="$1" into="$2"
    shift 2
    "$bundler" "$@" "$into.now" || return 1
    cmp -s "$into.now" "$into" || cp "$into.now" "$into"
}

# What the code of includes reads from a program, into the C file `into`. That is the catalog `commands` of its
# commands, the notes `notes` of its release, and the messages of each folder after them, which join those of includes.
# The bundler `bundler` is that of library_bundle.c. LIBRARY_FILES holds the words of each table of files that the
# program bundles, `--files <name> <end> <folder>` for each
LIBRARY_FILES=()
library_bundled() {
    local bundler="$1" into="$2" commands="$3" notes="$4"
    shift 4
    bundled_into "$bundler" "$into" "$TOP/includes/develop/toolchains/toolchains.json" "$commands" "$notes" \
        ${LIBRARY_FILES[@]+"${LIBRARY_FILES[@]}"} "$BASE_TOP/includes/text/messages/catalogs" "$@"
}
