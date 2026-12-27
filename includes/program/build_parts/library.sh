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

# every source of includes that a program links, into LIBRARY_SOURCES
library_sources_found() {
    local source
    LIBRARY_SOURCES=()
    while IFS= read -r source; do
        LIBRARY_SOURCES+=("$source")
    done < <(find "$TOP/includes/base/arith" "$TOP/includes/base/sort" "$TOP/includes/develop/code" "$TOP/includes/develop/compile_db" "$TOP/includes/develop/coverage" "$TOP/includes/develop/debug" "$TOP/includes/graphics/font" \
                  "$TOP/includes/graphics/raster" "$TOP/includes/graphics/frame_buffer" "$TOP/includes/graphics/glass" \
                  "$TOP/includes/window" "$TOP/includes/graphics/compositor" "$TOP/includes/graphics/vector" \
                  "$TOP/includes/reddo/physics" "$TOP/includes/reddo/audio" "$TOP/includes/reddo/reddo2d" \
                  "$TOP/includes/develop/file_paging" "$TOP/includes/base/system_calls" "$TOP/includes/base/job_ring" \
                  "$TOP/includes/program/command_line" "$TOP/includes/develop/container" "$TOP/includes/develop/deploy" \
                  "$TOP/includes/develop/executables" "$TOP/includes/program/install" "$TOP/includes/develop/jupyter" \
                  "$TOP/includes/compute/learn" "$TOP/includes/develop/editor" "$TOP/includes/base/pool" \
                  "$TOP/includes/program/machine" "$TOP/includes/develop/runner" "$TOP/includes/develop/runs" \
                  "$TOP/includes/develop/sea" "$TOP/includes/develop/servers" "$TOP/includes/compute/tessera_service" \
                  "$TOP/includes/text" "$TOP/includes/network/tls" "$TOP/includes/network/comms" \
                  "$TOP/includes/develop/terminal" "$TOP/includes/develop/toolchains" "$TOP/includes/develop/tools" \
                  -name '*.c' -not -path '*/regexp/platform/*' | sort)
    # the calls into the system, from the folders of the platform. They are the files of each
    # system, but not those of the probe, tessera_run and the window, which other programs link. The client of X11, the
    # pads and the sound of each system are the window's alone
    while IFS= read -r source; do
        LIBRARY_SOURCES+=("$source")
    done < <(find "$TOP/includes/platform/windows" "$TOP/includes/platform/posix" -name '*.c' -not -name '*_probe.c' \
                  -not -name '*_tessera_run.c' -not -name '*_tessera_measure.c' -not -name '*_tessera_link.c' -not -name '*_tessera_serve.c' -not -name '*_mmio_read.c' -not -name '*_driver_events.c' -not -name '*_window.c' -not -name 'x11_*.c' -not -name '*_pad.c' \
                  -not -name '*_audio.c' -not -name '*_gcov.c' | sort)
    LIBRARY_SOURCES+=("$TOP/includes/platform/folder_watch.c" "$TOP/includes/platform/platform_shared.c"
              "$TOP/includes/platform/platform_pool.c" "$TOP/includes/platform/platform_file.c"
              "$TOP/includes/platform/platform_process.c")
    for source in "$TOP/includes/file_defs/qry/writer"/*.c; do
        [[ -f "$source" ]] && LIBRARY_SOURCES+=("$source")
    done
    LIBRARY_SOURCES+=("$TOP/includes/file_defs/qry/qry_read.c" "$TOP/includes/file_defs/qry/qry_writer_files.c"
              "$TOP/includes/formats/cfg_json/cfg_json.c"
              "$TOP/includes/file_defs/ksg/ksg_seal.c"
              "$TOP/includes/file_defs/ksg/ksg_writing.c")
    # the codecs of the remote link: BLAKE3 names each payload, and zstd packs it and reads it back
    LIBRARY_SOURCES+=("$TOP/includes/codecs/blake3/blake3.c")
    # the codecs of the link's ssh: X25519 and Ed25519 for its keys, ChaCha20 and Poly1305 for its cipher
    LIBRARY_SOURCES+=("$TOP/includes/codecs/ed25519/ed25519.c" "$TOP/includes/codecs/sha512/sha512.c"
              "$TOP/includes/codecs/chacha20/chacha20.c")
    for source in "$TOP/includes/codecs/zstd"/*.c; do
        LIBRARY_SOURCES+=("$source")
    done
    # the engine's context coder and its tower on the host: the suites of the engine's compression and tower link them
    # from here
    for source in "$TOP/includes/codecs/kcr"/kcr_*.c \
        "$TOP/includes/codecs/kcr/compression_context.c" \
        "$TOP/includes/codecs/tower/tower_host.c"; do
        LIBRARY_SOURCES+=("$source")
    done
    # the read of a PNG image, which a theme shows behind the window's editor. Its data comes through the inflate, and the
    # CRC of zip checks each chunk
    for source in "$TOP/includes/codecs/inflate"/*.c; do
        LIBRARY_SOURCES+=("$source")
    done
    LIBRARY_SOURCES+=("$TOP/includes/formats/png/png.c" "$TOP/includes/formats/png/png_write.c" "$TOP/includes/formats/ico/ico_write.c" "$TOP/includes/formats/jpeg/jpeg.c" "$TOP/includes/formats/jpeg/jpeg_write.c" "$TOP/includes/codecs/zip/zip_crc.c")
    # the ZIP archive that a package of a project goes into
    LIBRARY_SOURCES+=("$TOP/includes/codecs/zip/zip_write.c")
    # the files that an animation goes into, a frame at a time
    LIBRARY_SOURCES+=("$TOP/includes/formats/gif/gif.c" "$TOP/includes/formats/png/apng.c" "$TOP/includes/formats/avi/avi.c" "$TOP/includes/formats/mov/mov.c" "$TOP/includes/formats/psd/psd.c" "$TOP/includes/formats/psd/psd_read.c")
    # the files that a sound comes from, beside the WAV file that the mixer reads itself
    LIBRARY_SOURCES+=("$TOP/includes/formats/mp3/mp3.c" "$TOP/includes/formats/ogg/ogg.c" "$TOP/includes/formats/ogg/vorbis_setup.c" "$TOP/includes/formats/ogg/vorbis_block.c")
    # the pages of a PDF file, which the preview draws
    for source in "$TOP/includes/formats/pdf"/pdf_*.c; do
        LIBRARY_SOURCES+=("$source")
    done
    # the base64 of the data url of an SVG image and of the data of a layer of a Tiled map
    LIBRARY_SOURCES+=("$TOP/includes/codecs/base64/base64.c")
    # the deflate that the pages of an atlas of reddo2d go through as PNG files
    for source in "$TOP/includes/codecs/deflate"/*.c; do
        LIBRARY_SOURCES+=("$source")
    done
    # the exact integers that the palette places its colors with
    for source in "$TOP/includes/base/exact_types/integers"/exact_integer_{add,limbs,multiply,divide,gcd,decimal,hash,line}.c; do
        LIBRARY_SOURCES+=("$source")
    done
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
# The bundler `bundler` is that of library_bundle.c
library_bundled() {
    local bundler="$1" into="$2" commands="$3" notes="$4"
    shift 4
    bundled_into "$bundler" "$into" "$TOP/includes/develop/toolchains/toolchains.json" "$commands" "$notes" \
        --files rulesets .rrs "$TOP/includes/reddo/reddo2d/rulesets" "$TOP/includes/text/messages/catalogs" "$@"
}
