#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds word_web_corpus_check and joins the rows of each language of the Salishan extraction. Each table must equal the
# table of word_web.py byte for byte. word_web.py writes its tables to build/corpora first.
#
#     utils/test/includes/compute/instrument/word_web/word_web_corpus_check.sh <rows_dir>
#
# <rows_dir> holds one .rows file a language and a list of the languages in `names`
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
ROWS="$1"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
OUT="$TOP/build/word_web"
mkdir -p "$OUT"

cc "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" \
    -o "$OUT/word_web_corpus_check" "$HERE/word_web_corpus_check.c" "$TOP/includes/compute/instrument/word_web/word_web_corpus.c" \
    "$TOP/includes/text/utf8/utf8.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1

passed=0
failed=0
while read -r name; do
    "$OUT/word_web_corpus_check" "$ROWS/$name.rows" "$OUT/$name.web.tsv" > "$OUT/$name.log" || {
        echo "  FAIL $name: the web did not join"
        failed=$((failed + 1))
        continue
    }
    if cmp -s "$OUT/$name.web.tsv" "$TOP/build/corpora/$name.web.tsv"; then
        passed=$((passed + 1))
    else
        echo "  FAIL $name: the table differs from word_web.py's"
        failed=$((failed + 1))
    fi
done < "$ROWS/names"
echo "  word web: $passed equal, $failed failed"
[ "$failed" -eq 0 ]
