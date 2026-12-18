#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds each Navier-Stokes driver through run.sh on its own cfg, and runs none. Each build is one check.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HERE="$(cd "$TEST/.." && pwd)"
CHECKS=0
FAILED=0
for program in core_rule matching_rule core_radius core_tangent; do
    CHECKS=$((CHECKS + 1))
    if BUILD_ONLY=1 bash "$HERE/run.sh" "$program" "$HERE/cfg/$program.cfg"; then
        echo "  ok   $program builds"
    else
        echo "  FAIL $program does not build"
        FAILED=$((FAILED + 1))
    fi
done
echo "  navier_stokes builds: $CHECKS checks, $FAILED failed"
[ "$FAILED" -eq 0 ]
