#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds the record programs of this directory and the two Navier-Stokes reports, and runs none. Each build is one
# check. The zeta programs of exact_zeta/ have their own suite (exact_zeta/test/run.sh).
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HERE="$(cd "$TEST/.." && pwd)"
CHECKS=0
FAILED=0
for script in exact_zeta_arrival exact_zeta_lobes exact_zeta_scaled exact_zeta_spherical exact_zeta_tail \
    exact_zeta_turing exact_navier_stokes/build_exact_navier_stokes; do
    CHECKS=$((CHECKS + 1))
    if BUILD_ONLY=1 bash "$HERE/$script.sh"; then
        echo "  ok   $script builds"
    else
        echo "  FAIL $script does not build"
        FAILED=$((FAILED + 1))
    fi
done
echo "  experimental builds: $CHECKS checks, $FAILED failed"
[ "$FAILED" -eq 0 ]
