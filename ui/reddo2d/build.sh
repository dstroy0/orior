#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# build.sh: the game compositor, `build.sh [target]`, into build/cli/<target>/ under its name in bin_names.tsv. It
# links its own sources with the library of includes that the programs of reddo share (program_parts.sh). The compiler is
# CC where the caller sets it, else clang.
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
CC="${CC:-clang}"
source "$TOP/includes/reddo/reddo2d/program_parts.sh"

reddo_target "${1:-}"
reddo_library || exit 1
NAME="$(bin_named game_compositor)"
reddo_bundled "$NAME" "$HERE/commands.json" "$TOP/ui/cli/release_notes.md" || exit 1
reddo_linked "$NAME" "" "$BUNDLED" "$HERE"/*.c || exit 1
