// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// font_program.c: the read of a font program. The read makes three passes over the text. The first checks the form of
// each statement and counts the records of each table. Then one cell comes from the caller's owner at those counts.
// The second pass fills the glyphs' names and characters, and the two tables of keys go into order once. The third
// pass fills the rest, and finds a glyph by its name with a binary search.
//
// The checks after the passes hold each order array to a permutation of its glyph's strokes. The read refuses two
// glyphs with one name or one character. It refuses two ranges of one fact that overlap, and two equal kern pairs. A
// component comes before each glyph that uses it. Thus the components make no cycle, and every bake of the program
// ends. The shape is the read of emit_listing in monolith_emit.cpp: count, take one cell, then fill fixed records
#include "font_program.h"
#include "../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes between the words of a statement, the digits, the hex digits and the bytes of a locale tag
static const char s_blanks[] = " \t\r";
static const char s_digits[] = "0123456789";
static const char s_hex[] = "0123456789ABCDEFabcdef";
static const char s_tag_bytes[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-";

// the names of the bidirectional classes, in the order of their numbers
static const char *const s_classes[FONT_CLASSES] = {"AL",  "AN", "B",   "BN",  "CS",  "EN",  "ES", "ET",
                                                    "FSI", "L",  "LRE", "LRI", "LRO", "NSM", "ON", "PDF",
                                                    "PDI", "R",  "RLE", "RLI", "RLO", "S",   "WS"};

// the names of the tips and the steps, in the order of their numbers
static const char *const s_tips[3] = {"stop", "hook", "sweep"};
static const char *const s_steps[3] = {"ltr", "rtl", "ttb"};

// the blocks that a statement sits in: the top, a glyph, a locale layer, and a form inside a layer
#define FONT_IN_TOP 0u
#define FONT_IN_GLYPH 1u
#define FONT_IN_LAYER 2u
#define FONT_IN_FORM 3u

// the passes: the count, the glyphs' names, and the fill
#define FONT_PASS_COUNT 0u
#define FONT_PASS_NAMES 1u
#define FONT_PASS_FILL 2u

// the bound of a coordinate and of a move, in design units, either side of 0
#define FONT_PROGRAM_REACH (2 * FONT_PROGRAM_EM_MAX)

// one word of a statement: its bytes and its length
typedef struct
{
    const char *text;
    unsigned int length;
} FontWord;

// The state of a read. The program, the pass, the line and the block. Whether the head came, and the glyph and the
// layer of the block, with the first glyph of the layer. Then the count of each table, which the fill uses as the place
// of its next record. Last, the answer
typedef struct
{
    FontProgram *program;
    unsigned int pass;
    unsigned int line;
    unsigned int block;
    int headed;
    unsigned int glyph;
    unsigned int layer;
    unsigned int layer_first;
    unsigned int glyphs;
    unsigned int strokes;
    unsigned int uses;
    unsigned int orders;
    unsigned int ranges;
    unsigned int kerns;
    unsigned int forms;
    unsigned int layers;
    unsigned int rules;
    unsigned int named;
    unsigned int coded;
} FontReader;

typedef struct
{
    FontReader *reader;
    const FontWord *words;
    FontWord *words_out;
    unsigned long long *bytes_out;
    unsigned int count;
    const FontWord *word;
    const char *text;
    int low;
    int high;
    int *value_out;
    unsigned int *code_out;
    unsigned int *last_out;
    char *dst;
    unsigned int capacity;
    const char *const *names;
    unsigned int names_count;
    unsigned int fact;
    unsigned int from;
    FontStroke *stroke;
    FontOrder *order;
} FontReadCtx;

// 1 where the word is the text `text`
EMBED_INLINE int font_word_is(const FontReadCtx *args)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = FONT_PROGRAM_STATEMENT);
    return (args->word->length == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->word->text, .other = args->text, .bytes = length) == 0);
}

// the place of the word among `names_count` names, or `names_count` where it is none of them
EMBED_INLINE unsigned int font_word_among(const FontReadCtx *args)
{
    for (unsigned int at = 0u; at < args->names_count; at += 1u)
    {
        if (EMBED_CALL(font_word_is, FontReadCtx, .word = args->word, .text = args->names[at]))
        {
            return at;
        }
    }
    return args->names_count;
}

// A decimal number, with a sign where it is below 0, from `low` to `high` into `value_out`. The answer is FONT_READ,
// FONT_NUMBER for a word that is no number, or FONT_RANGE for a number past its range
EMBED_INLINE unsigned int font_word_number(const FontReadCtx *args)
{
    const unsigned int sign = ((args->word->length != 0u) && (args->word->text[0] == '-')) ? 1u : 0u;
    const unsigned int digits = args->word->length - sign;
    if ((digits == 0u) || (digits > 9u) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = args->word->text + sign, .cap = digits, .other = s_digits) !=
         digits))
    {
        return FONT_NUMBER;
    }
    const embed_iword value = EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = args->word->text, .end = NULL);
    if ((value < args->low) || (value > args->high))
    {
        return FONT_RANGE;
    }
    // the value is inside the range of an int, which `low` and `high` bound
    *args->value_out = (int)value;
    return FONT_READ;
}

// a character written `U+` and its hex digits, into `code_out`; FONT_READ, FONT_NUMBER or FONT_RANGE
EMBED_INLINE unsigned int font_word_code(const FontReadCtx *args)
{
    const FontWord *const word = args->word;
    if ((word->length < 3u) || (word->length > 8u) || (word->text[0] != 'U') || (word->text[1] != '+') ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word->text + 2u, .cap = word->length - 2u, .other = s_hex) !=
         (word->length - 2u)))
    {
        return FONT_NUMBER;
    }
    const embed_word value =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = word->text + 2u, .end = NULL, .base = 16u);
    if ((value == 0u) || (value > 0x10ffffu))
    {
        return FONT_RANGE;
    }
    // a character is below 2^21, inside an unsigned int
    *args->code_out = (unsigned int)value;
    return FONT_READ;
}

// A character, or a range of them written as two characters with `..` between, into `code_out` and `last_out`. The
// first is not past the last
EMBED_INLINE unsigned int font_word_codes(const FontReadCtx *args)
{
    const FontWord *const word = args->word;
    const char *const dots = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = word->text, .cap = word->length,
                                        .other = "..", .other_len = 2u);
    // the dots, where found, lie inside the word
    const unsigned int split =
        ((dots != NULL) && (dots < word->text + word->length)) ? (unsigned int)(dots - word->text) : word->length;
    const FontWord first = {word->text, split};
    unsigned int answer = EMBED_CALL(font_word_code, FontReadCtx, .word = &first, .code_out = args->code_out);
    *args->last_out = *args->code_out;
    if ((answer == FONT_READ) && (split != word->length))
    {
        const FontWord last = {word->text + split + 2u, word->length - split - 2u};
        answer = EMBED_CALL(font_word_code, FontReadCtx, .word = &last, .code_out = args->last_out);
        answer = ((answer == FONT_READ) && (*args->last_out < *args->code_out)) ? FONT_RANGE : answer;
    }
    return answer;
}

// the word copied into `dst`, `capacity` bytes with its end; FONT_TEXT_LONG where it does not fit
EMBED_INLINE unsigned int font_word_copy(const FontReadCtx *args)
{
    if (args->word->length >= args->capacity)
    {
        return FONT_TEXT_LONG;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->dst, .src = args->word->text, .bytes = args->word->length);
    args->dst[args->word->length] = '\0';
    return FONT_READ;
}

// the order of two keys of names, of two keys of characters, of two kern pairs and of two ranges
static int font_name_order(const void *left, const void *right)
{
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const FontNameKey *)left)->name,
                           .other = ((const FontNameKey *)right)->name, .bytes = FONT_PROGRAM_NAME);
}

static int font_code_order(const void *left, const void *right)
{
    const unsigned int one = ((const FontCodeKey *)left)->code;
    const unsigned int other = ((const FontCodeKey *)right)->code;
    return (one > other) - (one < other);
}

static int font_kern_order(const void *left, const void *right)
{
    const FontKern *const one = left;
    const FontKern *const other = right;
    const int first = (one->left > other->left) - (one->left < other->left);
    return (first != 0) ? first : ((one->right > other->right) - (one->right < other->right));
}

static int font_range_order(const void *left, const void *right)
{
    const FontRange *const one = left;
    const FontRange *const other = right;
    const int first = (one->fact > other->fact) - (one->fact < other->fact);
    return (first != 0) ? first : ((one->first > other->first) - (one->first < other->first));
}

// The place of the glyph of the base named by the word, or FONT_BASE where none has the name. The keys are in order,
// and a binary search finds the name
EMBED_INLINE unsigned int font_glyph_named(const FontReadCtx *args)
{
    const FontProgram *const program = args->reader->program;
    FontNameKey sought;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &sought, .val = 0, .bytes = sizeof(sought));
    if (EMBED_CALL(font_word_copy, FontReadCtx, .word = args->word, .dst = sought.name,
                   .capacity = FONT_PROGRAM_NAME) != FONT_READ)
    {
        return FONT_BASE;
    }
    unsigned int low = 0u;
    unsigned int high = program->named;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = font_name_order(&program->by_name[middle], &sought);
        if (order == 0)
        {
            return program->by_name[middle].glyph;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return FONT_BASE;
}

// Each word from `from` a range of characters with the fact `fact` and the value in `value_out`. The count takes one
// record for each, and the fill writes it
EMBED_INLINE unsigned int font_ranges_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if (args->from >= args->count)
    {
        return FONT_WORDS;
    }
    for (unsigned int at = args->from; at < args->count; at += 1u)
    {
        unsigned int first = 0u;
        unsigned int last = 0u;
        const unsigned int answer =
            EMBED_CALL(font_word_codes, FontReadCtx, .word = &args->words[at], .code_out = &first, .last_out = &last);
        if (answer != FONT_READ)
        {
            return answer;
        }
        if (reader->pass == FONT_PASS_FILL)
        {
            // the value is a small number of its fact, not below 0
            reader->program->range[reader->ranges] =
                (FontRange){first, last, args->fact, (unsigned int)*args->value_out};
        }
        reader->ranges += 1u;
    }
    return FONT_READ;
}

// The options of a stroke after its points, from `from`: `w` and one or two widths, and `tip` and its name
EMBED_INLINE unsigned int font_stroke_options(const FontReadCtx *args)
{
    FontStroke *const stroke = args->stroke;
    for (unsigned int at = args->from; at < args->count;)
    {
        const int width_word = EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[at], .text = "w");
        const int tip_word = EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[at], .text = "tip");
        if ((!width_word && !tip_word) || (at + 1u >= args->count))
        {
            return FONT_WORDS;
        }
        if (tip_word)
        {
            const unsigned int tip = EMBED_CALL(font_word_among, FontReadCtx, .word = &args->words[at + 1u],
                                                .names = s_tips, .names_count = 3u);
            if (tip == 3u)
            {
                return FONT_UNKNOWN;
            }
            stroke->tip = tip;
            at += 2u;
            continue;
        }
        unsigned int answer = EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[at + 1u], .low = 0,
                                         .high = FONT_PROGRAM_EM_MAX, .value_out = &stroke->width_from);
        stroke->width_to = stroke->width_from;
        at += 2u;
        // a second width, where the next word is a number, is the width at the stroke's end
        if ((answer == FONT_READ) && (at < args->count) &&
            (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = args->words[at].text, .cap = 1u, .other = s_digits) == 1u))
        {
            answer = EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[at], .low = 0,
                                .high = FONT_PROGRAM_EM_MAX, .value_out = &stroke->width_to);
            at += 1u;
        }
        if (answer != FONT_READ)
        {
            return answer;
        }
    }
    return FONT_READ;
}

// A stroke of the kind `fact`: its points, then its options. The count counts it, and the fill writes it into the
// glyph of the block
EMBED_INLINE unsigned int font_stroke_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    static const unsigned int s_points[4] = {2u, 3u, 4u, 1u};
    const unsigned int points = s_points[args->fact];
    if (args->count < 1u + (2u * points))
    {
        return FONT_WORDS;
    }
    FontStroke stroke;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stroke, .val = 0, .bytes = sizeof(stroke));
    stroke.kind = args->fact;
    stroke.width_from = reader->program->pen;
    stroke.width_to = reader->program->pen;
    for (unsigned int point = 0u; point < points; point += 1u)
    {
        unsigned int answer =
            EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[1u + (2u * point)],
                       .low = -FONT_PROGRAM_REACH, .high = FONT_PROGRAM_REACH, .value_out = &stroke.x[point]);
        answer = (answer == FONT_READ)
                     ? EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[2u + (2u * point)],
                                  .low = -FONT_PROGRAM_REACH, .high = FONT_PROGRAM_REACH, .value_out = &stroke.y[point])
                     : answer;
        if (answer != FONT_READ)
        {
            return answer;
        }
    }
    const unsigned int answer = EMBED_CALL(font_stroke_options, FontReadCtx, .words = args->words, .count = args->count,
                                           .from = 1u + (2u * points), .stroke = &stroke);
    if (answer != FONT_READ)
    {
        return answer;
    }
    if (reader->pass == FONT_PASS_FILL)
    {
        FontGlyph *const glyph = &reader->program->glyph[reader->glyph];
        if (glyph->strokes >= FONT_PROGRAM_STROKES)
        {
            return FONT_STROKES_MANY;
        }
        reader->program->stroke[reader->strokes] = stroke;
        glyph->stroke_count += 1u;
        glyph->strokes += 1u;
    }
    reader->strokes += 1u;
    return FONT_READ;
}

// A component of the glyph of the block: `use`, the name of a glyph of the base before it, and its move. A scale in
// percent can follow
EMBED_INLINE unsigned int font_use_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if ((args->count < 4u) || (args->count > 5u))
    {
        return FONT_WORDS;
    }
    FontUse use = {0u, 0u, 0, 0, 100};
    unsigned int answer = EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[2], .low = -FONT_PROGRAM_REACH,
                                     .high = FONT_PROGRAM_REACH, .value_out = &use.dx);
    answer = (answer == FONT_READ)
                 ? EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[3], .low = -FONT_PROGRAM_REACH,
                              .high = FONT_PROGRAM_REACH, .value_out = &use.dy)
                 : answer;
    answer = ((answer == FONT_READ) && (args->count == 5u))
                 ? EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[4], .low = 1, .high = 1000,
                              .value_out = &use.scale)
                 : answer;
    if (answer != FONT_READ)
    {
        return answer;
    }
    if (reader->pass == FONT_PASS_FILL)
    {
        FontProgram *const program = reader->program;
        FontGlyph *const glyph = &program->glyph[reader->glyph];
        use.component = EMBED_CALL(font_glyph_named, FontReadCtx, .reader = reader, .word = &args->words[1]);
        if (use.component == FONT_BASE)
        {
            return FONT_NAME_UNKNOWN;
        }
        if (use.component >= reader->glyph)
        {
            return FONT_LATER;
        }
        const FontGlyph *const component = &program->glyph[use.component];
        if (component->depth + 1u > FONT_PROGRAM_DEPTH)
        {
            return FONT_DEEP;
        }
        if (glyph->strokes + component->strokes > FONT_PROGRAM_STROKES)
        {
            return FONT_STROKES_MANY;
        }
        use.at = glyph->stroke_count;
        program->use[reader->uses] = use;
        glyph->use_count += 1u;
        glyph->strokes += component->strokes;
        glyph->depth = (component->depth + 1u > glyph->depth) ? (component->depth + 1u) : glyph->depth;
    }
    reader->uses += 1u;
    return FONT_READ;
}

// The pieces of an order array from `from`, each a stroke number or numbers joined by `+`. Then `source` and the text
// of where the order comes from. The fill writes the record into `order`
EMBED_INLINE unsigned int font_pieces_read(const FontReadCtx *args)
{
    FontOrder *const order = args->order;
    unsigned int at = args->from;
    for (; (at < args->count) && !EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[at], .text = "source");
         at += 1u)
    {
        const FontWord *const word = &args->words[at];
        unsigned int begun = 0u;
        int joined = 0;
        while (begun <= word->length)
        {
            const char *const plus = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = word->text + begun,
                                                .cap = word->length - begun, .byte = '+');
            // the join mark, where found, lies inside the word
            const unsigned int end = ((plus != NULL) && (plus < word->text + word->length))
                                         ? (unsigned int)(plus - word->text)
                                         : word->length;
            const FontWord piece = {word->text + begun, end - begun};
            int number = 0;
            const unsigned int answer = EMBED_CALL(font_word_number, FontReadCtx, .word = &piece, .low = 1,
                                                   .high = (int)FONT_PROGRAM_STROKES, .value_out = &number);
            if (answer != FONT_READ)
            {
                return answer;
            }
            if (order->count >= FONT_PROGRAM_STROKES)
            {
                return FONT_STROKES_MANY;
            }
            // the number is from 1 to FONT_PROGRAM_STROKES, inside a byte
            order->piece[order->count] = (unsigned char)number;
            order->joined[order->count] = (unsigned char)joined;
            order->count += 1u;
            joined = 1;
            begun = end + 1u;
        }
    }
    if (at < args->count)
    {
        if (at + 2u != args->count)
        {
            return FONT_WORDS;
        }
        return EMBED_CALL(font_word_copy, FontReadCtx, .word = &args->words[at + 1u], .dst = order->source,
                          .capacity = FONT_PROGRAM_SOURCE);
    }
    return (order->count != 0u) ? FONT_READ : FONT_WORDS;
}

// An order array: in a glyph or a form it is that glyph's, and in a layer it names a glyph of the base first
EMBED_INLINE unsigned int font_order_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    const int named = reader->block == FONT_IN_LAYER;
    if (args->count < (named ? 3u : 2u))
    {
        return FONT_WORDS;
    }
    static FontOrder s_order;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_order, .val = 0, .bytes = sizeof(s_order));
    s_order.glyph = reader->glyph;
    s_order.layer = (reader->block == FONT_IN_GLYPH) ? FONT_BASE : reader->layer;
    const unsigned int answer = EMBED_CALL(font_pieces_read, FontReadCtx, .words = args->words, .count = args->count,
                                           .from = named ? 2u : 1u, .order = &s_order);
    if (answer != FONT_READ)
    {
        return answer;
    }
    if (reader->pass == FONT_PASS_FILL)
    {
        if (named)
        {
            s_order.glyph = EMBED_CALL(font_glyph_named, FontReadCtx, .reader = reader, .word = &args->words[1]);
            if (s_order.glyph == FONT_BASE)
            {
                return FONT_LAYER_ONLY;
            }
        }
        reader->program->order[reader->orders] = s_order;
    }
    reader->orders += 1u;
    return FONT_READ;
}

// A glyph of the base begins: `glyph`, its name and its character where it has one
EMBED_INLINE unsigned int font_glyph_begun(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if ((args->count < 2u) || (args->count > 3u))
    {
        return FONT_WORDS;
    }
    unsigned int code = 0u;
    unsigned int answer = (args->count == 3u)
                              ? EMBED_CALL(font_word_code, FontReadCtx, .word = &args->words[2], .code_out = &code)
                              : FONT_READ;
    if (answer != FONT_READ)
    {
        return answer;
    }
    if (args->words[1].length >= FONT_PROGRAM_NAME)
    {
        return FONT_TEXT_LONG;
    }
    if (reader->pass != FONT_PASS_COUNT)
    {
        FontProgram *const program = reader->program;
        FontGlyph *const glyph = &program->glyph[reader->glyphs];
        if (reader->pass == FONT_PASS_NAMES)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = glyph, .val = 0, .bytes = sizeof(*glyph));
            answer = EMBED_CALL(font_word_copy, FontReadCtx, .word = &args->words[1], .dst = glyph->name,
                                .capacity = FONT_PROGRAM_NAME);
            glyph->code = code;
            glyph->layer = FONT_BASE;
            glyph->base = FONT_BASE;
            glyph->line = reader->line;
            FontNameKey *const key = &program->by_name[reader->named];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .val = 0, .bytes = sizeof(*key));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->name, .src = glyph->name, .bytes = FONT_PROGRAM_NAME);
            key->glyph = reader->glyphs;
            if (code != 0u)
            {
                program->by_code[reader->coded] = (FontCodeKey){code, reader->glyphs};
            }
        }
        else
        {
            glyph->stroke_first = reader->strokes;
            glyph->use_first = reader->uses;
        }
    }
    reader->glyph = reader->glyphs;
    reader->glyphs += 1u;
    reader->named += 1u;
    reader->coded += (code != 0u) ? 1u : 0u;
    reader->block = FONT_IN_GLYPH;
    return answer;
}

// A form inside a layer begins: `form` and the name of the glyph of the base that it replaces in the layer. A layer
// holds one form of a glyph at most
EMBED_INLINE unsigned int font_form_begun(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if (args->count != 2u)
    {
        return FONT_WORDS;
    }
    if (reader->pass != FONT_PASS_COUNT)
    {
        FontProgram *const program = reader->program;
        FontGlyph *const glyph = &program->glyph[reader->glyphs];
        if (reader->pass == FONT_PASS_NAMES)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = glyph, .val = 0, .bytes = sizeof(*glyph));
            glyph->line = reader->line;
        }
        else
        {
            const unsigned int base =
                EMBED_CALL(font_glyph_named, FontReadCtx, .reader = reader, .word = &args->words[1]);
            if (base == FONT_BASE)
            {
                return FONT_LAYER_ONLY;
            }
            for (unsigned int earlier = reader->layer_first; earlier < reader->glyphs; earlier += 1u)
            {
                if (program->glyph[earlier].base == base)
                {
                    return FONT_TWICE;
                }
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = glyph->name, .src = program->glyph[base].name,
                       .bytes = FONT_PROGRAM_NAME);
            glyph->code = program->glyph[base].code;
            glyph->layer = reader->layer;
            glyph->base = base;
            glyph->stroke_first = reader->strokes;
            glyph->use_first = reader->uses;
        }
    }
    reader->glyph = reader->glyphs;
    reader->glyphs += 1u;
    reader->block = FONT_IN_FORM;
    return FONT_READ;
}

// A locale layer begins: `layer`, its BCP 47 tag, and `source` with the text of where it comes from
EMBED_INLINE unsigned int font_layer_begun(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if ((args->count != 2u) && (args->count != 4u))
    {
        return FONT_WORDS;
    }
    const FontWord *const tag = &args->words[1];
    if ((tag->length == 0u) || (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = tag->text, .cap = tag->length,
                                           .other = s_tag_bytes) != tag->length))
    {
        return FONT_UNKNOWN;
    }
    if ((args->count == 4u) && !EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[2], .text = "source"))
    {
        return FONT_WORDS;
    }
    unsigned int answer = FONT_READ;
    if (reader->pass == FONT_PASS_FILL)
    {
        FontProgram *const program = reader->program;
        FontLayer *const layer = &program->layer[reader->layers];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = layer, .val = 0, .bytes = sizeof(*layer));
        answer = EMBED_CALL(font_word_copy, FontReadCtx, .word = tag, .dst = layer->tag, .capacity = FONT_PROGRAM_TAG);
        answer = ((answer == FONT_READ) && (args->count == 4u))
                     ? EMBED_CALL(font_word_copy, FontReadCtx, .word = &args->words[3], .dst = layer->source,
                                  .capacity = FONT_PROGRAM_SOURCE)
                     : answer;
        layer->step = FONT_BASE;
        for (unsigned int earlier = 0u; (answer == FONT_READ) && (earlier < reader->layers); earlier += 1u)
        {
            answer = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = program->layer[earlier].tag, .other = layer->tag,
                                 .bytes = FONT_PROGRAM_TAG) == 0)
                         ? FONT_TWICE
                         : answer;
        }
    }
    reader->layer = reader->layers;
    reader->layers += 1u;
    reader->layer_first = reader->glyphs;
    reader->block = FONT_IN_LAYER;
    return answer;
}

// A statement of the head: `font` and its name, `em`, `baseline` or `pen` and its units
EMBED_INLINE unsigned int font_head_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    FontProgram *const program = reader->program;
    if (args->count != 2u)
    {
        return FONT_WORDS;
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[0], .text = "font"))
    {
        if (reader->headed)
        {
            return FONT_TWICE;
        }
        reader->headed = 1;
        return EMBED_CALL(font_word_copy, FontReadCtx, .word = &args->words[1], .dst = program->name,
                          .capacity = FONT_PROGRAM_NAME);
    }
    int *const value = EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[0], .text = "em") ? &program->em
                       : EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[0], .text = "baseline")
                           ? &program->baseline
                           : &program->pen;
    const int low = (value == &program->em) ? FONT_PROGRAM_EM_MIN : ((value == &program->pen) ? 1 : 0);
    return EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[1], .low = low, .high = FONT_PROGRAM_EM_MAX,
                      .value_out = value);
}

// A statement of the facts of characters: `width`, `class`, `cluster` or `join`, a value, and ranges
EMBED_INLINE unsigned int font_facts_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    static const char *const s_clusters[2] = {"mark", "joiner"};
    static const char *const s_joins[3] = {"right", "dual", "transparent"};
    if (args->count < 2u)
    {
        return FONT_WORDS;
    }
    const FontWord *const kind = &args->words[0];
    const FontWord *const value_word = &args->words[1];
    int value = 0;
    unsigned int fact = FONT_FACT_WIDTH;
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = kind, .text = "width"))
    {
        const unsigned int answer =
            EMBED_CALL(font_word_number, FontReadCtx, .word = value_word, .low = 1, .high = 2, .value_out = &value);
        if (answer != FONT_READ)
        {
            return answer;
        }
    }
    else if (EMBED_CALL(font_word_is, FontReadCtx, .word = kind, .text = "class"))
    {
        fact = FONT_FACT_CLASS;
        value = (int)EMBED_CALL(font_word_among, FontReadCtx, .word = value_word, .names = s_classes,
                                .names_count = FONT_CLASSES);
    }
    else if (EMBED_CALL(font_word_is, FontReadCtx, .word = kind, .text = "cluster"))
    {
        if (EMBED_CALL(font_word_is, FontReadCtx, .word = value_word, .text = "hangul"))
        {
            reader->program->hangul = (args->count == 2u) ? 1 : reader->program->hangul;
            return (args->count == 2u) ? FONT_READ : FONT_WORDS;
        }
        fact = FONT_FACT_CLUSTER;
        value = 1 + (int)EMBED_CALL(font_word_among, FontReadCtx, .word = value_word, .names = s_clusters,
                                    .names_count = 2u);
        value = (value == 3) ? (int)FONT_CLASSES : value;
    }
    else
    {
        fact = FONT_FACT_JOIN;
        value =
            1 + (int)EMBED_CALL(font_word_among, FontReadCtx, .word = value_word, .names = s_joins, .names_count = 3u);
        value = (value == 4) ? (int)FONT_CLASSES : value;
    }
    if (value == (int)FONT_CLASSES)
    {
        return FONT_UNKNOWN;
    }
    return EMBED_CALL(font_ranges_read, FontReadCtx, .reader = reader, .words = args->words, .count = args->count,
                      .from = 2u, .fact = fact, .value_out = &value);
}

// `kern`, two characters and the units between them
EMBED_INLINE unsigned int font_kern_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if (args->count != 4u)
    {
        return FONT_WORDS;
    }
    FontKern kern = {0u, 0u, 0};
    unsigned int answer = EMBED_CALL(font_word_code, FontReadCtx, .word = &args->words[1], .code_out = &kern.left);
    answer = (answer == FONT_READ)
                 ? EMBED_CALL(font_word_code, FontReadCtx, .word = &args->words[2], .code_out = &kern.right)
                 : answer;
    answer = (answer == FONT_READ)
                 ? EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[3], .low = -FONT_PROGRAM_EM_MAX,
                              .high = FONT_PROGRAM_EM_MAX, .value_out = &kern.units)
                 : answer;
    if ((answer == FONT_READ) && (reader->pass == FONT_PASS_FILL))
    {
        reader->program->kern[reader->kerns] = kern;
    }
    reader->kerns += 1u;
    return answer;
}

// `forms`, a letter that joins, and its forms alone, at a word's end, at its start and in its middle, `-` for none
EMBED_INLINE unsigned int font_forms_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if (args->count != 6u)
    {
        return FONT_WORDS;
    }
    FontForms forms = {0u, {0u, 0u, 0u, 0u}};
    unsigned int answer = EMBED_CALL(font_word_code, FontReadCtx, .word = &args->words[1], .code_out = &forms.code);
    for (unsigned int form = 0u; (answer == FONT_READ) && (form < 4u); form += 1u)
    {
        answer = EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[2u + form], .text = "-")
                     ? FONT_READ
                     : EMBED_CALL(font_word_code, FontReadCtx, .word = &args->words[2u + form],
                                  .code_out = &forms.form[form]);
    }
    if ((answer == FONT_READ) && (reader->pass == FONT_PASS_FILL))
    {
        reader->program->forms[reader->forms] = forms;
    }
    reader->forms += 1u;
    return answer;
}

// `rule last` and the name of a component, whose strokes come last in each glyph that uses it
EMBED_INLINE unsigned int font_rule_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if ((args->count != 3u) || !EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[1], .text = "last"))
    {
        return FONT_WORDS;
    }
    if (reader->pass == FONT_PASS_FILL)
    {
        const unsigned int component =
            EMBED_CALL(font_glyph_named, FontReadCtx, .reader = reader, .word = &args->words[2]);
        if (component == FONT_BASE)
        {
            return FONT_NAME_UNKNOWN;
        }
        reader->program->rule[reader->rules] = (FontRule){FONT_RULE_LAST, component};
    }
    reader->rules += 1u;
    return FONT_READ;
}

// `step` and its direction, of the font at the top and of the layer in a layer
EMBED_INLINE unsigned int font_step_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if (args->count != 2u)
    {
        return FONT_WORDS;
    }
    const unsigned int step =
        EMBED_CALL(font_word_among, FontReadCtx, .word = &args->words[1], .names = s_steps, .names_count = 3u);
    if (step == 3u)
    {
        return FONT_UNKNOWN;
    }
    if (reader->block == FONT_IN_TOP)
    {
        reader->program->step = step;
    }
    else if (reader->pass == FONT_PASS_FILL)
    {
        reader->program->layer[reader->layer].step = step;
    }
    return FONT_READ;
}

// One statement of `count` words, by its first word and its block. The answer is FONT_READ, or why not
EMBED_INLINE unsigned int font_statement(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    const FontWord *const first = &args->words[0];
    if (!reader->headed && !EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "font"))
    {
        return FONT_NO_HEAD;
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "end"))
    {
        if ((args->count != 1u) || (reader->block == FONT_IN_TOP))
        {
            return FONT_BLOCK;
        }
        reader->block = (reader->block == FONT_IN_FORM) ? FONT_IN_LAYER : FONT_IN_TOP;
        return FONT_READ;
    }
    static const char *const s_strokes[4] = {"line", "quad", "cubic", "dot"};
    const unsigned int stroke =
        EMBED_CALL(font_word_among, FontReadCtx, .word = first, .names = s_strokes, .names_count = 4u);
    const int in_glyph = (reader->block == FONT_IN_GLYPH) || (reader->block == FONT_IN_FORM);
    if (in_glyph)
    {
        if (stroke != 4u)
        {
            return EMBED_CALL(font_stroke_read, FontReadCtx, .reader = reader, .words = args->words,
                              .count = args->count, .fact = stroke);
        }
        if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "use"))
        {
            return EMBED_CALL(font_use_read, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
        }
        return EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "order")
                   ? EMBED_CALL(font_order_read, FontReadCtx, .reader = reader, .words = args->words,
                                .count = args->count)
                   : FONT_UNKNOWN;
    }
    if (reader->block == FONT_IN_LAYER)
    {
        if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "form"))
        {
            return EMBED_CALL(font_form_begun, FontReadCtx, .reader = reader, .words = args->words,
                              .count = args->count);
        }
        if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "order"))
        {
            return EMBED_CALL(font_order_read, FontReadCtx, .reader = reader, .words = args->words,
                              .count = args->count);
        }
        return EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "step")
                   ? EMBED_CALL(font_step_read, FontReadCtx, .reader = reader, .words = args->words,
                                .count = args->count)
                   : FONT_UNKNOWN;
    }
    static const char *const s_head[4] = {"font", "em", "baseline", "pen"};
    static const char *const s_facts[4] = {"width", "class", "cluster", "join"};
    if (EMBED_CALL(font_word_among, FontReadCtx, .word = first, .names = s_head, .names_count = 4u) != 4u)
    {
        // the head is the count's, which reads it once
        return (reader->pass == FONT_PASS_COUNT) ? EMBED_CALL(font_head_read, FontReadCtx, .reader = reader,
                                                              .words = args->words, .count = args->count)
                                                 : FONT_READ;
    }
    if (EMBED_CALL(font_word_among, FontReadCtx, .word = first, .names = s_facts, .names_count = 4u) != 4u)
    {
        return EMBED_CALL(font_facts_read, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "glyph"))
    {
        return EMBED_CALL(font_glyph_begun, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "layer"))
    {
        return EMBED_CALL(font_layer_begun, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "kern"))
    {
        return EMBED_CALL(font_kern_read, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "forms"))
    {
        return EMBED_CALL(font_forms_read, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "rule"))
    {
        return EMBED_CALL(font_rule_read, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
    }
    return EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "step")
               ? EMBED_CALL(font_step_read, FontReadCtx, .reader = reader, .words = args->words, .count = args->count)
               : FONT_UNKNOWN;
}

// The words of the statement of `size` bytes at `text` into `words_out`, their count into `code_out`. A word in
// double quotes holds its blanks. The answer is FONT_READ, or FONT_WORDS past the bound or at a quote left open
EMBED_INLINE unsigned int font_words_split(const FontReadCtx *args)
{
    FontWord *const words = args->words_out;
    const char *const text = args->text;
    // the statement's bytes are below FONT_PROGRAM_STATEMENT
    const unsigned int size = (unsigned int)args->capacity;
    unsigned int count = 0u;
    unsigned int at = 0u;
    while (at < size)
    {
        at += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = size - at,
                                       .other = s_blanks);
        if (at >= size)
        {
            break;
        }
        if (count >= FONT_PROGRAM_WORDS)
        {
            return FONT_WORDS;
        }
        if (text[at] == '"')
        {
            const char *const close =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at + 1u, .cap = size - at - 1u, .byte = '"');
            if ((close == NULL) || (close >= text + size))
            {
                return FONT_WORDS;
            }
            // the quote's close lies inside the statement
            const unsigned int end = (unsigned int)(close - text);
            words[count] = (FontWord){text + at + 1u, end - at - 1u};
            at = end + 1u;
        }
        else
        {
            const unsigned int length = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at,
                                                                 .cap = size - at, .other = s_blanks);
            words[count] = (FontWord){text + at, length};
            at += length;
        }
        count += 1u;
    }
    *args->code_out = count;
    return FONT_READ;
}

// One pass over the text, a statement a line. A line of blanks and a line whose first word begins with `;` hold no
// statement. The answer is FONT_READ, or why not with the reader's line at the statement
EMBED_INLINE unsigned int font_pass(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    const char *const text = args->text;
    const unsigned long long size = (unsigned long long)args->capacity;
    static FontWord s_words[FONT_PROGRAM_WORDS];
    reader->line = 0u;
    reader->block = FONT_IN_TOP;
    for (unsigned long long at = 0ULL; at < size;)
    {
        const char *const newline =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = (size_t)(size - at), .byte = '\n');
        // the newline, where found, lies inside the text
        const unsigned long long end = (newline != NULL) ? (unsigned long long)(newline - text) : size;
        reader->line += 1u;
        if (end - at >= FONT_PROGRAM_STATEMENT)
        {
            return FONT_TEXT_LONG;
        }
        unsigned int count = 0u;
        unsigned int answer = EMBED_CALL(font_words_split, FontReadCtx, .words_out = s_words, .text = text + at,
                                         .capacity = (unsigned int)(end - at), .code_out = &count);
        at = end + 1ULL;
        if ((answer == FONT_READ) && (count != 0u) && (s_words[0].text[0] != ';'))
        {
            answer = EMBED_CALL(font_statement, FontReadCtx, .reader = reader, .words = s_words, .count = count);
        }
        if (answer != FONT_READ)
        {
            return answer;
        }
    }
    if (!reader->headed)
    {
        return FONT_NO_HEAD;
    }
    return (reader->block == FONT_IN_TOP) ? FONT_READ : FONT_BLOCK;
}

// The tables carved from one cell at the counts, each at a place that is a multiple of 8 bytes. The room of the sorts
// goes after them, as large as the largest table that a sort orders. The bytes of the tables go into `bytes_out`, and
// the answer is the bytes of the cell. With the program's cell there, each table takes its place in it
EMBED_INLINE unsigned long long font_tables_placed(const FontReadCtx *args)
{
    const FontReader *const reader = args->reader;
    FontProgram *const program = reader->program;
    unsigned char *const base = (unsigned char *)program->cell;
    const unsigned long long sizes[11] = {(unsigned long long)reader->glyphs * sizeof(FontGlyph),
                                          (unsigned long long)reader->strokes * sizeof(FontStroke),
                                          (unsigned long long)reader->uses * sizeof(FontUse),
                                          (unsigned long long)reader->orders * sizeof(FontOrder),
                                          (unsigned long long)reader->ranges * sizeof(FontRange),
                                          (unsigned long long)reader->kerns * sizeof(FontKern),
                                          (unsigned long long)reader->forms * sizeof(FontForms),
                                          (unsigned long long)reader->layers * sizeof(FontLayer),
                                          (unsigned long long)reader->rules * sizeof(FontRule),
                                          (unsigned long long)reader->named * sizeof(FontNameKey),
                                          (unsigned long long)reader->coded * sizeof(FontCodeKey)};
    unsigned long long place[11];
    unsigned long long at = 0ULL;
    for (unsigned int table = 0u; table < 11u; table += 1u)
    {
        place[table] = at;
        at += (sizes[table] + 7ULL) & ~7ULL;
    }
    // the sorts order the names, the characters, the kern pairs and the ranges
    unsigned long long room = sizes[9];
    room = (sizes[10] > room) ? sizes[10] : room;
    room = (sizes[5] > room) ? sizes[5] : room;
    room = (sizes[4] > room) ? sizes[4] : room;
    if (base != NULL)
    {
        program->glyph = (FontGlyph *)(void *)(base + place[0]);
        program->stroke = (FontStroke *)(void *)(base + place[1]);
        program->use = (FontUse *)(void *)(base + place[2]);
        program->order = (FontOrder *)(void *)(base + place[3]);
        program->range = (FontRange *)(void *)(base + place[4]);
        program->kern = (FontKern *)(void *)(base + place[5]);
        program->forms = (FontForms *)(void *)(base + place[6]);
        program->layer = (FontLayer *)(void *)(base + place[7]);
        program->rule = (FontRule *)(void *)(base + place[8]);
        program->by_name = (FontNameKey *)(void *)(base + place[9]);
        program->by_code = (FontCodeKey *)(void *)(base + place[10]);
    }
    *args->bytes_out = at;
    return at + room + 8ULL;
}

// `count` records of `size` bytes at `dst` sorted by `order` through the room at `scratch`. The answer is the place
// after the first of two neighbors that order as equal, and 0 where no two do
typedef struct
{
    void *dst;
    void *scratch;
    unsigned int count;
    size_t size;
    int (*order)(const void *left, const void *right);
} FontSortCtx;
EMBED_INLINE unsigned int font_sorted_twice(const FontSortCtx *args)
{
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = args->dst, .scratch = args->scratch, .bytes = args->size,
                     .count = args->count, .order = args->order);
    const unsigned char *const records = args->dst;
    for (unsigned int at = 1u; at < args->count; at += 1u)
    {
        if (args->order(records + ((at - 1u) * args->size), records + (at * args->size)) == 0)
        {
            return at;
        }
    }
    return 0u;
}

// 1 where two ranges of one fact overlap, in ranges sorted by fact and first character
EMBED_INLINE int font_ranges_overlap(const FontReadCtx *args)
{
    const FontProgram *const program = args->reader->program;
    for (unsigned int at = 1u; at < program->ranges; at += 1u)
    {
        const FontRange *const before = &program->range[at - 1u];
        const FontRange *const range = &program->range[at];
        if ((before->fact == range->fact) && (before->last >= range->first))
        {
            return 1;
        }
    }
    return 0;
}

// The check that each order array is a permutation of its glyph's strokes: each stroke from 1 to the count once. A
// refusal puts the glyph's line in the reader
EMBED_INLINE unsigned int font_orders_checked(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    const FontProgram *const program = reader->program;
    for (unsigned int at = 0u; at < program->orders; at += 1u)
    {
        const FontOrder *const order = &program->order[at];
        const unsigned int strokes = program->glyph[order->glyph].strokes;
        unsigned long long seen = 0ULL;
        int whole = order->count == strokes;
        for (unsigned int piece = 0u; whole && (piece < order->count); piece += 1u)
        {
            const unsigned long long bit = 1ULL << (order->piece[piece] - 1u);
            whole = (order->piece[piece] <= strokes) && ((seen & bit) == 0ULL);
            seen |= bit;
        }
        if (!whole)
        {
            reader->line = program->glyph[order->glyph].line;
            return FONT_ORDER;
        }
    }
    return FONT_READ;
}

// the place of the glyph of the base whose character is `code`, FONT_BASE where none, by a binary search
unsigned int font_program_coded(const FontProgram *program, unsigned int code)
{
    unsigned int low = 0u;
    unsigned int high = program->coded;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const unsigned int found = program->by_code[middle].code;
        if (found == code)
        {
            return program->by_code[middle].glyph;
        }
        low = (found < code) ? (middle + 1u) : low;
        high = (found < code) ? high : middle;
    }
    return FONT_BASE;
}

// the check that each letter that joins, and each of its forms, is a glyph of the base
EMBED_INLINE unsigned int font_forms_checked(const FontReadCtx *args)
{
    const FontProgram *const program = args->reader->program;
    for (unsigned int at = 0u; at < program->forms_count; at += 1u)
    {
        const FontForms *const forms = &program->forms[at];
        int found = font_program_coded(program, forms->code) != FONT_BASE;
        for (unsigned int form = 0u; found && (form < 4u); form += 1u)
        {
            found = (forms->form[form] == 0u) || (font_program_coded(program, forms->form[form]) != FONT_BASE);
        }
        if (!found)
        {
            return FONT_NAME_UNKNOWN;
        }
    }
    return FONT_READ;
}

// The second and third passes over the program's cell, with the sorts and the checks after them. The answer is
// FONT_READ, or why not with the reader's line
EMBED_INLINE unsigned int font_filled(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    FontProgram *const program = reader->program;
    void *const scratch = args->dst;
    *reader = (FontReader){.program = program, .pass = FONT_PASS_NAMES, .headed = 1};
    unsigned int answer =
        EMBED_CALL(font_pass, FontReadCtx, .reader = reader, .text = args->text, .capacity = args->capacity);
    if (answer != FONT_READ)
    {
        return answer;
    }
    unsigned int twice = EMBED_CALL(font_sorted_twice, FontSortCtx, .dst = program->by_name, .scratch = scratch,
                                    .count = program->named, .size = sizeof(FontNameKey), .order = font_name_order);
    twice = (twice != 0u)
                ? program->by_name[twice].glyph
                : ((EMBED_CALL(font_sorted_twice, FontSortCtx, .dst = program->by_code, .scratch = scratch,
                               .count = program->coded, .size = sizeof(FontCodeKey), .order = font_code_order) != 0u)
                       ? FONT_BASE - 1u
                       : 0u);
    if (twice != 0u)
    {
        reader->line = (twice < program->glyphs) ? program->glyph[twice].line : 0u;
        return FONT_TWICE;
    }
    *reader = (FontReader){.program = program, .pass = FONT_PASS_FILL, .headed = 1};
    answer = EMBED_CALL(font_pass, FontReadCtx, .reader = reader, .text = args->text, .capacity = args->capacity);
    if (answer != FONT_READ)
    {
        return answer;
    }
    reader->line = 0u;
    if (EMBED_CALL(font_sorted_twice, FontSortCtx, .dst = program->kern, .scratch = scratch, .count = program->kerns,
                   .size = sizeof(FontKern), .order = font_kern_order) != 0u)
    {
        return FONT_TWICE;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = program->range, .scratch = scratch, .bytes = sizeof(FontRange),
                     .count = program->ranges, .order = font_range_order);
    if (EMBED_CALL(font_ranges_overlap, FontReadCtx, .reader = reader))
    {
        return FONT_TWICE;
    }
    answer = EMBED_CALL(font_orders_checked, FontReadCtx, .reader = reader);
    return (answer == FONT_READ) ? EMBED_CALL(font_forms_checked, FontReadCtx, .reader = reader) : answer;
}

unsigned int font_program_read(const FontProgramCfg *args)
{
    *args->line_out = 0u;
    FontProgram *const program = args->program_out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = program, .val = 0, .bytes = sizeof(*program));
    if (args->size > FONT_PROGRAM_BYTES)
    {
        return FONT_TOO_LARGE;
    }
    if ((args->text[args->size] != '\0') ||
        (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = (size_t)args->size) != args->size))
    {
        return FONT_NOT_TEXT;
    }
    program->em = 1000;
    program->baseline = 800;
    program->pen = 80;
    program->owner = args->owner;
    // the size is below FONT_PROGRAM_BYTES, inside an unsigned int
    const unsigned int size = (unsigned int)args->size;
    FontReader reader;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reader, .val = 0, .bytes = sizeof(reader));
    reader.program = program;
    unsigned int answer = EMBED_CALL(font_pass, FontReadCtx, .reader = &reader, .text = args->text, .capacity = size);
    answer = ((answer == FONT_READ) && (program->baseline > program->em)) ? FONT_RANGE : answer;
    if (answer != FONT_READ)
    {
        *args->line_out = reader.line;
        return answer;
    }
    unsigned long long tables = 0ULL;
    const unsigned long long bytes =
        EMBED_CALL(font_tables_placed, FontReadCtx, .reader = &reader, .bytes_out = &tables);
    program->cell = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (program->cell == NULL)
    {
        return FONT_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = program->cell, .val = 0, .bytes = bytes);
    (void)EMBED_CALL(font_tables_placed, FontReadCtx, .reader = &reader, .bytes_out = &tables);
    program->glyphs = reader.glyphs;
    program->strokes = reader.strokes;
    program->uses = reader.uses;
    program->orders = reader.orders;
    program->ranges = reader.ranges;
    program->kerns = reader.kerns;
    program->forms_count = reader.forms;
    program->layers = reader.layers;
    program->rules = reader.rules;
    program->named = reader.named;
    program->coded = reader.coded;
    answer = EMBED_CALL(font_filled, FontReadCtx, .reader = &reader, .text = args->text, .capacity = size,
                        .dst = (char *)program->cell + tables);
    if (answer != FONT_READ)
    {
        *args->line_out = reader.line;
        g_platform_guard->buf_release(program->cell, args->owner);
        program->cell = NULL;
    }
    return answer;
}

void font_program_release(const FontProgramCfg *args)
{
    if (args->program->cell != NULL)
    {
        g_platform_guard->buf_release(args->program->cell, args->program->owner);
        args->program->cell = NULL;
    }
}
