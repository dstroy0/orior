# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# exact_types.sh, sourced by a build script. It holds the C sources of exact_types, of the platform of the program,
# and of the modules of MMgr that they reach. It holds the include folders and the settings that each of them
# compiles with too. A program that links exact_types links all of them. Each source compiles as C11, one at a time, with EXACT_TYPES_FLAGS.
#
#     source includes/exact_types/exact_types.sh
#     cc -std=c11 "${EXACT_TYPES_FLAGS[@]}" -c <source>       for each of "${EXACT_TYPES_SOURCES[@]}"
#     ... the objects ... "${EXACT_TYPES_LIBRARIES[@]}"
#
# EXACT_TYPES_INTEGERS holds the sources of the integers alone, for a script that names its own subset of them.
EXACT_TYPES_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EXACT_TYPES_REPO="$(cd "$EXACT_TYPES_TOP/../.." && pwd)"
source "$EXACT_TYPES_REPO/includes/file_defs/file_defs.sh"

EXACT_TYPES_INTEGERS=("$EXACT_TYPES_TOP"/integers/exact_integer_{add,limbs,multiply,divide,gcd,decimal,hash}.c)
EXACT_TYPES_RECORD=("$EXACT_TYPES_TOP/integers/exact_record/exact_record.c")

# the platform of a library: the pool, the owners, and the calls into the system (platform.sh). The process that loads
# the library runs the process stage, platform_open of platform.h, before its first call into it
EXACT_TYPES_PLATFORM_LIBRARY=("$PLATFORM_TOP/platform_pool.c" "$PLATFORM_TOP/platform_file.c" "${PLATFORM_SYSTEM[@]}")

# the platform of a program: main and the process stage, and the platform of a library. A program that links them
# defines program_main (platform.h) and no main
EXACT_TYPES_PLATFORM=("$PLATFORM_TOP/platform_process.c" "${EXACT_TYPES_PLATFORM_LIBRARY[@]}")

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
*) EXACT_TYPES_LIBRARIES=(-lpthread -ldl) ;;
esac

# what one command of the compiler adds to the sources of a program of the platform. It holds the flags of MMgr and
# of the platform, the line of MMgr, the platform and the cellblock. The libraries of the system come last in it, and
# so it goes after every source of the command. It goes with FILE_DEFS_FORMATS, as FILE_DEFS holds a second copy of
# MMgr
EXACT_TYPES_PLATFORM_PROGRAM=("${FILE_DEFS_MMGR_FLAGS[@]}" -I "$PLATFORM_TOP" "${FILE_DEFS_LINEA[@]}"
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
    case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*)
        words=(nvcc "${host[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics"
            "${extra[@]}" "${EXACT_TYPES_FLAGS[@]}")
        ;;
    *) words=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" -O2 -fPIC "${extra[@]}" "${EXACT_TYPES_FLAGS[@]}") ;;
    esac
    shared_objects_built words "$@" || return 1
    EXACT_TYPES_OBJECTS=("${SHARED_OBJECTS[@]}")
    return 0
}

# exact_types_device_line: the line of MMgr, the cellblock and the device hooks of the platform (platform_device.cu).
# Each compiles as CUDA for both passes of nvcc, as the CUDA guide of MMgr says. A program of the device link of nvcc
# (-rdc=true) links these in place of the C objects of the line and of the cellblock. Its .cu sources then reach the
# tables of MMgr in each pass. The line also holds the job interface of tessera (tessera_job.cu). That interface
# crosses the bytes of a job in and out of the pool of the device.
#
# The compile takes the caller's HOST_FLAGS and GENCODE, and the caller's EXACT_TYPES_EXTRA where set, such as the
# define that marks a library. EXACT_TYPES_DEVICE_LINE holds the objects. 0, or 1 where a source did not compile
exact_types_device_line()
{
    local host=("${HOST_FLAGS[@]+"${HOST_FLAGS[@]}"}")
    local gencode=("${GENCODE[@]+"${GENCODE[@]}"}")
    local extra=("${EXACT_TYPES_EXTRA[@]+"${EXACT_TYPES_EXTRA[@]}"}")
    local words=(nvcc "${host[@]}" -std=c++20 -O2 "${gencode[@]}" -rdc=true -x cu "${extra[@]}" "${EXACT_TYPES_FLAGS[@]}")
    shared_objects_built words "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_CARCER[@]}" \
        "$PLATFORM_TOP/platform_device.cu" \
        "$EXACT_TYPES_REPO/src/cu/engine/runtime/daemon/tessera_job.cu" || return 1
    EXACT_TYPES_DEVICE_LINE=("${SHARED_OBJECTS[@]}")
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

# exact_types_device_program PROGRAM SOURCE...: the program at PROGRAM. It is a program of the platform, and it
# reaches the device through platform_device.h. The call compiles each C source of it with exact_types_compile.
# The compile takes the caller's EXACT_TYPES_PROGRAM_FLAGS where set. nvcc then links them with the objects of
# exact_types_device_platform_link. 0, or 1 where a source did not compile or the program did not link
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
            msvc="$(ls -d "/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC"/*/bin/Hostx64/x64 2> /dev/null | tail -1)"
            [ -n "$msvc" ] || msvc="$(ls -d "/c/Program Files/Microsoft Visual Studio"/*/*/VC/Tools/MSVC/*/bin/Hostx64/x64 2> /dev/null | tail -1)"
            [ -n "$msvc" ] || { echo "  no host compiler nvcc accepts on this platform was found."; return 1; }
            HOST_FLAGS=(-ccbin "$msvc" -Xcompiler /Zc:preprocessor)
        fi
        ;;
    esac
    if [ -z "${GENCODE[*]+set}" ] || [ -z "${GENCODE[*]}" ]; then
        local capability
        capability="$(nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2> /dev/null | head -1 | tr -d ' .')"
        GENCODE=(-gencode "arch=compute_${capability:-86},code=sm_${capability:-86}")
    fi
    exact_types_device_platform_link || return 1
    local caller=("${EXACT_TYPES_OBJECTS[@]+"${EXACT_TYPES_OBJECTS[@]}"}")
    local extra=("${EXACT_TYPES_EXTRA[@]+"${EXACT_TYPES_EXTRA[@]}"}")
    EXACT_TYPES_EXTRA=("${extra[@]+"${extra[@]}"}" "${EXACT_TYPES_PROGRAM_FLAGS[@]+"${EXACT_TYPES_PROGRAM_FLAGS[@]}"}")
    exact_types_compile "$@"
    local compiled=$?
    EXACT_TYPES_EXTRA=("${extra[@]+"${extra[@]}"}")
    [ "$compiled" -eq 0 ] || return 1
    local objects=("${EXACT_TYPES_OBJECTS[@]}")
    EXACT_TYPES_OBJECTS=("${caller[@]+"${caller[@]}"}")
    local host=("${HOST_FLAGS[@]+"${HOST_FLAGS[@]}"}")
    nvcc "${host[@]}" "${FILE_DEFS_LTO_NVCC_LINK[@]}" -rdc=true "${GENCODE[@]}" -o "$program" "${objects[@]}" \
        "${PLATFORM_LINK[@]}" || return 1
    return 0
}
