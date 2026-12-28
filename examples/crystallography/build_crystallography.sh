#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds one example of this directory with the instruments that it calls, into build/crystallography. Then it runs
# the example with the arguments that follow its name (host_example.sh).
#
#     examples/crystallography/build_crystallography.sh a_cell_as_exact_points
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
source "$HERE/../host_example.sh"
host_example "$HERE" "$@"
