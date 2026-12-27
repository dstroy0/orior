#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# icon_test.sh: the program that writes the icon file of reddo, reddo_icon_file.c. The script gui_test.sh builds it and
# runs it from build/icon_test. The name of the program comes after the script
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
ORIOR_CHECKS="$HERE" ORIOR_CHECKS_RUN=icon_test exec bash "$TOP/utils/test/src/ui/gui/gui_test.sh" "$@"
