#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Runs the checks that the scripts of the blob viewers hold for themselves. Host work, no device
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PYTHON="$(command -v python || command -v python3)"
"$PYTHON" -I "$TEST/blob_viz_tools/checks_test.py" "$@" < /dev/null
