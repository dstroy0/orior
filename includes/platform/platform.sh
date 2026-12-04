# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# platform.sh, sourced by a build script: the files of the platform, which hold every call into the system. The
# folder windows holds the calls of Windows. The folder posix holds the calls that the POSIX systems share. Under it, a
# folder for each of those systems holds the calls of that system alone. Each file compiles to nothing on a system that
# is not its own. Thus a build names the files of every system.
#
#     source includes/platform/platform.sh
PLATFORM_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# The toolchains that a build runs, as this tree's imp finds them: the CUDA toolkit's programs, off the PATH too
source "$PLATFORM_TOP/../../ui/cli/toolchain_where.sh"

# `platform_device_choice "$@"` reads where a script's run goes from its words: --host, or --device, which is also
# the choice of no word. PLATFORM_RUN_HOST is 1 for the host. A host run leaves out each program that measures the
# device. A device run starts them, and each says to run with --host where the machine has no device
platform_device_choice()
{
    PLATFORM_RUN_HOST=0
    local word
    for word in "$@"; do
        case "$word" in
            --host) PLATFORM_RUN_HOST=1 ;;
            --device) PLATFORM_RUN_HOST=0 ;;
            *) ;;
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
    "$PLATFORM_TOP/../mmgr/src/config/mmgr_string_shim.c") ;;
*) PLATFORM_LINUX_PROGRAM=() ;;
esac
# The words that compile a program of Linux with no C library, as ui/cli/build.sh compiles one. No math call sets
# errno. An atomic on aarch64 is the processor's own instruction, with no call into libgcc. C++ compiles with no
# exceptions: nothing throws, and the unwind of an exception is a call into the runtime of C++
PLATFORM_LINUX_WORDS=()
PLATFORM_LINUX_LINK=()
case "$(uname -s)" in
Linux)
    PLATFORM_LINUX_WORDS=(-fno-math-errno -fno-exceptions)
    case "$(uname -m)" in
    aarch64) PLATFORM_LINUX_WORDS+=(-mno-outline-atomics) ;;
    *) ;;
    esac
    PLATFORM_LINUX_LINK=(-nostdlib -static)
    ;;
*) ;;
esac
# ORIOR_COVERAGE=1 builds a suite of the host for the scan's coverage, as ui/cli/build.sh builds the CLI for it.
# Clang compiles the suite, because the counters of GCC call into libgcov, which needs the C library. Each source
# takes the counters of gcov. A program of Linux links linux_gcov.o, the tree's runtime of the counters of clang.
# The runtime compiles here with no counters of its own, into a file of its own name, then takes its place.
#
# The runtime compiles as a program with no C library. Clang at -O2 can turn a loop that counts the bytes of a text
# into a call to strlen. The word below stops that, and the link then needs no strlen
PLATFORM_COVERAGE_WORDS=()
PLATFORM_GCOV=()
if [ -n "${ORIOR_COVERAGE:-}" ]; then
    CC="${CC:-clang}"
    PLATFORM_COVERAGE_WORDS=(--coverage -fprofile-update=atomic)
    if [ "$(uname -s)" = "Linux" ]; then
        platform_gcov="$PLATFORM_TOP/../../build/coverage_runtime/$(uname -m)/linux_gcov.o"
        mkdir -p "$(dirname "$platform_gcov")"
        "$CC" -std=c11 -O2 -ffreestanding -c "${PLATFORM_LINUX_WORDS[@]}" -I "$PLATFORM_TOP/../embedded_types/include" \
            -o "$platform_gcov.$$" "$PLATFORM_TOP/posix/linux/linux_gcov.c" && mv -f "$platform_gcov.$$" "$platform_gcov"
        PLATFORM_GCOV=("$platform_gcov")
        unset platform_gcov
    fi
fi
# The same words for the host compiler that nvcc runs, each one passed to it through -Xcompiler. An nvcc line that
# compiles host code takes them, and its atomics and its math call into no library
PLATFORM_LINUX_NVCC_WORDS=()
for platform_word in "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}"; do
    PLATFORM_LINUX_NVCC_WORDS+=(-Xcompiler "$platform_word")
done
unset platform_word

# the run of the qry writer: its shared memory, its file and its clock
PLATFORM_QRY_RUN=("$PLATFORM_TOP/windows/windows_qry_run.c" "$PLATFORM_TOP/posix/posix_qry_run.c")

# the programs that a program starts and holds: their pipes, their jobs or groups, their ends and their processor time
PLATFORM_PROGRAMS=("$PLATFORM_TOP/windows/platform_windows_programs.c" "$PLATFORM_TOP/posix/platform_posix_programs.c"
    "$PLATFORM_TOP/posix/linux/platform_linux_programs.c" "$PLATFORM_TOP/posix/macos/platform_macos_programs.c")

# the probe of the lstar interface: its fault rule, over the programs of the platform
PLATFORM_PROBE=("$PLATFORM_TOP/windows/windows_probe.c" "$PLATFORM_TOP/posix/posix_probe.c" "${PLATFORM_PROGRAMS[@]}")

# tessera_run: a job's records and its parent's life, over the programs of the platform. A build that links the tessera
# client takes the programs with the client, and the files of tessera_run's own alone
PLATFORM_TESSERA_RUN_OWN=("$PLATFORM_TOP/windows/windows_tessera_run.c" "$PLATFORM_TOP/posix/posix_tessera_run.c")
PLATFORM_TESSERA_RUN=("${PLATFORM_TESSERA_RUN_OWN[@]}" "${PLATFORM_PROGRAMS[@]}")
