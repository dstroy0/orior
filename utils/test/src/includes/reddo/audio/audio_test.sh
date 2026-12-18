#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# audio_test.sh: the checks of includes/reddo/audio, each *_test.c here. The script gui_test.sh builds them with the
# modules of the window, of physics, of audio and of reddo2d. It runs them from build/audio_test, one at a time. The
# checks named after it run alone where any are
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
ORIOR_CHECKS="$HERE" ORIOR_CHECKS_RUN=audio_test exec bash "$TOP/utils/test/src/ui/gui/gui_test.sh" "$@"
