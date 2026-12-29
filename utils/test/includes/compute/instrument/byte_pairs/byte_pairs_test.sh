#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds byte_pairs_test on the host with the pairs of bytes and the sift of English, and runs it
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/byte_pairs"
INSTRUMENT="$TOP/includes/compute/instrument"
mkdir -p "$OUT"

"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Wno-missing-field-initializers "${EXACT_TYPES_FLAGS[@]}" \
    -o "$OUT/byte_pairs_test" "$HERE/byte_pairs_test.c" "$INSTRUMENT/byte_pairs/byte_pairs.c" \
    "$INSTRUMENT/english_sift/english_sift.c" "$INSTRUMENT/text_corpus/text_corpus.c" \
    "$INSTRUMENT/unicode_class/unicode_class.c" "$TOP/deps/export/includes/base/arith/arith.c" \
    "$TOP/deps/export/includes/text/utf8/utf8.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
# the test writes its file under the top of the tree
cd "$TOP" || exit 1
"$OUT/byte_pairs_test"
