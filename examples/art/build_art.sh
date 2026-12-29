#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds one example of this directory with the instruments that it calls, into build/art. Then it runs the
# example with the arguments that follow its name (host_example.sh).
#
#     examples/art/build_art.sh fixed_pattern_removed_to_the_bit
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
source "$HERE/../host_example.sh"
# the drawn scene of the noise examples
HOST_EXAMPLE_ALSO=(examples/sound/drawn_scene.c)
host_example "$HERE" "$@"
