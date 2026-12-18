#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds the track driver and cell_shift through their scripts, and runs neither. Each build is one check. The tests
# of the driver's modules have their suites under utils/test/examples.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HERE="$(cd "$TEST/.." && pwd)"
CHECKS=0
FAILED=0
for script in build_driver build_cell_shift; do
    CHECKS=$((CHECKS + 1))
    if bash "$HERE/$script.sh"; then
        echo "  ok   $script builds"
    else
        echo "  FAIL $script does not build"
        FAILED=$((FAILED + 1))
    fi
done
echo "  cell_tracking builds: $CHECKS checks, $FAILED failed"
[ "$FAILED" -eq 0 ]
