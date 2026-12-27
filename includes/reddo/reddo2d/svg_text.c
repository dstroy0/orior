// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_text.c: the text of SVG. A run of text is the characters of one node of text inside a `text` or a `tspan`. The
// paint places each run of the document once, before it paints, from the run before it. A run that a `text` or a
// `tspan` places takes its x and y, and each run moves by its dx and dy. A chunk of runs goes from a placed run to the
// next. A text anchor of end then moves each chunk by its length, and middle by half its length.
//
// A run takes its characters with their entities put back, in UTF-8. Each blank or run of blanks is one space. The
// blanks at the start and at the end of a text draw nothing, and nor does a blank after a space. A character comes from
// the first program that the font-family names and that holds it, then from the code face (svg_glyph.c). A program
// steps half an em for each cell of its character, and the face steps by the advance of its glyph
#include "../../platform/platform_pool.h"
#include "svg_internal.h"

// the most families of a font-family that name a program
#define TEXT_FAMILIES 8u
// the step of a space that no font holds, and of a cell of a program, in ems
#define TEXT_CELL_EMS 0.5f
// the slant of an italic, across for each unit up, and the weight at which the pen of a program has its own width
#define TEXT_SLANT 0.2f
#define TEXT_WEIGHT_PEN 400.0f

// the bytes that are blanks in a text
static const char s_blanks[] = " \t\r\n";

// A run as it lays out: the fonts, the document and the run, and its place. `outline` takes the glyphs, EMBED_NULL to
// measure the run alone, at `pixels` pixels a unit. `spaced` is 1 where a blank draws no space, and the run leaves it
// as it ends. The advance of the run goes in `advance`
typedef struct
{
    const SvgText *text;
    const Reddo2dSvgDocument *document;
    const Reddo2dSvgShape *shape;
    SvgTextPlace place;
    VectorOutline *outline;
    float pixels;
    float advance;
    unsigned int spaced;
} TextLaid;

// A run of glyphs as it fills: the programs that its family names and their count, and the pen across. Last, the cell
// of the outline of the face, EMBED_NULL until a glyph of the face needs it
typedef struct
{
    const FontProgram *programs[TEXT_FAMILIES];
    unsigned int programs_count;
    float pen_x;
    FontContours *contours;
} TextGlyphs;

// the program named `family` of the programs of the text, by a binary search, EMBED_NULL where none has the name
static const FontProgram *text_program_found(const SvgText *text, const char *source, Reddo2dXmlPiece family)
{
    unsigned int low = 0u;
    unsigned int high = text->programs_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = svg_order(text->programs[middle]->name, source, family);
        if (order == 0)
        {
            return text->programs[middle];
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return EMBED_NULL;
}

// The programs that the families of `families` name, in the order of the list, into the glyphs. A family goes between
// two commas, with no blank or quote round it
static void text_families_found(const SvgText *text, const char *source, Reddo2dXmlPiece families, TextGlyphs *glyphs)
{
    unsigned int at = families.at;
    const unsigned int end = families.at + families.length;
    while ((at < end) && (glyphs->programs_count < TEXT_FAMILIES) && (text->programs_count != 0u))
    {
        const char *const comma =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = source + at, .cap = end - at, .byte = ',');
        // the comma lies inside the list
        const unsigned int stop = (comma != EMBED_NULL) ? (unsigned int)(comma - source) : end;
        Reddo2dXmlPiece family = svg_trimmed(source, (Reddo2dXmlPiece){.at = at, .length = stop - at});
        const unsigned int quoted = (family.length >= 2u) &&
                                    ((source[family.at] == '"') || (source[family.at] == '\'')) &&
                                    (source[family.at + family.length - 1u] == source[family.at]);
        family = (quoted == 1u) ? (Reddo2dXmlPiece){.at = family.at + 1u, .length = family.length - 2u} : family;
        const FontProgram *const program = text_program_found(text, source, family);
        if (program != EMBED_NULL)
        {
            glyphs->programs[glyphs->programs_count] = program;
            glyphs->programs_count += 1u;
        }
        at = stop + 1u;
    }
}

// The character that begins at `bytes` in UTF-8, of `count` bytes at most, into `code`. The answer is its bytes, or 0
// for bytes that are not UTF-8, as a byte past its end, an overlong form or a surrogate
static unsigned int text_code_read(const unsigned char *bytes, unsigned int count, unsigned int *code)
{
    const unsigned int lead = bytes[0];
    const unsigned int length =
        (lead < 0x80u)
            ? 1u
            : ((lead < 0xc2u) ? 0u : ((lead < 0xe0u) ? 2u : ((lead < 0xf0u) ? 3u : ((lead < 0xf5u) ? 4u : 0u))));
    static const unsigned int s_least[5] = {0u, 0u, 0x80u, 0x800u, 0x10000u};
    if ((length == 0u) || (length > count))
    {
        return 0u;
    }
    unsigned int value = (length == 1u) ? lead : (lead & (0x7fu >> length));
    for (unsigned int at = 1u; at < length; at += 1u)
    {
        // each byte after the lead carries 6 bits of the character
        if ((bytes[at] & 0xc0u) != 0x80u)
        {
            return 0u;
        }
        value = (value << 6u) | (bytes[at] & 0x3fu);
    }
    *code = value;
    const unsigned int surrogate = (value >= 0xd800u) && (value <= 0xdfffu);
    return ((value < s_least[length]) || (value > 0x10ffffu) || (surrogate == 1u)) ? 0u : length;
}

// The glyph of the character `code` put at the pen of the run, and the pen moved past it. The answer is REDDO2D_READ,
// REDDO2D_NAME_UNKNOWN where no font holds it, REDDO2D_TABLE_FULL past the room of the outline, or REDDO2D_NO_CELL
static unsigned int text_glyph_put(const TextLaid *laid, TextGlyphs *glyphs, unsigned int code)
{
    const Reddo2dSvgStyle *const style = &laid->shape->style;
    const float size = style->font_size;
    SvgGlyphMap map = {.x = glyphs->pen_x,
                       .y = laid->place.y,
                       .slant = (style->font_italic != 0u) ? TEXT_SLANT : 0.0f,
                       .pixels = laid->pixels};
    for (unsigned int at = 0u; at < glyphs->programs_count; at += 1u)
    {
        const FontProgram *const program = glyphs->programs[at];
        const unsigned int glyph = font_program_coded(program, code);
        if (glyph == FONT_BASE)
        {
            continue;
        }
        const FontCategory *const category = font_program_category(program, code);
        const unsigned int cells =
            ((category != EMBED_NULL) && (category->width != FONT_WIDTH_NONE)) ? category->width : 1u;
        // the em and the baseline are at most FONT_PROGRAM_EM_MAX, and a weight at most 1000, which floats hold whole
        map.scale = size / (float)program->em;
        map.baseline = (float)program->baseline;
        const float pen = (float)style->font_weight / TEXT_WEIGHT_PEN;
        if ((laid->outline != EMBED_NULL) && (svg_glyph_pen_put(program, glyph, &map, pen, laid->outline) == 0u))
        {
            return REDDO2D_TABLE_FULL;
        }
        // a cell is at most a few wide, which a float holds whole
        glyphs->pen_x += (float)cells * TEXT_CELL_EMS * size;
        return REDDO2D_READ;
    }
    const Font *const face = laid->text->face;
    const unsigned int glyph =
        (face != EMBED_NULL) ? EMBED_CALL(font_glyph, FontCfg, .font = face, .character = code) : 0u;
    if (glyph == 0u)
    {
        glyphs->pen_x += (code == 0x20u) ? (TEXT_CELL_EMS * size) : 0.0f;
        return (code == 0x20u) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    }
    map.scale = size / face->units;
    if (laid->outline != EMBED_NULL)
    {
        glyphs->contours = (glyphs->contours != EMBED_NULL)
                               ? glyphs->contours
                               : g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(FontContours), laid->text->owner);
        if (glyphs->contours == EMBED_NULL)
        {
            return REDDO2D_NO_CELL;
        }
        if (svg_glyph_face_put(face, glyph, &map, glyphs->contours, laid->outline) == 0u)
        {
            return REDDO2D_TABLE_FULL;
        }
    }
    glyphs->pen_x += map.scale * EMBED_CALL(font_advance, FontGlyphCfg, .font = face, .glyph = glyph);
    return REDDO2D_READ;
}

// The run laid out from its place: each glyph put, and its advance and its last space into the laid run. The answer
// is REDDO2D_READ, REDDO2D_UNKNOWN for a text that is not UTF-8 or an entity that names no character, or the refusal of
// a glyph
static unsigned int text_laid(TextLaid *laid)
{
    const Reddo2dXml *const xml = laid->document->xml;
    const Reddo2dSvgShape *const shape = laid->shape;
    TextGlyphs glyphs = {.programs_count = 0u, .pen_x = laid->place.x, .contours = EMBED_NULL};
    text_families_found(laid->text, xml->text, shape->style.font_family, &glyphs);
    const unsigned int room = shape->data.length + 1u;
    char *const chars = g_platform_guard->temporary_buf_alloc(room, laid->text->owner);
    if (chars == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int count = EMBED_CALL(reddo2d_xml_unescaped, Reddo2dXmlCfg, .xml_read = xml, .piece = shape->data,
                                          .cdata = xml->nodes[shape->node].cdata, .out = chars, .room = room);
    unsigned int answer = (count == REDDO2D_NONE) ? REDDO2D_UNKNOWN : REDDO2D_READ;
    unsigned int spaced = laid->spaced;
    unsigned int at = 0u;
    while ((answer == REDDO2D_READ) && (at < count))
    {
        const unsigned int blanks = (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = chars + at,
                                                             .cap = count - at, .other = s_blanks);
        unsigned int code = 0x20u;
        at += blanks;
        // a run of blanks draws one space, and none at the end of a text or after a space
        if ((blanks != 0u) && ((spaced == 1u) || ((at == count) && (laid->place.trail_dropped == 1u))))
        {
            continue;
        }
        const unsigned int bytes =
            (blanks != 0u) ? 0u : text_code_read((const unsigned char *)(chars + at), count - at, &code);
        if ((blanks == 0u) && (bytes == 0u))
        {
            answer = REDDO2D_UNKNOWN;
            break;
        }
        at += bytes;
        answer = text_glyph_put(laid, &glyphs, code);
        spaced = (code == 0x20u) ? 1u : 0u;
    }
    g_platform_guard->buf_release(chars, laid->text->owner);
    if (glyphs.contours != EMBED_NULL)
    {
        g_platform_guard->buf_release(glyphs.contours, laid->text->owner);
    }
    laid->advance = glyphs.pen_x - laid->place.x;
    laid->spaced = spaced;
    return answer;
}

unsigned int svg_text_outline(const SvgText *text, const Reddo2dSvgDocument *document, const Reddo2dSvgShape *shape,
                              VectorOutline *outline, float pixels)
{
    if ((text == EMBED_NULL) || (text->places == EMBED_NULL))
    {
        return REDDO2D_READ;
    }
    // the shape lies in the table of the document
    const SvgTextPlace place = text->places[(embed_word)(shape - document->shapes)];
    TextLaid laid = {.text = text,
                     .document = document,
                     .shape = shape,
                     .place = place,
                     .outline = outline,
                     .pixels = pixels,
                     .spaced = place.lead_dropped};
    return text_laid(&laid);
}

// The runs of each chunk moved by its text anchor. End moves them back by the length of the chunk, and middle by
// half of it. A chunk runs from a run that a `text` or a `tspan` places to the next
static void text_anchored(const Reddo2dSvgDocument *document, SvgTextPlace *places)
{
    const unsigned int count = document->shapes_count;
    unsigned int at = 0u;
    while (at < count)
    {
        const Reddo2dSvgShape *const first = &document->shapes[at];
        unsigned int end = at + 1u;
        while ((end < count) && (document->shapes[end].kind == REDDO2D_SVG_TEXT) &&
               (document->shapes[end].numbers[4] == 0.0f) && (document->shapes[end].numbers[5] == 0.0f))
        {
            end += 1u;
        }
        const unsigned int anchor =
            (first->kind == REDDO2D_SVG_TEXT) ? first->style.text_anchor : REDDO2D_SVG_ANCHOR_START;
        const float length = (places[end - 1u].x + places[end - 1u].advance) - places[at].x;
        const float shift = (anchor == REDDO2D_SVG_ANCHOR_END)      ? -length
                            : (anchor == REDDO2D_SVG_ANCHOR_MIDDLE) ? (-0.5f * length)
                                                                    : 0.0f;
        for (unsigned int run = at; run < end; run += 1u)
        {
            places[run].x += shift;
        }
        at = end;
    }
}

unsigned int svg_text_placed(SvgText *text, const Reddo2dSvgDocument *document, unsigned int *refused_out)
{
    const unsigned int count = document->shapes_count;
    text->places = EMBED_NULL;
    unsigned int runs = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        runs += (document->shapes[at].kind == REDDO2D_SVG_TEXT) ? 1u : 0u;
    }
    if (runs == 0u)
    {
        return REDDO2D_READ;
    }
    text->places = g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(SvgTextPlace), text->owner);
    if (text->places == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    float x = 0.0f;
    float y = 0.0f;
    unsigned int spaced = 1u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dSvgShape *const shape = &document->shapes[at];
        text->places[at] = (SvgTextPlace){.x = 0.0f, .y = 0.0f, .advance = 0.0f};
        if (shape->kind != REDDO2D_SVG_TEXT)
        {
            continue;
        }
        const float *const numbers = shape->numbers;
        spaced = (numbers[4] == 2.0f) ? 1u : spaced;
        x = ((numbers[4] != 0.0f) ? numbers[0] : x) + numbers[2];
        y = ((numbers[5] != 0.0f) ? numbers[1] : y) + numbers[3];
        const unsigned int last = ((at + 1u) == count) || (document->shapes[at + 1u].kind != REDDO2D_SVG_TEXT) ||
                                  (document->shapes[at + 1u].numbers[4] == 2.0f);
        TextLaid laid = {.text = text,
                         .document = document,
                         .shape = shape,
                         .place = {.x = x, .y = y, .lead_dropped = spaced, .trail_dropped = last},
                         .spaced = spaced};
        const unsigned int answer = text_laid(&laid);
        if (answer != REDDO2D_READ)
        {
            *refused_out = at;
            g_platform_guard->buf_release(text->places, text->owner);
            text->places = EMBED_NULL;
            return answer;
        }
        laid.place.advance = laid.advance;
        text->places[at] = laid.place;
        spaced = laid.spaced;
        x += laid.advance;
    }
    text_anchored(document, text->places);
    return REDDO2D_READ;
}
