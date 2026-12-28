#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational

# toolchain_where.sh, sourced by a script. `toolchain_where <tool> [program]` prints the path of a tool's program. It
# looks on the PATH first, then in the folders of toolchain_folders.tsv. A script so runs a toolchain that is on the
# machine and not on the PATH, as CUDA is in /usr/local/cuda. Where neither has it, the call says so and returns 1.
#
#     source utils/tools/toolchain_where.sh
#     NVDISASM="$(toolchain_where cuda nvdisasm)" || exit 1
TOOLCHAIN_WHERE_TABLE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/toolchain_folders.tsv"
case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*) TOOLCHAIN_WHERE_SYSTEM=windows ;;
    Darwin) TOOLCHAIN_WHERE_SYSTEM=macos ;;
    *) TOOLCHAIN_WHERE_SYSTEM=linux ;;
esac

toolchain_where()
{
    local tool="$1" program="${2:-}" suffix="" row_tool row_system row_program folder variable found
    [ "$TOOLCHAIN_WHERE_SYSTEM" = windows ] && suffix=.exe
    if [ -z "$program" ]; then
        program="$(awk -F'\t' -v tool="$tool" -v host="$TOOLCHAIN_WHERE_SYSTEM" \
            '$1 == tool && $2 == host { print $3; exit }' "$TOOLCHAIN_WHERE_TABLE" | tr -d '\r')"
        program="${program:-$tool}"
    fi
    if found="$(type -P "$program$suffix" || type -P "$program")"; then
        [ "$TOOLCHAIN_WHERE_SYSTEM" = windows ] && found="$(cygpath -m "$found")"
        printf '%s\n' "$found"
        return 0
    fi
    while IFS=$'\t' read -r row_tool row_system row_program folder; do
        [ "$row_tool" = "$tool" ] && [ "$row_system" = "$TOOLCHAIN_WHERE_SYSTEM" ] || continue
        folder="${folder%$'\r'}"
        if [ "${folder#\$}" != "$folder" ]; then
            variable="${folder%%/*}"
            variable="${variable#\$}"
            [ -n "${!variable:-}" ] || continue
            folder="${!variable}/${folder#*/}"
            [ "$TOOLCHAIN_WHERE_SYSTEM" = windows ] && folder="$(cygpath -m "$folder")"
        fi
        # the newest version, where a star stands for one
        found="$(compgen -G "$folder/$program$suffix" | sort -V | tail -n 1)"
        if [ -n "$found" ]; then
            printf '%s\n' "$found"
            return 0
        fi
    done < "$TOOLCHAIN_WHERE_TABLE"
    echo "  no $program of $tool is on the PATH, or in a folder of utils/tools/toolchain_folders.tsv" >&2
    return 1
}

# `toolchain_folder <tool> [program]` prints the folder of that program, in the form of this shell's paths
toolchain_folder()
{
    local found
    found="$(toolchain_where "$@")" || return 1
    [ "$TOOLCHAIN_WHERE_SYSTEM" = windows ] && found="$(cygpath -u "$found")"
    dirname "$found"
}

# Each program of the CUDA toolkit, as a function of its own name that runs it. A script can run nvcc, check it with
# command -v, or put it first in a list of words. It then reaches the toolkit off the PATH too. The functions go to each
# script that this one starts. A program that is absent gets no function, and a script's own check of it finds none.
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
