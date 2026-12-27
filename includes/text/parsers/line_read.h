// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// line_read.h: a text's lines read one at a time out of its bytes, and a line's words and numbers read one at a time
#ifndef LINE_READ_H
#define LINE_READ_H

#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // the line at `*at` of the `size` bytes at `bytes`, read into `line`, which has room for `room`, as much of it as
    // fits. `*at` moves past it. The result is 1, or 0 where no line stays
    int line_read(const unsigned char *bytes, unsigned long long size, unsigned long long *at, char *line,
                  embed_word room);

    // the bytes of the longest line of the `size` bytes at `bytes`, without its newline. A line buffer of one byte more
    // takes each line of the text whole through line_read
    unsigned long long line_longest(const unsigned char *bytes, unsigned long long size);

    // the word at `*at`, past the spaces and tabs before it, up to the next space, tab or end of line. It goes into
    // `word`, which has room for `room`, and `*at` moves past it. The result is 1, or 0 where no word stays or it does
    // not fit
    int line_word(const char **at, char *word, embed_word room);

    // the text at `*at` up to the next `end` or the end of the line, into `text`, which has room for `room`. `*at`
    // moves to the `end` that it stopped at. The result is 1, or 0 where no character is there or it does not fit
    int line_until(const char **at, char end, char *text, embed_word room);

    // the number at `*at`, past the spaces and tabs before it, into `value`. It is in decimal, or with `hex` in hex,
    // with or without 0x before it. `*at` moves past it. The result is 1, or 0 where no digit is there or it passes 64
    // bits
    int line_number(const char **at, int hex, unsigned long long *value);

    // the decimal number at `*at`, past the spaces and tabs before it, into `value`. `*at` moves past it. The result is
    // 1, or 0 where no digit is there or an unsigned int does not hold it
    int line_unsigned(const char **at, unsigned int *value);

    // the decimal number at `*at`, past the spaces and tabs before it and a `-` before its digits, into `value`. `*at`
    // moves past it. The result is 1, or 0 where no digit is there or an int does not hold it
    int line_signed(const char **at, int *value);

    // the characters `text` at `*at`, past the spaces and tabs before them, and `*at` moved past them: 1, or 0 where
    // they are not there
    int line_characters(const char **at, const char *text);

#ifdef __cplusplus
}
#endif

#endif
