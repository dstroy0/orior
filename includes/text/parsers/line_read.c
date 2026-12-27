// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// line_read.c: a text's lines read one at a time out of its bytes, and a line's words and numbers read one at a time
#include "line_read.h"
#include "../../platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int line_read_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

int line_read(const unsigned char *bytes, unsigned long long size, unsigned long long *at, char *line, embed_word room)
{
    if (*at >= size)
    {
        return 0;
    }
    // the rest of the text, which an embed_word counts as the text is in memory
    const unsigned char *const end = (const unsigned char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = bytes + *at,
                                                                       .bytes = (embed_word)(size - *at), .val = '\n');
    const embed_word length = (end != EMBED_NULL) ? (embed_word)(end - (bytes + *at)) : (embed_word)(size - *at);
    const embed_word copy_len = (length < room) ? length : (room - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line, .src = bytes + *at, .bytes = copy_len);
    line[copy_len] = '\0';
    *at += (unsigned long long)length + 1ULL;
    return 1;
}

unsigned long long line_longest(const unsigned char *bytes, unsigned long long size)
{
    unsigned long long longest = 0ULL;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        // the rest of the text, which an embed_word counts as the text is in memory
        const unsigned char *const end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = bytes + at, .bytes = (embed_word)(size - at), .val = '\n');
        const unsigned long long length = (end != EMBED_NULL) ? (unsigned long long)(end - (bytes + at)) : (size - at);
        longest = (length > longest) ? length : longest;
        at += length + 1ULL;
    }
    return longest;
}

// `*at` moved past the spaces and tabs at it
static void line_spaces_passed(const char **at)
{
    while ((**at == ' ') || (**at == '\t'))
    {
        *at += 1;
    }
}

// 1 where `character` ends a word: a space, a tab, a line's end or the text's end
static int line_word_ended(char character)
{
    return (character == ' ') || (character == '\t') || (character == '\r') || (character == '\n') ||
           (character == '\0');
}

int line_word(const char **at, char *word, embed_word room)
{
    line_spaces_passed(at);
    embed_word length = 0u;
    while (!line_word_ended((*at)[length]))
    {
        length += 1u;
    }
    if ((length == 0u) || (length >= room))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = *at, .bytes = length);
    word[length] = '\0';
    *at += length;
    return 1;
}

int line_until(const char **at, char end, char *text, embed_word room)
{
    // the bytes that stop the text: `end` and the line ends. An `end` of 0 is the terminator, which stops it already
    const char stops[4] = {'\r', '\n', end, '\0'};
    const embed_word length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = *at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = stops);
    if ((length == 0u) || (length >= room))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = *at, .bytes = length);
    text[length] = '\0';
    *at += length;
    return 1;
}

int line_number(const char **at, int hex, unsigned long long *value)
{
    line_spaces_passed(at);
    const char *walk = *at;
    if (hex && (walk[0] == '0') && ((walk[1] == 'x') || (walk[1] == 'X')))
    {
        walk += 2;
    }
    const unsigned long long base = hex ? 16ULL : 10ULL;
    unsigned long long read = 0ULL;
    unsigned int digits = 0u;
    for (;; walk += 1)
    {
        // Explicit casts read the byte as its code point, and the folded letter as a count from 'a'
        const embed_u8 character = (embed_u8)*walk;
        const unsigned long long digit =
            EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = character)
                ? (unsigned long long)(character - '0')
            : (hex && EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = character))
                ? (unsigned long long)(EMBED_CALL(ascii.lower, AsciiCfg, .byte = character) - 'a') + 10ULL
                : base;
        if (digit >= base)
        {
            break;
        }
        if (read > ((~0ULL - digit) / base))
        {
            return 0;
        }
        read = (read * base) + digit;
        digits += 1u;
    }
    if (digits == 0u)
    {
        return 0;
    }
    *value = read;
    *at = walk;
    return 1;
}

int line_characters(const char **at, const char *text)
{
    line_spaces_passed(at);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (line_read_text_order(*at, text, (embed_word)(length)) != 0)
    {
        return 0;
    }
    *at += length;
    return 1;
}

int line_unsigned(const char **at, unsigned int *value)
{
    unsigned long long read = 0ULL;
    const char *walk = *at;
    if (!line_number(&walk, 0, &read) || (read > 0xffffffffULL))
    {
        return 0;
    }
    // the test above bounds the number inside 32 bits
    *value = (unsigned int)read;
    *at = walk;
    return 1;
}

int line_signed(const char **at, int *value)
{
    line_spaces_passed(at);
    const char *walk = *at;
    const int negative = (*walk == '-');
    walk += negative ? 1 : 0;
    unsigned long long read = 0ULL;
    if (!line_number(&walk, 0, &read) || (read > (negative ? 0x80000000ULL : 0x7fffffffULL)))
    {
        return 0;
    }
    // the test above bounds the magnitude inside an int's range, its least taken through a long long
    *value = (int)(negative ? -(long long)read : (long long)read);
    *at = walk;
    return 1;
}
