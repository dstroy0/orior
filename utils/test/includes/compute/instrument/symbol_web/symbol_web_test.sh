#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds symbol_web_test on the host with the symbol web and the text corpus, and runs it
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/symbol_web"
mkdir -p "$OUT"

"${CC:-cc}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/symbol_web_test" "$HERE/symbol_web_test.c" \
    "$TOP/includes/compute/instrument/symbol_web/symbol_web.c" \
    "$TOP/includes/compute/instrument/corpus_gate/corpus_gate.c" \
    "$TOP/includes/compute/instrument/clustering/clustering.c" \
    "$TOP/includes/compute/instrument/treebank/treebank.c" \
    "$TOP/includes/compute/instrument/language_family/language_family.c" \
    "$TOP/includes/compute/instrument/word_length/word_length.c" \
    "$TOP/includes/compute/instrument/word_profile/word_profile.c" \
    "$TOP/includes/compute/instrument/indic_text/indic_text.c" \
    "$TOP/includes/compute/instrument/unicode_class/unicode_class.c" \
    "$TOP/includes/compute/instrument/unicode_form/unicode_form.c" \
    "$TOP/includes/compute/instrument/text_marks/text_marks.c" \
    "$TOP/includes/compute/instrument/interlinear_gloss/interlinear_gloss.c" \
    "$TOP/includes/compute/instrument/text_corpus/text_corpus.c" \
    "$TOP/deps/export/includes/base/arith/arith.c" "$TOP/deps/export/includes/text/utf8/utf8.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/symbol_web_test" "$OUT"
