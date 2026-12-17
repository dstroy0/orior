#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# The proofs of theory/crossing, the model of the crossings of platform_device.cu. Lake builds them with the theory of
# MMgr and embedded_types under includes/. A theorem that sorry closes passes lake build with a warning alone, and so
# the test fails on each sorry in the theory.
#
#     utils/test/src/platform/crossing_theory_test.sh
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$TEST/../../../.." && pwd)"
THEORY="$TOP/theory/crossing"

STATUS=0
(cd "$THEORY" && lake build) || STATUS=1
if [ "$STATUS" -eq 0 ]; then
    if grep -nwH "sorry" "$THEORY/Crossing.lean" "$THEORY"/Crossing/*.lean; then
        echo "  a proof of theory/crossing is open"
        STATUS=1
    else
        echo "  every proof of theory/crossing is closed"
    fi
else
    echo "  lake build of theory/crossing failed"
fi
echo "  crossing theory test exit $STATUS"
exit "$STATUS"
