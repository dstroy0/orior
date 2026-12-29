#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds each C program of this folder of examples, and runs none. Each build is one check (host_example.sh)
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
source "$HERE/../host_example.sh"
# the drawn scene of the noise examples
HOST_EXAMPLE_ALSO=(examples/sound/drawn_scene.c)
host_examples_built "$HERE"
