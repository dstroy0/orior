#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds one language example of this directory with the instruments that it calls, into build/language. Then it runs
# the example with the arguments that follow its name. The compiler is CC where the environment names one, else cc.
#
#     examples/language/build_language.sh identity [corpora]
#
# BUILD_ONLY=1 builds the example and runs nothing
set -u

# The path as the shell writes it. A program of Windows can hand over D:/ for /d/, and an object cannot have a colon in
# its name
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
TOP="$(cd "$HERE/../.." && pwd -P)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# One folder per platform. A Linux shell and a Windows shell can share this tree, and neither runs the
# binary of the other
OUT="$TOP/build/language/$(uname -s | tr "[:upper:]" "[:lower:]")"
mkdir -p "$OUT"

if [ $# -lt 1 ]; then
    echo "usage: build_language.sh NAME [arguments], with NAME one of:"
    for one in "$HERE"/*/*.c; do
        echo "  $(basename "$one" .c)"
    done
    exit 2
fi
NAME="$1"
shift
PROGRAM="$(ls "$HERE"/*/"$NAME.c" 2>/dev/null | head -1)"
if [ -z "$PROGRAM" ]; then
    echo "  no language example $NAME"
    exit 2
fi

# The sources that the examples share compile one time for these words, and each example links their objects
# (shared_objects.sh)
INSTRUMENT="$TOP/includes/compute/instrument"
SHARED_SOURCES=("$HERE"/*.c "$TOP/examples/0_experimental/exact_zeta/zeta_shuffle.c")
for module in bit_volume clustering corpus_gate dispersion indic_text interlinear_gloss language_family match_rate \
    pcg64 symbol_web symmetric_eigen text_archive text_corpus text_marks treebank unicode_class unicode_form \
    word_length word_profile; do
    SHARED_SOURCES+=("$INSTRUMENT/$module/$module.c")
done
SHARED_SOURCES+=("$TOP"/deps/base/includes/codecs/zip/zip_{archive,index}.c
    "$TOP/deps/export/includes/codecs/zip/zip_crc.c" "$TOP"/deps/export/includes/codecs/inflate/inflate*.c
    "$TOP/deps/export/includes/base/arith/arith.c" "$TOP/deps/export/includes/text/utf8/utf8.c"
    "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" "${EXACT_TYPES_CARCER[@]}")
WORDS=("${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Wno-missing-field-initializers
    "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" "${EXACT_TYPES_FLAGS[@]}")
shared_objects_built WORDS "${SHARED_SOURCES[@]}" || exit 1
"${WORDS[@]}" -o "$OUT/$NAME" "$PROGRAM" "${SHARED_OBJECTS[@]}" "${EXACT_TYPES_LIBRARIES[@]}" || exit 1
if [ "${BUILD_ONLY:-0}" = "1" ]; then
    echo "  built $OUT/$NAME"
    exit 0
fi
# The programs read their corpora from the top of the tree
cd "$TOP" || exit 1
"$OUT/$NAME" "$@"
