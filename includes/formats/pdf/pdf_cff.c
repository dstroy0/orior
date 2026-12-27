// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_cff.c: a compact font read, and its glyphs outlined, as Adobe's notes 5176 and 5177 give the format and the
// glyph programs of type 2. The font stays as its bytes, and each index gives the range of an entry when a caller asks.
// A glyph program runs on a stack of numbers, and its lines and curves go into a path through the caller's matrix
#include "pdf_internal.h"

// the numbers of a stack, the deepest subroutines, and the operands of a dictionary
#define CFF_STACK 64u
#define CFF_DEPTH 10u
#define CFF_OPERANDS 48u
#define CFF_STEPS 200000u

// the operators of a dictionary, an escaped one with 0x0c00 over its byte
#define CFF_CHARSET 15u
#define CFF_ENCODING 16u
#define CFF_CHARSTRINGS 17u
#define CFF_PRIVATE 18u
#define CFF_LOCAL 19u
#define CFF_MATRIX 0x0c07u
#define CFF_ROS 0x0c1eu
#define CFF_PARTS 0x0c24u
#define CFF_SELECT 0x0c25u

// the byte and the big-endian half word of the font at `at`, 0 past its end
static unsigned int cff_byte(const PdfCff *cff, unsigned long long at)
{
    return (at < cff->size) ? cff->bytes[at] : 0u;
}

static unsigned int cff_half(const PdfCff *cff, unsigned long long at)
{
    return (cff_byte(cff, at) << 8u) | cff_byte(cff, at + 1ULL);
}

// ---- the indexes and the dictionaries ----

// the entry `entry` of the index at `index`, its range into `from` and `to`. 1, or 0 where the index has no such entry
static int cff_entry(const PdfCff *cff, unsigned long long index, unsigned int entry, unsigned long long *from,
                     unsigned long long *to)
{
    const unsigned int count = cff_half(cff, index);
    const unsigned int width = cff_byte(cff, index + 2ULL);
    if ((index == 0ULL) || (entry >= count) || (width == 0u) || (width > 4u))
    {
        return 0;
    }
    unsigned long long place[2] = {0ULL, 0ULL};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const unsigned long long at = index + 3ULL + ((unsigned long long)(entry + side) * width);
        for (unsigned int byte = 0u; byte < width; byte += 1u)
        {
            place[side] = (place[side] << 8u) | cff_byte(cff, at + byte);
        }
    }
    // the places count from the byte before the data
    const unsigned long long data = index + 2ULL + ((unsigned long long)(count + 1u) * width);
    *from = data + place[0];
    *to = data + place[1];
    return (*to >= *from) && (*to <= cff->size);
}

// the place past the index at `index`
static unsigned long long cff_index_end(const PdfCff *cff, unsigned long long index)
{
    const unsigned int count = cff_half(cff, index);
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if (count == 0u)
    {
        return index + 2ULL;
    }
    return cff_entry(cff, index, count - 1u, &from, &to) ? to : cff->size;
}

// The number of a dictionary at `*at`, whose first byte is `first`, with the place moved past it
static float cff_operand(const PdfCff *cff, unsigned int first, unsigned long long *at)
{
    if (first == 28u)
    {
        // a half word with a sign
        const int value = (int)cff_half(cff, *at);
        *at += 2ULL;
        return (float)((value > 32767) ? value - 65536 : value);
    }
    if (first == 29u)
    {
        const unsigned int value = (cff_half(cff, *at) << 16u) | cff_half(cff, *at + 2ULL);
        *at += 4ULL;
        // a word with a sign
        return (float)(int)value;
    }
    if (first == 30u)
    {
        // the digits of a real number, two to a byte: a point, an exponent with or without a minus, a minus, and the
        // end
        double number = 0.0;
        double place = 1.0;
        int power = 0;
        int pointed = 0;
        int negative = 0;
        int raised = 0;
        int lowered = 0;
        for (unsigned int half = 0u; half < 64u; half += 1u)
        {
            const unsigned int byte = cff_byte(cff, *at + (half / 2u));
            const unsigned int digit = ((half % 2u) == 0u) ? byte >> 4u : byte & 15u;
            if (digit == 15u)
            {
                *at += (half / 2u) + 1u;
                break;
            }
            if (digit < 10u)
            {
                power = raised ? (power * 10) + (int)digit : power;
                number = raised ? number : (number * 10.0) + (double)digit;
                place *= (pointed && !raised) ? 10.0 : 1.0;
            }
            pointed = pointed || (digit == 10u);
            raised = raised || (digit == 11u) || (digit == 12u);
            lowered = lowered || (digit == 12u);
            negative = negative || (digit == 14u);
        }
        number /= place;
        for (int step = 0; step < ((power < 40) ? power : 40); step += 1)
        {
            number = lowered ? number / 10.0 : number * 10.0;
        }
        return (float)(negative ? -number : number);
    }
    if (first <= 246u)
    {
        return (float)((int)first - 139);
    }
    const unsigned int second = cff_byte(cff, *at);
    *at += 1ULL;
    return (first <= 250u) ? (float)((((int)first - 247) * 256) + (int)second + 108)
                           : (float)((-((int)first - 251) * 256) - (int)second - 108);
}

// The operands of the operator `operator_named` of the dictionary from `from` to before `to`, into `out`. The result is
// their count
static unsigned int cff_key(const PdfCff *cff, unsigned long long from, unsigned long long to,
                            unsigned int operator_named, float *out)
{
    float operand[CFF_OPERANDS];
    unsigned int count = 0u;
    unsigned long long at = from;
    while (at < to)
    {
        const unsigned int first = cff_byte(cff, at);
        at += 1ULL;
        if ((first >= 28u) && (first != 31u) && (first != 255u))
        {
            const float value = cff_operand(cff, first, &at);
            if (count < CFF_OPERANDS)
            {
                operand[count] = value;
                count += 1u;
            }
            continue;
        }
        const unsigned int found = (first == 12u) ? 0x0c00u | cff_byte(cff, at) : first;
        at += (first == 12u) ? 1ULL : 0ULL;
        if (found == operator_named)
        {
            memor.cpy(&(MemoriaCfg){.dst = out, .src = operand, .bytes = count * EMBED_SIZEOF(float)});
            return count;
        }
        count = 0u;
    }
    return 0u;
}

// the place that the operator `operator_named` of a dictionary gives, 0 where it has none
static unsigned long long cff_place(const PdfCff *cff, unsigned long long from, unsigned long long to,
                                    unsigned int operator_named)
{
    float operand[CFF_OPERANDS];
    const unsigned int count = cff_key(cff, from, to, operator_named, operand);
    // a place of a font is below 1 << 24, which a float holds whole
    return ((count != 0u) && (operand[count - 1u] > 0.0f)) ? (unsigned long long)operand[count - 1u] : 0ULL;
}

// the index of the local subroutines of the private dictionary that the dictionary from `from` to `to` names
static unsigned long long cff_local(const PdfCff *cff, unsigned long long from, unsigned long long to)
{
    float operand[CFF_OPERANDS];
    if ((cff_key(cff, from, to, CFF_PRIVATE, operand) != 2u) || (operand[0] < 0.0f) || (operand[1] <= 0.0f))
    {
        return 0ULL;
    }
    const unsigned long long start = (unsigned long long)operand[1];
    const unsigned long long end = start + (unsigned long long)operand[0];
    const unsigned long long local = cff_place(cff, start, (end < cff->size) ? end : cff->size, CFF_LOCAL);
    return (local != 0ULL) ? start + local : 0ULL;
}

int pdf_cff_read(const unsigned char *bytes, unsigned long long size, PdfCff *cff)
{
    memor.set(&(MemoriaCfg){.dst = cff, .val = 0, .bytes = EMBED_SIZEOF(*cff)});
    cff->bytes = bytes;
    cff->size = size;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    // an OpenType file holds the font in its table CFF
    if ((size > 12ULL) && (memor.cmp(&(MemoriaCfg){.src = bytes, .other = "OTTO", .bytes = 4u}) == 0))
    {
        const unsigned int tables = cff_half(cff, 4ULL);
        for (unsigned int table = 0u; table < tables; table += 1u)
        {
            const unsigned long long row = 12ULL + (16ULL * table);
            const unsigned long long start =
                ((unsigned long long)cff_half(cff, row + 8ULL) << 16u) | cff_half(cff, row + 10ULL);
            if (((row + 16ULL) <= size) && (start < size) &&
                (memor.cmp(&(MemoriaCfg){.src = bytes + row, .other = "CFF ", .bytes = 4u}) == 0))
            {
                return pdf_cff_read(bytes + start, size - start, cff);
            }
        }
        return 0;
    }
    if ((size < 4ULL) || (bytes[0] != 1u))
    {
        return 0;
    }
    const unsigned long long names = bytes[2];
    const unsigned long long tops = cff_index_end(cff, names);
    cff->names_index = cff_index_end(cff, tops);
    cff->global_index = cff_index_end(cff, cff->names_index);
    if (!cff_entry(cff, tops, 0u, &from, &to))
    {
        return 0;
    }
    float operand[CFF_OPERANDS];
    cff->glyphs_index = cff_place(cff, from, to, CFF_CHARSTRINGS);
    cff->charset = cff_place(cff, from, to, CFF_CHARSET);
    cff->encoding = cff_place(cff, from, to, CFF_ENCODING);
    cff->by_cid = cff_key(cff, from, to, CFF_ROS, operand) != 0u;
    cff->glyphs = cff_half(cff, cff->glyphs_index);
    static const float s_thousandth[6] = {0.001f, 0.0f, 0.0f, 0.001f, 0.0f, 0.0f};
    const int shaped = cff_key(cff, from, to, CFF_MATRIX, operand) == 6u;
    memor.cpy(
        &(MemoriaCfg){.dst = cff->matrix, .src = shaped ? operand : s_thousandth, .bytes = EMBED_SIZEOF(cff->matrix)});
    cff->parts = 1u;
    cff->local_index[0] = cff_local(cff, from, to);
    if (cff->by_cid)
    {
        const unsigned long long parts = cff_place(cff, from, to, CFF_PARTS);
        const unsigned int count = cff_half(cff, parts);
        cff->select = cff_place(cff, from, to, CFF_SELECT);
        cff->parts = (count < PDF_CFF_PARTS) ? count : PDF_CFF_PARTS;
        for (unsigned int part = 0u; part < cff->parts; part += 1u)
        {
            if (cff_entry(cff, parts, part, &from, &to))
            {
                cff->local_index[part] = cff_local(cff, from, to);
                // a part can hold the matrix where the font has none
                const int own = !shaped && (part == 0u) && (cff_key(cff, from, to, CFF_MATRIX, operand) == 6u);
                if (own)
                {
                    memor.cpy(&(MemoriaCfg){.dst = cff->matrix, .src = operand, .bytes = EMBED_SIZEOF(cff->matrix)});
                }
            }
        }
    }
    return (cff->glyphs_index != 0ULL) && (cff->glyphs != 0u);
}

// ---- the names ----

// the name of the glyph `glyph` as a number of the strings, or its CID in a font of CIDs
static unsigned int cff_glyph_name(const PdfCff *cff, unsigned int glyph)
{
    if (glyph == 0u)
    {
        return 0u;
    }
    if (cff->charset < 3ULL)
    {
        // the first charset of the format counts as its strings do
        return glyph;
    }
    const unsigned int form = cff_byte(cff, cff->charset);
    unsigned long long at = cff->charset + 1ULL;
    if (form == 0u)
    {
        return cff_half(cff, at + (2ULL * (glyph - 1u)));
    }
    unsigned int passed = 1u;
    while (at < cff->size)
    {
        const unsigned int first = cff_half(cff, at);
        const unsigned int more = (form == 1u) ? cff_byte(cff, at + 2ULL) : cff_half(cff, at + 2ULL);
        if (glyph <= (passed + more))
        {
            return first + (glyph - passed);
        }
        passed += more + 1u;
        at += (form == 1u) ? 3ULL : 4ULL;
    }
    return 0u;
}

unsigned int pdf_cff_cid(const PdfCff *cff, unsigned int cid)
{
    if (!cff->by_cid)
    {
        return (cid < cff->glyphs) ? cid : 0u;
    }
    if ((cff->charset < 3ULL) || (cid == 0u))
    {
        return (cid < cff->glyphs) ? cid : 0u;
    }
    // the runs of the charset walked once
    const unsigned int form = cff_byte(cff, cff->charset);
    unsigned long long at = cff->charset + 1ULL;
    unsigned int glyph = 1u;
    while ((glyph < cff->glyphs) && (at < cff->size))
    {
        const unsigned int first = cff_half(cff, at);
        const unsigned int more =
            (form == 0u) ? 0u : ((form == 1u) ? cff_byte(cff, at + 2ULL) : cff_half(cff, at + 2ULL));
        if ((cid >= first) && (cid <= (first + more)))
        {
            return glyph + (cid - first);
        }
        glyph += more + 1u;
        at += (form == 0u) ? 2ULL : ((form == 1u) ? 3ULL : 4ULL);
    }
    return 0u;
}

unsigned int pdf_cff_named(const PdfCff *cff, const char *name, unsigned int length)
{
    if (cff->by_cid || (name == EMBED_NULL))
    {
        return 0u;
    }
    for (unsigned int glyph = 1u; glyph < cff->glyphs; glyph += 1u)
    {
        const unsigned int string = cff_glyph_name(cff, glyph);
        const char *known = pdf_standard_string(string);
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        unsigned long long known_length =
            (known != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = known, .cap = 64u}) : 0ULL;
        // the strings of the font start after the 391 standard ones
        if ((string >= 391u) && cff_entry(cff, cff->names_index, string - 391u, &from, &to))
        {
            known = (const char *)(const void *)(cff->bytes + from);
            known_length = to - from;
        }
        if ((known != EMBED_NULL) && (known_length == length) &&
            (memor.cmp(&(MemoriaCfg){.src = known, .other = name, .bytes = length}) == 0))
        {
            return glyph;
        }
    }
    return 0u;
}

unsigned int pdf_cff_code(const PdfCff *cff, unsigned int code)
{
    if (cff->encoding < 2ULL)
    {
        const char *const name = pdf_code_name(PDF_ENCODING_STANDARD, code);
        const unsigned long long length =
            (name != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 64u}) : 0ULL;
        // a name is far inside an unsigned int
        return pdf_cff_named(cff, name, (unsigned int)length);
    }
    const unsigned int form = cff_byte(cff, cff->encoding) & 0x7fu;
    const unsigned int count = cff_byte(cff, cff->encoding + 1ULL);
    unsigned int glyph = 1u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (form == 0u)
        {
            if (cff_byte(cff, cff->encoding + 2ULL + at) == code)
            {
                return at + 1u;
            }
            continue;
        }
        const unsigned int first = cff_byte(cff, cff->encoding + 2ULL + (2ULL * at));
        const unsigned int more = cff_byte(cff, cff->encoding + 3ULL + (2ULL * at));
        if ((code >= first) && (code <= (first + more)))
        {
            return glyph + (code - first);
        }
        glyph += more + 1u;
    }
    return 0u;
}

// ---- the glyph programs ----

// The run of one glyph program. It holds the font, the local subroutines, the path and the matrix to it. Then the
// stack, the pen, the count of the hints, whether a part of the outline is open, and whether the first width is past
typedef struct
{
    const PdfCff *cff;
    unsigned long long local;
    PdfPath *path;
    const float *matrix;
    float stack[CFF_STACK];
    unsigned int count;
    float x;
    float y;
    unsigned int hints;
    int open;
    int wide;
    int ended;
    unsigned int steps;
} CffRun;

static void run_closed(CffRun *run)
{
    if (run->open)
    {
        pdf_path_step(run->path, PDF_CLOSE, EMBED_NULL);
    }
    run->open = 0;
}

static void run_moved(CffRun *run, float across, float up)
{
    float point[2];
    run_closed(run);
    run->x += across;
    run->y += up;
    pdf_matrix_point(run->matrix, run->x, run->y, point);
    pdf_path_step(run->path, PDF_MOVE, point);
    run->open = 1;
}

static void run_line(CffRun *run, float across, float up)
{
    float point[2];
    run->x += across;
    run->y += up;
    pdf_matrix_point(run->matrix, run->x, run->y, point);
    pdf_path_step(run->path, PDF_LINE, point);
}

// the curve whose three points each go on from the one before by the pairs of `by`
static void run_curve(CffRun *run, const float *by)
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

// The first operator that clears the stack can have the glyph's width under its `takes` numbers. The width goes
static void run_width_passed(CffRun *run, int extra)
{
    if (!run->wide && extra && (run->count != 0u))
    {
        run->count -= 1u;
        memor.move_down(
            &(MemoriaCfg){.dst = run->stack, .src = run->stack + 1, .bytes = run->count * EMBED_SIZEOF(float)});
    }
    run->wide = 1;
}

// the lines that go across and up in turn, the first across where `level` is 1
static void run_steps(CffRun *run, int level)
{
    for (unsigned int at = 0u; at < run->count; at += 1u)
    {
        run_line(run, level ? run->stack[at] : 0.0f, level ? 0.0f : run->stack[at]);
        level = !level;
    }
}

// the curves that start level and end upright, or the other way, in turn. The last one can have a fifth number
static void run_turns(CffRun *run, int level)
{
    unsigned int at = 0u;
    while ((at + 4u) <= run->count)
    {
        const float *const from = run->stack + at;
        const float last = ((run->count - at) == 5u) ? from[4] : 0.0f;
        const float by[6] = {level ? from[0] : 0.0f, level ? 0.0f : from[0], from[1], from[2],
                             level ? last : from[3], level ? from[3] : last};
        run_curve(run, by);
        level = !level;
        at += 4u;
    }
}

// the curves whose ends are level where `level` is 1, and upright else. The first can have a number for the other way
static void run_flat(CffRun *run, int level)
{
    unsigned int at = run->count % 4u;
    float other = (at != 0u) ? run->stack[0] : 0.0f;
    at = (at != 0u) ? 1u : 0u;
    while ((at + 4u) <= run->count)
    {
        const float *const from = run->stack + at;
        const float by[6] = {level ? from[0] : other, level ? other : from[0], from[1], from[2],
                             level ? from[3] : 0.0f,  level ? 0.0f : from[3]};
        run_curve(run, by);
        other = 0.0f;
        at += 4u;
    }
}

// the curves of six numbers, with lines of two before them or after them
static void run_mixed(CffRun *run, int lines_first, int line_last)
{
    unsigned int at = 0u;
    const unsigned int kept = lines_first ? 6u : (line_last ? 2u : 0u);
    while ((run->count >= kept) && ((at + (lines_first ? 2u : 6u)) <= (run->count - kept)))
    {
        if (lines_first)
        {
            run_line(run, run->stack[at], run->stack[at + 1u]);
            at += 2u;
        }
        else
        {
            run_curve(run, run->stack + at);
            at += 6u;
        }
    }
    if (lines_first && ((at + 6u) <= run->count))
    {
        run_curve(run, run->stack + at);
    }
    if (line_last && ((at + 2u) <= run->count))
    {
        run_line(run, run->stack[at], run->stack[at + 1u]);
    }
}

// the two curves of the flex operator `escaped`
static void run_flex(CffRun *run, unsigned int escaped)
{
    const float *const from = run->stack;
    if ((escaped == 35u) && (run->count >= 12u))
    {
        run_curve(run, from);
        run_curve(run, from + 6);
    }
    else if ((escaped == 34u) && (run->count >= 7u))
    {
        const float first[6] = {from[0], 0.0f, from[1], from[2], from[3], 0.0f};
        const float last[6] = {from[4], 0.0f, from[5], -from[2], from[6], 0.0f};
        run_curve(run, first);
        run_curve(run, last);
    }
    else if ((escaped == 36u) && (run->count >= 9u))
    {
        const float first[6] = {from[0], from[1], from[2], from[3], from[4], 0.0f};
        const float last[6] = {from[5], 0.0f, from[6], from[7], from[8], -(from[1] + from[3] + from[7])};
        run_curve(run, first);
        run_curve(run, last);
    }
    else if ((escaped == 37u) && (run->count >= 11u))
    {
        const float across = from[0] + from[2] + from[4] + from[6] + from[8];
        const float up = from[1] + from[3] + from[5] + from[7] + from[9];
        const int level = ((across < 0.0f) ? -across : across) > ((up < 0.0f) ? -up : up);
        const float last[6] = {from[6], from[7], from[8], from[9], level ? from[10] : -across, level ? -up : from[10]};
        run_curve(run, from);
        run_curve(run, last);
    }
}

static void run_charstring(CffRun *run, unsigned long long from, unsigned long long to, unsigned int depth);

// the subroutine of the index `index` that the last number of the stack names, run `depth` deep
static void run_subroutine(CffRun *run, unsigned long long index, unsigned int depth)
{
    const unsigned int count = cff_half(run->cff, index);
    // the numbers of a font's subroutines start below 0, so that the short forms reach more of them
    const int bias = (count < 1240u) ? 107 : ((count < 33900u) ? 1131 : 32768);
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if (run->count == 0u)
    {
        return;
    }
    run->count -= 1u;
    const int number = (int)run->stack[run->count] + bias;
    if ((number >= 0) && (depth < CFF_DEPTH) && cff_entry(run->cff, index, (unsigned int)number, &from, &to))
    {
        run_charstring(run, from, to, depth + 1u);
    }
}

// the glyph program from `from` to before `to` run, `depth` subroutines deep
static void run_charstring(CffRun *run, unsigned long long from, unsigned long long to, unsigned int depth)
{
    const PdfCff *const cff = run->cff;
    unsigned long long at = from;
    while ((at < to) && !run->ended)
    {
        const unsigned int byte = cff_byte(cff, at);
        at += 1ULL;
        run->steps += 1u;
        if (run->steps > CFF_STEPS)
        {
            run->ended = 1;
            return;
        }
        if ((byte >= 32u) || (byte == 28u))
        {
            float value = 0.0f;
            if (byte == 255u)
            {
                // a number of 16 bits and 16 bits of its fraction
                const int whole = (int)((cff_half(cff, at) << 16u) | cff_half(cff, at + 2ULL));
                value = (float)whole / 65536.0f;
                at += 4ULL;
            }
            else
            {
                value = cff_operand(cff, byte, &at);
            }
            if (run->count < CFF_STACK)
            {
                run->stack[run->count] = value;
                run->count += 1u;
            }
            continue;
        }
        switch (byte)
        {
        case 1u:
        case 3u:
        case 18u:
        case 23u:
            // the hints of the stems, two numbers each
            run_width_passed(run, (run->count % 2u) != 0u);
            run->hints += run->count / 2u;
            break;
        case 19u:
        case 20u:
            // a mask of the hints, with the stems that no operator closed before it
            run_width_passed(run, (run->count % 2u) != 0u);
            run->hints += run->count / 2u;
            at += (run->hints + 7u) / 8u;
            break;
        case 21u:
            run_width_passed(run, run->count > 2u);
            run_moved(run, (run->count > 1u) ? run->stack[0] : 0.0f, (run->count > 1u) ? run->stack[1] : 0.0f);
            break;
        case 22u:
            run_width_passed(run, run->count > 1u);
            run_moved(run, (run->count != 0u) ? run->stack[0] : 0.0f, 0.0f);
            break;
        case 4u:
            run_width_passed(run, run->count > 1u);
            run_moved(run, 0.0f, (run->count != 0u) ? run->stack[0] : 0.0f);
            break;
        case 5u:
            for (unsigned int pair = 0u; (pair + 2u) <= run->count; pair += 2u)
            {
                run_line(run, run->stack[pair], run->stack[pair + 1u]);
            }
            break;
        case 6u:
        case 7u:
            run_steps(run, byte == 6u);
            break;
        case 8u:
            run_mixed(run, 0, 0);
            break;
        case 24u:
            run_mixed(run, 0, 1);
            break;
        case 25u:
            run_mixed(run, 1, 0);
            break;
        case 26u:
        case 27u:
            run_flat(run, byte == 27u);
            break;
        case 30u:
        case 31u:
            run_turns(run, byte == 31u);
            break;
        case 10u:
            run_subroutine(run, run->local, depth);
            continue;
        case 29u:
            run_subroutine(run, cff->global_index, depth);
            continue;
        case 11u:
            return;
        case 12u:
            run_flex(run, cff_byte(cff, at));
            at += 1ULL;
            break;
        case 14u:
            run_closed(run);
            run->ended = 1;
            break;
        default:
            break;
        }
        run->count = 0u;
    }
}

// the part of a font of CIDs that holds the glyph `glyph`
static unsigned int cff_part(const PdfCff *cff, unsigned int glyph)
{
    if (!cff->by_cid || (cff->select == 0ULL))
    {
        return 0u;
    }
    if (cff_byte(cff, cff->select) == 0u)
    {
        return cff_byte(cff, cff->select + 1ULL + glyph);
    }
    // the ranges, each a first glyph and a part, found by halves
    unsigned int low = 0u;
    unsigned int high = cff_half(cff, cff->select + 1ULL);
    while ((low + 1u) < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (cff_half(cff, cff->select + 3ULL + (3ULL * middle)) <= glyph)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return cff_byte(cff, cff->select + 5ULL + (3ULL * low));
}

void pdf_cff_outline(const PdfCff *cff, unsigned int glyph, const float *matrix, PdfPath *path)
{
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    const unsigned int part = cff_part(cff, glyph);
    if (!cff_entry(cff, cff->glyphs_index, glyph, &from, &to))
    {
        return;
    }
    CffRun run = {.cff = cff, .path = path, .matrix = matrix};
    run.local = (part < cff->parts) ? cff->local_index[part] : 0ULL;
    run_charstring(&run, from, to, 0u);
    run_closed(&run);
}
