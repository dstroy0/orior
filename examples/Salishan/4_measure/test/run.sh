#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds each record program of this folder through its script, and runs none. Each build is one check.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HERE="$(cd "$TEST/.." && pwd)"
CHECKS=0
FAILED=0
for script in gold_readings lexical_suffix_origins reduplication_glottalization subgrouping; do
    CHECKS=$((CHECKS + 1))
    if BUILD_ONLY=1 bash "$HERE/$script.sh"; then
        echo "  ok   $script builds"
    else
        echo "  FAIL $script does not build"
        FAILED=$((FAILED + 1))
    fi
done
echo "  salishan builds: $CHECKS checks, $FAILED failed"
[ "$FAILED" -eq 0 ]
