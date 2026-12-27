// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_fonts.c: the fonts of a page, as section 9 of ISO 32000 gives them. A font reads once for its document. A font of
// one byte finds the glyph of each code by the name that its encoding gives, or by the font's own encoding. A font of
// CIDs takes two bytes, and its map gives the CID. The widths come from the dictionary, and the outlines from the font
// file inside the PDF
#include "pdf_internal.h"

// the CIDs of a font at most
#define FONT_CIDS 65536u
// The flags of a font: one width for all glyphs, serifs, glyphs that are symbols of its own, a slant, and a weight
#define FONT_FIXED 1LL
#define FONT_SERIF 2LL
#define FONT_SYMBOLIC 4LL
#define FONT_ITALIC 64LL
#define FONT_BOLD 262144LL

// ---- the character maps of a TrueType font ----

// the big-endian half word of the font at `at`, 0 past its end
static unsigned int truetype_half(const Font *font, unsigned long long at)
{
    return ((at + 1ULL) < font->size) ? EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = at) : 0u;
}

// the glyph that the map at `at` of the font gives the code `code`, 0 where it gives none
static unsigned int truetype_mapped(const Font *font, unsigned long long at, unsigned int code)
{
    const unsigned int form = truetype_half(font, at);
    if (form == 0u)
    {
        return ((code < 256u) && ((at + 6ULL + code) < font->size)) ? font->data[at + 6ULL + code] : 0u;
    }
    if (form == 6u)
    {
        const unsigned int first = truetype_half(font, at + 6ULL);
        const unsigned int count = truetype_half(font, at + 8ULL);
        return ((code >= first) && ((code - first) < count)) ? truetype_half(font, at + 10ULL + (2ULL * (code - first)))
                                                             : 0u;
    }
    if (form == 4u)
    {
        const unsigned int doubled = truetype_half(font, at + 6ULL);
        for (unsigned int row = 0u; row < doubled; row += 2u)
        {
            const unsigned int last = truetype_half(font, at + 14ULL + row);
            const unsigned int first = truetype_half(font, at + 16ULL + doubled + row);
            if (code > last)
            {
                continue;
            }
            if (code < first)
            {
                return 0u;
            }
            const unsigned int delta = truetype_half(font, at + 16ULL + (2ULL * doubled) + row);
            const unsigned long long offset_at = at + 16ULL + (3ULL * doubled) + row;
            const unsigned int offset = truetype_half(font, offset_at);
            const unsigned int glyph =
                (offset == 0u) ? code : truetype_half(font, offset_at + offset + (2ULL * (code - first)));
            return ((offset != 0u) && (glyph == 0u)) ? 0u : (glyph + delta) & 0xffffu;
        }
        return 0u;
    }
    if (form == 12u)
    {
        const unsigned int groups = (truetype_half(font, at + 12ULL) << 16u) | truetype_half(font, at + 14ULL);
        for (unsigned int group = 0u; (group < groups) && ((at + 16ULL + (12ULL * group)) < font->size); group += 1u)
        {
            const unsigned long long row = at + 16ULL + (12ULL * group);
            const unsigned int first = (truetype_half(font, row) << 16u) | truetype_half(font, row + 2ULL);
            const unsigned int last = (truetype_half(font, row + 4ULL) << 16u) | truetype_half(font, row + 6ULL);
            if ((code >= first) && (code <= last))
            {
                return truetype_half(font, row + 10ULL) + (code - first);
            }
        }
    }
    return 0u;
}

// the glyph of `code` in the map of the platform `platform` and its encoding `encoding`, 0 where the font has none
static unsigned int truetype_code(const Font *font, unsigned int platform, unsigned int encoding, unsigned int code)
{
    unsigned long long map = 0ULL;
    for (unsigned int table = 0u; table < font->tables; table += 1u)
    {
        map = (memor.cmp(&(MemoriaCfg){.src = font->tag[table], .other = "cmap", .bytes = 4u}) == 0)
                  ? font->table[table]
                  : map;
    }
    const unsigned int count = (map != 0ULL) ? truetype_half(font, map + 2ULL) : 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const unsigned long long at = map + 4ULL + (8ULL * row);
        if ((truetype_half(font, at) == platform) && (truetype_half(font, at + 2ULL) == encoding))
        {
            const unsigned int offset = (truetype_half(font, at + 4ULL) << 16u) | truetype_half(font, at + 6ULL);
            return truetype_mapped(font, map + offset, code);
        }
    }
    return 0u;
}

// ---- the widths ----

// `value` as the width of the CIDs from `first` to `last`
static void widths_put(PdfFont *font, long long first, long long last, float value)
{
    for (long long cid = (first < 0LL) ? 0LL : first; (cid <= last) && (cid < (long long)font->advances); cid += 1LL)
    {
        font->advance[cid] = value;
    }
}

// The widths of the CIDs from the array /W. A first CID has its array of widths after it, or a last CID and one width
static void widths_read(PdfDocument *document, PdfFont *font, PdfValue array)
{
    PdfValue cursor = pdf_walk(array);
    PdfValue value;
    float held[2] = {0.0f};
    unsigned int count = 0u;
    while (cursor.bytes != EMBED_NULL)
    {
        const unsigned int kind = pdf_value_next(&cursor, 1, &value);
        if ((kind == PDF_TOKEN_END) || (kind == PDF_TOKEN_ARRAY_END))
        {
            return;
        }
        const PdfValue one = pdf_resolved(document, value);
        if (pdf_kind(one) == PDF_TOKEN_ARRAY)
        {
            PdfValue inside = pdf_walk(one);
            PdfValue width;
            // a CID is a small whole number
            long long cid = (long long)held[0];
            while (pdf_value_next(&inside, 1, &width) != PDF_TOKEN_ARRAY_END)
            {
                if (inside.at >= inside.end)
                {
                    break;
                }
                widths_put(font, cid, cid, pdf_number(pdf_resolved(document, width), 0.0f));
                cid += 1LL;
            }
            count = 0u;
            continue;
        }
        if (count < 2u)
        {
            held[count] = pdf_number(one, 0.0f);
            count += 1u;
            continue;
        }
        widths_put(font, (long long)held[0], (long long)held[1], pdf_number(one, 0.0f));
        count = 0u;
    }
}

// the table of `count` widths taken, each `otherwise`. 1, or 0 where the pool cannot meet it
static int widths_taken(PdfDocument *document, PdfFont *font, unsigned int count, float otherwise)
{
    font->otherwise = otherwise;
    font->advance = pdf_taken(document, count * EMBED_SIZEOF(float));
    font->advances = (font->advance != EMBED_NULL) ? count : 0u;
    widths_put(font, 0LL, (long long)count - 1LL, otherwise);
    return font->advance != EMBED_NULL;
}

// ---- the font files ----

// the font file of `descriptor` read into `font`, whose kind says what it is
static void file_read(PdfDocument *document, PdfFonts *fonts, PdfFont *font, PdfValue descriptor)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    const PdfValue truetype = pdf_key(document, descriptor, "FontFile2");
    const PdfValue compact = pdf_key(document, descriptor, "FontFile3");
    const PdfValue packed = (truetype.bytes != EMBED_NULL) ? truetype : compact;
    const PdfValue file = (packed.bytes != EMBED_NULL) ? packed : pdf_key(document, descriptor, "FontFile");
    if ((file.bytes == EMBED_NULL) || (pdf_stream(document, file, &bytes, &size) != PDF_STREAM_BYTES) || (size < 12ULL))
    {
        return;
    }
    if (pdf_cff_read(bytes, size, &font->cff))
    {
        font->kind = PDF_FONT_CFF;
        return;
    }
    if (packed.bytes == EMBED_NULL)
    {
        font->kind = pdf_type1_read(document, bytes, size, &font->type1) ? PDF_FONT_TYPE1 : PDF_FONT_NONE;
        return;
    }
    // the font reads whole where it has a character map of Unicode, and its outlines read without one too
    (void)EMBED_CALL(font_data.read, FontDataCfg, .font_out = &font->truetype, .data = bytes, .size = size,
                     .ranges = fonts->ranges);
    font->kind = ((font->truetype.units > 0.0f) && (font->truetype.glyphs != 0u)) ? PDF_FONT_TRUETYPE : PDF_FONT_NONE;
}

// ---- the faces of the caller ----

// whether the name of the font has the word `part` in it
static int name_holds(PdfValue name, const char *part)
{
    return (name.bytes != EMBED_NULL) && (pdf_found(name.bytes, name.at, name.end, part) < name.end);
}

// The face of the caller read for a font that the file does not hold, by the flags of `descriptor` and by its name. The
// result is the font of symbols that it stands for, 0 for one of letters
static unsigned int face_read(PdfDocument *document, PdfFonts *fonts, PdfFont *font, PdfValue descriptor)
{
    const PdfValue name = pdf_key(document, font->dictionary, "BaseFont");
    const long long flags = pdf_whole(pdf_key(document, descriptor, "Flags"), 0LL);
    const unsigned int symbols = name_holds(name, "Symbol")     ? PDF_SYMBOLS_GREEK
                                 : name_holds(name, "Dingbats") ? PDF_SYMBOLS_DINGBATS
                                                                : 0u;
    unsigned int style = 0u;
    style |= (((flags & FONT_BOLD) != 0LL) || name_holds(name, "Bold")) ? PDF_FACE_BOLD : 0u;
    style |= (((flags & FONT_ITALIC) != 0LL) || name_holds(name, "Italic") || name_holds(name, "Oblique"))
                 ? PDF_FACE_ITALIC
                 : 0u;
    style |= (((flags & FONT_SERIF) != 0LL) || name_holds(name, "Times")) ? PDF_FACE_SERIF : 0u;
    style |= (((flags & FONT_FIXED) != 0LL) || name_holds(name, "Courier")) ? PDF_FACE_FIXED : 0u;
    style = (symbols == PDF_SYMBOLS_GREEK) ? PDF_FACE_MATH : ((symbols != 0u) ? 0u : style);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = (document->face != EMBED_NULL) ? document->face(style, &size) : EMBED_NULL;
    if ((bytes != EMBED_NULL) && EMBED_CALL(font_data.read, FontDataCfg, .font_out = &font->truetype, .data = bytes,
                                            .size = size, .ranges = fonts->ranges))
    {
        font->kind = PDF_FONT_TRUETYPE;
        font->faced = 1;
    }
    return symbols;
}

// ---- the encodings ----

// the name of each code of a font of one byte, as the values of /Differences or the names of a base encoding
typedef struct
{
    PdfValue different[256];
    unsigned int base;
    int based;
} FontNames;

static void names_read(PdfDocument *document, PdfValue encoding, FontNames *names)
{
    memor.set(&(MemoriaCfg){.dst = names, .val = 0, .bytes = EMBED_SIZEOF(*names)});
    const PdfValue base =
        (pdf_kind(encoding) == PDF_TOKEN_NAME) ? encoding : pdf_key(document, encoding, "BaseEncoding");
    names->based = 1;
    if (pdf_named(base, "WinAnsiEncoding"))
    {
        names->base = PDF_ENCODING_WIN;
    }
    else if (pdf_named(base, "MacRomanEncoding"))
    {
        names->base = PDF_ENCODING_MAC;
    }
    else
    {
        names->base = PDF_ENCODING_STANDARD;
        names->based = pdf_named(base, "StandardEncoding");
    }
    PdfValue cursor = pdf_walk(pdf_key(document, encoding, "Differences"));
    PdfValue value;
    long long code = 0LL;
    while (cursor.bytes != EMBED_NULL)
    {
        const unsigned int kind = pdf_value_next(&cursor, 1, &value);
        if ((kind == PDF_TOKEN_END) || (kind == PDF_TOKEN_ARRAY_END))
        {
            return;
        }
        if (kind == PDF_TOKEN_NAME)
        {
            if ((code >= 0LL) && (code < 256LL))
            {
                names->different[code] = value;
            }
            code += 1LL;
        }
        else
        {
            code = pdf_whole(pdf_resolved(document, value), code);
        }
    }
}

// the name of `code` into `name`, and its length. The length is 0 where the encoding names none
static unsigned int name_of(const FontNames *names, unsigned int code, const char **name)
{
    const PdfValue different = names->different[code];
    if (different.bytes != EMBED_NULL)
    {
        // a name starts after its slash, and its length is far inside an unsigned int
        *name = (const char *)(const void *)(different.bytes + different.at + 1ULL);
        return (unsigned int)(different.end - different.at - 1ULL);
    }
    *name = names->based ? pdf_code_name(names->base, code) : EMBED_NULL;
    return (*name != EMBED_NULL) ? (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = *name, .cap = 64u}) : 0u;
}

// the glyph of `code` in the TrueType font `font`
static unsigned int truetype_glyph(const Font *font, const FontNames *names, int symbolic, unsigned int code)
{
    const char *name = EMBED_NULL;
    const unsigned int length = name_of(names, code, &name);
    unsigned int glyph = 0u;
    if ((length != 0u) && (!symbolic || (names->different[code].bytes != EMBED_NULL)))
    {
        const unsigned int character = pdf_name_character(name, length);
        glyph = (character != 0u) ? truetype_code(font, 3u, 1u, character) : 0u;
    }
    // a font of symbols puts its codes in a private part of its map
    glyph = (glyph != 0u) ? glyph : truetype_code(font, 3u, 0u, 0xf000u + code);
    glyph = (glyph != 0u) ? glyph : truetype_code(font, 3u, 0u, code);
    glyph = (glyph != 0u) ? glyph : truetype_code(font, 1u, 0u, code);
    if (glyph != 0u)
    {
        return glyph;
    }
    const char *const standard = pdf_code_name(PDF_ENCODING_WIN, code);
    const unsigned int character =
        (standard != EMBED_NULL)
            ? pdf_name_character(standard, (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = standard, .cap = 64u}))
            : code;
    glyph = truetype_code(font, 3u, 1u, character);
    return (glyph != 0u) ? glyph : truetype_code(font, 0u, 3u, character);
}

// The disc of ZapfDingbats: its code, its width in thousandths, then its middle and its radius in ems. Programs that
// plot draw each circle with it, thus it keeps the size that the font gives it
#define DISC_CODE 0x6cu
#define DISC_ADVANCE 791.0f
#define DISC_X 0.396f
#define DISC_Y 0.347f
#define DISC_RADIUS 0.361f
// the part of the radius from the end of a quarter of a circle to its control
#define DISC_CONTROL 0.5522847f

// the disc put into `path` as four curves
static void disc_outline(const float *matrix, PdfPath *path)
{
    // the end of each quarter from the middle, and the way that the circle goes on there
    static const float s_ends[5][2] = {{1.0f, 0.0f}, {0.0f, 1.0f}, {-1.0f, 0.0f}, {0.0f, -1.0f}, {1.0f, 0.0f}};
    const float em[6] = {DISC_RADIUS, 0.0f, 0.0f, DISC_RADIUS, DISC_X, DISC_Y};
    float joined[6];
    float curve[6];
    pdf_matrix_joined(em, matrix, joined);
    pdf_matrix_point(joined, s_ends[0][0], s_ends[0][1], curve);
    pdf_path_step(path, PDF_MOVE, curve);
    for (unsigned int quarter = 0u; quarter < 4u; quarter += 1u)
    {
        const float *const from = s_ends[quarter];
        const float *const to = s_ends[quarter + 1u];
        pdf_matrix_point(joined, from[0] + (DISC_CONTROL * to[0]), from[1] + (DISC_CONTROL * to[1]), curve);
        pdf_matrix_point(joined, to[0] + (DISC_CONTROL * from[0]), to[1] + (DISC_CONTROL * from[1]), curve + 2);
        pdf_matrix_point(joined, to[0], to[1], curve + 4);
        pdf_path_step(path, PDF_CURVE, curve);
    }
    pdf_path_step(path, PDF_CLOSE, EMBED_NULL);
}

// The glyph of `code` in the face of the caller that stands for the font. The width of the glyph goes over the width
// that the file gives, or takes its place where the file gives none
static unsigned int faced_glyph(PdfFont *font, const FontNames *names, unsigned int symbols, int wide,
                                unsigned int code)
{
    const char *name = EMBED_NULL;
    const unsigned int length = name_of(names, code, &name);
    const int own = (symbols != 0u) && (names->different[code].bytes == EMBED_NULL);
    const unsigned int character =
        own ? pdf_symbol_character(symbols, code) : ((length != 0u) ? pdf_name_character(name, length) : 0u);
    const unsigned int glyph =
        (character != 0u) ? EMBED_CALL(font_character.glyph, FontCfg, .font = &font->truetype, .character = character)
                          : 0u;
    const float advance =
        (EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = &font->truetype, .glyph = glyph) * 1000.0f) /
        font->truetype.units;
    if (!wide && (code < font->advances))
    {
        font->advance[code] = (glyph != 0u) ? advance : 0.0f;
    }
    if (own && (symbols == PDF_SYMBOLS_DINGBATS) && (code == DISC_CODE))
    {
        font->disc = 1;
        font->advance[code] = wide ? font->advance[code] : DISC_ADVANCE;
    }
    const float place = (code < font->advances) ? font->advance[code] : 0.0f;
    font->narrowed[code] = ((place > 0.0f) && (advance > place)) ? place / advance : 1.0f;
    return glyph;
}

// ---- the three forms of a font ----

// a font of one byte whose glyphs are in a font file
static void simple_read(PdfDocument *document, PdfFonts *fonts, PdfFont *font)
{
    const PdfValue dictionary = font->dictionary;
    const PdfValue descriptor = pdf_key(document, dictionary, "FontDescriptor");
    file_read(document, fonts, font, descriptor);
    const unsigned int symbols = (font->kind == PDF_FONT_NONE) ? face_read(document, fonts, font, descriptor) : 0u;
    if (!widths_taken(document, font, 256u, pdf_number(pdf_key(document, descriptor, "MissingWidth"), 0.0f)))
    {
        return;
    }
    const long long first = pdf_whole(pdf_key(document, dictionary, "FirstChar"), 0LL);
    const PdfValue widths = pdf_key(document, dictionary, "Widths");
    PdfValue cursor = pdf_walk(widths);
    PdfValue value;
    for (long long code = first; cursor.bytes != EMBED_NULL; code += 1LL)
    {
        const unsigned int kind = pdf_value_next(&cursor, 1, &value);
        if ((kind == PDF_TOKEN_END) || (kind == PDF_TOKEN_ARRAY_END))
        {
            break;
        }
        widths_put(font, code, code, pdf_number(pdf_resolved(document, value), 0.0f));
    }
    FontNames names;
    names_read(document, pdf_key(document, dictionary, "Encoding"), &names);
    // a face stands for a font of letters in the standard encoding where the file names no other
    names.based = names.based || font->faced;
    const int symbolic = (pdf_whole(pdf_key(document, descriptor, "Flags"), 0LL) & FONT_SYMBOLIC) != 0LL;
    for (unsigned int code = 0u; code < 256u; code += 1u)
    {
        unsigned int glyph = 0u;
        if (font->faced)
        {
            glyph = faced_glyph(font, &names, symbols, widths.bytes != EMBED_NULL, code);
        }
        else if (font->kind == PDF_FONT_TRUETYPE)
        {
            glyph = truetype_glyph(&font->truetype, &names, symbolic, code);
        }
        else if (font->kind == PDF_FONT_CFF)
        {
            const char *name = EMBED_NULL;
            const unsigned int length = name_of(&names, code, &name);
            glyph = (length != 0u) ? pdf_cff_named(&font->cff, name, length) : 0u;
            glyph =
                ((glyph == 0u) && (names.different[code].bytes == EMBED_NULL)) ? pdf_cff_code(&font->cff, code) : glyph;
            glyph = ((glyph == 0u) && font->cff.by_cid) ? pdf_cff_cid(&font->cff, code) : glyph;
        }
        else if (font->kind == PDF_FONT_TYPE1)
        {
            const char *name = EMBED_NULL;
            const unsigned int length = name_of(&names, code, &name);
            glyph = (length != 0u) ? pdf_type1_named(&font->type1, name, length) : 0u;
            glyph = ((glyph == 0u) && (names.different[code].bytes == EMBED_NULL)) ? font->type1.code[code] : glyph;
        }
        // a font has at most 65536 glyphs
        font->glyph[code] = (unsigned short)glyph;
    }
}

// a font whose glyphs are contents. Its widths are in the units of its matrix
static void content_read(PdfDocument *document, PdfFont *font)
{
    const PdfValue dictionary = font->dictionary;
    font->kind = PDF_FONT_CONTENT;
    font->resources = pdf_key(document, dictionary, "Resources");
    static const float s_thousandth[6] = {0.001f, 0.0f, 0.0f, 0.001f, 0.0f, 0.0f};
    memor.cpy(&(MemoriaCfg){.dst = font->matrix, .src = s_thousandth, .bytes = EMBED_SIZEOF(font->matrix)});
    (void)pdf_numbers(document, pdf_key(document, dictionary, "FontMatrix"), font->matrix, 6u);
    if (!widths_taken(document, font, 256u, 0.0f))
    {
        return;
    }
    const long long first = pdf_whole(pdf_key(document, dictionary, "FirstChar"), 0LL);
    PdfValue cursor = pdf_walk(pdf_key(document, dictionary, "Widths"));
    PdfValue value;
    for (long long code = first; cursor.bytes != EMBED_NULL; code += 1LL)
    {
        const unsigned int kind = pdf_value_next(&cursor, 1, &value);
        if ((kind == PDF_TOKEN_END) || (kind == PDF_TOKEN_ARRAY_END))
        {
            break;
        }
        widths_put(font, code, code, pdf_number(pdf_resolved(document, value), 0.0f) * font->matrix[0] * 1000.0f);
    }
    FontNames names;
    names_read(document, pdf_key(document, dictionary, "Encoding"), &names);
    const PdfValue contents = pdf_key(document, dictionary, "CharProcs");
    PdfValue pair = pdf_walk(contents);
    PdfValue key;
    while (pdf_pair_next(&pair, &key, &value))
    {
        for (unsigned int code = 0u; code < 256u; code += 1u)
        {
            const char *name = EMBED_NULL;
            const unsigned int length = name_of(&names, code, &name);
            if ((length != 0u) && ((key.end - key.at) == (length + 1ULL)) &&
                (memor.cmp(&(MemoriaCfg){.src = key.bytes + key.at + 1ULL, .other = name, .bytes = length}) == 0))
            {
                font->content[code] = value;
            }
        }
    }
}

// The CID of each code that the character map `map` gives, into a table of two bytes each. A map of the reader's own
// needs no table, as its codes are the CIDs
static void map_read(PdfDocument *document, PdfFont *font, PdfValue map)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (pdf_stream(document, map, &bytes, &size) != PDF_STREAM_BYTES)
    {
        return;
    }
    unsigned short *const table = pdf_taken(document, FONT_CIDS * EMBED_SIZEOF(unsigned short));
    if (table == EMBED_NULL)
    {
        return;
    }
    for (unsigned int code = 0u; code < FONT_CIDS; code += 1u)
    {
        table[code] = (unsigned short)code;
    }
    PdfValue cursor = {bytes, 0ULL, size};
    PdfValue token;
    unsigned int form = 0u;
    unsigned int held[2] = {0u};
    unsigned int count = 0u;
    for (unsigned int kind = pdf_token(&cursor, 0, &token); kind != PDF_TOKEN_END; kind = pdf_token(&cursor, 0, &token))
    {
        if (kind == PDF_TOKEN_WORD)
        {
            form = pdf_worded(token, "begincidrange") ? 2u : (pdf_worded(token, "begincidchar") ? 1u : 0u);
            count = 0u;
        }
        else if ((form != 0u) && (kind == PDF_TOKEN_HEX) && (count < form))
        {
            unsigned char code[4] = {0u};
            const unsigned long long length = pdf_string(token, code, EMBED_SIZEOF(code));
            held[count] = (length == 2ULL) ? (((unsigned int)code[0] << 8u) | code[1]) : code[0];
            count += 1u;
        }
        else if ((form != 0u) && (kind == PDF_TOKEN_NUMBER) && (count == form))
        {
            const long long first = pdf_whole(token, 0LL);
            const unsigned int last = held[form - 1u];
            for (unsigned int code = held[0]; code <= last; code += 1u)
            {
                // the mask keeps a CID
                table[code] = (unsigned short)((first + (long long)(code - held[0])) & 0xffffLL);
            }
            count = 0u;
        }
    }
    font->code_cid = table;
}

// a font of CIDs
static void wide_read(PdfDocument *document, PdfFonts *fonts, PdfFont *font)
{
    const PdfValue below = pdf_item(document, pdf_key(document, font->dictionary, "DescendantFonts"), 0u);
    font->wide = 1;
    file_read(document, fonts, font, pdf_key(document, below, "FontDescriptor"));
    if (!widths_taken(document, font, FONT_CIDS, pdf_number(pdf_key(document, below, "DW"), 1000.0f)))
    {
        return;
    }
    widths_read(document, font, pdf_key(document, below, "W"));
    const PdfValue map = pdf_key(document, below, "CIDToGIDMap");
    if (pdf_kind(map) == PDF_TOKEN_DICTIONARY)
    {
        (void)pdf_stream(document, map, &font->cid_glyph, &font->cid_glyphs);
    }
    const PdfValue encoding = pdf_key(document, font->dictionary, "Encoding");
    if (pdf_kind(encoding) == PDF_TOKEN_DICTIONARY)
    {
        map_read(document, font, encoding);
    }
}

PdfFont *pdf_font(PdfDocument *document, PdfFonts *fonts, PdfValue dictionary)
{
    for (unsigned int at = 0u; at < fonts->fonts; at += 1u)
    {
        const PdfValue known = fonts->font[at]->dictionary;
        if ((known.bytes == dictionary.bytes) && (known.at == dictionary.at))
        {
            return fonts->font[at];
        }
    }
    if ((fonts->fonts >= PDF_FONTS) || (pdf_kind(dictionary) != PDF_TOKEN_DICTIONARY))
    {
        return EMBED_NULL;
    }
    if (fonts->ranges == EMBED_NULL)
    {
        fonts->ranges = pdf_taken(document, (unsigned long long)FONT_RANGES * EMBED_SIZEOF(fonts->ranges[0]));
        fonts->contours = pdf_taken(document, EMBED_SIZEOF(FontContours));
    }
    PdfFont *const font = pdf_taken(document, EMBED_SIZEOF(PdfFont));
    if ((font == EMBED_NULL) || (fonts->ranges == EMBED_NULL) || (fonts->contours == EMBED_NULL))
    {
        return EMBED_NULL;
    }
    memor.set(&(MemoriaCfg){.dst = font, .val = 0, .bytes = EMBED_SIZEOF(*font)});
    font->dictionary = dictionary;
    const PdfValue type = pdf_key(document, dictionary, "Subtype");
    if (pdf_named(type, "Type0"))
    {
        wide_read(document, fonts, font);
    }
    else if (pdf_named(type, "Type3"))
    {
        content_read(document, font);
    }
    else
    {
        simple_read(document, fonts, font);
    }
    // the font serves the rest of the document
    pdf_stays(document);
    fonts->font[fonts->fonts] = font;
    fonts->fonts += 1u;
    return font;
}

unsigned int pdf_font_glyph(const PdfFont *font, unsigned int code, unsigned int *cid)
{
    if (!font->wide)
    {
        *cid = code;
        return (code < 256u) ? font->glyph[code] : 0u;
    }
    *cid = ((font->code_cid != EMBED_NULL) && (code < FONT_CIDS)) ? font->code_cid[code] : code;
    if (font->cid_glyph != EMBED_NULL)
    {
        const unsigned long long at = 2ULL * *cid;
        return ((at + 1ULL) < font->cid_glyphs)
                   ? (((unsigned int)font->cid_glyph[at] << 8u) | (unsigned int)font->cid_glyph[at + 1ULL])
                   : 0u;
    }
    return (font->kind == PDF_FONT_CFF) ? pdf_cff_cid(&font->cff, *cid) : *cid;
}

void pdf_font_outline(PdfFonts *fonts, const PdfFont *font, unsigned int glyph, unsigned int code, const float *matrix,
                      PdfPath *path)
{
    float joined[6];
    if (font->kind == PDF_FONT_CFF)
    {
        pdf_matrix_joined(font->cff.matrix, matrix, joined);
        pdf_cff_outline(&font->cff, glyph, joined, path);
        return;
    }
    if (font->kind == PDF_FONT_TYPE1)
    {
        pdf_matrix_joined(font->type1.matrix, matrix, joined);
        pdf_type1_outline(&font->type1, glyph, joined, path);
        return;
    }
    if (font->disc && (code == DISC_CODE))
    {
        disc_outline(matrix, path);
        return;
    }
    // a face shows nothing for a character that it does not have
    if ((font->kind != PDF_FONT_TRUETYPE) || (font->faced && (glyph == 0u)))
    {
        return;
    }
    const float across = font->faced ? font->narrowed[code & 0xffu] : 1.0f;
    const float em[6] = {across / font->truetype.units, 0.0f, 0.0f, 1.0f / font->truetype.units, 0.0f, 0.0f};
    pdf_matrix_joined(em, matrix, joined);
    FontContours *const contours = fonts->contours;
    contours->points = 0u;
    contours->contours = 0u;
    contours->matrices = 0u;
    EMBED_CALL(font_glyph_matrix.outline, FontGlyphMatrixCfg, .font = &font->truetype, .glyph = glyph, .matrix = joined,
               .depth = 0u, .out = contours);
    unsigned int first = 0u;
    for (unsigned int contour = 0u; contour < contours->contours; contour += 1u)
    {
        const unsigned int end = contours->end[contour];
        const float *const placed = contours->matrix[contours->placed[contour]];
        float start[2];
        float now[2];
        if ((end <= first) || (end > contours->points))
        {
            break;
        }
        pdf_matrix_point(placed, contours->x[first], contours->y[first], start);
        memor.cpy(&(MemoriaCfg){.dst = now, .src = start, .bytes = EMBED_SIZEOF(now)});
        pdf_path_step(path, PDF_MOVE, start);
        for (unsigned int at = first + 1u; at < end; at += 1u)
        {
            float point[2];
            pdf_matrix_point(placed, contours->x[at], contours->y[at], point);
            if (contours->control[at] == 0u)
            {
                pdf_path_step(path, PDF_LINE, point);
                memor.cpy(&(MemoriaCfg){.dst = now, .src = point, .bytes = EMBED_SIZEOF(now)});
                continue;
            }
            // the quadratic curve over the control to the next point, as a cubic one
            float next[2] = {start[0], start[1]};
            if ((at + 1u) < end)
            {
                pdf_matrix_point(placed, contours->x[at + 1u], contours->y[at + 1u], next);
            }
            const float curve[6] = {now[0] + ((point[0] - now[0]) * (2.0f / 3.0f)),
                                    now[1] + ((point[1] - now[1]) * (2.0f / 3.0f)),
                                    next[0] + ((point[0] - next[0]) * (2.0f / 3.0f)),
                                    next[1] + ((point[1] - next[1]) * (2.0f / 3.0f)),
                                    next[0],
                                    next[1]};
            pdf_path_step(path, PDF_CURVE, curve);
            memor.cpy(&(MemoriaCfg){.dst = now, .src = next, .bytes = EMBED_SIZEOF(now)});
            at += 1u;
        }
        pdf_path_step(path, PDF_CLOSE, EMBED_NULL);
        first = end;
    }
}
