// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// miner_text.cpp: the texts, the bytes and the hex of the client, and its lines of output
#include "miner_internal.h"

void miner_said(const char *text)
{
    miner_said_pair(text, "");
}

void miner_said_pair(const char *label, const char *text)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, label);
    mmgr_line_put(output_line, text);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

void miner_refused(const char *what)
{
    miner_said_pair("\n[REFUSED] ", what);
}

bool miner_text_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = other,
                      .ci = EMBED_FALSE);
}

embed_word miner_text_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

bool miner_text_set(char *field, embed_word capacity, const char *text)
{
    const embed_word length = miner_text_length(text);
    if (length >= capacity)
    {
        field[0] = '\0';
        return false;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = field, .src = text, .bytes = length + 1u);
    return true;
}

embed_word miner_bytes_from_hex(const char *hex, embed_u8 *bytes, embed_word capacity)
{
    const embed_word length = miner_text_length(hex);
    if (((length % 2u) != 0u) || ((length / 2u) > capacity))
    {
        return 0u;
    }
    for (embed_word at = 0u; at < length; at += 2u)
    {
        unsigned value = 0u;
        for (embed_word nibble = 0u; nibble < 2u; nibble += 1u)
        {
            // Explicit casts read the byte as its code point, and the folded letter as a count from 'a'
            const embed_u8 character = (embed_u8)hex[at + nibble];
            if (!EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = character))
            {
                return 0u;
            }
            const unsigned digit = EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = character)
                                       ? (unsigned)(character - '0')
                                       : (unsigned)(EMBED_CALL(ascii.lower, AsciiCfg, .byte = character) - 'a') + 10u;
            value = (value << 4) | digit;
        }
        bytes[at / 2u] = (embed_u8)value;
    }
    return length / 2u;
}

void miner_hex_from_bytes(const embed_u8 *bytes, embed_word count, char *rendered)
{
    static const char digits[] = "0123456789abcdef";
    for (embed_word at = 0u; at < count; at += 1u)
    {
        rendered[2u * at] = digits[bytes[at] >> 4];
        rendered[(2u * at) + 1u] = digits[bytes[at] & 0x0Fu];
    }
    rendered[2u * count] = '\0';
}

void miner_block_hash(const embed_u8 *digest, char *rendered)
{
    embed_u8 reversed[32];

    for (embed_word at = 0u; at < 32u; at += 1u)
    {
        reversed[at] = digest[31u - at];
    }
    miner_hex_from_bytes(reversed, EMBED_SIZEOF(reversed), rendered);
}

void miner_hex_from_word(embed_u32 value, char *rendered)
{
    VerbaLinea buffer_line = mmgr_line_over(rendered, 9u);
    mmgr_line_hex(&buffer_line, value, 8u);
    (void)mmgr_line_finish(&buffer_line);
}

embed_u32 miner_word_from_hex(const char *hex)
{
    return (embed_u32)(unsigned long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = hex, .end = EMBED_NULL,
                                                .base = 16);
}

void miner_field_written(embed_u8 *field, embed_u32 value)
{
    field[0] = (embed_u8)value;
    field[1] = (embed_u8)(value >> 8);
    field[2] = (embed_u8)(value >> 16);
    field[3] = (embed_u8)(value >> 24);
}

embed_u32 miner_field_read(const embed_u8 *field)
{
    // Explicit casts widen each byte to the word that the shifts build
    return (embed_u32)field[0] | ((embed_u32)field[1] << 8) | ((embed_u32)field[2] << 16) | ((embed_u32)field[3] << 24);
}
