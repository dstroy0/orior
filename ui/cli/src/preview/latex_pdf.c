// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_pdf.c: the items of the LaTeX layout written as PDF 1.4. pdf.c gives the shape of the objects, their offsets
// and the cross-reference table. A file of the faces goes in as a Type 0 font of Identity-H over a CIDFontType2 font,
// and a CID is a glyph id. Its program is a TrueType subset with the glyph ids of the file. A glyph that the text uses
// keeps its outline, and each other glyph is empty. archive_pack.c deflates each stream.
//
// A page of the PDF is a page of the layout, at 72 PDF points to 72.27 points of TeX. A run stands on its baseline at
// the foot of its rectangle, as each LaTeX run does. A rule is a filled rectangle. A box is a filled rectangle with a
// border of \fboxrule. A link of a run is a link annotation over its rectangle
#include "latex_pdf.h"

#include "latex_faces.h"
#include "latex_pictures.h"
#include "preview_latex.h"

#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/utf8/utf8.h"
#include "../editor/archive.h"
#include "endian/endian.h"

// The mark of a glyph that the text uses, in the high bit. The low bits hold the first character that maps to it
#define PDF_USED 0x80000000u
#define PDF_CHARACTER 0x001fffffu

// the tables that a subset keeps, in the order of their tags, and the rows of the tables that it changes
#define PDF_KEPT 9u
#define PDF_GLYF 2u
#define PDF_HEAD 3u
#define PDF_LOCA 6u
static const char s_kept[PDF_KEPT][5] = {"cvt ", "fpgm", "glyf", "head", "hhea", "hmtx", "loca", "maxp", "prep"};
// the tables that a subset cannot go without: glyf, head, hhea, hmtx, loca and maxp
static const int s_needed[PDF_KEPT] = {0, 0, 1, 1, 1, 1, 1, 1, 0};

// the width of a box's border, \fboxrule, 0.4pt in hundredths of a point
#define PDF_BORDER 40LL

// the bytes of a font's name, its tag and the terminator among them. A PostScript name holds 63 at most
#define PDF_NAME 80u

// the bfchar rows of one block of a ToUnicode CMap at most
#define PDF_BFCHAR 100u

// One file of the faces: its font, its first row among the marks, its first object, and whether a run uses it
typedef struct
{
    const Font *font;
    unsigned int base;
    unsigned int object;
    int used;
} PdfFile;

// The state of one write: the PDF, the offsets of its objects, the files and the marks of their glyphs. Then the items
// and their text read out of its cell. Then the row of the first item of each picture. `sheet` has one more than the
// count of the objects that a page of a PDF needs, 0 for any other picture. `framed` is 1 for a picture that does not
// read, whose frame draws alone. Then the count of the pictures, their first object, and the first of the objects of
// those pages
typedef struct
{
    PlatformText out;
    unsigned long long *offsets;
    PdfFile files[LATEX_FILES];
    unsigned int *marks;
    const CliPreviewItems *items;
    const char *text;
    unsigned int *picture;
    unsigned int *sheet;
    unsigned int *framed;
    unsigned int pictures;
    unsigned int first_picture;
    unsigned int first_sheet;
    unsigned int sheets_end;
} PdfWrite;

// the 16 bits of the font at `at`, high byte first
static unsigned int pdf_u16(const Font *font, unsigned long long at)
{
    return EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at);
}

// the 32 bits of the font at `at`, high byte first
static unsigned int pdf_u32(const Font *font, unsigned long long at)
{
    return (pdf_u16(font, at) << 16u) | pdf_u16(font, at + 2ULL);
}

// `length` up to the next multiple of 4
static unsigned long long pdf_padded(unsigned long long length)
{
    return (length + 3ULL) & ~3ULL;
}

// `hundredths` of a TeX point in thousandths of a PDF point, which is 72.27 / 72 of it, rounded
static long long pdf_milli(long long hundredths)
{
    const long long scaled = hundredths * 72000LL;
    return (scaled >= 0LL) ? ((scaled + 3613LL) / 7227LL) : -((3613LL - scaled) / 7227LL);
}

// a count of thousandths written as a number with three digits after the point
static void pdf_number(VerbaLinea *out, long long thousandths)
{
    // the size of a value is never negative
    const unsigned long long size = (unsigned long long)((thousandths < 0LL) ? -thousandths : thousandths);
    if (thousandths < 0LL)
    {
        mmgr_line_ch(out, '-');
    }
    mmgr_line_decimal(out, size / 1000ULL, 1u);
    mmgr_line_ch(out, '.');
    mmgr_line_decimal(out, size % 1000ULL, 3u);
}

// a rectangle from its left and its foot across its width and up its height, in thousandths of a PDF point
static void pdf_rectangle(VerbaLinea *out, long long left, long long foot, long long width, long long height)
{
    pdf_number(out, left);
    mmgr_line_ch(out, ' ');
    pdf_number(out, foot);
    mmgr_line_ch(out, ' ');
    pdf_number(out, width);
    mmgr_line_ch(out, ' ');
    pdf_number(out, height);
}

// the ink of the role `role` as its three parts, then `paint`
static void pdf_ink(VerbaLinea *out, unsigned int role, const char *paint)
{
    const unsigned int ink = EMBED_CALL(cli_preview_item.ink, CliPreviewItemCfg, .role = role);
    for (unsigned int shift = 24u; shift > 0u; shift -= 8u)
    {
        const unsigned int part = (ink >> (shift - 8u)) & 0xffu;
        pdf_number(out, (((long long)part * 1000LL) + 127LL) / 255LL);
        mmgr_line_ch(out, ' ');
    }
    mmgr_line_put(out, paint);
}

// `code` written as the hex of its UTF-16 units
static void pdf_units(VerbaLinea *out, unsigned int code)
{
    if (code >= 0x10000u)
    {
        mmgr_line_hex(out, 0xd800u + ((code - 0x10000u) >> 10u), 4u);
        mmgr_line_hex(out, 0xdc00u + ((code - 0x10000u) & 0x3ffu), 4u);
        return;
    }
    mmgr_line_hex(out, code, 4u);
}

// `length` bytes of `text` as the body of a PDF literal, each bracket and backslash after a backslash
static void pdf_literal(VerbaLinea *out, const char *text, unsigned int length)
{
    unsigned int at = 0u;
    while (at < length)
    {
        const embed_word plain =
            cellul.span_not(&(CatenaFinitaCfg){.src = text + at, .cap = (embed_word)(length - at), .other = "()\\"});
        (void)mmgr_line_put_n(out, text + at, plain);
        // a span is no longer than the bytes left, which an unsigned int counts
        at += (unsigned int)plain;
        if (at < length)
        {
            mmgr_line_ch(out, '\\');
            mmgr_line_ch(out, text[at]);
            at += 1u;
        }
    }
}

// the Adler-32 sum of `size` bytes of `data`, as zlib closes a deflated stream
static unsigned int pdf_adler(const unsigned char *data, unsigned long long size)
{
    unsigned long long low = 1ULL;
    unsigned long long high = 0ULL;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        low = (low + data[at]) % 65521ULL;
        high = (high + low) % 65521ULL;
    }
    // each half is below 65521
    return (unsigned int)((high << 16u) | low);
}

// the object `number` begun at the PDF's end, its offset recorded
static void pdf_object(PdfWrite *write, unsigned int number)
{
    write->offsets[number - 1u] = platform_text_size(&write->out);
    mmgr_line_decimal(&write->out.line, number, 1u);
    mmgr_line_put(&write->out.line, " 0 obj\n");
}

// The object `number` as a stream of `size` bytes of `data`, in a zlib stream where the deflate fits. The entries
// `entries` go in its dictionary after the length. 1, or 0 where the pool cannot meet the deflate's cell
static int pdf_stream(PdfWrite *write, unsigned int number, const unsigned char *data, unsigned long long size,
                      const char *entries)
{
    // the fixed codes take 9 bits at most for each byte, and the zlib stream adds 2 bytes before and 4 after
    const unsigned long long capacity = size + (size / 8ULL) + 64ULL;
    unsigned char *const packed = g_platform_guard->temporary_buf_alloc(capacity + 6ULL, g_preview_owner);
    if (packed == EMBED_NULL)
    {
        return 0;
    }
    const unsigned long long deflated = (size == 0ULL)
                                            ? 0ULL
                                            : EMBED_CALL(cli_archive_size.deflate, CliArchiveSizeCfg, .data = data,
                                                         .size = size, .out = packed + 2, .capacity = capacity);
    VerbaLinea *const out = &write->out.line;
    pdf_object(write, number);
    mmgr_line_put(out, "<< /Length ");
    if (deflated != 0ULL)
    {
        // a zlib header for deflate in a window of 32 KiB, with no dictionary
        packed[0] = 0x78u;
        packed[1] = 0x01u;
        (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = packed + 2ULL + deflated, .val = pdf_adler(data, size),
                         .width = MMGR_ENDIAN_32);
        mmgr_line_decimal(out, deflated + 6ULL, 1u);
        mmgr_line_put(out, " /Filter /FlateDecode");
    }
    else
    {
        mmgr_line_decimal(out, size, 1u);
    }
    mmgr_line_put(out, entries);
    mmgr_line_put(out, " >>\nstream\n");
    // a stream's bytes go in as they are, each a char of the PDF
    (void)mmgr_line_put_n(out, (deflated != 0ULL) ? (const char *)packed : (const char *)data,
                          (deflated != 0ULL) ? (deflated + 6ULL) : size);
    mmgr_line_put(out, "\nendstream\nendobj\n");
    g_platform_guard->buf_release(packed, g_preview_owner);
    return 1;
}

// the item `at` of `items`, read out of its cell
static CliPreviewItem pdf_item(const CliPreviewItems *items, unsigned int at)
{
    CliPreviewItem item = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = items->cell, .offset = CLI_PREVIEW_ITEM_AT(at), .dst = &item, .bytes = EMBED_SIZEOF(item)});
    return item;
}

// the glyph of `code` in the file's font, 0 where the font has none
static unsigned int pdf_glyph(const Font *font, unsigned int code)
{
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    return (glyph < font->glyphs) ? glyph : 0u;
}

// The place of the font's table directory in its file: the first font's of a collection, else the file's start
static unsigned long long pdf_directory(const Font *font)
{
    // the tag of a collection reads "ttcf"
    return (pdf_u32(font, 0ULL) == 0x74746366u) ? pdf_u32(font, 12ULL) : 0ULL;
}

// The place and the length of the table `tag` of the font. 1, or 0 where the font has none in its bytes
static int pdf_table(const Font *font, const char *tag, unsigned long long *at_out, unsigned long long *length_out)
{
    const unsigned long long directory = pdf_directory(font);
    const unsigned int tables = pdf_u16(font, directory + 4ULL);
    const unsigned int sought = (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg,
                                                         .src = (const unsigned char *)tag, .width = MMGR_ENDIAN_32);
    for (unsigned int at = 0u; at < tables; at += 1u)
    {
        const unsigned long long record = directory + 12ULL + (16ULL * at);
        if (pdf_u32(font, record) == sought)
        {
            *at_out = pdf_u32(font, record + 8ULL);
            *length_out = pdf_u32(font, record + 12ULL);
            return (*at_out + *length_out) <= font->size;
        }
    }
    return 0;
}

// each glyph that a run uses marked among the marks of its file, with the first character that maps to it
static void pdf_marked(PdfWrite *write)
{
    const CliPreviewItems *const items = write->items;
    for (unsigned int at = 0u; at < items->items; at += 1u)
    {
        const CliPreviewItem item = pdf_item(items, at);
        const unsigned int file =
            (item.type == CLI_PREVIEW_ITEM_TEXT) ? latex_file_of(item.face, item.flags) : LATEX_FILES;
        if ((file >= LATEX_FILES) || (write->files[file].font == EMBED_NULL))
        {
            continue;
        }
        PdfFile *const one = &write->files[file];
        unsigned int *const marks = write->marks + one->base;
        one->used = 1;
        // the glyph of no character goes in every subset
        marks[0] |= PDF_USED;
        const char *const run = write->text + item.text;
        unsigned long long place = 0ULL;
        while (place < item.length)
        {
            unsigned long long bytes = 1ULL;
            const unsigned int code = EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = run, .at = place,
                                                 .size = item.length, .length = &bytes);
            const unsigned int glyph = pdf_glyph(one->font, code);
            marks[glyph] |= PDF_USED | (((marks[glyph] & PDF_CHARACTER) == 0u) ? (code & PDF_CHARACTER) : 0u);
            place += (bytes != 0ULL) ? bytes : 1ULL;
        }
    }
}

// each glyph that a composite glyph among the marks takes as a part, marked, until no mark is new
static void pdf_components(const Font *font, unsigned int *marks)
{
    int grown = 1;
    while (grown)
    {
        grown = 0;
        for (unsigned int glyph = 0u; glyph < font->glyphs; glyph += 1u)
        {
            unsigned long long from = 0ULL;
            unsigned long long to = 0ULL;
            // a composite glyph has a count of contours below 0
            if (((marks[glyph] & PDF_USED) == 0u) ||
                !EMBED_CALL(font_glyph_table.glyph_range, FontGlyphCfg, .font = font, .glyph = glyph, .from = &from,
                            .to = &to) ||
                (to < from + 10ULL) || (EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = from) >= 0))
            {
                continue;
            }
            // each part: its flags, its glyph, its two offsets, then its scale. Flag 0x20 says more parts come
            unsigned long long place = from + 10ULL;
            unsigned int flags = 0x20u;
            while (((flags & 0x20u) != 0u) && (place + 4ULL <= to))
            {
                flags = pdf_u16(font, place);
                const unsigned int part = pdf_u16(font, place + 2ULL);
                if ((part < font->glyphs) && ((marks[part] & PDF_USED) == 0u))
                {
                    marks[part] |= PDF_USED;
                    grown = 1;
                }
                const unsigned long long offsets = ((flags & 0x01u) != 0u) ? 4ULL : 2ULL;
                const unsigned long long scale = ((flags & 0x08u) != 0u)   ? 2ULL
                                                 : ((flags & 0x40u) != 0u) ? 4ULL
                                                 : ((flags & 0x80u) != 0u) ? 8ULL
                                                                           : 0ULL;
                place += 4ULL + offsets + scale;
            }
        }
    }
}

// the 32 bit sum of the words of `length` bytes at `bytes`, the bytes past it to the next word zero
static unsigned int pdf_sum(const unsigned char *bytes, unsigned long long length)
{
    unsigned int sum = 0u;
    for (unsigned long long at = 0ULL; at < length; at += 4ULL)
    {
        sum += (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = bytes + at, .width = MMGR_ENDIAN_32);
    }
    return sum;
}

// The subset of the font for the glyphs that `marks` marks, with their glyph ids, and its size. A glyph with no mark
// has no outline. The call writes the bytes into `cell` where that is not EMBED_NULL, a cell of the size and zero. 0
// where the font lacks a table that a subset needs
static unsigned long long pdf_subset(const Font *font, const unsigned int *marks, unsigned char *cell)
{
    unsigned long long at[PDF_KEPT] = {0};
    unsigned long long size[PDF_KEPT] = {0};
    unsigned long long place[PDF_KEPT] = {0};
    int has[PDF_KEPT] = {0};
    unsigned int tables = 0u;
    for (unsigned int kept = 0u; kept < PDF_KEPT; kept += 1u)
    {
        has[kept] = pdf_table(font, s_kept[kept], &at[kept], &size[kept]);
        if (!has[kept] && s_needed[kept])
        {
            return 0ULL;
        }
        tables += has[kept] ? 1u : 0u;
    }
    // the glyphs' outlines, each at a multiple of 4, and the long form of loca
    size[PDF_GLYF] = 0ULL;
    for (unsigned int glyph = 0u; glyph < font->glyphs; glyph += 1u)
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        if (((marks[glyph] & PDF_USED) != 0u) && EMBED_CALL(font_glyph_table.glyph_range, FontGlyphCfg, .font = font,
                                                            .glyph = glyph, .from = &from, .to = &to))
        {
            size[PDF_GLYF] += pdf_padded(to - from);
        }
    }
    size[PDF_LOCA] = 4ULL * ((unsigned long long)font->glyphs + 1ULL);
    unsigned long long total = 12ULL + (16ULL * tables);
    for (unsigned int kept = 0u; kept < PDF_KEPT; kept += 1u)
    {
        place[kept] = total;
        total += has[kept] ? pdf_padded(size[kept]) : 0ULL;
    }
    if (cell == EMBED_NULL)
    {
        return total;
    }
    // the header: the version of TrueType outlines, the count of tables and the three numbers of their search
    unsigned int search = 1u;
    unsigned int selector = 0u;
    while ((search * 2u) <= tables)
    {
        search *= 2u;
        selector += 1u;
    }
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell, .val = 0x00010000u, .width = MMGR_ENDIAN_32);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + 4, .val = tables, .width = MMGR_ENDIAN_16);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + 6, .val = search * 16u, .width = MMGR_ENDIAN_16);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + 8, .val = selector, .width = MMGR_ENDIAN_16);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + 10, .val = (tables - search) * 16u,
                     .width = MMGR_ENDIAN_16);
    for (unsigned int kept = 0u; kept < PDF_KEPT; kept += 1u)
    {
        if (has[kept] && (kept != PDF_GLYF) && (kept != PDF_LOCA))
        {
            memor.cpy(&(MemoriaCfg){.dst = cell + place[kept], .src = font->data + at[kept], .bytes = size[kept]});
        }
    }
    // head: the sum of the file comes last, and loca takes its long form
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + place[PDF_HEAD] + 8, .val = 0u,
                     .width = MMGR_ENDIAN_32);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + place[PDF_HEAD] + 50, .val = 1u,
                     .width = MMGR_ENDIAN_16);
    unsigned long long outlines = 0ULL;
    for (unsigned int glyph = 0u; glyph < font->glyphs; glyph += 1u)
    {
        // each outline's place in glyf is below the 32 bits of a file's size
        (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + place[PDF_LOCA] + (4ULL * glyph),
                         .val = (unsigned int)outlines, .width = MMGR_ENDIAN_32);
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        if (((marks[glyph] & PDF_USED) != 0u) && EMBED_CALL(font_glyph_table.glyph_range, FontGlyphCfg, .font = font,
                                                            .glyph = glyph, .from = &from, .to = &to))
        {
            memor.cpy(
                &(MemoriaCfg){.dst = cell + place[PDF_GLYF] + outlines, .src = font->data + from, .bytes = to - from});
            outlines += pdf_padded(to - from);
        }
    }
    // the last place in loca is below the 32 bits of a file's size
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + place[PDF_LOCA] + (4ULL * font->glyphs),
                     .val = (unsigned int)outlines, .width = MMGR_ENDIAN_32);
    unsigned long long entry = 12ULL;
    for (unsigned int kept = 0u; kept < PDF_KEPT; kept += 1u)
    {
        if (!has[kept])
        {
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = cell + entry, .src = s_kept[kept], .bytes = 4u});
        (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + entry + 4,
                         .val = pdf_sum(cell + place[kept], size[kept]), .width = MMGR_ENDIAN_32);
        // a table's place and size are below the 32 bits of a file's size
        (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + entry + 8, .val = (unsigned int)place[kept],
                         .width = MMGR_ENDIAN_32);
        (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + entry + 12, .val = (unsigned int)size[kept],
                         .width = MMGR_ENDIAN_32);
        entry += 16ULL;
    }
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = cell + place[PDF_HEAD] + 8,
                     .val = 0xb1b0afbau - pdf_sum(cell, total), .width = MMGR_ENDIAN_32);
    return total;
}

// The name of the file `file`: a tag of six capitals, a plus and the font's PostScript name. A font with no name of
// the safe characters within the bound takes OriorFace
static void pdf_font_name(const Font *font, unsigned int file, char *name)
{
    VerbaLinea line = {name, PDF_NAME, 0ULL};
    mmgr_line_put(&line, "ORIOR");
    // the tag's last capital is the file's row, A to I
    mmgr_line_ch(&line, (char)('A' + file));
    mmgr_line_ch(&line, '+');
    const unsigned long long tag = line.at;
    unsigned long long table = 0ULL;
    unsigned long long length = 0ULL;
    const unsigned int count = pdf_table(font, "name", &table, &length) ? pdf_u16(font, table + 2ULL) : 0u;
    const unsigned long long strings = table + pdf_u16(font, table + 4ULL);
    int named = 0;
    for (unsigned int record = 0u; (record < count) && !named; record += 1u)
    {
        const unsigned long long row = table + 6ULL + (12ULL * record);
        const unsigned int platform = pdf_u16(font, row);
        const unsigned int units = pdf_u16(font, row + 8ULL) / 2u;
        // the PostScript name is name 6, and the Unicode and Windows platforms hold it in UTF-16
        if ((pdf_u16(font, row + 6ULL) != 6u) || ((platform != 0u) && (platform != 3u)) || (units == 0u) ||
            ((tag + units) >= PDF_NAME))
        {
            continue;
        }
        const unsigned long long text = strings + pdf_u16(font, row + 10ULL);
        line.at = tag;
        named = 1;
        for (unsigned int unit = 0u; (unit < units) && named; unit += 1u)
        {
            const unsigned int code = pdf_u16(font, text + (2ULL * unit));
            named = (code > 0x20u) && (code < 0x7fu) &&
                    (cellul.chr(&(CatenaFinitaCfg){.src = "()<>[]{}/%#", .cap = 11u, .byte = (embed_u8)code}) ==
                     EMBED_NULL);
            // a safe character is ASCII, a char
            mmgr_line_ch(&line, (char)code);
        }
    }
    if (!named)
    {
        line.at = tag;
        mmgr_line_put(&line, "OriorFace");
    }
    (void)mmgr_line_finish(&line);
}

// a value in the font's units in thousandths of the font's em
static long long pdf_em(const Font *font, long long units)
{
    const long long em = (font->units > 0.0f) ? (long long)font->units : 1000LL;
    const long long scaled = units * 1000000LL;
    return (scaled >= 0LL) ? ((scaled + (em / 2LL)) / em) : -(((em / 2LL) - scaled) / em);
}

// The ToUnicode CMap of the file `file`, as the object `number`. Each used glyph that a character maps to has that
// character. A ligature has the characters that it joins, and an old style figure or a small capital has the one that
// it stands for. Thus a reader copies the letters. The result is 1, or 0 where the pool cannot meet its cells
static int pdf_to_unicode(PdfWrite *write, unsigned int file, unsigned int number)
{
    const PdfFile *const one = &write->files[file];
    const unsigned int *const marks = write->marks + one->base;
    unsigned int rows = 0u;
    for (unsigned int glyph = 0u; glyph < one->font->glyphs; glyph += 1u)
    {
        rows += ((marks[glyph] & PDF_CHARACTER) != 0u) ? 1u : 0u;
    }
    PlatformText cmap;
    platform_text_begun(&cmap, CLI_LATEX_PDF_BYTES, platform_place_g_preview_owner, PLATFORM_TIER_TEMPORARY);
    if (cmap.cell == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea *const out = &cmap.line;
    mmgr_line_put(out, "/CIDInit /ProcSet findresource begin\n12 dict begin\nbegincmap\n/CIDSystemInfo << /Registry "
                       "(Adobe) /Ordering (UCS) /Supplement 0 >> def\n/CMapName /Adobe-Identity-UCS def\n/CMapType 2 "
                       "def\n1 begincodespacerange\n<0000> <ffff>\nendcodespacerange\n");
    unsigned int left = rows;
    unsigned int block = 0u;
    for (unsigned int glyph = 0u; glyph < one->font->glyphs; glyph += 1u)
    {
        if ((marks[glyph] & PDF_CHARACTER) == 0u)
        {
            continue;
        }
        if (block == 0u)
        {
            mmgr_line_decimal(out, (left < PDF_BFCHAR) ? left : PDF_BFCHAR, 1u);
            mmgr_line_put(out, " beginbfchar\n");
        }
        mmgr_line_ch(out, '<');
        mmgr_line_hex(out, glyph, 4u);
        mmgr_line_put(out, "> <");
        unsigned int parts[LATEX_LIGATURE_LONGEST];
        const unsigned int joined = latex_file_ligature_parts(file, marks[glyph] & PDF_CHARACTER, parts);
        for (unsigned int part = 0u; part < joined; part += 1u)
        {
            pdf_units(out, parts[part]);
        }
        if (joined == 0u)
        {
            pdf_units(out, latex_file_plain(file, marks[glyph] & PDF_CHARACTER));
        }
        mmgr_line_put(out, ">\n");
        block += 1u;
        left -= 1u;
        if ((block == PDF_BFCHAR) || (left == 0u))
        {
            mmgr_line_put(out, "endbfchar\n");
            block = 0u;
        }
    }
    mmgr_line_put(out, "endcmap\nCMapName currentdict /CMap defineresource pop\nend\nend\n");
    const int whole = mmgr_line_ok(out);
    const int put = whole && pdf_stream(write, number, (const unsigned char *)cmap.cell, platform_text_size(&cmap), "");
    platform_text_ended(&cmap);
    return put;
}

// The five objects of the file `file` from its first: the Type 0 font, its CIDFontType2 font, its descriptor, its
// subset and its ToUnicode CMap. A font that its license keeps out of a document has no subset, and a reader takes
// another in its place. 1, or 0 where the pool cannot meet the cells
static int pdf_font(PdfWrite *write, unsigned int file)
{
    const PdfFile *const one = &write->files[file];
    const Font *const font = one->font;
    const unsigned int *const marks = write->marks + one->base;
    VerbaLinea *const out = &write->out.line;
    const unsigned int first = one->object;
    char name[PDF_NAME];
    pdf_font_name(font, file, name);
    unsigned long long os2 = 0ULL;
    unsigned long long os2_length = 0ULL;
    const int has_os2 = pdf_table(font, "OS/2", &os2, &os2_length);
    // fsType 2 forbids an embed, and bit 0x200 allows only bitmaps
    const unsigned int kind = has_os2 ? pdf_u16(font, os2 + 8ULL) : 0u;
    const int embedded = ((kind & 0x000fu) != 0x0002u) && ((kind & 0x0200u) == 0u);
    pdf_object(write, first);
    mmgr_line_put(out, "<< /Type /Font /Subtype /Type0 /BaseFont /");
    mmgr_line_put(out, name);
    mmgr_line_put(out, " /Encoding /Identity-H /DescendantFonts [");
    mmgr_line_decimal(out, first + 1u, 1u);
    mmgr_line_put(out, " 0 R] /ToUnicode ");
    mmgr_line_decimal(out, first + 4u, 1u);
    mmgr_line_put(out, " 0 R >>\nendobj\n");
    pdf_object(write, first + 1u);
    mmgr_line_put(out, "<< /Type /Font /Subtype /CIDFontType2 /BaseFont /");
    mmgr_line_put(out, name);
    mmgr_line_put(out, " /CIDSystemInfo << /Registry (Adobe) /Ordering (Identity) /Supplement 0 >> /FontDescriptor ");
    mmgr_line_decimal(out, first + 2u, 1u);
    mmgr_line_put(out, " 0 R /CIDToGIDMap /Identity /DW 0 /W [");
    for (unsigned int glyph = 0u; glyph < font->glyphs; glyph += 1u)
    {
        if ((marks[glyph] & PDF_USED) == 0u)
        {
            continue;
        }
        // an advance in font units is below 65536
        const float advance = EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = font, .glyph = glyph);
        mmgr_line_decimal(out, glyph, 1u);
        mmgr_line_put(out, " [");
        pdf_number(out, pdf_em(font, (long long)advance));
        mmgr_line_put(out, "] ");
    }
    mmgr_line_put(out, "] >>\nendobj\n");
    unsigned long long head = 0ULL;
    unsigned long long head_length = 0ULL;
    (void)pdf_table(font, "head", &head, &head_length);
    unsigned long long post = 0ULL;
    unsigned long long post_length = 0ULL;
    // the angle is a 16.16 number of degrees, its 32 bits signed
    const long long angle =
        pdf_table(font, "post", &post, &post_length) ? (long long)(int)pdf_u32(font, post + 4ULL) : 0LL;
    // OS/2 from its version 2 holds the height of a capital
    const long long capital = (has_os2 && (pdf_u16(font, os2) >= 2u))
                                  ? (long long)EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = os2 + 88ULL)
                                  : (long long)font->ascent;
    pdf_object(write, first + 2u);
    mmgr_line_put(out, "<< /Type /FontDescriptor /FontName /");
    mmgr_line_put(out, name);
    mmgr_line_put(out, " /Flags 4 /FontBBox [");
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const long long value = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = head + 36ULL + (2ULL * corner));
        pdf_number(out, pdf_em(font, value));
        mmgr_line_put(out, (corner < 3u) ? " " : "");
    }
    mmgr_line_put(out, "] /ItalicAngle ");
    pdf_number(out, (angle * 1000LL) / 65536LL);
    mmgr_line_put(out, " /Ascent ");
    pdf_number(out, pdf_em(font, (long long)font->ascent));
    mmgr_line_put(out, " /Descent ");
    pdf_number(out, pdf_em(font, (long long)font->descent));
    mmgr_line_put(out, " /CapHeight ");
    pdf_number(out, pdf_em(font, capital));
    mmgr_line_put(out, " /StemV 80");
    const unsigned long long size = embedded ? pdf_subset(font, marks, EMBED_NULL) : 0ULL;
    if (size != 0ULL)
    {
        mmgr_line_put(out, " /FontFile2 ");
        mmgr_line_decimal(out, first + 3u, 1u);
        mmgr_line_put(out, " 0 R");
    }
    mmgr_line_put(out, " >>\nendobj\n");
    int put = 1;
    if (size != 0ULL)
    {
        unsigned char *const cell = g_platform_guard->temporary_buf_alloc(size, g_preview_owner);
        if (cell == EMBED_NULL)
        {
            return 0;
        }
        memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = size});
        (void)pdf_subset(font, marks, cell);
        char entries[40];
        VerbaLinea line = {entries, EMBED_SIZEOF(entries), 0ULL};
        mmgr_line_put(&line, " /Length1 ");
        mmgr_line_decimal(&line, size, 1u);
        (void)mmgr_line_finish(&line);
        put = pdf_stream(write, first + 3u, cell, size, entries);
        g_platform_guard->buf_release(cell, g_preview_owner);
    }
    else
    {
        pdf_object(write, first + 3u);
        mmgr_line_put(out, "null\nendobj\n");
    }
    return put && pdf_to_unicode(write, file, first + 4u);
}

// A run at its left and its baseline, in its file's glyph ids. A run with a link puts its annotation in `annots`
static void pdf_run(const PdfWrite *write, const CliPreviewItem *item, const long long *place, VerbaLinea *content,
                    VerbaLinea *annots)
{
    const unsigned int file = latex_file_of(item->face, item->flags);
    if ((file >= LATEX_FILES) || (write->files[file].font == EMBED_NULL))
    {
        return;
    }
    const Font *const font = write->files[file].font;
    mmgr_line_put(content, "BT /F");
    mmgr_line_decimal(content, file, 1u);
    mmgr_line_ch(content, ' ');
    pdf_number(content, pdf_milli(item->size));
    mmgr_line_put(content, " Tf ");
    pdf_ink(content, item->role, "rg 1 0 0 1 ");
    pdf_number(content, place[0]);
    mmgr_line_ch(content, ' ');
    pdf_number(content, place[1]);
    mmgr_line_put(content, " Tm <");
    const char *const run = write->text + item->text;
    unsigned long long at = 0ULL;
    while (at < item->length)
    {
        unsigned long long bytes = 1ULL;
        const unsigned int code =
            EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = run, .at = at, .size = item->length, .length = &bytes);
        mmgr_line_hex(content, pdf_glyph(font, code), 4u);
        at += (bytes != 0ULL) ? bytes : 1ULL;
    }
    mmgr_line_put(content, "> Tj ET\n");
    if (item->link_length == 0u)
    {
        return;
    }
    mmgr_line_put(annots, "<< /Type /Annot /Subtype /Link /Rect [");
    pdf_number(annots, place[0]);
    mmgr_line_ch(annots, ' ');
    pdf_number(annots, place[1]);
    mmgr_line_ch(annots, ' ');
    pdf_number(annots, place[2]);
    mmgr_line_ch(annots, ' ');
    pdf_number(annots, place[3]);
    mmgr_line_put(annots, "] /Border [0 0 0] /A << /S /URI /URI (");
    pdf_literal(annots, write->text + item->link, item->link_length);
    mmgr_line_put(annots, ") >> >>\n");
}

// the place of the picture `item` among the pictures of the write, their count where none has its path and its page
static unsigned int pdf_picture_of(const PdfWrite *write, const CliPreviewItem *item)
{
    for (unsigned int at = 0u; at < write->pictures; at += 1u)
    {
        const CliPreviewItem other = pdf_item(write->items, write->picture[at]);
        if ((other.length == item->length) && (other.page == item->page) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = write->text + other.text, .other = write->text + item->text, .bytes = item->length}) == 0))
        {
            return at;
        }
    }
    return write->pictures;
}

// the path of the picture at the place `at` into `path`. 1, or 0 where it does not fit
static int pdf_picture_path(const PdfWrite *write, unsigned int at, char path[PATH_MAX_LEN])
{
    const CliPreviewItem item = pdf_item(write->items, write->picture[at]);
    VerbaLinea line = {path, PATH_MAX_LEN, 0ULL};
    (void)mmgr_line_put_n(&line, write->text + item.text, item.length);
    return mmgr_line_finish(&line) != 0ULL;
}

// an object of a page of a PDF begun in the write `context`. One past those counted has no offset to record
static void pdf_sheet_begun(void *context, unsigned int number)
{
    PdfWrite *const write = context;
    if (number < write->sheets_end)
    {
        pdf_object(write, number);
    }
}

// The page of the PDF file that the picture at the place `at` shows, put as a form with its objects from `first`. Their
// count goes into `objects`. A `first` of 0 counts them alone. 1, or 0 where the file is no PDF that reads
static int pdf_sheet(PdfWrite *write, unsigned int at, unsigned int first, unsigned int *objects)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    *objects = 0u;
    unsigned char *const bytes = pdf_picture_path(write, at, path) ? latex_picture_pdf(path, &size) : EMBED_NULL;
    const int read =
        (bytes != EMBED_NULL) &&
        (EMBED_CALL(formats_pdf.form, PdfCfg, .bytes = bytes, .size = size,
                    .page = pdf_item(write->items, write->picture[at]).page, .number = write->first_picture + at,
                    .first = first, .objects = objects, .out = (first != 0u) ? &write->out.line : EMBED_NULL,
                    .begun = pdf_sheet_begun, .context = write, .owner = g_preview_owner) == PDF_READ);
    g_platform_guard->buf_release(bytes, g_preview_owner);
    return read;
}

// The pictures of the items listed, each path and page once. The rows go in a cell of their count, with one more than
// the count of the objects of each page of a PDF. 1, or 0 where the pool cannot meet it
static int pdf_pictures_listed(PdfWrite *write)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < write->items->items; at += 1u)
    {
        count += (pdf_item(write->items, at).type == CLI_PREVIEW_ITEM_PICTURE) ? 1u : 0u;
    }
    write->picture = g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)count + 1ULL) * 3ULL * EMBED_SIZEOF(unsigned int), g_preview_owner);
    if (write->picture == EMBED_NULL)
    {
        return 0;
    }
    write->sheet = write->picture + count + 1u;
    write->framed = write->sheet + count + 1u;
    for (unsigned int at = 0u; at < write->items->items; at += 1u)
    {
        const CliPreviewItem item = pdf_item(write->items, at);
        if ((item.type == CLI_PREVIEW_ITEM_PICTURE) && (pdf_picture_of(write, &item) == write->pictures))
        {
            write->picture[write->pictures] = at;
            write->pictures += 1u;
        }
    }
    for (unsigned int at = 0u; at < write->pictures; at += 1u)
    {
        unsigned int objects = 0u;
        write->sheet[at] = pdf_sheet(write, at, 0u, &objects) ? objects + 1u : 0u;
        char path[PATH_MAX_LEN];
        const int reads = (write->sheet[at] != 0u) || (pdf_picture_path(write, at, path) && latex_picture_reads(path));
        write->framed[at] = reads ? 0u : 1u;
    }
    return 1;
}

// The JPEG file at `path` with the head `head` as the image object `number`. Its bytes go in as they are, and the
// reader of the PDF decodes them. The Adobe form of CMYK takes its samples inverted. 1, or 0 where the file does not
// read
static int pdf_jpeg(PdfWrite *write, unsigned int number, const char *path, const JpegHead *head)
{
    unsigned long long size = 0ULL;
    unsigned long long got = 0ULL;
    if (!platform_file_size(path, &size))
    {
        return 0;
    }
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(size, g_preview_owner);
    const int read = (bytes != EMBED_NULL) && platform_file_read(path, bytes, size, &got);
    if (read)
    {
        VerbaLinea *const out = &write->out.line;
        pdf_object(write, number);
        mmgr_line_put(out, "<< /Type /XObject /Subtype /Image /Width ");
        mmgr_line_decimal(out, head->width, 1u);
        mmgr_line_put(out, " /Height ");
        mmgr_line_decimal(out, head->height, 1u);
        mmgr_line_put(out, (head->components == 1u)
                               ? " /ColorSpace /DeviceGray"
                               : ((head->components == 3u) ? " /ColorSpace /DeviceRGB" : " /ColorSpace /DeviceCMYK"));
        mmgr_line_put(out, head->inverted ? " /Decode [1 0 1 0 1 0 1 0]" : "");
        mmgr_line_put(out, " /BitsPerComponent 8 /Filter /DCTDecode /Length ");
        mmgr_line_decimal(out, got, 1u);
        mmgr_line_put(out, " >>\nstream\n");
        // a stream's bytes go in as they are, each a char of the PDF
        (void)mmgr_line_put_n(out, (const char *)bytes, got);
        mmgr_line_put(out, "\nendstream\nendobj\n");
    }
    g_platform_guard->buf_release(bytes, g_preview_owner);
    return read;
}

// The picture at the place `at` as an image of the PDF, at the size of its file. The page of a PDF goes in as a form,
// with its objects from `first`. A file that does not read gives one white pixel. 1, or 0 where the pool cannot meet
// the cells, or where a file changed under the write
static int pdf_picture(PdfWrite *write, unsigned int at, unsigned int first)
{
    char path[PATH_MAX_LEN];
    const int named_whole = pdf_picture_path(write, at, path);
    if (write->sheet[at] != 0u)
    {
        unsigned int objects = 0u;
        return pdf_sheet(write, at, first, &objects) && ((objects + 1u) == write->sheet[at]);
    }
    JpegHead head = {0};
    if (named_whole && latex_picture_jpeg(path, &head) && pdf_jpeg(write, write->first_picture + at, path, &head))
    {
        return 1;
    }
    Raster picture = {0};
    const int read = named_whole && latex_picture_read(path, &picture);
    const unsigned int width = read ? picture.width : 1u;
    const unsigned int height = read ? picture.height : 1u;
    const unsigned long long pixels = (unsigned long long)width * height;
    unsigned char *const samples = g_platform_guard->temporary_buf_alloc(pixels * 3ULL, g_preview_owner);
    int put = 0;
    if (samples != EMBED_NULL)
    {
        for (unsigned long long pixel = 0ULL; pixel < pixels; pixel += 1ULL)
        {
            const Color color = read ? picture.pixels[pixel] : FORMATS_RGB(0xffu, 0xffu, 0xffu);
            // each channel is a byte
            samples[3ULL * pixel] = (unsigned char)RED_OF(color);
            samples[(3ULL * pixel) + 1ULL] = (unsigned char)GREEN_OF(color);
            samples[(3ULL * pixel) + 2ULL] = (unsigned char)BLUE_OF(color);
        }
        char entries[128];
        VerbaLinea named = {entries, EMBED_SIZEOF(entries), 0ULL};
        mmgr_line_put(&named, " /Type /XObject /Subtype /Image /Width ");
        mmgr_line_decimal(&named, width, 1u);
        mmgr_line_put(&named, " /Height ");
        mmgr_line_decimal(&named, height, 1u);
        mmgr_line_put(&named, " /ColorSpace /DeviceRGB /BitsPerComponent 8");
        put = (mmgr_line_finish(&named) != 0ULL) &&
              pdf_stream(write, write->first_picture + at, samples, pixels * 3ULL, entries);
    }
    g_platform_guard->buf_release(samples, g_preview_owner);
    latex_picture_released(&picture);
    return put;
}

// The page `page` drawn into `content`, each item that stands on it at its place, and its links into `annots`
static void pdf_page_put(PdfWrite *write, unsigned int page, VerbaLinea *content, VerbaLinea *annots)
{
    const CliPreviewItems *const items = write->items;
    // the page's foot down the column, the origin of the PDF's page
    const long long page_foot = (long long)items->page_gap +
                                ((long long)page * (long long)(items->page_height + items->page_gap)) +
                                (long long)items->page_height;
    const long long border = pdf_milli(PDF_BORDER);
    for (unsigned int at = 0u; at < items->items; at += 1u)
    {
        const CliPreviewItem item = pdf_item(items, at);
        if ((item.type == CLI_PREVIEW_ITEM_BLOCK) || (cli_preview_page_of(items, item.y) != page))
        {
            continue;
        }
        // the item's left, foot, right and top on the page, in thousandths of a PDF point
        const long long place[4] = {pdf_milli(item.x), pdf_milli(page_foot - item.y - item.height),
                                    pdf_milli((long long)item.x + item.width), pdf_milli(page_foot - item.y)};
        if (item.type == CLI_PREVIEW_ITEM_TEXT)
        {
            pdf_run(write, &item, place, content, annots);
        }
        else if ((item.type == CLI_PREVIEW_ITEM_RULE) ||
                 ((item.type == CLI_PREVIEW_ITEM_BOX) && (item.role != CLI_PREVIEW_ROLE_NONE)))
        {
            pdf_ink(content, item.role, "rg ");
            pdf_rectangle(content, place[0], place[1], place[2] - place[0], place[3] - place[1]);
            mmgr_line_put(content, " re f\n");
        }
        const int framed =
            (item.type == CLI_PREVIEW_ITEM_PICTURE) && (write->framed[pdf_picture_of(write, &item)] != 0u);
        if (((item.type == CLI_PREVIEW_ITEM_BOX) && (item.stroke != CLI_PREVIEW_ROLE_NONE)) || framed)
        {
            // The border inside the box, its line's middle half its width in from each side. A picture that does not
            // read has the frame that the window draws in its place
            pdf_ink(content, framed ? item.role : item.stroke, "RG ");
            pdf_number(content, border);
            mmgr_line_put(content, " w ");
            pdf_rectangle(content, place[0] + (border / 2LL), place[1] + (border / 2LL), place[2] - place[0] - border,
                          place[3] - place[1] - border);
            mmgr_line_put(content, " re S\n");
        }
        if ((item.type == CLI_PREVIEW_ITEM_PICTURE) && !framed)
        {
            // an image fills the unit square, which the matrix lays on the item's place
            mmgr_line_put(content, "q ");
            pdf_number(content, place[2] - place[0]);
            mmgr_line_put(content, " 0 0 ");
            pdf_number(content, place[3] - place[1]);
            mmgr_line_ch(content, ' ');
            pdf_number(content, place[0]);
            mmgr_line_ch(content, ' ');
            pdf_number(content, place[1]);
            mmgr_line_put(content, " cm /I");
            mmgr_line_decimal(content, pdf_picture_of(write, &item), 1u);
            mmgr_line_put(content, " Do Q\n");
        }
        if (item.type == CLI_PREVIEW_ITEM_SEGMENT)
        {
            // a segment runs from its left and top across its width and down its height, as wide as a border
            pdf_ink(content, item.role, "RG ");
            pdf_number(content, border);
            mmgr_line_put(content, " w ");
            pdf_number(content, place[0]);
            mmgr_line_ch(content, ' ');
            pdf_number(content, place[3]);
            mmgr_line_put(content, " m ");
            pdf_number(content, place[2]);
            mmgr_line_ch(content, ' ');
            pdf_number(content, place[1]);
            mmgr_line_put(content, " l S\n");
        }
    }
}

// `text` as a PDF text string in UTF-16, for the document's title
static void pdf_title(VerbaLinea *out, const char *text)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = PATH_MAX_LEN});
    mmgr_line_put(out, "<feff");
    unsigned long long at = 0ULL;
    while (at < length)
    {
        unsigned long long bytes = 1ULL;
        pdf_units(out,
                  EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = text, .at = at, .size = length, .length = &bytes));
        at += (bytes != 0ULL) ? bytes : 1ULL;
    }
    mmgr_line_ch(out, '>');
}

// The pages of the PDF, each with its contents after it. 1, or 0 where the pool cannot meet the cells
static int pdf_pages(PdfWrite *write, unsigned int first_page, const char *resources)
{
    const CliPreviewItems *const items = write->items;
    VerbaLinea *const out = &write->out.line;
    PlatformText content;
    PlatformText annots;
    platform_text_begun(&content, CLI_LATEX_PDF_BYTES, platform_place_g_preview_owner, PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&annots, CLI_LATEX_PDF_BYTES, platform_place_g_preview_owner, PLATFORM_TIER_TEMPORARY);
    int put = (content.cell != EMBED_NULL) && (annots.cell != EMBED_NULL);
    for (unsigned int page = 0u; put && (page < items->pages); page += 1u)
    {
        platform_text_reset(&content);
        platform_text_reset(&annots);
        pdf_page_put(write, page, &content.line, &annots.line);
        put = mmgr_line_ok(&content.line) && mmgr_line_ok(&annots.line);
        const unsigned int number = first_page + (2u * page);
        pdf_object(write, number);
        mmgr_line_put(out, "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 ");
        pdf_number(out, pdf_milli(items->page_width));
        mmgr_line_ch(out, ' ');
        pdf_number(out, pdf_milli(items->page_height));
        mmgr_line_put(out, "] /Resources << /Font << ");
        mmgr_line_put(out, resources);
        mmgr_line_put(out, ">> ");
        if (write->pictures != 0u)
        {
            mmgr_line_put(out, "/XObject << ");
            for (unsigned int picture = 0u; picture < write->pictures; picture += 1u)
            {
                mmgr_line_put(out, "/I");
                mmgr_line_decimal(out, picture, 1u);
                mmgr_line_ch(out, ' ');
                mmgr_line_decimal(out, write->first_picture + picture, 1u);
                mmgr_line_put(out, " 0 R ");
            }
            mmgr_line_put(out, ">> ");
        }
        mmgr_line_put(out, ">> /Contents ");
        mmgr_line_decimal(out, number + 1u, 1u);
        mmgr_line_put(out, " 0 R");
        const unsigned long long links = platform_text_size(&annots);
        if (links != 0ULL)
        {
            mmgr_line_put(out, " /Annots [\n");
            (void)mmgr_line_put_n(out, annots.cell, links);
            mmgr_line_ch(out, ']');
        }
        mmgr_line_put(out, " >>\nendobj\n");
        put = put &&
              pdf_stream(write, number + 1u, (const unsigned char *)content.cell, platform_text_size(&content), "");
    }
    platform_text_ended(&annots);
    platform_text_ended(&content);
    return put;
}

// The PDF of `items` written into the write's text: the catalog, the page tree, the information, the fonts, the
// pictures, then the pages. 1, or 0 where the pool cannot meet the cells
static int pdf_document(PdfWrite *write, const char *title)
{
    const CliPreviewItems *const items = write->items;
    VerbaLinea *const out = &write->out.line;
    // 1 is the catalog, 2 the page tree and 3 the information. Five objects follow for each file that a run uses,
    // and one for each picture. Then come the objects of the pages of a PDF among the pictures. Last come a page and
    // its contents for each page
    unsigned int fonts = 0u;
    char resources[16u * LATEX_FILES];
    VerbaLinea named = {resources, EMBED_SIZEOF(resources), 0ULL};
    for (unsigned int file = 0u; file < LATEX_FILES; file += 1u)
    {
        if (!write->files[file].used)
        {
            continue;
        }
        write->files[file].object = 4u + (5u * fonts);
        fonts += 1u;
        mmgr_line_put(&named, "/F");
        mmgr_line_decimal(&named, file, 1u);
        mmgr_line_ch(&named, ' ');
        mmgr_line_decimal(&named, write->files[file].object, 1u);
        mmgr_line_put(&named, " 0 R ");
    }
    (void)mmgr_line_finish(&named);
    write->first_picture = 4u + (5u * fonts);
    write->first_sheet = write->first_picture + write->pictures;
    write->sheets_end = write->first_sheet;
    for (unsigned int at = 0u; at < write->pictures; at += 1u)
    {
        write->sheets_end += (write->sheet[at] != 0u) ? write->sheet[at] - 1u : 0u;
    }
    const unsigned int first_page = write->sheets_end;
    const unsigned int objects = first_page - 1u + (2u * items->pages);
    write->offsets = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)objects * EMBED_SIZEOF(unsigned long long), g_preview_owner);
    if (write->offsets == EMBED_NULL)
    {
        return 0;
    }
    mmgr_line_put(out, "%PDF-1.4\n%\xe2\xe3\xcf\xd3\n");
    pdf_object(write, 1u);
    mmgr_line_put(out, "<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
    pdf_object(write, 2u);
    mmgr_line_put(out, "<< /Type /Pages /Kids [");
    for (unsigned int page = 0u; page < items->pages; page += 1u)
    {
        mmgr_line_put(out, (page != 0u) ? " " : "");
        mmgr_line_decimal(out, first_page + (2u * page), 1u);
        mmgr_line_put(out, " 0 R");
    }
    mmgr_line_put(out, "] /Count ");
    mmgr_line_decimal(out, items->pages, 1u);
    mmgr_line_put(out, " >>\nendobj\n");
    pdf_object(write, 3u);
    mmgr_line_put(out, "<< /Title ");
    pdf_title(out, title);
    mmgr_line_put(out, " /Producer (orior) >>\nendobj\n");
    int put = 1;
    for (unsigned int file = 0u; put && (file < LATEX_FILES); file += 1u)
    {
        put = !write->files[file].used || pdf_font(write, file);
    }
    unsigned int sheet = write->first_sheet;
    for (unsigned int at = 0u; put && (at < write->pictures); at += 1u)
    {
        put = pdf_picture(write, at, sheet);
        sheet += (write->sheet[at] != 0u) ? write->sheet[at] - 1u : 0u;
    }
    put = put && pdf_pages(write, first_page, resources);
    const unsigned long long xref = platform_text_size(&write->out);
    mmgr_line_put(out, "xref\n0 ");
    mmgr_line_decimal(out, objects + 1u, 1u);
    mmgr_line_put(out, "\n0000000000 65535 f \n");
    for (unsigned int at = 0u; at < objects; at += 1u)
    {
        mmgr_line_decimal(out, write->offsets[at], 10u);
        mmgr_line_put(out, " 00000 n \n");
    }
    mmgr_line_put(out, "trailer\n<< /Size ");
    mmgr_line_decimal(out, objects + 1u, 1u);
    mmgr_line_put(out, " /Root 1 0 R /Info 3 0 R >>\nstartxref\n");
    mmgr_line_decimal(out, xref, 1u);
    mmgr_line_put(out, "\n%%EOF\n");
    g_platform_guard->buf_release(write->offsets, g_preview_owner);
    return put;
}

// why the call fails for want of memory
static void pdf_refused(VerbaLinea *err_msg)
{
    command_line_message_put(
        &(MessageCfg){.id = "archive-path.not-enough-memory",
                      .out = err_msg,
                      .names = (const char *const[]){"what"},
                      .values = (const char *const[]){command_line_message("menu.file.export-as-pdf")},
                      .count = 1u});
}

// The PDF of `items` at the path. The text of the items and the marks of the glyphs go in cells of their sizes, taken
// once. 1, or 0 with why given
static int pdf_items_written(const CliLatexPdfCfg *args, const CliPreviewItems *items)
{
    PdfWrite *const write = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(PdfWrite), g_preview_owner);
    if (write == EMBED_NULL)
    {
        pdf_refused(args->err_msg);
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = write, .val = 0, .bytes = EMBED_SIZEOF(PdfWrite)});
    write->items = items;
    unsigned int glyphs = 0u;
    for (unsigned int file = 0u; file < LATEX_FILES; file += 1u)
    {
        write->files[file].font = latex_file_font(file);
        write->files[file].base = glyphs;
        glyphs += (write->files[file].font != EMBED_NULL) ? write->files[file].font->glyphs : 0u;
    }
    const unsigned long long mark_bytes = ((unsigned long long)glyphs + 1ULL) * EMBED_SIZEOF(unsigned int);
    unsigned int *const marks = g_platform_guard->temporary_buf_alloc(mark_bytes, g_preview_owner);
    char *const text =
        g_platform_guard->temporary_buf_alloc((unsigned long long)items->text_bytes + 1ULL, g_preview_owner);
    platform_text_begun(&write->out, CLI_LATEX_PDF_BYTES, platform_place_g_preview_owner, PLATFORM_TIER_MOVABLE);
    int written = (marks != EMBED_NULL) && (text != EMBED_NULL);
    if (written)
    {
        memor.set(&(MemoriaCfg){.dst = marks, .val = 0, .bytes = mark_bytes});
        text[items->text_bytes] = '\0';
        (void)((items->text_bytes == 0u) ||
               g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                   .cell = items->text_cell, .offset = 0u, .dst = text, .bytes = items->text_bytes}));
        write->marks = marks;
        write->text = text;
        pdf_marked(write);
        for (unsigned int file = 0u; file < LATEX_FILES; file += 1u)
        {
            if (write->files[file].used)
            {
                pdf_components(write->files[file].font, marks + write->files[file].base);
            }
        }
        written = pdf_pictures_listed(write) && pdf_document(write, (args->title != EMBED_NULL) ? args->title : "") &&
                  mmgr_line_ok(&write->out.line);
        g_platform_guard->buf_release(write->picture, g_preview_owner);
    }
    const char *const bytes = written ? platform_text_bytes(&write->out) : EMBED_NULL;
    if (bytes == EMBED_NULL)
    {
        pdf_refused(args->err_msg);
        written = 0;
    }
    else if (!platform_file_written(args->path, bytes, platform_text_size(&write->out)))
    {
        command_line_message_put(&(MessageCfg){.id = "command-line-files.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        written = 0;
    }
    else if (args->pages_out != EMBED_NULL)
    {
        *args->pages_out = items->pages;
    }
    platform_text_ended(&write->out);
    g_platform_guard->buf_release(text, g_preview_owner);
    g_platform_guard->buf_release(marks, g_preview_owner);
    g_platform_guard->buf_release(write, g_preview_owner);
    return written;
}

int cli_latex_pdf_written(const CliLatexPdfCfg *args)
{
    CliPreviewItems items = {0};
    if (!EMBED_CALL(cli_preview_latex.layout, CliPreviewLatexCfg, .text = args->text, .length = args->length,
                    .folder = args->folder, .plugin = args->plugin, .first_line = 0u, .items = &items))
    {
        pdf_refused(args->err_msg);
        return 0;
    }
    const int written = pdf_items_written(args, &items);
    if (items.cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(items.cell, g_preview_owner);
    }
    if (items.text_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(items.text_cell, g_preview_owner);
    }
    return written;
}

// What the document's text goes to: the call's arguments and whether the PDF went out
typedef struct
{
    const CliLatexPdfCfg *args;
    int written;
} PdfExported;

// the document's text written as the PDF
static void pdf_text_each(const EachTextLengthCfg *args)
{
    PdfExported *const exported = (PdfExported *)args->context;
    const CliLatexPdfCfg *const call = exported->args;
    exported->written = cli_latex_pdf_written(&(CliLatexPdfCfg){.text = args->text,
                                                                .length = args->length,
                                                                .path = call->path,
                                                                .folder = call->folder,
                                                                .plugin = call->plugin,
                                                                .title = call->title,
                                                                .pages_out = call->pages_out,
                                                                .err_msg = call->err_msg});
}

int cli_latex_pdf_exported(const CliLatexPdfCfg *args)
{
    PdfExported exported = {args, 0};
    if (!EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = pdf_text_each,
                    .context = &exported))
    {
        command_line_message_put(&(MessageCfg){.id = "editor.no-file", .out = args->err_msg});
        return 0;
    }
    return exported.written;
}
