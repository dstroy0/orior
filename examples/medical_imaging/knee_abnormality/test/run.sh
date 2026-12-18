#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds knee_period through knee_period.sh, and does not run it. The build is one check.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HERE="$(cd "$TEST/.." && pwd)"
FAILED=0
if bash "$HERE/knee_period.sh"; then
    echo "  ok   knee_period builds"
else
    echo "  FAIL knee_period does not build"
    FAILED=1
fi
echo "  knee builds: 1 checks, $FAILED failed"
[ "$FAILED" -eq 0 ]
