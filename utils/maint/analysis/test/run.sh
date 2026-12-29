#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds each survey of this folder, and runs none. Each build is one check (examples/host_example.sh)
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
source "$HERE/../../../examples/host_example.sh"
source "$HERE/analysis_sources.sh"
host_examples_built "$HERE"
