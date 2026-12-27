// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_hex.h
 * @brief The bytes of a text of hex digits, in a record of a fixed bound.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note Each two digits give one byte, the first digit the high half. A last digit with no pair drops out.
 * @warning A text past BENCH_HEX_BYTES_MAX bytes writes its reason to the error stream and ends the program. A
 *          character that is not a hex digit does the same.
 */

#ifndef BENCH_HEX_H
#define BENCH_HEX_H

#include "../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_linea.h"

#include "embed_types.h"

/** @brief The bytes of a text at max. */
#define BENCH_HEX_BYTES_MAX 1024u

/** @brief The bytes of a text, `count` of them. */
typedef struct
{
    embed_u8 at[BENCH_HEX_BYTES_MAX];
    embed_word count;
} BenchHexBytes;

/**
 * @brief Returns the value of one hex digit.
 *
 * @param[in] hex   The text, for the message of a refusal [BORROWS].
 * @param[in] digit The digit.
 * @return          Its value, 0 to 15.
 */
static inline embed_u8 bench_hex_digit(const char *hex, char digit)
{
    if (!EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = (embed_u8)digit))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "bench_hex: '");
            mmgr_line_ch(&error_line, (char)(digit));
            mmgr_line_put(&error_line, "' in \"");
            mmgr_line_put(&error_line, hex);
            mmgr_line_put(&error_line, "\" is not a hex digit\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    const embed_u8 folded = EMBED_CALL(ascii.lower, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = (embed_u8)digit);
    // Explicit cast narrows the value of a digit, below 16, to a byte
    return (embed_u8)((folded <= (embed_u8)'9') ? (folded - (embed_u8)'0') : (folded - (embed_u8)'a' + 10u));
}

/**
 * @brief Returns the bytes that a text of hex digits gives.
 *
 * @param[in] hex The text, ended by a zero byte [BORROWS].
 * @return        Its bytes and their count.
 */
static inline BenchHexBytes bench_hex_bytes(const char *hex)
{
    BenchHexBytes bytes;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = hex, .cap = ~(embed_word)0);
    if ((length / 2u) > BENCH_HEX_BYTES_MAX)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "bench_hex: a text of ");
            mmgr_line_decimal(&error_line, (embed_u64)(length), 1u);
            mmgr_line_put(&error_line, " digits, past the ");
            mmgr_line_decimal(&error_line, (embed_u64)(unsigned)(BENCH_HEX_BYTES_MAX), 1u);
            mmgr_line_put(&error_line, " bytes it holds at max\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        platform_process_ended(1);
    }
    bytes.count = length / 2u;
    for (embed_word at = 0u; at < bytes.count; at += 1u)
    {
        // Explicit cast joins two digits, each below 16, to one byte
        bytes.at[at] = (embed_u8)((bench_hex_digit(hex, hex[2u * at]) << 4u) | bench_hex_digit(hex, hex[2u * at + 1u]));
    }
    return bytes;
}

#endif
