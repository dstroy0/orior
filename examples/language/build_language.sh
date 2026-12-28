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

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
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

"${CC:-cc}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/$NAME" "$PROGRAM" \
    "$HERE/german_texts.c" "$HERE/language_sources.c" "$HERE/language_report.c" \
    "$TOP/examples/0_experimental/exact_zeta/zeta_shuffle.c" \
    "$TOP/includes/compute/instrument/text_archive/text_archive.c" \
    "$TOP"/deps/base/includes/codecs/zip/zip_{archive,index}.c "$TOP/deps/export/includes/codecs/zip/zip_crc.c" \
    "$TOP"/deps/export/includes/codecs/inflate/inflate*.c \
    "$TOP/includes/compute/instrument/language_family/language_family.c" \
    "$TOP/includes/compute/instrument/corpus_gate/corpus_gate.c" \
    "$TOP/includes/compute/instrument/indic_text/indic_text.c" \
    "$TOP/includes/compute/instrument/unicode_class/unicode_class.c" \
    "$TOP/includes/compute/instrument/word_length/word_length.c" \
    "$TOP/includes/compute/instrument/word_profile/word_profile.c" \
    "$TOP/includes/compute/instrument/symbol_web/symbol_web.c" \
    "$TOP/includes/compute/instrument/text_corpus/text_corpus.c" \
    "$TOP/deps/export/includes/base/arith/arith.c" "$TOP/deps/export/includes/text/utf8/utf8.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
if [ "${BUILD_ONLY:-0}" = "1" ]; then
    echo "  built $OUT/$NAME"
    exit 0
fi
# The programs read their corpora from the top of the tree
cd "$TOP" || exit 1
"$OUT/$NAME" "$@"
