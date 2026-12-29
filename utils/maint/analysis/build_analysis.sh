#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds one survey of this directory with the instruments that it calls, into build/analysis. Then it runs the survey
# with the arguments that follow its name (examples/host_example.sh).
#
#     utils/maint/analysis/build_analysis.sh gate_sweep
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
source "$HERE/../../../examples/host_example.sh"
source "$HERE/analysis_sources.sh"
host_example "$HERE" "$@"
