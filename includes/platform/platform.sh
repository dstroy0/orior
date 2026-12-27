# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# platform.sh, sourced by a build script: the files of the platform, which hold every call into the system. The
# folder windows holds the calls of Windows. The folder posix holds the calls that the POSIX systems share. Under it, a
# folder for each of those systems holds the calls of that system alone. Each file compiles to nothing on a system that
# is not its own. Thus a build names the files of every system.
#
#     source includes/platform/platform.sh
PLATFORM_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# `toolchain_folder <tool> <program>` prints the folder of a program of a toolchain. A build that finds its toolchains
# off the PATH defines the call. Elsewhere this one takes the program from the PATH
if ! declare -F toolchain_folder > /dev/null; then
    toolchain_folder()
    {
        local found
        found="$(command -v "${2:-$1}")" || return 1
        dirname "$found"
    }
fi

# `platform_device_choice "$@"` reads where a script's run goes from its words: --host, or --device, which is also
# the choice of no word. PLATFORM_RUN_HOST is 1 for the host. A host run leaves out each program that measures the
# device. A device run starts them, and each says to run with --host where the machine has no device.
# PLATFORM_WORDS holds the other words, in their order, for a script that reads names
platform_device_choice()
{
    PLATFORM_RUN_HOST=0
    PLATFORM_WORDS=()
    local word
    for word in "$@"; do
        case "$word" in
            --host) PLATFORM_RUN_HOST=1 ;;
            --device) PLATFORM_RUN_HOST=0 ;;
            *) PLATFORM_WORDS+=("$word") ;;
        esac
    done
}

# the calls of the platform into the system, which every program links, and the calls built on them that are the same
# on every system. They take no cell of the pool
PLATFORM_SYSTEM=("$PLATFORM_TOP/windows/platform_windows.c" "$PLATFORM_TOP/posix/platform_posix.c"
    "$PLATFORM_TOP/posix/linux/platform_linux.c" "$PLATFORM_TOP/posix/macos/platform_macos.c"
    "$PLATFORM_TOP/platform_shared.c")

# The calls of Linux into its kernel, each a system call with no C library: files, processes, sockets and the terminal
# (posix_kernel.h). A library links them too. A program also links the entry and the copies of memory below
PLATFORM_LINUX_CALLS=("$PLATFORM_TOP/posix/linux/linux_calls.c" "$PLATFORM_TOP/posix/linux/linux_process_calls.c"
    "$PLATFORM_TOP/posix/linux/linux_socket_calls.c" "$PLATFORM_TOP/posix/linux/linux_terminal_calls.c")
PLATFORM_SYSTEM+=("${PLATFORM_LINUX_CALLS[@]}")

# the same calls on macOS, each the wrapper of libSystem, as Apple keeps no stable interface of system calls
PLATFORM_SYSTEM+=("$PLATFORM_TOP/posix/macos/macos_calls.c")

# Both POSIX systems build these calls of posix_kernel.h on those of the kernel. They are the environment, the search
# along PATH, the walk of the frames, the local time and the address of a host
PLATFORM_SYSTEM+=("$PLATFORM_TOP/posix/posix_kernel_shared.c" "$PLATFORM_TOP/posix/posix_zone.c"
    "$PLATFORM_TOP/posix/posix_resolver.c")

# The entry of a program of Linux, static and with no C library: linux_runtime.c gives the start, the thread storage
# and the image's arrays. MMgr's string shim gives the four calls of memory that a compiler emits. A program of
# another system takes those from its C library, and so the list is empty there: the shim would define them twice
case "$(uname -s)" in
Linux) PLATFORM_LINUX_PROGRAM=("$PLATFORM_TOP/posix/linux/linux_runtime.c"
    "$PLATFORM_TOP/../../deps/mmgr/src/config/mmgr_string_shim.c") ;;
*) PLATFORM_LINUX_PROGRAM=() ;;
esac
# The words that compile a program of Linux with no C library, as each build of a program compiles one. No math call sets
# errno. An atomic on aarch64 is the processor's own instruction, with no call into libgcc. C++ compiles with no
# exceptions: nothing throws, and the unwind of an exception is a call into the runtime of C++. A function has no
# stack protector, which a gcc of a distribution adds by default. Its failure is a call into the C library
PLATFORM_LINUX_WORDS=()
PLATFORM_LINUX_LINK=()
case "$(uname -s)" in
Linux)
    PLATFORM_LINUX_WORDS=(-fno-math-errno -fno-exceptions -fno-stack-protector)
    case "$(uname -m)" in
    aarch64) PLATFORM_LINUX_WORDS+=(-mno-outline-atomics) ;;
    *) ;;
    esac
    PLATFORM_LINUX_LINK=(-nostdlib -static)
    ;;
*) ;;
esac
# ORIOR_COVERAGE=1 gives a program of Linux gcov's counters. GCC's manual gives them this way to a program with no C
# library. Each object puts its gcov information in the section gcov_info and has no constructor of its counters. At
# the end that exit gives, the runtime linux_gcc_gcov.c streams the information. Then the merge-stream of gcov-tool
# adds each stream to the .gcda.
#
# The library libgcov comes after every object of the link, for the one call of it that the runtime makes. Each path
# in a .gcno is absolute, and gcov thus finds each source from any folder. The words of the device pass of nvcc leave
# these out (exact_types.sh). Clang's counters take another runtime (linux_gcov.c). A coverage build here
# thus takes GCC alone.
#
# The functions of MMgr and embedded_types carry no counters: their own suites and scan measure
# them, and the report leaves them out. Every check still runs their code. Their counters made a check of sha256 take
# twelve times its plain time on the Pi 5, and two times without them. A build reaches their sources as
# deps/mmgr and as includes/file_defs/../../deps/mmgr. The filter thus names the folders alone
PLATFORM_COVERAGE_WORDS=()
if [[ -n "${ORIOR_COVERAGE:-}" ]] && [ "$(uname -s)" = Linux ]; then
    if cc --version 2> /dev/null | grep -qi clang; then
        echo "  build failed: a coverage build of Linux takes the counters of GCC, and cc is clang"
        exit 1
    fi
    PLATFORM_COVERAGE_WORDS=(--coverage -fprofile-update=atomic -fprofile-info-section=gcov_info -fprofile-abs-path
        "-fprofile-exclude-files=/mmgr/;/embedded_types/")
    PLATFORM_LINUX_WORDS+=("${PLATFORM_COVERAGE_WORDS[@]}")
    PLATFORM_LINUX_PROGRAM+=("$PLATFORM_TOP/posix/linux/linux_gcc_gcov.c")
    PLATFORM_LINUX_LINK+=(-lgcov)
fi
# The same words for the host compiler that nvcc runs, each one passed to it through -Xcompiler. An nvcc line that
# compiles host code takes them, and its atomics and its math call into no library. The program nvcc runs the host
# compiler through sh, which ends a command at a semicolon. A word that holds one goes between single quotes, which sh
# takes off
PLATFORM_LINUX_NVCC_WORDS=()
for platform_word in "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}"; do
    case "$platform_word" in
    *\;*) PLATFORM_LINUX_NVCC_WORDS+=(-Xcompiler "'$platform_word'") ;;
    *) PLATFORM_LINUX_NVCC_WORDS+=(-Xcompiler "$platform_word") ;;
    esac
done
unset platform_word

# the run of the qry writer: its shared memory, its file and its clock
PLATFORM_QRY_RUN=("$PLATFORM_TOP/windows/windows_qry_run.c" "$PLATFORM_TOP/posix/posix_qry_run.c")

# the programs that a program starts and holds: their pipes, their jobs or groups, their ends and their processor time
PLATFORM_PROGRAMS=("$PLATFORM_TOP/windows/platform_windows_programs.c" "$PLATFORM_TOP/posix/platform_posix_programs.c"
    "$PLATFORM_TOP/posix/linux/platform_linux_programs.c" "$PLATFORM_TOP/posix/macos/platform_macos_programs.c")

# The mount of a tree as a folder, read only (platform_mount.h). Linux serves it through FUSE, and the others refuse
# it. It holds the programs, since Linux starts fusermount3 to mount the folder
PLATFORM_MOUNT=("$PLATFORM_TOP/windows/windows_mount.c" "$PLATFORM_TOP/posix/linux/linux_mount.c"
    "$PLATFORM_TOP/posix/macos/macos_mount.c" "${PLATFORM_PROGRAMS[@]}")

# the probe of the lstar interface: its fault rule, over the programs of the platform
PLATFORM_PROBE=("$PLATFORM_TOP/windows/windows_probe.c" "$PLATFORM_TOP/posix/posix_probe.c" "${PLATFORM_PROGRAMS[@]}")

# tessera_run: a job's records and its parent's life, over the programs of the platform. A build that links the tessera
# client takes the programs with the client, and the files of tessera_run's own alone
PLATFORM_TESSERA_RUN_OWN=("$PLATFORM_TOP/../compute/tessera/windows_tessera_run.c" "$PLATFORM_TOP/../compute/tessera/posix_tessera_run.c")
PLATFORM_TESSERA_RUN=("${PLATFORM_TESSERA_RUN_OWN[@]}" "${PLATFORM_PROGRAMS[@]}")

# the link of a tessera client to the system's daemon: its named pipe or its local socket
PLATFORM_TESSERA_LINK=("$PLATFORM_TOP/../compute/tessera/windows_tessera_link.c" "$PLATFORM_TOP/../compute/tessera/posix_tessera_link.c")

# the measure of the tessera daemon: the processes that it watches, and the system's counters of device memory
PLATFORM_TESSERA_MEASURE=("$PLATFORM_TOP/../compute/tessera/windows_tessera_measure.c" "$PLATFORM_TOP/../compute/tessera/posix_tessera_measure.c")

# the system's side of the tessera daemon: its endpoint, its peers' links, the users of its peers, and the service
PLATFORM_TESSERA_SERVE=("$PLATFORM_TOP/../compute/tessera/windows_tessera_serve.c" "$PLATFORM_TOP/../compute/tessera/posix_tessera_serve.c")
