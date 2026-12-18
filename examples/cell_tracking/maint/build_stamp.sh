#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

# The engine is the repository's own, at src/cu/engine: every build reads it there, and a tree without it fails
# here, before anything compiles
ENGINE="$(cd "$TOP/.." && pwd)/src/cu/engine"

# the top of the repository TOP is in, where every build goes under build/; TOP itself where git gives none
BUILD_ROOT="$(git -C "$TOP" rev-parse --show-toplevel 2> /dev/null)"
[ -n "$BUILD_ROOT" ] || BUILD_ROOT="$TOP"
if [ ! -f "$ENGINE/engine_config.h" ]; then
    echo "  build failed: no engine at $ENGINE"
    exit 1
fi

# This tree's imp finds the nvcc and the host compiler (ui/cli/toolchain_where.sh). Where imp finds none, no function
# of that name exists, and a build's own check of the compiler finds none
source "$ENGINE/../../../ui/cli/toolchain_where.sh"

# The folder of a path that a build names. Paths under engine/, c/, cu/, sims/ and ../includes/ are the repository's.
# They start at its src folder, as the build of the engine reads them. Each other path is the project's
build_path()
{
    local path="$1"
    case "$path" in
        engine/*) printf '%s\n' "$ENGINE/${path#engine/}" ;;
        c/* | cu/* | sims/* | ../includes/*) printf '%s\n' "$ENGINE/../../$path" ;;
        *) printf '%s\n' "$TOP/$path" ;;
    esac
}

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
    echo "  published $FINAL/$(basename "$artifact")"
}
