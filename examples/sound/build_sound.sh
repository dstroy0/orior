#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds one example of this directory with the instruments that it calls, into build/sound. Then it runs the
# example with the arguments that follow its name (host_example.sh).
#
#     examples/sound/build_sound.sh vocalization_scale corpus.sym
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
source "$HERE/../host_example.sh"
# the reader of a corpus of bytes and its drawn orders
HOST_EXAMPLE_ALSO=(examples/any_corpus/byte_corpus.c)
host_example "$HERE" "$@"
