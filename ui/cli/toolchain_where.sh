#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

# toolchain_where.sh, sourced by a script. `toolchain_where <tool> [program]` prints the path of a tool's program as
# this tree's imp finds it, with `imp file toolchains where`. That is by the folder that the reader chose for the tool,
# the PATH, then the folders that includes/develop/toolchains/toolchains.json names. A script so runs a toolchain that is on the machine
# and not on the PATH, as CUDA is in /usr/local/cuda. Where imp finds none, the call says how to give the folder and
# returns 1. Where this tree has no imp built, the call says how to build it and returns 1
#
#     source ui/cli/toolchain_where.sh
#     NVDISASM="$(toolchain_where cuda nvdisasm)" || exit 1

TOOLCHAIN_WHERE_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

# The imp of this tree for this machine, as ui/cli/build.sh names it. Where the tree has none yet, ui/cli/build.sh
# builds it first, its output on stderr, which leaves stdout to the path
toolchain_where_imp()
{
    local found
    found="$(toolchain_where_built)"
    if [ -z "$found" ]; then
        # Scripts that start together share one build. The first to make the folder holds the lock, which
        # utils/tools/toolchain_where.py makes the same way. A script that waited finds the imp that the first built
        (
            local lock="$TOOLCHAIN_WHERE_TOP/build/cli/imp_building"
            mkdir -p "$TOOLCHAIN_WHERE_TOP/build/cli"
            until mkdir "$lock" 2> /dev/null; do
                sleep 1
            done
            trap 'rmdir "$lock"' EXIT
            if [ -z "$(toolchain_where_built)" ]; then
                "$BASH" "$TOOLCHAIN_WHERE_TOP/ui/cli/build.sh" < /dev/null >&2
            fi
        )
        found="$(toolchain_where_built)"
    fi
    if [ -z "$found" ]; then
        echo "  ui/cli/build.sh built no imp for this machine" >&2
        return 1
    fi
    printf '%s\n' "$found"
}

# The plain build's imp of this tree for this machine, or nothing. The lookup takes no imp of a coverage or a
# sanitizer build. Such a build can be older than the tree, and its imp can lack a word that the lookup asks
toolchain_where_built()
{
    local host suffix=""
    case "$(uname -s)" in
        MINGW* | MSYS* | CYGWIN*)
            host="x86_64-pc-windows-msvc"
            suffix=".exe"
            ;;
        Darwin) host="$(uname -m)-apple-darwin" ;;
        *) host="$(uname -m)-unknown-linux-gnu" ;;
    esac
    local name
    name="$(awk -F'\t' '$1 == "cli" { print $2 }' "$TOOLCHAIN_WHERE_TOP/bin_names.tsv")"
    local plain="$TOOLCHAIN_WHERE_TOP/build/cli/$host/$name$suffix"
    if [ -x "$plain" ]; then
        printf '%s\n' "$plain"
    fi
}

toolchain_where()
{
    local imp
    imp="$(toolchain_where_imp)" || return 1
    if ! "$imp" file toolchains where "$@"; then
        echo "  harness.py doctor names each toolchain that is missing, and how to get it" >&2
        return 1
    fi
}

# `toolchain_folder <tool> [program]` prints the folder of that program, in the form of this shell's paths. On Windows
# imp answers with a path of Windows, which the shell of Git takes as /c/... where cygpath writes it so
toolchain_folder()
{
    local found
    found="$(toolchain_where "$@")" || return 1
    case "$(uname -s)" in
        MINGW* | MSYS* | CYGWIN*) found="$(cygpath -u "$found")" ;;
        *) ;;
    esac
    dirname "$found"
}

# Each program of the CUDA toolkit that imp finds, as a function of its own name that runs it. A script can run nvcc,
# check it with command -v, or put it first in a list of words. It then reaches the toolkit off the PATH too. The
# functions go to each script that this one starts. A program that imp does not find gets no function, and a script's
# own check of it finds none. One answer of imp serves a script and the scripts it starts
if [ -z "${TOOLCHAIN_CUDA_READ:-}" ]; then
    export TOOLCHAIN_CUDA_READ=1
    if TOOLCHAIN_NVCC="$(toolchain_where cuda nvcc 2> /dev/null)"; then
        export TOOLCHAIN_NVCC
        nvcc() { "$TOOLCHAIN_NVCC" "$@"; }
        export -f nvcc
    fi
    if TOOLCHAIN_NVDISASM="$(toolchain_where cuda nvdisasm 2> /dev/null)"; then
        export TOOLCHAIN_NVDISASM
        nvdisasm() { "$TOOLCHAIN_NVDISASM" "$@"; }
        export -f nvdisasm
    fi
    if TOOLCHAIN_CUOBJDUMP="$(toolchain_where cuda cuobjdump 2> /dev/null)"; then
        export TOOLCHAIN_CUOBJDUMP
        cuobjdump() { "$TOOLCHAIN_CUOBJDUMP" "$@"; }
        export -f cuobjdump
    fi
    if TOOLCHAIN_PTXAS="$(toolchain_where cuda ptxas 2> /dev/null)"; then
        export TOOLCHAIN_PTXAS
        ptxas() { "$TOOLCHAIN_PTXAS" "$@"; }
        export -f ptxas
    fi
fi
