// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// crystal_text.h: the lines and the words of a CIF file, as parts of its text
#ifndef CRYSTAL_TEXT_H
#define CRYSTAL_TEXT_H
#include "crystal_deposit.h"

EMBED_BEGIN_DECLS

// The line at `*at` with no white space at its ends, and `*at` at the line after it. 0 at the end of the text
int crystal_line(const char *text, unsigned long long size, unsigned long long *at, CrystalText *line);

// The next word of a line from `*at` on, with white space on each side of it. 0 where there is none
int crystal_word(const CrystalText *line, unsigned int *at, CrystalText *word);

// The word after the first `name` of the text that has white space after it. 0 where there is none
int crystal_word_after(const char *text, unsigned long long size, const char *name, CrystalText *word);

// 1 where a part starts with `wanted`, where it equals it, and where it equals it with no regard to case
int crystal_starts(const CrystalText *part, const char *wanted);
int crystal_same(const CrystalText *part, const char *wanted);
int crystal_same_folded(const CrystalText *part, const char *wanted);

EMBED_END_DECLS
#endif
