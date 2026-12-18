#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds each game theory program of this folder through build_game_theory.sh, and runs none. Each build is one check.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HERE="$(cd "$TEST/.." && pwd)"
CHECKS=0
FAILED=0
for source in "$HERE"/*/*.cu; do
    name="$(basename "$source" .cu)"
    CHECKS=$((CHECKS + 1))
    if BUILD_ONLY=1 bash "$HERE/build_game_theory.sh" "$name"; then
        echo "  ok   $name builds"
    else
        echo "  FAIL $name does not build"
        FAILED=$((FAILED + 1))
    fi
done
echo "  game_theory builds: $CHECKS checks, $FAILED failed"
[ "$FAILED" -eq 0 ]
