#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Runs the tests of the Python scripts of the examples. Host work, no device
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="${BUILD_OUT:-$TEST/../../../../build/python_test}"
PYTHON="$(command -v python || command -v python3)"
FAILED=0
"$PYTHON" -I "$TEST/blob_viz_tools/viewers_test.py" "$OUT/viewers" < /dev/null || FAILED=1
"$PYTHON" -I "$TEST/cell_tracking/score_submission_test.py" < /dev/null || FAILED=1
exit "$FAILED"
