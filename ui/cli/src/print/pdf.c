// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf.c: the pages arranged as a PDF of orior's own writing, PDF 1.4. Its text is in the Courier faces that every PDF
// reader contains: regular, bold, oblique and bold oblique. The call encodes it as WinAnsi, and writes a character that
// has no place there as a question mark. The call writes only the pages that the layout names
#include "../../../../includes/base/arith/arith.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "print.h"

// the bytes that the call takes a page's contents with
#define CLI_PDF_CONTENT_CAPACITY (4ULL << 20u)

// the color of the line numbers
static const unsigned char s_number_color[3] = {0x88u, 0x88u, 0x88u};

// The characters past Latin-1's printable ones that WinAnsi writes from 0x80 to 0x9F, each its byte
static const unsigned int s_win_ansi[27][2] = {
    {0x20acu, 0x80u}, {0x201au, 0x82u}, {0x0192u, 0x83u}, {0x201eu, 0x84u}, {0x2026u, 0x85u}, {0x2020u, 0x86u},
    {0x2021u, 0x87u}, {0x02c6u, 0x88u}, {0x2030u, 0x89u}, {0x0160u, 0x8au}, {0x2039u, 0x8bu}, {0x0152u, 0x8cu},
    {0x017du, 0x8eu}, {0x2018u, 0x91u}, {0x2019u, 0x92u}, {0x201cu, 0x93u}, {0x201du, 0x94u}, {0x2022u, 0x95u},
    {0x2013u, 0x96u}, {0x2014u, 0x97u}, {0x02dcu, 0x98u}, {0x2122u, 0x99u}, {0x0161u, 0x9au}, {0x203au, 0x9bu},
    {0x0153u, 0x9cu}, {0x017eu, 0x9eu}, {0x0178u, 0x9fu}};

typedef struct
{
    unsigned int character;
    VerbaLinea *out;
    const char *text;
    unsigned long long length;
    unsigned int value;
    float value_f32;
    unsigned int positions;
    const unsigned char *rgb;
    const char *face;
    float x;
    float baseline;
    const CliPrintLaid *positioned;
    unsigned int page;
    float height;
    int gray;
    unsigned long long *offsets;
    unsigned int number;
} PdfCtx;
// A character as WinAnsi writes it, '?' where it has no place there
EMBED_INLINE unsigned char cli_win_ansi(const PdfCtx *args)
{
    if (((args->character >= 0x20u) && (args->character <= 0x7eu)) ||
        ((args->character >= 0xa0u) && (args->character <= 0xffu)))
    {
        // a character of Latin-1 is its one byte
        return (unsigned char)args->character;
    }
    for (unsigned int at = 0u; at < 27u; at += 1u)
    {
        if (s_win_ansi[at][0] == args->character)
        {
            // each of the table's bytes is below 0x100
            return (unsigned char)s_win_ansi[at][1];
        }
    }
    return '?';
}

// What one call of cli_string works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned int characters[PATH_MAX_LEN * 4u];
} CliStringCell;

// cli_string, working in `cell`
EMBED_INLINE void cli_string_with(const PdfCtx *args, CliStringCell *cell)
{
    const char *text = args->text;
    mmgr_line_ch(args->out, '(');
    unsigned long long done = 0ULL;
    while (done < args->length)
    {
        // the text read a piece at a time, each piece cut where a character starts, or whole where none starts in it
        const unsigned long long left = args->length - done;
        const unsigned long long max = (left < PATH_MAX_LEN) ? left : PATH_MAX_LEN;
        unsigned long long cut = max;
        while ((cut > 0ULL) && (cut < left) && ((((unsigned char)text[done + cut]) & 0xc0u) == 0x80u))
        {
            cut -= 1ULL;
        }
        const unsigned long long piece = (cut > 0ULL) ? cut : max;
        const unsigned long long count =
            EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = text + done, .size = piece,
                       .characters = cell->characters, .capacity_u64 = PATH_MAX_LEN * 4u);
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            const unsigned char byte = EMBED_CALL(cli_win_ansi, PdfCtx, .character = cell->characters[at]);
            if ((byte == '(') || (byte == ')') || (byte == '\\'))
            {
                mmgr_line_ch(args->out, '\\');
            }
            // a byte of WinAnsi written as the char it is
            mmgr_line_ch(args->out, (char)byte);
        }
        done += piece;
    }
    mmgr_line_ch(args->out, ')');
}

// `length` bytes of `text` as a PDF string of WinAnsi bytes, its brackets and backslashes escaped
EMBED_INLINE void cli_string(const PdfCtx *args)
{
    CliStringCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_print_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    cli_string_with(args, cell);
    g_platform_guard->buf_release(cell, g_print_owner);
}

// a hex digit in upper case
EMBED_INLINE char cli_upper_hex(const PdfCtx *args)
{
    static const char s_digits[17] = "0123456789ABCDEF";
    return s_digits[args->value & 0x0fu];
}

// What one call of cli_text_string works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned int characters[PATH_MAX_LEN];
} CliTextStringCell;

// cli_text_string, working in `cell`
EMBED_INLINE void cli_text_string_with(const PdfCtx *args, CliTextStringCell *cell)
{
    const char *text = args->text;
    mmgr_line_put(args->out, "<FEFF");
    const unsigned long long count = EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = text,
                                                .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}),
                                                .characters = cell->characters, .capacity_u64 = PATH_MAX_LEN);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const unsigned int character = cell->characters[at];
        unsigned int units[2] = {character, 0u};
        unsigned int unit_count = 1u;
        if (character >= 0x10000u)
        {
            units[0] = 0xd800u + ((character - 0x10000u) >> 10u);
            units[1] = 0xdc00u + ((character - 0x10000u) & 0x3ffu);
            unit_count = 2u;
        }
        for (unsigned int unit = 0u; unit < unit_count; unit += 1u)
        {
            for (unsigned int shift = 16u; shift > 0u; shift -= 4u)
            {
                mmgr_line_ch(args->out, EMBED_CALL(cli_upper_hex, PdfCtx, .value = units[unit] >> (shift - 4u)));
            }
        }
    }
    mmgr_line_ch(args->out, '>');
}

// `text` as a PDF text string in UTF-16, for the document's title
EMBED_INLINE void cli_text_string(const PdfCtx *args)
{
    CliTextStringCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_print_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    cli_text_string_with(args, cell);
    g_platform_guard->buf_release(cell, g_print_owner);
}

// a number written with `positions` digits after the point, rounded
EMBED_INLINE void cli_fix(const PdfCtx *args)
{
    const double scale = (args->positions == 3u) ? 1000.0 : 100.0;
    const long long whole = arith_round_whole((double)args->value_f32 * scale);
    // the value's size, never negative
    const unsigned long long size = (unsigned long long)((whole < 0LL) ? -whole : whole);
    // a scale of 100 or 1000, which an unsigned long long represents whole
    const unsigned long long divisor = (unsigned long long)scale;
    if (whole < 0LL)
    {
        mmgr_line_ch(args->out, '-');
    }
    mmgr_line_decimal(args->out, size / divisor, 1u);
    mmgr_line_ch(args->out, '.');
    mmgr_line_decimal(args->out, size % divisor, args->positions);
}

EMBED_INLINE void cli_shade(const PdfCtx *args)
{
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(cli_fix, PdfCtx, .out = args->out, .value_f32 = (float)args->rgb[at] / 255.0f, .positions = 3u);
        mmgr_line_ch(args->out, ' ');
    }
    mmgr_line_put(args->out, "rg");
}

// one row's number or piece written at `x` on its baseline
EMBED_INLINE void machine_show(const PdfCtx *args)
{
    // the face at the text's size, 9.5 points
    mmgr_line_ch(args->out, '/');
    mmgr_line_put(args->out, args->face);
    mmgr_line_put(args->out, " 9.5 Tf 1 0 0 1 ");
    EMBED_CALL(cli_fix, PdfCtx, .out = args->out, .value_f32 = args->x, .positions = 2u);
    mmgr_line_ch(args->out, ' ');
    EMBED_CALL(cli_fix, PdfCtx, .out = args->out, .value_f32 = args->baseline, .positions = 2u);
    mmgr_line_put(args->out, " Tm ");
    cli_shade(args);
    mmgr_line_ch(args->out, ' ');
    cli_string(args);
    mmgr_line_put(args->out, " Tj\n");
}

// The content of one page: each row's number and pieces at their columns
EMBED_INLINE void cli_content(const PdfCtx *args)
{
    int gray = args->gray;
    unsigned char number_tint[3];
    if (gray)
    {
        EMBED_CALL(cli_print_text.color, CliPrintTextCfg, .text = "#888888", .length = 7u, .gray = 1,
                   .rgb = number_tint);
    }
    else
    {
        memor.cpy(&(MemoriaCfg){.dst = number_tint, .src = s_number_color, .bytes = 3u});
    }
    mmgr_line_put(args->out, "BT\n");
    const unsigned int first = args->page * args->positioned->rows_per_page;
    const unsigned int last = ((first + args->positioned->rows_per_page) < args->positioned->rows)
                                  ? (first + args->positioned->rows_per_page)
                                  : args->positioned->rows;
    for (unsigned int index = first; index < last; index += 1u)
    {
        const CliPrintRow *const row = &args->positioned->row[index];
        const float baseline = args->height - CLI_PRINT_MARGIN - ((float)(index - first) * CLI_PRINT_LEADING) -
                               (CLI_PRINT_LEADING * 0.75f);
        if (row->numbered)
        {
            char number[32];
            VerbaLinea line = {number, EMBED_SIZEOF(number), 0ULL};
            const unsigned long long width =
                (args->positioned->number_columns > 2ULL) ? (args->positioned->number_columns - 2ULL) : 0ULL;
            mmgr_line_decimal_columns(&line, row->number, (unsigned int)width);
            const unsigned long long length = mmgr_line_finish(&line);
            EMBED_CALL(machine_show, PdfCtx, .out = args->out, .face = "F1", .x = CLI_PRINT_MARGIN,
                       .baseline = baseline, .rgb = number_tint, .text = number,
                       .length = (length < EMBED_SIZEOF(number)) ? length : 0ULL);
        }
        for (unsigned int at = 0u; at < row->pieces; at += 1u)
        {
            const CliPrintPiece *const piece = &args->positioned->piece[row->first + at];
            static const char *const s_faces[4] = {"F1", "F2", "F3", "F4"};
            const float x =
                CLI_PRINT_MARGIN + ((float)(args->positioned->number_columns + piece->column) * CLI_PRINT_ADVANCE);
            EMBED_CALL(machine_show, PdfCtx, .out = args->out,
                       .face = s_faces[(piece->bold ? 1u : 0u) | (piece->italic ? 2u : 0u)], .x = x,
                       .baseline = baseline, .rgb = piece->color, .text = args->positioned->text + piece->text,
                       .length = piece->length);
        }
    }
    mmgr_line_put(args->out, "ET\n");
}

// the object `number` begun at the out's place, recorded among the offsets
EMBED_INLINE void cli_object(const PdfCtx *args)
{
    args->offsets[args->number - 1u] = args->out->at;
    mmgr_line_decimal(args->out, args->number, 1u);
    mmgr_line_put(args->out, " 0 obj\n");
}

void cli_print_pdf(const CliPrintLayoutListingOutCfg *args)
{
    unsigned long long *pages = args->pages;
    static const char *const s_faces[4] = {"Courier", "Courier-Bold", "Courier-Oblique", "Courier-BoldOblique"};
    const CliPrintLaid *const positioned = cli_print_layout_listing_out.position_out(args);
    float width = 0.0f;
    float height = 0.0f;
    EMBED_CALL(cli_print_layout_width.size, CliPrintLayoutWidthCfg, .layout = args->layout, .width = &width,
               .height = &height);
    // the pages printed, the objects' offsets and a page's contents, in cells sized to the pages arranged
    const unsigned int max = (positioned->pages < CLI_PRINT_PAGES) ? positioned->pages : CLI_PRINT_PAGES;
    unsigned int *const printed = g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)max + 1ULL) * EMBED_SIZEOF(unsigned int), g_print_owner);
    unsigned long long *const offsets =
        g_platform_guard->temporary_buf_alloc((7ULL + (2ULL * max)) * EMBED_SIZEOF(unsigned long long), g_print_owner);
    PlatformText content;
    platform_text_begun(&content, CLI_PDF_CONTENT_CAPACITY, platform_place_g_print_owner, PLATFORM_TIER_TEMPORARY);
    const int begun = content.cell != EMBED_NULL;
    *pages = 0ULL;
    if ((printed == EMBED_NULL) || (offsets == EMBED_NULL) || !begun)
    {
        // with no capacity to write it in, the call writes nothing
        g_platform_guard->buf_release(printed, g_print_owner);
        g_platform_guard->buf_release(offsets, g_print_owner);
        platform_text_ended(&content);
        return;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < positioned->pages; at += 1u)
    {
        if (EMBED_CALL(cli_print_table.prints, CliPrintCfg, .layout = args->layout, .page_u64 = at + 1ULL) &&
            (count < max))
        {
            printed[count] = at;
            count += 1u;
        }
    }
    // 1 the catalog, 2 the pages, 3 to 6 the faces, 7 the document's information; then each page and its contents,
    // two objects a page
    const unsigned int first_page = 8u;
    const unsigned int objects = 7u + (2u * count);
    mmgr_line_put(args->out, "%PDF-1.4\n%\xe2\xe3\xcf\xd3\n");
    EMBED_CALL(cli_object, PdfCtx, .out = args->out, .offsets = offsets, .number = 1u);
    mmgr_line_put(args->out, "<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
    EMBED_CALL(cli_object, PdfCtx, .out = args->out, .offsets = offsets, .number = 2u);
    mmgr_line_put(args->out, "<< /Type /Pages /Kids [");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(args->out, (at != 0u) ? " " : "");
        mmgr_line_decimal(args->out, first_page + (at * 2u), 1u);
        mmgr_line_put(args->out, " 0 R");
    }
    mmgr_line_put(args->out, "] /Count ");
    mmgr_line_decimal(args->out, count, 1u);
    mmgr_line_put(args->out, " >>\nendobj\n");
    for (unsigned int face = 0u; face < 4u; face += 1u)
    {
        EMBED_CALL(cli_object, PdfCtx, .out = args->out, .offsets = offsets, .number = 3u + face);
        mmgr_line_put(args->out, "<< /Type /Font /Subtype /Type1 /BaseFont /");
        mmgr_line_put(args->out, s_faces[face]);
        mmgr_line_put(args->out, " /Encoding /WinAnsiEncoding >>\nendobj\n");
    }
    EMBED_CALL(cli_object, PdfCtx, .out = args->out, .offsets = offsets, .number = 7u);
    mmgr_line_put(args->out, "<< /Title ");
    EMBED_CALL(cli_text_string, PdfCtx, .out = args->out, .text = args->listing->title);
    mmgr_line_put(args->out, " /Producer (orior) >>\nendobj\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int page = first_page + (at * 2u);
        EMBED_CALL(cli_object, PdfCtx, .out = args->out, .offsets = offsets, .number = page);
        mmgr_line_put(args->out, "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 ");
        EMBED_CALL(cli_fix, PdfCtx, .out = args->out, .value_f32 = width, .positions = 2u);
        mmgr_line_ch(args->out, ' ');
        EMBED_CALL(cli_fix, PdfCtx, .out = args->out, .value_f32 = height, .positions = 2u);
        mmgr_line_put(args->out, "] /Resources << /Font << /F1 3 0 R /F2 4 0 R /F3 5 0 R /F4 6 0 R >> >> /Contents ");
        mmgr_line_decimal(args->out, page + 1u, 1u);
        mmgr_line_put(args->out, " 0 R >>\nendobj\n");
        platform_text_reset(&content);
        EMBED_CALL(cli_content, PdfCtx, .positioned = positioned, .page = printed[at], .height = height,
                   .gray = args->layout->gray, .out = &content.line);
        const unsigned long long length = mmgr_line_ok(&content.line) ? platform_text_size(&content) : 0ULL;
        EMBED_CALL(cli_object, PdfCtx, .out = args->out, .offsets = offsets, .number = page + 1u);
        mmgr_line_put(args->out, "<< /Length ");
        mmgr_line_decimal(args->out, length, 1u);
        mmgr_line_put(args->out, " >>\nstream\n");
        mmgr_line_put_n(args->out, content.cell, length);
        mmgr_line_put(args->out, "endstream\nendobj\n");
    }
    const unsigned long long xref = args->out->at;
    mmgr_line_put(args->out, "xref\n0 ");
    mmgr_line_decimal(args->out, objects + 1u, 1u);
    mmgr_line_put(args->out, "\n0000000000 65535 f \n");
    for (unsigned int at = 0u; at < objects; at += 1u)
    {
        mmgr_line_decimal(args->out, offsets[at], 10u);
        mmgr_line_put(args->out, " 00000 n \n");
    }
    mmgr_line_put(args->out, "trailer\n<< /Size ");
    mmgr_line_decimal(args->out, objects + 1u, 1u);
    mmgr_line_put(args->out, " /Root 1 0 R /Info 7 0 R >>\nstartxref\n");
    mmgr_line_decimal(args->out, xref, 1u);
    mmgr_line_put(args->out, "\n%%EOF\n");
    *pages = count;
    g_platform_guard->buf_release(printed, g_print_owner);
    g_platform_guard->buf_release(offsets, g_print_owner);
    platform_text_ended(&content);
}
