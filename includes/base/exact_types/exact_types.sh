# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# exact_types.sh, sourced by a build script. It holds the C sources of exact_types, of the platform of the program,
# and of the modules of MMgr that they reach. It holds the include folders and the settings that each of them
# compiles with too. A program that links exact_types links all of them. Each source compiles as C11, one at a time, with EXACT_TYPES_FLAGS.
#
#     source includes/base/exact_types/exact_types.sh
#     cc -std=c11 "${EXACT_TYPES_FLAGS[@]}" -c <source>       for each of "${EXACT_TYPES_SOURCES[@]}"
#     ... the objects ... "${EXACT_TYPES_LIBRARIES[@]}"
#
# EXACT_TYPES_INTEGERS holds the sources of the integers alone, for a script that names its own subset of them.
EXACT_TYPES_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EXACT_TYPES_REPO="$(cd "$EXACT_TYPES_TOP/../../.." && pwd)"
source "$EXACT_TYPES_REPO/includes/file_defs/file_defs.sh"

EXACT_TYPES_INTEGERS=("$EXACT_TYPES_TOP"/integers/exact_integer_{add,limbs,multiply,divide,gcd,decimal,hash,line}.c)
EXACT_TYPES_RECORD=("$EXACT_TYPES_TOP/integers/exact_record/exact_record.c")

# the platform of a library: the pool, the owners, and the calls into the system (platform.sh). The process that loads
# the library runs the process stage, platform_open of platform.h, before its first call into it
EXACT_TYPES_PLATFORM_LIBRARY=("$PLATFORM_TOP/platform_pool.c" "$PLATFORM_TOP/platform_file.c" "${PLATFORM_SYSTEM[@]}")

# the platform of a program: main and the process stage, and the platform of a library. A program that links them
# defines program_main (platform.h) and no main
EXACT_TYPES_PLATFORM=("$PLATFORM_TOP/platform_process.c" "${EXACT_TYPES_PLATFORM_LIBRARY[@]}"
    "${PLATFORM_LINUX_PROGRAM[@]+"${PLATFORM_LINUX_PROGRAM[@]}"}")

# the cellblock of MMgr, which the platform places. It calls the hooks that the platform defines. A build keeps it out
# of the objects that the tessera daemon links
EXACT_TYPES_CARCER=("$PLATFORM_TOP/platform_carcer.c")

# the modules of MMgr: the line and the modules that it reaches, and the cellblock
EXACT_TYPES_MMGR=("${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_CARCER[@]}")

EXACT_TYPES_SOURCES=("${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_RECORD[@]}" "${EXACT_TYPES_PLATFORM[@]}"
    "${EXACT_TYPES_MMGR[@]}")

# the sources of a program that does arithmetic on the exact integers and builds no record program
EXACT_TYPES_ARITHMETIC=("${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_MMGR[@]}")

EXACT_TYPES_FLAGS=("${FILE_DEFS_MMGR_FLAGS[@]}" -I "$EXACT_TYPES_TOP/integers" -I "$EXACT_TYPES_TOP/integers/exact_record"
    -I "$PLATFORM_TOP")

# the libraries of the system that the platform calls: the address wait on Windows, and the threads and the loader on
# Linux and macOS.
# The object of platform_windows.c names the library of the address wait to MSVC itself. A link that names no libraries still
# gets it there
case "$(uname -s)" in
MINGW* | MSYS* | CYGWIN*) EXACT_TYPES_LIBRARIES=(-lsynchronization) ;;
Linux) EXACT_TYPES_LIBRARIES=("${PLATFORM_LINUX_LINK[@]+"${PLATFORM_LINUX_LINK[@]}"}") ;;
*) EXACT_TYPES_LIBRARIES=(-lpthread -ldl) ;;
esac

# what one command of the compiler adds to the sources of a program of the platform. It holds the flags of MMgr and
# of the platform, the line of MMgr, the platform and the cellblock. The libraries of the system come last in it, and
# so it goes after every source of the command. It goes with FILE_DEFS_FORMATS, as FILE_DEFS holds a second copy of
# MMgr. On Linux it also holds the words of a program with no C library
EXACT_TYPES_PLATFORM_PROGRAM=("${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" "${FILE_DEFS_MMGR_FLAGS[@]}" -I "$PLATFORM_TOP" "${FILE_DEFS_LINEA[@]}"
    "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}" "${EXACT_TYPES_LIBRARIES[@]}")

source "$EXACT_TYPES_REPO/utils/maint/engine/shared_objects.sh"

# exact_types_compile SOURCE...: each source compiled as C11 by shared_objects_built. A program that compiles a source
# with the same words links the same object. The compile takes the caller's HOST_FLAGS, the caller's
# EXACT_TYPES_EXTRA where set, and EXACT_TYPES_FLAGS. EXACT_TYPES_OBJECTS holds the objects in the order of the
# sources. 0, or 1 where a source did not compile
exact_types_compile()
{
    local extra=("${EXACT_TYPES_EXTRA[@]+"${EXACT_TYPES_EXTRA[@]}"}")
    local host=("${HOST_FLAGS[@]+"${HOST_FLAGS[@]}"}")
    local words
    # A caller that sets EXACT_TYPES_COMPILE_WORDS gives the compiler and its words, in place of those of the system
    if [ -n "${EXACT_TYPES_COMPILE_WORDS[*]+set}" ] && [ "${#EXACT_TYPES_COMPILE_WORDS[@]}" -gt 0 ]; then
        words=("${EXACT_TYPES_COMPILE_WORDS[@]}" "${extra[@]+"${extra[@]}"}" "${EXACT_TYPES_FLAGS[@]}")
    else
        case "$(uname -s)" in
        MINGW* | MSYS* | CYGWIN*)
            words=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${host[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics"
                "${extra[@]}" "${EXACT_TYPES_FLAGS[@]}")
            ;;
        *) words=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" -O2 -fPIC "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" "${extra[@]}" "${EXACT_TYPES_FLAGS[@]}") ;;
        esac
    fi
    shared_objects_built words "$@" || return 1
    EXACT_TYPES_OBJECTS=("${SHARED_OBJECTS[@]}")
    return 0
}

# The split build. The host pass compiles each .cu as C++ with no device code, and each C source as C11. The device
# pass compiles each to LTO-IR for each architecture. EXACT_TYPES_SPLIT_DEVICE_OF holds the device object of each
# host object, under "<arch>|<object>". A link takes the device objects of the objects that it links.
#
# The device link optimizes the whole program at link time, so that the bounds of each job kernel hold the code that
# it calls. It writes <stem>.sm_<arch>.cubin beside the program for each architecture, and the platform loads the one
# of the device. The link needs one setting of -fmad across every object. A caller that sets
# EXACT_TYPES_DEVICE_EXTRA gives those words to the device line and to the sources of its link, such as -fmad=false.
declare -gA EXACT_TYPES_SPLIT_DEVICE_OF

# EXACT_TYPES_ARCHES set to the architectures of the caller's GENCODE, or to that of the part where it sets none
exact_types_split_arches()
{
    EXACT_TYPES_ARCHES=()
    local word
    for word in "${GENCODE[@]+"${GENCODE[@]}"}"; do
        [[ "$word" =~ code=sm_([0-9]+[a-z]?) ]] && EXACT_TYPES_ARCHES+=("${BASH_REMATCH[1]}")
    done
    if [ "${#EXACT_TYPES_ARCHES[@]}" -eq 0 ]; then
        local capability
        capability="$(nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2> /dev/null | head -1 | tr -d ' .')"
        EXACT_TYPES_ARCHES=("${capability:-86}")
    fi
}

# EXACT_TYPES_SPLIT_FLAGS set to the words of the array that $1 names. Each word of nvcc that names a pass, an
# architecture or a standard goes out. What stays is the includes, the defines and the words of the host compiler
exact_types_split_flags()
{
    local -n exact_types_split_given="$1"
    EXACT_TYPES_SPLIT_FLAGS=()
    local index=0
    local count="${#exact_types_split_given[@]}"
    while [ "$index" -lt "$count" ]; do
        local word="${exact_types_split_given[$index]}"
        case "$word" in
        nvcc | */nvcc | -rdc=true | -rdc=false | -dc | -c | -x | cu | c | c++ | -lineinfo | -std=* | -O0 | -O1 | -O2 | -O3 | \
            -arch=* | --expt-relaxed-constexpr | --extended-lambda | -Wno-deprecated-gpu-targets | /std:c11 | -fPIC) ;;
        -gencode | -arch | -Xptxas | -ccbin) index=$((index + 1)) ;;
        -Xcompiler)
            index=$((index + 1))
            local passed="${exact_types_split_given[$index]}"
            # the words of the C standard of a host compile stay with the C sources
            [[ "$passed" == */std:c11* ]] || EXACT_TYPES_SPLIT_FLAGS+=(-Xcompiler "$passed")
            ;;
        *) EXACT_TYPES_SPLIT_FLAGS+=("$word") ;;
        esac
        index=$((index + 1))
    done
}

# exact_types_uncounted WORDS: the words of gcov's counters (PLATFORM_COVERAGE_WORDS of platform.sh) taken out of the
# array that WORDS names, alone or after -Xcompiler. The device pass of a coverage build takes its words through it.
# Its objects reach the device link alone, and so no program runs their host code and none writes their counts
exact_types_uncounted()
{
    local -n exact_types_uncounted_given="$1"
    [ "${#PLATFORM_COVERAGE_WORDS[@]}" -gt 0 ] || return 0
    local kept=()
    local index=0
    local count="${#exact_types_uncounted_given[@]}"
    while [ "$index" -lt "$count" ]; do
        local word="${exact_types_uncounted_given[$index]}"
        local next="${exact_types_uncounted_given[$((index + 1))]-}"
        if [ "$word" = -Xcompiler ] && exact_types_counted_word "$next"; then
            index=$((index + 2))
            continue
        fi
        exact_types_counted_word "$word" || kept+=("$word")
        index=$((index + 1))
    done
    exact_types_uncounted_given=("${kept[@]+"${kept[@]}"}")
}

# 0 where $1 is a word of gcov's counters (PLATFORM_COVERAGE_WORDS), as it is or between the single quotes of nvcc's
# form (platform.sh), else 1
exact_types_counted_word()
{
    local word="$1"
    local counted
    for counted in "${PLATFORM_COVERAGE_WORDS[@]}"; do
        [ "$word" = "$counted" ] || [ "$word" = "'$counted'" ] && return 0
    done
    return 1
}

# exact_types_split_built WORDS SOURCE...: each .cu compiled in both passes with the includes and the defines of the
# array that WORDS names. SHARED_OBJECTS holds the host objects in the order of the sources, as shared_objects_built
# gives them, and EXACT_TYPES_SPLIT_DEVICE_OF their cubins. 0, or 1 where a source did not compile
exact_types_split_built()
{
    local named="$1"
    exact_types_split_flags "$named"
    shift
    [ "$#" -gt 0 ] || { SHARED_OBJECTS=(); return 0; }
    local flags=("${EXACT_TYPES_SPLIT_FLAGS[@]+"${EXACT_TYPES_SPLIT_FLAGS[@]}"}")
    local host=("${HOST_FLAGS[@]+"${HOST_FLAGS[@]}"}")
    local host_words
    case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*)
        host_words=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${host[@]}" -x c++ -Xcompiler "/std:c++20 /Zc:__cplusplus /EHsc /O2" "${flags[@]+"${flags[@]}"}")
        ;;
    *) host_words=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${host[@]}" -x c++ -std=c++20 -O2 -Xcompiler -fPIC "${flags[@]+"${flags[@]}"}") ;;
    esac
    shared_objects_built host_words "$@" || return 1
    local objects=("${SHARED_OBJECTS[@]}")
    exact_types_split_arches
    local arch
    local index
    for arch in "${EXACT_TYPES_ARCHES[@]}"; do
        local device_words=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${host[@]}" -x cu -rdc=true -dlto -std=c++20 -O2 "-arch=sm_$arch" "${flags[@]+"${flags[@]}"}") # NOSONAR: the function it goes to reads it through its name
        exact_types_uncounted device_words
        SHARED_OBJECTS_PHASE=-dc SHARED_OBJECTS_SUFFIX="lto.$SHARED_OBJECTS_EXTENSION" shared_objects_built device_words "$@" || return 1
        for index in "${!objects[@]}"; do
            EXACT_TYPES_SPLIT_DEVICE_OF["$arch|${objects[$index]}"]="${SHARED_OBJECTS[$index]}"
        done
    done
    SHARED_OBJECTS=("${objects[@]}")
    return 0
}

# exact_types_split_device_added WORDS OBJECTS... -- SOURCE...: the device pass of C sources whose host objects the
# caller already built, the source at each place of the objects. The cubins go into EXACT_TYPES_SPLIT_DEVICE_OF under
# those objects. 0, or 1 where a source did not compile
exact_types_split_device_added()
{
    local named="$1"
    exact_types_split_flags "$named"
    shift
    local objects=()
    local argument="${1-}"
    while [ "$#" -gt 0 ] && [ "$argument" != "--" ]; do
        objects+=("$argument")
        shift
        argument="${1-}"
    done
    shift
    local flags=("${EXACT_TYPES_SPLIT_FLAGS[@]+"${EXACT_TYPES_SPLIT_FLAGS[@]}"}")
    local host=("${HOST_FLAGS[@]+"${HOST_FLAGS[@]}"}")
    local saved_objects=("${SHARED_OBJECTS[@]+"${SHARED_OBJECTS[@]}"}")
    exact_types_split_arches
    local arch
    local index
    for arch in "${EXACT_TYPES_ARCHES[@]}"; do
        local device_words=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${host[@]}" -x cu -rdc=true -dlto -std=c++20 -O2 "-arch=sm_$arch" "${flags[@]+"${flags[@]}"}") # NOSONAR: the function it goes to reads it through its name
        exact_types_uncounted device_words
        SHARED_OBJECTS_PHASE=-dc SHARED_OBJECTS_SUFFIX="lto.$SHARED_OBJECTS_EXTENSION" shared_objects_built device_words "$@" || return 1
        for index in "${!objects[@]}"; do
            EXACT_TYPES_SPLIT_DEVICE_OF["$arch|${objects[$index]}"]="${SHARED_OBJECTS[$index]}"
        done
    done
    SHARED_OBJECTS=("${saved_objects[@]+"${saved_objects[@]}"}")
    return 0
}

# exact_types_device_line: exact_types_device_platform with the job interface of tessera (tessera_job.cu). The interface
# of tessera crosses the bytes of a job in and out of the pool of the device. 0, or 1 where a source did not compile
exact_types_device_line()
{
    exact_types_device_platform "$EXACT_TYPES_REPO/includes/compute/tessera/tessera_job.cu"
}

# exact_types_device_platform [SOURCE.cu ...]: the line of MMgr, the cellblock, the device hooks of the platform
# (platform_device.cu) and each .cu of the call, in both passes. The defaults of the device's settings come on the host
# alone. The host pass compiles the line and the cellblock as C11, and each .cu as C++. The device pass compiles all of
# them to cubins, which the link of each program that links the host objects takes. A program with no tessera job, as
# arto is, names no .cu.
#
# The compile takes the caller's HOST_FLAGS and GENCODE, and the caller's EXACT_TYPES_EXTRA where set, such as the
# define that marks a library. EXACT_TYPES_DEVICE_LINE holds the host objects. 0, or 1 where a source did not compile
exact_types_device_platform()
{
    local extra=("${EXACT_TYPES_EXTRA[@]+"${EXACT_TYPES_EXTRA[@]}"}")
    local caller=("${EXACT_TYPES_OBJECTS[@]+"${EXACT_TYPES_OBJECTS[@]}"}")
    exact_types_compile "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_CARCER[@]}" || return 1
    local line_objects=("${EXACT_TYPES_OBJECTS[@]}")
    EXACT_TYPES_OBJECTS=("${caller[@]+"${caller[@]}"}")
    local words=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${extra[@]+"${extra[@]}"}" "${EXACT_TYPES_DEVICE_EXTRA[@]+"${EXACT_TYPES_DEVICE_EXTRA[@]}"}" "${EXACT_TYPES_FLAGS[@]}") # NOSONAR: the function it goes to reads it through its name
    exact_types_split_device_added words "${line_objects[@]}" -- "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_CARCER[@]}" ||
        return 1
    exact_types_split_built words "$PLATFORM_TOP/platform_device.cu" "$@" || return 1
    local device_objects=("${SHARED_OBJECTS[@]}")
    # the defaults of the device's settings, a unit of C on the host alone (platform_device_defaults.c)
    caller=("${EXACT_TYPES_OBJECTS[@]+"${EXACT_TYPES_OBJECTS[@]}"}")
    exact_types_compile "$PLATFORM_TOP/platform_device_defaults.c" || return 1
    line_objects+=("${EXACT_TYPES_OBJECTS[@]}")
    EXACT_TYPES_OBJECTS=("${caller[@]+"${caller[@]}"}")
    EXACT_TYPES_DEVICE_LINE=("${line_objects[@]}" "${device_objects[@]}")
    return 0
}

# exact_types_split_link PROGRAM ITEM...: the program at PROGRAM linked from the items, with no runtime of CUDA. A .cu
# among them compiles in both passes with the caller's EXACT_TYPES_PROGRAM_FLAGS. An object, a library or a word of
# the link goes to the host link as it is. The device link of each architecture takes the cubins of the objects, and
# writes <stem>.sm_<arch>.cubin beside the program. 0, or 1 where a source did not compile or a link failed
exact_types_split_link()
{
    local program="$1"
    shift
    local sources=()
    local items=()
    local item
    for item in "$@"; do
        case "$item" in
        *.cu) sources+=("$item") ;;
        # the static link of Linux with no C library is the host compiler's, and nvcc passes it on through -Xcompiler
        -nostdlib | -static) items+=(-Xcompiler "$item") ;;
        *) items+=("$item") ;;
        esac
    done
    local flags=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${EXACT_TYPES_PROGRAM_FLAGS[@]+"${EXACT_TYPES_PROGRAM_FLAGS[@]}"}" "${EXACT_TYPES_DEVICE_EXTRA[@]+"${EXACT_TYPES_DEVICE_EXTRA[@]}"}" "${EXACT_TYPES_FLAGS[@]}") # NOSONAR: the function it goes to reads it through its name
    exact_types_split_built flags "${sources[@]+"${sources[@]}"}" || return 1
    items=("${SHARED_OBJECTS[@]+"${SHARED_OBJECTS[@]}"}" "${items[@]+"${items[@]}"}")
    local host=("${HOST_FLAGS[@]+"${HOST_FLAGS[@]}"}")
    # the stem of the cubin: the path past the extension of the file name, where the name has one
    local stem="$program"
    local file_name="${program##*/}"
    [[ "$file_name" == *.* ]] && stem="${program%.*}"
    exact_types_split_arches
    local arch
    for arch in "${EXACT_TYPES_ARCHES[@]}"; do
        local cubins=()
        for item in "${items[@]}"; do
            [ -n "${EXACT_TYPES_SPLIT_DEVICE_OF["$arch|$item"]+set}" ] && cubins+=("${EXACT_TYPES_SPLIT_DEVICE_OF["$arch|$item"]}")
        done
        # a program of host code alone has no device code to link, and writes no cubin
        [ "${#cubins[@]}" -eq 0 ] && continue
        nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${host[@]}" -dlink -dlto -cubin "-arch=sm_$arch" -o "$stem.sm_$arch.cubin" "${cubins[@]}" || return 1
    done
    nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${host[@]}" -cudart none -o "$program" "${items[@]}" || return 1
    return 0
}

# exact_types_split_devices_written FILE: each word of EXACT_TYPES_DEVICE_EXTRA into FILE as the line "extra", a tab,
# then the word. Then each device object of EXACT_TYPES_SPLIT_DEVICE_OF, a line each: its key, a tab, then the device
# object. A program that links the objects in another shell reads them back with exact_types_split_devices_read. Its
# device link then has their device code, and its own device code compiles with their words
exact_types_split_devices_written()
{
    local file="$1"
    local word
    local key
    {
        for word in "${EXACT_TYPES_DEVICE_EXTRA[@]+"${EXACT_TYPES_DEVICE_EXTRA[@]}"}"; do
            printf 'extra\t%s\n' "$word"
        done
        for key in "${!EXACT_TYPES_SPLIT_DEVICE_OF[@]}"; do
            printf '%s\t%s\n' "$key" "${EXACT_TYPES_SPLIT_DEVICE_OF["$key"]}"
        done
    } > "$file"
}

# exact_types_split_devices_read FILE: the words and the device objects that exact_types_split_devices_written put in
# FILE, back into EXACT_TYPES_DEVICE_EXTRA and EXACT_TYPES_SPLIT_DEVICE_OF. 0, or 1 where there is no FILE
exact_types_split_devices_read()
{
    local file="$1"
    [ -f "$file" ] || return 1
    EXACT_TYPES_DEVICE_EXTRA=()
    local key
    local value
    while IFS=$'\t' read -r key value; do
        case "$key" in
        "") ;;
        extra) EXACT_TYPES_DEVICE_EXTRA+=("$value") ;;
        *) EXACT_TYPES_SPLIT_DEVICE_OF["$key"]="$value" ;;
        esac
    done < "$file"
    return 0
}

# exact_types_platform_link: what a program of the platform links, compiled by exact_types_compile. PLATFORM_LINK holds
# the objects of the MMgr sources and of the process stage, the pool and the system calls of the platform. It also
# holds the carcer of the pool, then the libraries of the system. The caller's EXACT_TYPES_OBJECTS stay as they were.
# 0, or 1 where a source did not compile
exact_types_platform_link()
{
    local caller=("${EXACT_TYPES_OBJECTS[@]+"${EXACT_TYPES_OBJECTS[@]}"}")
    exact_types_compile "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}" || return 1
    PLATFORM_LINK=("${EXACT_TYPES_OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}")
    EXACT_TYPES_OBJECTS=("${caller[@]+"${caller[@]}"}")
    return 0
}

# exact_types_device_platform_link: what a program of the platform links where nvcc links it with its device link
# (-rdc=true). PLATFORM_LINK holds the objects of exact_types_device_line first. Then it holds the objects of the
# process stage, the pool and the system calls of the platform, and last the libraries of the system. The caller's
# EXACT_TYPES_OBJECTS stay as they were. 0, or 1 where a source did not compile
exact_types_device_platform_link()
{
    exact_types_device_line || return 1
    local caller=("${EXACT_TYPES_OBJECTS[@]+"${EXACT_TYPES_OBJECTS[@]}"}")
    exact_types_compile "${EXACT_TYPES_PLATFORM[@]}" || return 1
    PLATFORM_LINK=("${EXACT_TYPES_DEVICE_LINE[@]}" "${EXACT_TYPES_OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}")
    EXACT_TYPES_OBJECTS=("${caller[@]+"${caller[@]}"}")
    return 0
}

# exact_types_device_program PROGRAM SOURCE...: the program at PROGRAM, a program of the platform that reaches the
# device through platform_device.h, in the split build. The program links no runtime of CUDA. Each C source compiles
# as C11 and each .cu in both passes, with the caller's EXACT_TYPES_PROGRAM_FLAGS where set. A built object or a word of
# the link goes to the host link as it is. 0, or 1 where a source did not compile or a link failed
#
# The call takes the caller's HOST_FLAGS and GENCODE. Where the caller sets no HOST_FLAGS on Windows, the call takes
# the compiler of MSVC that nvcc accepts. Where the caller sets no GENCODE, the call takes the architecture of the part
exact_types_device_program()
{
    local program="$1"
    shift
    case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*)
        if [ -z "${HOST_FLAGS[*]+set}" ] || [ -z "${HOST_FLAGS[*]}" ]; then
            local msvc
            msvc="$(toolchain_folder msvc cl)"
            [ -n "$msvc" ] || { echo "  no host compiler nvcc accepts on this platform was found."; return 1; }
            HOST_FLAGS=(-ccbin "$msvc" -Xcompiler /Zc:preprocessor)
        fi
        ;;
    *) ;;
    esac
    exact_types_device_platform_link || return 1
    local c_sources=()
    local items=()
    local source
    for source in "$@"; do
        case "$source" in
        *.c) c_sources+=("$source") ;;
        *) items+=("$source") ;;
        esac
    done
    local caller=("${EXACT_TYPES_OBJECTS[@]+"${EXACT_TYPES_OBJECTS[@]}"}")
    local extra=("${EXACT_TYPES_EXTRA[@]+"${EXACT_TYPES_EXTRA[@]}"}")
    local objects=()
    if [ "${#c_sources[@]}" -gt 0 ]; then
        EXACT_TYPES_EXTRA=("${extra[@]+"${extra[@]}"}" "${EXACT_TYPES_PROGRAM_FLAGS[@]+"${EXACT_TYPES_PROGRAM_FLAGS[@]}"}")
        exact_types_compile "${c_sources[@]}"
        local compiled=$?
        EXACT_TYPES_EXTRA=("${extra[@]+"${extra[@]}"}")
        [ "$compiled" -eq 0 ] || return 1
        objects=("${EXACT_TYPES_OBJECTS[@]}")
    fi
    EXACT_TYPES_OBJECTS=("${caller[@]+"${caller[@]}"}")
    exact_types_split_link "$program" "${items[@]+"${items[@]}"}" "${objects[@]+"${objects[@]}"}" "${PLATFORM_LINK[@]}"
}
