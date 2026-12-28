#!/usr/bin/env sh
# Builds the C engine and runs the graders. One command, from a fresh clone, no arguments.
#
#     utils/maint/engine/build_engine.sh              configure, build, grade
#     utils/maint/engine/build_engine.sh --build-only configure and build, run nothing
#
# Needs cmake and a C11 compiler on PATH. No network, no submodule, no generator
# run first. The engine links no library outside the C standard headers. There is nothing to
# install before this works.
#
# Output lands in build/engine_c/ and is never read back by anything; delete it freely.

set -eu

here=$(dirname "$0")
root=$(cd "$here/../../.." && pwd)
src="$root/src/cu"
build="$root/build/engine_c"

run_graders=1
if [ "${1:-}" = "--build-only" ]; then
    run_graders=0
fi

if ! command -v cmake >/dev/null 2>&1; then
    echo "cmake is not on PATH. Install it, or build the engine by hand from $src." >&2
    exit 1
fi

# A MACHINE WITH A GPU RENDERS ON IT. That default takes two things that a stock configure does
# not do.
#
# The Visual Studio generator compiles .cu only where the CUDA toolkit installed its MSBuild
# integration, which a normal toolkit install often skips. CMake then stops with "No CUDA toolset
# found". Ninja needs no integration, and the script uses it wherever it is there.
#
# And nvcc is often not on PATH, even where the toolkit is there. The imp of this tree finds it in the
# folders that deps/tabvla/includes/develop/toolchains/toolchains.json names, and that folder goes on PATH for the configure. Without
# this, the build silently leaves out the device arm, and the renderer falls back to the host on a
# machine that has a card.
source "$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)/utils/tools/toolchain_where.sh"
if [ -z "${CUDA_PATH:-}" ] && [ -n "${TOOLCHAIN_NVCC:-}" ]; then
    # CMake finds the compiler on the PATH, and the folder of the one that this tree's imp finds goes first there
    PATH="$(dirname "$TOOLCHAIN_NVCC"):$PATH"
    export PATH
fi

generator=""
if command -v ninja >/dev/null 2>&1; then
    generator="-G Ninja"
fi

# MSVC NEEDS ITS ENVIRONMENT, AND NINJA DOES NOT SUPPLY ONE. CMake finds cl.exe through vswhere,
# even where it is absent from PATH. A configure here succeeds, and each compile then fails on
# "Cannot open include file: 'stddef.h'". The reason: vcvars sets INCLUDE and LIB, and this shell did
# not run it. The Visual Studio generator imports them itself; Ninja does not.
#
# Caught here and named. Otherwise the failure is a compiler error about a standard header, which
# reads as a broken toolchain and not as an absent environment.
#
# A name for the compiler fixes it, and a test for one is not enough. CMake prefers cl.exe on Windows,
# even where gcc sits on PATH. A check that merely finds gcc passes, and the build still goes to an
# MSVC that cannot see its own headers.
compiler=""
case "$(uname -s 2>/dev/null)" in
    MINGW*|MSYS*|CYGWIN*)
        if [ -z "${INCLUDE:-}" ]; then
            for candidate in gcc clang cc; do
                if command -v "$candidate" >/dev/null 2>&1; then
                    compiler="-DCMAKE_C_COMPILER=$candidate"
                    echo "[*] no MSVC environment here. The build is pinned to $candidate."
                    echo "    For an MSVC build run utils/maint/engine/build_engine.ps1 from PowerShell,"
                    echo "    which imports vcvars, or run this from a Developer Command Prompt."
                    break
                fi
            done
            if [ -z "$compiler" ]; then
                echo "No C compiler this shell can drive." >&2
                echo "  MSVC is installed but its environment is not imported here. Cl.exe" >&2
                echo "  fails to find stddef.h, and no gcc or clang is on PATH either." >&2
                echo "  Run utils/maint/engine/build_engine.ps1 from PowerShell, or run this from a" >&2
                echo "  Developer Command Prompt, or install gcc." >&2
                exit 1
            fi
        fi
        ;;
esac

# A cache that names another compiler makes the configure fail outright. The build tree is the output
# of a generator, and the header of this script says to delete it freely. To remove the two files of the CMake
# toolchain key is cheaper than a puzzle for a reader about why a rerun errors.
if [ -n "$compiler" ] && [ -f "$build/CMakeCache.txt" ]; then
    if ! grep -q "CMAKE_C_COMPILER:.*${compiler#-DCMAKE_C_COMPILER=}" "$build/CMakeCache.txt"; then
        echo "[*] cached toolchain differs, reconfiguring from scratch"
        rm -f "$build/CMakeCache.txt"
        rm -rf "$build/CMakeFiles"
    fi
fi

# The compiler nvcc drives a host compiler, and cannot run without one. On Windows that host compiler
# is MSVC, and it reaches PATH through vcvars, which this shell does not run. Here nvcc is present and
# unusable. A detect now, with a skip of CUDA, is better than a failed configure. A failed configure
# builds nothing, and a skip builds the host arms and names what it skipped.
#
# The host compiler of nvcc depends on the platform, and the wrong test passes on Windows. Git Bash
# carries gcc, and nvcc there requires cl.exe. With gcc, the configure gets as far as "Cannot find
# compiler 'cl.exe' in PATH" before it fails. Cl.exe on PATH is not enough either. Without the
# INCLUDE of vcvars, the host build above stays on gcc. A CUDA configure beside it then links the
# objects of nvcc with the tools of gcc, which fails.
want_cuda=0
if command -v nvcc >/dev/null 2>&1; then
    case "$(uname -s 2>/dev/null)" in
        MINGW*|MSYS*|CYGWIN*)
            if command -v cl.exe >/dev/null 2>&1 && [ -n "${INCLUDE:-}" ]; then
                want_cuda=1
            fi
            ;;
        *)
            if command -v cc >/dev/null 2>&1 || command -v gcc >/dev/null 2>&1; then
                want_cuda=1
            fi
            ;;
    esac
fi

# A CUDA configure on Windows links with MSVC's linker and resource compiler, and CMake finds neither
# by name here. The link.exe on PATH is the coreutils link of the shell, and the first windres on PATH
# belongs to another toolchain. The script names both: the linker beside cl.exe, and the rc.exe of the
# Windows SDK as the imp of this tree finds it.
msvc_tools=()
if [ "$want_cuda" -eq 1 ]; then
    case "$(uname -s 2>/dev/null)" in
        MINGW*|MSYS*|CYGWIN*)
            linker="$(toolchain_folder msvc cl)/link.exe"
            resources="$(toolchain_where winsdk rc)"
            if [ ! -f "$linker" ] || [ -z "$resources" ]; then
                echo "No MSVC linker beside cl.exe, or no rc.exe, for the device arm." >&2
                exit 1
            fi
            msvc_tools=("-DCMAKE_LINKER=$(cygpath -m "$linker")" "-DCMAKE_RC_COMPILER=$(cygpath -m "$resources")")
            ;;
    esac
fi

echo "[*] configuring $src"
if [ "$want_cuda" -eq 1 ]; then
    echo "[*] nvcc and a host compiler found, the device arm will be compiled in"
elif command -v nvcc >/dev/null 2>&1; then
    echo "[*] nvcc found but no host compiler on PATH. CUDA is skipped here."
    echo "    On Windows run utils/maint/engine/build_engine.ps1 instead; it imports the MSVC"
    echo "    environment nvcc needs and compiles the device arm."
else
    echo "[*] no nvcc, host arms only"
fi

# Unquoted: empty must expand to no argument and not to an empty one.
# shellcheck disable=SC2086
if [ "$want_cuda" -eq 1 ]; then
    cmake -S "$src" -B "$build" $generator $compiler "${msvc_tools[@]}" -DCMAKE_BUILD_TYPE=Release >/dev/null
else
    # a CUDA compiler in the cache of an earlier configure enables CUDA all the same, and the script
    # lets it go
    cmake -S "$src" -B "$build" $generator $compiler -DCMAKE_BUILD_TYPE=Release -UCMAKE_CUDA_COMPILER \
        -DCMAKE_DISABLE_FIND_PACKAGE_CUDAToolkit=ON -DORIOR_SKIP_CUDA=ON >/dev/null
fi

# NAMED TARGETS AND NOT THE DEFAULT ALL. One bench in this directory does not compile with MSVC, and
# thus a bare `cmake --build` fails on Windows while the engine itself builds fine. Measured
# 2026-09-16 against MSVC 14.44:
#
#     bench_lattice   utils/bench/bench_lattice.c:500 onward needs C99 _Complex arithmetic. MSVC supplies
#                     the types without the operators, and rejects the declarations.
#
# It is older than this script, and is not on the path of the engine. The name here saves a new
# search for it. A reader on Linux also learns that it should work there, and that this script
# simply does not build it.
#
# bench_dispatch WAS ONCE ON THIS LIST for the same reason, and no longer belongs to it. It reached
# CLOCK_MONOTONIC because its cycle counter gate tested __x86_64__ alone. GCC and Clang define it and
# MSVC never does, and thus each MSVC build went to a POSIX substitute. The gate now carries the MSVC
# definition, and the driver builds and runs here.
#
# orior_steer and orior_steer_arms WERE ONCE ON THIS LIST, and no longer exist. Both folded into
# orior_kernel, the whole engine in one translation unit.
echo "[*] building"
for target in orior_kernel orior_kernel_counted orior_raster orior_render \
              orior_exact_portable orior_host shift_agreement_host \
              test_steer test_adversarial test_arm_agreement bench_steer_arms bench_raster \
              bench_exact_arms bench_exact bench_dispatch bench_coherence \
              bench_scaling_reads bench_scaling_cycles; do
    if ! cmake --build "$build" --target "$target" >/dev/null 2>&1; then
        echo "[!] target $target did not build" >&2
        exit 1
    fi
done

# A multi-config generator puts binaries under a per-config directory, and a single-config one does
# not. A question to the filesystem is shorter than a question to cmake about its generator.
if [ -d "$build/Debug" ]; then
    bin="$build/Debug"
else
    bin="$build"
fi

echo "[+] built into $bin"

if [ "$run_graders" -eq 0 ]; then
    exit 0
fi

# Each grader returns non-zero on a failed check. The loop below reports the first one that fails
# and stops. It does not print a wall of output and exit zero.
failed=0
for grader in test_steer test_adversarial test_arm_agreement bench_steer_arms bench_raster bench_exact_arms; do
    exe="$bin/$grader"
    [ -f "$exe" ] || exe="$bin/$grader.exe"
    if [ ! -f "$exe" ]; then
        echo "[!] $grader was not built" >&2
        failed=$((failed + 1))
        continue
    fi

    echo ""
    echo "[*] $grader"
    if ! (cd "$bin" && "$exe"); then
        echo "[!] $grader reported a failure" >&2
        failed=$((failed + 1))
    fi
done

echo ""
if [ "$failed" -ne 0 ]; then
    echo "[!] $failed grader(s) failed"
    echo "  engine c test exit 1"
    exit 1
fi
echo "[+] all graders passed"
echo "  engine c test exit 0"
