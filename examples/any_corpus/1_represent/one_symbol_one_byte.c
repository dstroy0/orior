// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ANY-1-001
//
// A text with one byte for each symbol, and what the bytes of the file measured before.
//
//   Usage:  examples/any_corpus/build_any_corpus.sh one_symbol_one_byte source target [retain-layout]
//
// The width of a symbol was eight bits, and no one gave a reason. It is right for a Latin script and wrong for a Greek
// one, where UTF-8 takes two bytes for a character. A Greek text is 71.3 percent sequences of two bytes, and English is
// 99.4 percent single ones. A detector on bytes measured half a character there.
//
// With one byte for each of the 144 Greek symbols, the space came back as the bound of a word. Greek then stood in the
// group on every universal, and English moved by 0.001. Thus the new bytes alone do not make the result.
//
// The form of the file comes from its bytes, and never from trust. A file that is no UTF-8 gives a report of that.
//
// Give retain-layout for a corpus whose lines a person made. A programming language ignores its own spaces, and every
// break in it is there because someone put it there. To fold those takes a layer of the author away, and it moves H2
// by 0.187 bits.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/symbol_entropy/symbol_entropy.h"
#include "compute/instrument/unicode_class/unicode_class.h"
#include "platform/platform.h"
#include "text/utf8/utf8.h"

#include "../byte_corpus.h"

#define SEAT_PLACE platform_place_g_program_owner
#define SEAT_PATH 4096u
// the symbols that have a byte, from 1, as no symbol takes the byte 0
#define SEATS 255u
#define SEAT_WIDTHS 4u

// The file, the byte of each symbol of it, and the symbols in the order of their bytes. `widths` counts the sequences
// of each length
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    unsigned char *seated;
    unsigned long long count;
    unsigned int symbols[SEATS];
    unsigned int symbol_count;
    unsigned long long widths[SEAT_WIDTHS];
} SeatText;

typedef enum
{
    SEAT_MADE,
    SEAT_NO_UTF8,
    SEAT_TOO_MANY
} SeatAnswer;

// the bytes of the target, one for each symbol
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// the byte of a symbol, a new one where it has none, or 0 where every byte is in use
static unsigned char seat_of(SeatText *text, unsigned int symbol)
{
    unsigned int at = 0u;
    while ((at < text->symbol_count) && (text->symbols[at] != symbol))
    {
        at += 1u;
    }
    if (at == SEATS)
    {
        return 0u;
    }
    text->symbols[at] = symbol;
    text->symbol_count += (at == text->symbol_count) ? 1u : 0u;
    // Explicit cast of a value from 1 to 255
    return (unsigned char)(at + 1u);
}

// Every symbol of the file to its byte. `wrong` takes the place of the first byte that is no UTF-8
static SeatAnswer seat_text(SeatText *text, int layout, unsigned long long *wrong)
{
    unsigned long long at = 0ULL;
    int full = 0;
    while (at < text->size)
    {
        unsigned long long taken = 0ULL;
        if (utf8_whole(&(Utf8AtCfg){.text = (const char *)text->bytes, .at = at, .size = text->size}) == 0ULL)
        {
            *wrong = at;
            return SEAT_NO_UTF8;
        }
        const unsigned int symbol = utf8_character(
            &(Utf8AtCfg){.text = (const char *)text->bytes, .at = at, .size = text->size, .length = &taken});
        text->widths[taken - 1ULL] += 1ULL;
        at += taken;
        // CR LF is one line end, and the CR gives nothing where the lines fold
        const int joined = !layout && (symbol == '\r') && (at < text->size) && (text->bytes[at] == '\n');
        if (!joined && !full)
        {
            const int ends = !layout && ((symbol == '\r') || (symbol == '\n'));
            text->seated[text->count] = seat_of(text, ends ? (unsigned int)' ' : symbol);
            full = text->seated[text->count] == 0u;
            text->count += 1ULL;
        }
    }
    return full ? SEAT_TOO_MANY : SEAT_MADE;
}

// A number in base sixteen with capital letters, of `digits` digits or more. The table of the symbols has them, as the
// name of a code point does
static void seat_capitals_put(VerbaLinea *line, unsigned int number, unsigned int digits)
{
    while ((digits < 8u) && ((number >> (4u * digits)) != 0u))
    {
        digits += 1u;
    }
    for (unsigned int left = digits; left > 0u; left -= 1u)
    {
        mmgr_line_ch(line, "0123456789ABCDEF"[(number >> (4u * (left - 1u))) & 0xFu]);
    }
}

// A symbol as Python writes it: in quotes, with an escape for a quote, a backslash and what does not print
static void seat_symbol_put(VerbaLinea *line, unsigned int symbol)
{
    const char quote = (symbol == '\'') ? '"' : '\'';
    char bytes[4];
    mmgr_line_ch(line, quote);
    if ((symbol == '\n') || (symbol == '\r') || (symbol == '\t') || (symbol == '\\'))
    {
        mmgr_line_ch(line, '\\');
        mmgr_line_ch(line, (symbol == '\n') ? 'n' : ((symbol == '\r') ? 'r' : ((symbol == '\t') ? 't' : '\\')));
    }
    else if (unicode_printable(symbol))
    {
        const unsigned int size = unicode_encoded(symbol, bytes);
        for (unsigned int at = 0u; at < size; at += 1u)
        {
            mmgr_line_ch(line, bytes[at]);
        }
    }
    else
    {
        mmgr_line_put(line, (symbol < 0x100u) ? "\\x" : ((symbol < 0x10000u) ? "\\u" : "\\U"));
        mmgr_line_hex(line, symbol, (symbol < 0x100u) ? 2u : ((symbol < 0x10000u) ? 4u : 8u));
    }
    mmgr_line_ch(line, quote);
}

// The bytes of the target, and beside it a table with the symbol of each byte. 1, or 0 where a file did not write
static int seat_written(const SeatText *text, const char *target)
{
    char path[SEAT_PATH];
    VerbaLinea words = mmgr_line_over(path, SEAT_PATH);
    mmgr_line_put(&words, target);
    mmgr_line_put(&words, ".alphabet");
    const int formed = mmgr_line_ok(&words);
    (void)mmgr_line_finish(&words);
    PlatformFile *const file = (formed && platform_file_written(target, text->seated, text->count))
                                   ? platform_file_open(path, "wb")
                                   : EMBED_NULL;
    if (file == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea *const table = platform_file_line(file);
    for (unsigned int at = 0u; at < text->symbol_count; at += 1u)
    {
        seat_capitals_put(table, at + 1u, 2u);
        mmgr_line_ch(table, '\t');
        seat_symbol_put(table, text->symbols[at]);
        mmgr_line_put(table, "\tU+");
        seat_capitals_put(table, text->symbols[at], 4u);
        mmgr_line_ch(table, '\n');
    }
    return platform_file_close(file) == 0;
}

static double seat_collision(const unsigned char *bytes, unsigned long long size)
{
    unsigned int counts[BYTE_CORPUS_WIDTH] = {0u};
    SymbolCollision collision;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        counts[bytes[at]] += 1u;
    }
    (void)symbol_collision(counts, BYTE_CORPUS_WIDTH, &collision);
    return collision.bits;
}

// the symbols of the file, and the share of the sequences of each length
static void seat_shape_put(VerbaLinea *line, const SeatText *text, const char *source)
{
    char name[BYTE_CORPUS_NAME];
    unsigned long long total = 0ULL;
    const char *between = ", ";
    byte_corpus_name(source, 0, name);
    for (unsigned int at = 0u; at < SEAT_WIDTHS; at += 1u)
    {
        total += text->widths[at];
    }
    mmgr_line_put(line, name);
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, total, 1u);
    mmgr_line_put(line, " symbols over ");
    mmgr_line_decimal(line, text->size, 1u);
    mmgr_line_put(line, " bytes");
    for (unsigned int at = 0u; at < SEAT_WIDTHS; at += 1u)
    {
        if (text->widths[at] != 0ULL)
        {
            mmgr_line_put(line, between);
            mmgr_line_decimal(line, at + 1u, 1u);
            mmgr_line_put(line, " byte ");
            mmgr_line_fixed(line, (100.0 * (double)text->widths[at]) / (double)total, 1u, 0u, EMBED_FALSE);
            mmgr_line_ch(line, '%');
        }
    }
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    SeatText text = {.bytes = EMBED_NULL};
    unsigned long long wrong = 0ULL;
    int layout = 0;
    if (argc < 3)
    {
        mmgr_line_put(line, "usage: one_symbol_one_byte source target [retain-layout]\n");
        return 1;
    }
    for (int at = 3; at < argc; at += 1)
    {
        layout = layout || EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = "retain-layout", .other_cap = PLATFORM_TEXT_TO_TERMINATOR);
    }
    text.bytes = platform_file_mapped(argv[1], &text.size);
    if (text.bytes == EMBED_NULL)
    {
        mmgr_line_put(line, "no source at ");
        mmgr_line_put(line, argv[1]);
        mmgr_line_ch(line, '\n');
        return 1;
    }
    // The cell lasts to the end of the program and grows with the file: the persistent tier
    text.seated = (unsigned char *)platform_cell_taken(text.size, SEAT_PLACE, PLATFORM_TIER_PERSISTENT);
    if (text.seated == EMBED_NULL)
    {
        mmgr_line_put(line, "  the pool cannot hold the text\n");
        return 1;
    }
    const SeatAnswer answer = seat_text(&text, layout, &wrong);
    if (answer == SEAT_NO_UTF8)
    {
        mmgr_line_put(line, "  not valid UTF-8, first offending byte at ");
        mmgr_line_decimal(line, wrong, 1u);
        mmgr_line_ch(line, '\n');
        return 1;
    }
    seat_shape_put(line, &text, argv[1]);
    if (answer == SEAT_TOO_MANY)
    {
        mmgr_line_put(line, "  alphabet exceeds ");
        mmgr_line_decimal(line, SEATS, 1u);
        mmgr_line_put(line, " symbols, cannot re-seat in a byte\n");
        return 1;
    }
    if (!seat_written(&text, argv[2]))
    {
        mmgr_line_put(line, "  the target did not write to ");
        mmgr_line_put(line, argv[2]);
        mmgr_line_ch(line, '\n');
        return 1;
    }
    const double before = seat_collision(text.bytes, text.size);
    const double after = seat_collision(text.seated, text.count);
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, text.symbol_count, 1u);
    mmgr_line_put(line, " distinct symbols re-seated, one byte each\n  H2 over the raw bytes ");
    mmgr_line_fixed(line, before, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ", over the re-seated symbols ");
    mmgr_line_fixed(line, after, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ", moved ");
    mmgr_line_fixed(line, after - before, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, layout ? "\n  line endings retained\n" : "\n  line endings folded to spaces\n");
    return 0;
}
