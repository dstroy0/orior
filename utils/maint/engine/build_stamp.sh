#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational

# The engine is orior's src/cu/engine, found from this file's own place. A build in orior and a project
# that takes orior as a submodule and sources this file read the same engine. Without it the build fails here,
# before anything compiles
ENGINE="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)/src/cu/engine"
if [ ! -f "$ENGINE/engine_config.h" ]; then
    echo "  build failed: no engine at $ENGINE (git submodule update --init orior)"
    exit 1
fi

# The top of the repository that TOP is in, where every build goes under build/. A project that takes orior as a
# submodule has its own top. Where git gives none, TOP itself
BUILD_ROOT="$(git -C "$TOP" rev-parse --show-toplevel 2> /dev/null)"
[ -n "$BUILD_ROOT" ] || BUILD_ROOT="$TOP"

# The folder of a path that a build names. Paths under engine/, c/, cu/, sims/ and ../includes/ are orior's. They
# start at its src folder, as the build of the engine reads them. Each other path is the project's
build_path()
{
    case "$1" in
        engine/*) printf '%s\n' "$ENGINE/${1#engine/}" ;;
        c/* | cu/* | sims/* | ../includes/*) printf '%s\n' "$ENGINE/../../$1" ;;
        *) printf '%s\n' "$TOP/$1" ;;
    esac
}

# The compile cache (utils/maint/engine/compile_cache.py). The nvcc below compiles each source into COMPILE_CACHE_DIR
# once for its flags. A later build links that object until the source or a file that its compile read is newer. The
# key names the roots of this project and of the engine, and this file takes it once. COMPILE_CACHE=0 turns it off.
#
# This tree's imp finds the nvcc (ui/cli/toolchain_where.sh), and a CUDA toolchain off the PATH builds. Where imp
# finds none, no function of that name exists, and a build's own check of nvcc finds none
source "$ENGINE/../../../ui/cli/toolchain_where.sh"
COMPILE_CACHE_NVCC="${TOOLCHAIN_NVCC:-}"
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) COMPILE_CACHE_PYTHON="$(type -P python 2> /dev/null)" ;;
    *) COMPILE_CACHE_PYTHON="$(type -P python3 2> /dev/null)" ;;
esac
if [ "${COMPILE_CACHE:-1}" != 0 ] && [ -n "$COMPILE_CACHE_NVCC" ] && [ -n "$COMPILE_CACHE_PYTHON" ]; then
    COMPILE_CACHE_SCRIPT="$ENGINE/../../../utils/maint/engine/compile_cache.py"
    export COMPILE_CACHE_DIR="${COMPILE_CACHE_DIR:-$BUILD_ROOT/build/compile_cache}"
    export COMPILE_CACHE_KEY
    COMPILE_CACHE_KEY="$("$COMPILE_CACHE_PYTHON" "$COMPILE_CACHE_SCRIPT" key "$TOP" "$ENGINE/../../..")" || COMPILE_CACHE_KEY=""
    nvcc()
    {
        "$COMPILE_CACHE_PYTHON" "$COMPILE_CACHE_SCRIPT" nvcc "$COMPILE_CACHE_NVCC" "$@"
    }
fi

# The host compiler of a program for the host (CYCLE_RECORD_HOST_C=1). On Windows that is nvcc, which takes the folder
# of MSVC as CYCLE_HOST_CCBIN. This file finds the folder as the suites find it
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        if [ -z "${CYCLE_HOST_CCBIN:-}" ]; then
            CYCLE_HOST_CCBIN="$(ls -d "/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC"/*/bin/Hostx64/x64 2> /dev/null | tail -1)"
            if [ -z "$CYCLE_HOST_CCBIN" ]; then
                CYCLE_HOST_CCBIN="$(ls -d "/c/Program Files/Microsoft Visual Studio"/*/*/VC/Tools/MSVC/*/bin/Hostx64/x64 2> /dev/null | tail -1)"
            fi
            if [ -n "$CYCLE_HOST_CCBIN" ]; then
                CYCLE_HOST_CCBIN="$(cygpath -w "$CYCLE_HOST_CCBIN")"
            fi
        fi
        export CYCLE_HOST_CCBIN
        ;;
esac

build_stamp()
{
    local label="$1"
    if [ -n "${BUILD_OUT:-}" ]; then
        OUT="$BUILD_OUT"
        FINAL="$BUILD_OUT"
        mkdir -p "$OUT"
        return 0
    fi
    FINAL="$BUILD_ROOT/build"
    mkdir -p "$FINAL"
    find "$FINAL" -mindepth 1 -maxdepth 1 -type d \
        -name '[0-9][0-9][0-9][0-9][0-9][0-9][0-9][0-9]_[0-9][0-9][0-9][0-9][0-9][0-9]_*' \
        -mmin +1440 -exec rm -rf {} +
    OUT="$FINAL/$(date +%Y%m%d_%H%M%S)_$label"
    mkdir -p "$OUT"
    echo "  build directory: $OUT"
}

build_publish()
{
    local artifact="$1"
    [ "$FINAL" = "$OUT" ] && return 0
    cp -f "$artifact" "$FINAL/" || { echo "  build failed: could not copy $artifact to $FINAL (is it running?)"; return 1; }
    # The cubins of the device code of the artifact go with it, one for each architecture. The platform loads them from
    # beside it. The stem of each is the path past the extension of the file name, where the name has one
    local stem="$artifact"
    local file_name="${artifact##*/}"
    [[ "$file_name" == *.* ]] && stem="${artifact%.*}"
    local cubin
    for cubin in "$stem".sm_*.cubin; do
        [ -f "$cubin" ] || continue
        cp -f "$cubin" "$FINAL/" || { echo "  build failed: could not copy $cubin to $FINAL"; return 1; }
    done
    echo "  published $FINAL/$(basename "$artifact")"
}
