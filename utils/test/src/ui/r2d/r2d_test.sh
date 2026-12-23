#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# r2d_test.sh: the checks of r2d, each *_test.c here. The script gui_test.sh builds them with the modules of the
# window. It builds them with every source of ui/r2d but its main.c too. It runs them from build/r2d_test, one at a
# time. The checks named after it run alone where any are
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
ORIOR_CHECKS="$HERE" ORIOR_CHECKS_RUN=r2d_test ORIOR_CHECKS_PROGRAM=r2d ORIOR_CHECKS_POOL=reddo exec bash "$TOP/utils/test/src/ui/gui/gui_test.sh" "$@"
