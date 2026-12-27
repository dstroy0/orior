// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_type1.c: a font of Type 1 read, and its glyphs outlined, as Adobe Type 1 Font Format gives it. The font is a
// program of PostScript, whose second part is under the cipher of eexec. The call reads the names that every such font
// has, and runs no PostScript. The program of a glyph is under the same cipher with a key of its own
#include "pdf_internal.h"

// the keys and the two constants of the cipher, from chapter 7 of the format
#define TYPE1_KEY_FILE 55665u
#define TYPE1_KEY_GLYPH 4330u
#define TYPE1_CIPHER 52845u
#define TYPE1_SHIFT 22719u
// the most subroutines and glyphs, the numbers of a stack, the deepest subroutines, and the points of a flex
#define TYPE1_PARTS 65536LL
#define TYPE1_STACK 48u
#define TYPE1_DEPTH 12u
#define TYPE1_FLEX 7u
#define TYPE1_STEPS 200000u

// ---- the cipher and the tables ----

// the next plain byte for the byte `cipher` of the file, with the key moved on
static unsigned int cipher_next(unsigned int *key, unsigned int cipher)
{
    const unsigned int plain = cipher ^ (*key >> 8u);
    *key = (((cipher + *key) * TYPE1_CIPHER) + TYPE1_SHIFT) & 0xffffu;
    return plain & 0xffu;
}

// the value of the hex digit `byte`, 16 for any other byte
static unsigned int cipher_digit(unsigned int byte)
{
    if ((byte >= '0') && (byte <= '9'))
    {
        return byte - '0';
    }
    const unsigned int small = byte | 0x20u;
    return ((small >= 'a') && (small <= 'f')) ? (small - 'a') + 10u : 16u;
}

// The part of the `size` bytes of `bytes` after the word eexec, out of its cipher, into a cell of the document. The
// part can stand as hex digits. Its count goes into `out_size`. EMBED_NULL where the font has no such part
static const unsigned char *cipher_opened(PdfDocument *document, const unsigned char *bytes, unsigned long long size,
                                          unsigned long long *out_size)
{
    unsigned long long at = pdf_found(bytes, 0ULL, size, "eexec") + 5ULL;
    // a blank ends the word, and a file of Windows has two bytes for the end of its line
    at += ((at < size) && (bytes[at] == '\r') && ((at + 1ULL) < size) && (bytes[at + 1ULL] == '\n')) ? 2ULL : 1ULL;
    if ((at + 8ULL) > size)
    {
        return EMBED_NULL;
    }
    int hex = 1;
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        hex = hex && (cipher_digit(bytes[at + byte]) < 16u);
    }
    unsigned char *const plain = pdf_taken(document, size - at);
    if (plain == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    unsigned int key = TYPE1_KEY_FILE;
    unsigned long long count = 0ULL;
    unsigned int high = 16u;
    for (; at < size; at += 1ULL)
    {
        unsigned int cipher = bytes[at];
        if (hex)
        {
            const unsigned int digit = cipher_digit(cipher);
            if ((digit == 16u) || (high == 16u))
            {
                high = (digit < 16u) ? digit : high;
                continue;
            }
            cipher = (high << 4u) | digit;
            high = 16u;
        }
        // the first four bytes only stir the key, and the reader finds no name in them
        plain[count] = (unsigned char)cipher_next(&key, cipher);
        count += 1ULL;
    }
    *out_size = count;
    return plain;
}

// The program of `length` bytes after the word that `cursor` is at, whose range goes into `part`. The cursor goes past
// it. 1, or 0 where the text ends first
static int part_read(PdfValue *cursor, PdfValue length, PdfType1Part *part)
{
    PdfValue word;
    const long long count = pdf_whole(length, -1LL);
    (void)pdf_token(cursor, 0, &word);
    // one blank stands between the word and the program
    const unsigned long long at = word.end + 1ULL;
    if ((count < 0LL) || (at > cursor->end) || ((unsigned long long)count > (cursor->end - at)))
    {
        return 0;
    }
    part->at = at;
    part->length = (unsigned long long)count;
    cursor->at = at + (unsigned long long)count;
    return 1;
}

// the subroutines of the private part, each `dup number length RD program NP`
static void subroutines_read(PdfType1 *font, PdfValue cursor)
{
    PdfValue token;
    for (unsigned int kind = pdf_token(&cursor, 0, &token); (kind != PDF_TOKEN_END) && (kind != PDF_TOKEN_NAME);
         kind = pdf_token(&cursor, 0, &token))
    {
        if (!pdf_worded(token, "dup"))
        {
            continue;
        }
        PdfValue number;
        PdfValue length;
        PdfType1Part part = {0};
        (void)pdf_token(&cursor, 0, &number);
        (void)pdf_token(&cursor, 0, &length);
        const long long at = pdf_whole(number, -1LL);
        if (!part_read(&cursor, length, &part))
        {
            return;
        }
        if ((at >= 0LL) && (at < (long long)font->subrs))
        {
            font->part[at] = part;
        }
    }
}

// the glyphs of the private part, each `/name length RD program ND`, up to the word end
static void glyphs_read(PdfType1 *font, PdfValue cursor)
{
    const unsigned int room = font->glyphs;
    PdfValue token;
    font->glyphs = 0u;
    for (unsigned int kind = pdf_token(&cursor, 0, &token);
         (kind != PDF_TOKEN_END) && !pdf_worded(token, "end") && (font->glyphs < room);
         kind = pdf_token(&cursor, 0, &token))
    {
        if (kind != PDF_TOKEN_NAME)
        {
            continue;
        }
        PdfValue length;
        PdfType1Part *const part = &font->part[font->subrs + font->glyphs];
        (void)pdf_token(&cursor, 0, &length);
        if (!part_read(&cursor, length, part))
        {
            return;
        }
        part->name = token.at + 1ULL;
        // a name is far inside an unsigned int
        part->name_length = (unsigned int)(token.end - part->name);
        font->glyphs += 1u;
    }
}

unsigned int pdf_type1_named(const PdfType1 *font, const char *name, unsigned int length)
{
    for (unsigned int glyph = 0u; (name != EMBED_NULL) && (glyph < font->glyphs); glyph += 1u)
    {
        const PdfType1Part *const part = &font->part[font->subrs + glyph];
        if ((part->name_length == length) &&
            (memor.cmp(&(MemoriaCfg){.src = font->bytes + part->name, .other = name, .bytes = length}) == 0))
        {
            return glyph + 1u;
        }
    }
    return 0u;
}

// the glyph of the standard name of `code`
static unsigned int type1_standard(const PdfType1 *font, unsigned int code)
{
    const char *const name = pdf_code_name(PDF_ENCODING_STANDARD, code);
    const unsigned long long length =
        (name != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 64u}) : 0ULL;
    // a name is far inside an unsigned int
    return pdf_type1_named(font, name, (unsigned int)length);
}

// the glyph of each code from the encoding in the first part of the font, `dup code /name put` for each
static void encoding_read(PdfType1 *font, PdfValue cursor)
{
    PdfValue token;
    (void)pdf_token(&cursor, 0, &token);
    if (pdf_worded(token, "StandardEncoding"))
    {
        for (unsigned int code = 0u; code < 256u; code += 1u)
        {
            // a font of Type 1 has fewer glyphs than an unsigned short counts
            font->code[code] = (unsigned short)type1_standard(font, code);
        }
        return;
    }
    for (unsigned int kind = pdf_token(&cursor, 0, &token);
         (kind != PDF_TOKEN_END) && !pdf_worded(token, "def") && !pdf_worded(token, "readonly");
         kind = pdf_token(&cursor, 0, &token))
    {
        if (!pdf_worded(token, "dup"))
        {
            continue;
        }
        PdfValue number;
        PdfValue name;
        const unsigned int numbered = pdf_token(&cursor, 0, &number);
        const unsigned int named = pdf_token(&cursor, 0, &name);
        const long long code = pdf_whole(number, -1LL);
        if ((numbered == PDF_TOKEN_NUMBER) && (named == PDF_TOKEN_NAME) && (code >= 0LL) && (code < 256LL))
        {
            font->code[code] =
                (unsigned short)pdf_type1_named(font, (const char *)(const void *)(name.bytes + name.at + 1ULL),
                                                (unsigned int)(name.end - name.at - 1ULL));
        }
    }
}

// the text of `size` bytes of `bytes` after the name `name`, no value where the name stands nowhere
static PdfValue type1_key(const unsigned char *bytes, unsigned long long size, const char *name)
{
    const unsigned long long at = pdf_found(bytes, 0ULL, size, name);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 32u});
    return (at < size) ? (PdfValue){bytes, at + length, size} : (PdfValue){0};
}

int pdf_type1_read(PdfDocument *document, const unsigned char *bytes, unsigned long long size, PdfType1 *font)
{
    memor.set(&(MemoriaCfg){.dst = font, .val = 0, .bytes = EMBED_SIZEOF(*font)});
    font->bytes = cipher_opened(document, bytes, size, &font->size);
    if (font->bytes == EMBED_NULL)
    {
        return 0;
    }
    PdfValue token;
    PdfValue subrs = type1_key(font->bytes, font->size, "/Subrs");
    PdfValue glyphs = type1_key(font->bytes, font->size, "/CharStrings");
    PdfValue lead = type1_key(font->bytes, font->size, "/lenIV");
    (void)((lead.bytes != EMBED_NULL) ? pdf_token(&lead, 0, &token) : 0u);
    font->lead = (lead.bytes != EMBED_NULL) ? (int)pdf_whole(token, 4LL) : 4;
    (void)((subrs.bytes != EMBED_NULL) ? pdf_token(&subrs, 0, &token) : 0u);
    const long long subrs_most = (subrs.bytes != EMBED_NULL) ? pdf_whole(token, 0LL) : 0LL;
    (void)((glyphs.bytes != EMBED_NULL) ? pdf_token(&glyphs, 0, &token) : 0u);
    const long long glyphs_most = (glyphs.bytes != EMBED_NULL) ? pdf_whole(token, 0LL) : 0LL;
    if ((subrs_most < 0LL) || (subrs_most > TYPE1_PARTS) || (glyphs_most <= 0LL) || (glyphs_most >= TYPE1_PARTS))
    {
        return 0;
    }
    // the bounds keep both counts inside an unsigned int
    font->subrs = (unsigned int)subrs_most;
    font->glyphs = (unsigned int)glyphs_most;
    const unsigned long long parts = (unsigned long long)(subrs_most + glyphs_most) * EMBED_SIZEOF(PdfType1Part);
    font->part = pdf_taken(document, parts);
    if (font->part == EMBED_NULL)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = font->part, .val = 0, .bytes = parts});
    if (subrs.bytes != EMBED_NULL)
    {
        subroutines_read(font, subrs);
    }
    glyphs_read(font, glyphs);
    static const float s_thousandth[6] = {0.001f, 0.0f, 0.0f, 0.001f, 0.0f, 0.0f};
    memor.cpy(&(MemoriaCfg){.dst = font->matrix, .src = s_thousandth, .bytes = EMBED_SIZEOF(font->matrix)});
    PdfValue shape = type1_key(bytes, size, "/FontMatrix");
    if ((shape.bytes != EMBED_NULL) && (pdf_value_next(&shape, 0, &token) == PDF_TOKEN_ARRAY))
    {
        float matrix[6];
        if ((pdf_numbers(document, token, matrix, 6u) == 6u) && (matrix[0] != 0.0f))
        {
            memor.cpy(&(MemoriaCfg){.dst = font->matrix, .src = matrix, .bytes = EMBED_SIZEOF(matrix)});
        }
    }
    const PdfValue encoding = type1_key(bytes, size, "/Encoding");
    if (encoding.bytes != EMBED_NULL)
    {
        encoding_read(font, encoding);
    }
    return font->glyphs != 0u;
}

// ---- the programs of the glyphs ----

// The run of one glyph. It holds the font, the path and the matrix to it. Then the stack, and the numbers that a call
// out to PostScript leaves for the operator pop. Then the pen, the origin of the glyph, and its left side. Then the
// points of a flex, whose count is below 0 outside one, and whether a part of the outline is open
typedef struct
{
    const PdfType1 *font;
    PdfPath *path;
    const float *matrix;
    float stack[TYPE1_STACK];
    unsigned int count;
    float left[TYPE1_STACK];
    unsigned int lefts;
    float x;
    float y;
    float origin[2];
    float side;
    float flex[TYPE1_FLEX][2];
    int flexed;
    int open;
    int ended;
    unsigned int steps;
} Type1Run;

static void run_moved(Type1Run *run, float across, float up)
{
    run->x += across;
    run->y += up;
    if (run->flexed >= 0)
    {
        // the moves of a flex only place its points
        return;
    }
    float point[2];
    if (run->open)
    {
        pdf_path_step(run->path, PDF_CLOSE, EMBED_NULL);
    }
    pdf_matrix_point(run->matrix, run->x, run->y, point);
    pdf_path_step(run->path, PDF_MOVE, point);
    run->open = 1;
}

static void run_line(Type1Run *run, float across, float up)
{
    float point[2];
    run->x += across;
    run->y += up;
    pdf_matrix_point(run->matrix, run->x, run->y, point);
    pdf_path_step(run->path, PDF_LINE, point);
}

// the curve whose three points each go on from the one before by the pairs of `by`
static void run_curve(Type1Run *run, const float *by)
{
    float point[3][2];
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        run->x += by[2u * at];
        run->y += by[(2u * at) + 1u];
        pdf_matrix_point(run->matrix, run->x, run->y, point[at]);
    }
    pdf_path_step(run->path, PDF_CURVE, point[0]);
}

// the two curves of a flex from its seven points, the first of which only gives the reference
static void run_flexed(Type1Run *run)
{
    for (unsigned int curve = 0u; (run->flexed == (int)TYPE1_FLEX) && (curve < 2u); curve += 1u)
    {
        float point[3][2];
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            const float *const from = run->flex[1u + (3u * curve) + at];
            pdf_matrix_point(run->matrix, from[0], from[1], point[at]);
        }
        pdf_path_step(run->path, PDF_CURVE, point[0]);
    }
    run->flexed = -1;
}

// The call out to the PostScript of the font, by its number on the top of the stack. The numbers under it are for the
// call, and the operator pop takes them back. 0 to 2 make a flex, and 3 names the subroutine of new hints
static void run_out(Type1Run *run)
{
    if (run->count < 2u)
    {
        run->count = 0u;
        return;
    }
    const int number = (int)run->stack[run->count - 1u];
    const int wanted = (int)run->stack[run->count - 2u];
    run->count -= 2u;
    // the numbers that the stack holds bound those of the call
    const unsigned int taken = ((wanted > 0) && ((unsigned int)wanted <= run->count))
                                   ? (unsigned int)wanted
                                   : ((wanted > 0) ? run->count : 0u);
    run->lefts = 0u;
    for (unsigned int at = 0u; at < taken; at += 1u)
    {
        run->count -= 1u;
        run->left[run->lefts] = run->stack[run->count];
        run->lefts += 1u;
    }
    if (number == 1)
    {
        run->flexed = 0;
    }
    else if ((number == 2) && (run->flexed >= 0) && (run->flexed < (int)TYPE1_FLEX))
    {
        run->flex[run->flexed][0] = run->x;
        run->flex[run->flexed][1] = run->y;
        run->flexed += 1;
    }
    else if (number == 0)
    {
        run_flexed(run);
    }
}

static void run_part(Type1Run *run, const PdfType1Part *part, unsigned int depth);

// The glyph made of two: the letter of the standard code `run->stack[3]`, and the accent of `run->stack[4]` moved to
// its place over it
static void run_accented(Type1Run *run, unsigned int depth)
{
    const float moved[2] = {run->origin[0] + run->side + run->stack[1] - run->stack[0], run->origin[1] + run->stack[2]};
    const unsigned int code[2] = {(unsigned int)((int)run->stack[3] & 0xff), (unsigned int)((int)run->stack[4] & 0xff)};
    for (unsigned int half = 0u; half < 2u; half += 1u)
    {
        const unsigned int glyph = type1_standard(run->font, code[half]);
        run->count = 0u;
        run->ended = 0;
        if (half == 1u)
        {
            memor.cpy(&(MemoriaCfg){.dst = run->origin, .src = moved, .bytes = EMBED_SIZEOF(moved)});
        }
        if ((glyph != 0u) && (depth < TYPE1_DEPTH))
        {
            run_part(run, &run->font->part[run->font->subrs + glyph - 1u], depth + 1u);
        }
    }
    run->ended = 1;
}

// the operator `escaped` that follows the byte 12. 1 where the stack keeps its numbers
static int run_escaped(Type1Run *run, unsigned int escaped, unsigned int depth)
{
    switch (escaped)
    {
    case 6u:
        if (run->count >= 5u)
        {
            run_accented(run, depth);
        }
        return 0;
    case 7u:
        run->side = run->stack[0];
        run->x = run->origin[0] + run->stack[0];
        run->y = run->origin[1] + run->stack[1];
        return 0;
    case 12u:
        if ((run->count >= 2u) && (run->stack[run->count - 1u] != 0.0f))
        {
            run->stack[run->count - 2u] /= run->stack[run->count - 1u];
            run->count -= 1u;
        }
        return 1;
    case 16u:
        run_out(run);
        return 1;
    case 17u:
        if ((run->lefts != 0u) && (run->count < TYPE1_STACK))
        {
            run->lefts -= 1u;
            run->stack[run->count] = run->left[run->lefts];
            run->count += 1u;
        }
        return 1;
    default:
        // the hints, and the point after a flex, where the pen is already
        return 0;
    }
}

// the operator `byte` run. 1 where the stack keeps its numbers
static int run_operator(Type1Run *run, unsigned int byte, unsigned int depth)
{
    const float *const from = run->stack;
    switch (byte)
    {
    case 4u:
        run_moved(run, 0.0f, from[0]);
        return 0;
    case 5u:
        run_line(run, from[0], from[1]);
        return 0;
    case 6u:
        run_line(run, from[0], 0.0f);
        return 0;
    case 7u:
        run_line(run, 0.0f, from[0]);
        return 0;
    case 8u:
        run_curve(run, from);
        return 0;
    case 9u:
        if (run->open)
        {
            pdf_path_step(run->path, PDF_CLOSE, EMBED_NULL);
        }
        run->open = 0;
        return 0;
    case 10u: {
        run->count -= (run->count != 0u) ? 1u : 0u;
        const int number = (int)run->stack[run->count];
        if ((number >= 0) && ((unsigned int)number < run->font->subrs) && (depth < TYPE1_DEPTH))
        {
            run_part(run, &run->font->part[number], depth + 1u);
        }
        return 1;
    }
    case 13u:
        run->side = from[0];
        run->x = run->origin[0] + from[0];
        run->y = run->origin[1];
        return 0;
    case 14u:
        run->ended = 1;
        return 0;
    case 21u:
        run_moved(run, from[0], from[1]);
        return 0;
    case 22u:
        run_moved(run, from[0], 0.0f);
        return 0;
    case 30u: {
        const float by[6] = {0.0f, from[0], from[1], from[2], from[3], 0.0f};
        run_curve(run, by);
        return 0;
    }
    case 31u: {
        const float by[6] = {from[0], 0.0f, from[1], from[2], 0.0f, from[3]};
        run_curve(run, by);
        return 0;
    }
    default:
        return 0;
    }
}

// the program `part` run out of its cipher, `depth` subroutines deep
static void run_part(Type1Run *run, const PdfType1Part *part, unsigned int depth)
{
    const PdfType1 *const font = run->font;
    const unsigned long long end = part->at + part->length;
    const int plain = font->lead < 0;
    unsigned int key = TYPE1_KEY_GLYPH;
    // the bytes of a number that is not whole yet: how many are to come, and the value so far
    unsigned int wanted = 0u;
    unsigned int form = 0u;
    unsigned int value = 0u;
    int escaped = 0;
    for (unsigned long long at = part->at; (at < end) && !run->ended; at += 1ULL)
    {
        const unsigned int byte = plain ? font->bytes[at] : cipher_next(&key, font->bytes[at]);
        run->steps += 1u;
        run->ended = run->ended || (run->steps > TYPE1_STEPS);
        if (!plain && ((at - part->at) < (unsigned long long)font->lead))
        {
            continue;
        }
        float number = 0.0f;
        int whole = 0;
        if (wanted != 0u)
        {
            value = (value << 8u) | byte;
            wanted -= 1u;
            whole = wanted == 0u;
            // the forms of a number: two bytes over 247 or under 251, and four bytes with a sign
            number = (form == 255u) ? (float)(int)value
                                    : ((form <= 250u) ? (float)((((int)form - 247) * 256) + (int)value + 108)
                                                      : (float)((-((int)form - 251) * 256) - (int)value - 108));
        }
        else if (escaped)
        {
            escaped = 0;
            run->count = run_escaped(run, byte, depth) ? run->count : 0u;
            continue;
        }
        else if (byte >= 247u)
        {
            form = byte;
            value = 0u;
            wanted = (byte == 255u) ? 4u : 1u;
        }
        else if (byte >= 32u)
        {
            number = (float)((int)byte - 139);
            whole = 1;
        }
        else if (byte == 12u)
        {
            escaped = 1;
            continue;
        }
        else if (byte == 11u)
        {
            return;
        }
        else
        {
            // an operator with fewer numbers than it takes reads zeros
            for (unsigned int one = run->count; one < 6u; one += 1u)
            {
                run->stack[one] = 0.0f;
            }
            run->count = run_operator(run, byte, depth) ? run->count : 0u;
            continue;
        }
        if (whole && (run->count < TYPE1_STACK))
        {
            run->stack[run->count] = number;
            run->count += 1u;
        }
    }
}

void pdf_type1_outline(const PdfType1 *font, unsigned int glyph, const float *matrix, PdfPath *path)
{
    if ((glyph == 0u) || (glyph > font->glyphs))
    {
        return;
    }
    Type1Run run = {.font = font, .path = path, .matrix = matrix, .flexed = -1};
    run_part(&run, &font->part[font->subrs + glyph - 1u], 0u);
    if (run.open)
    {
        pdf_path_step(path, PDF_CLOSE, EMBED_NULL);
    }
}
