// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// font_program.c: the read of a font program. The read makes three passes over the text. The first checks the form of
// each statement and counts the records of each table. Then one cell comes from the caller's owner at those counts.
// The second pass fills the glyphs' names and characters, and the two tables of keys go into order once. The third
// pass fills the rest, and finds a glyph by its name with a binary search.
//
// The checks after the passes hold each order array to a permutation of its glyph's strokes. The read refuses two
// glyphs with one name or one character. It refuses two ranges that overlap, and two equal kern pairs. A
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

// the bytes of a link of a category's dot chain
static const char s_chain_bytes[] = "abcdefghijklmnopqrstuvwxyz0123456789-";

// The bytes of the name of a dictionary file. The name holds no slash, and thus the file lies in the font's own
// folder. Then the bytes of the keys of a key statement: each printable byte of ASCII
static const char s_file_bytes[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-";
static const char s_key_bytes[] = "!\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`"
                                  "abcdefghijklmnopqrstuvwxyz{|}~";

// the names of the tips and of the 8 neighbors, in the order of their numbers
static const char *const s_tips[3] = {"stop", "hook", "sweep"};
static const char *const s_directions[FONT_DIRECTIONS] = {"n", "ne", "e", "se", "s", "sw", "w", "nw"};

// the blocks that a statement sits in: the top, a glyph, a locale layer, a form inside a layer, a category and an input
#define FONT_IN_TOP 0u
#define FONT_IN_GLYPH 1u
#define FONT_IN_LAYER 2u
#define FONT_IN_FORM 3u
#define FONT_IN_CATEGORY 4u
#define FONT_IN_INPUT 5u

// the mark of a fact of a category that the category does not give
#define FONT_UNSET 0xffffffffu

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

// The state of a read. The program, the pass, the line and the block. Whether the head came, and the glyph, the layer,
// the category and the input of the block, with the first glyph of the layer. Then the count of each table, which the
// fill uses as the place of its next record
typedef struct
{
    FontProgram *program;
    unsigned int pass;
    unsigned int line;
    unsigned int block;
    int headed;
    unsigned int glyph;
    unsigned int layer;
    unsigned int category;
    unsigned int input;
    unsigned int inputs;
    unsigned int keys;
    unsigned int pairs;
    unsigned int layer_first;
    unsigned int categories;
    unsigned int glyphs;
    unsigned int strokes;
    unsigned int edges;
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

static int font_key_order(const void *left, const void *right)
{
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const FontKey *)left)->keys,
                           .other = ((const FontKey *)right)->keys, .bytes = FONT_PROGRAM_KEYS);
}

static int font_pair_order(const void *left, const void *right)
{
    const FontPair *const one = left;
    const FontPair *const other = right;
    const int first = (one->first > other->first) - (one->first < other->first);
    return (first != 0) ? first : ((one->second > other->second) - (one->second < other->second));
}

static int font_range_order(const void *left, const void *right)
{
    const unsigned int one = ((const FontRange *)left)->first;
    const unsigned int other = ((const FontRange *)right)->first;
    return (one > other) - (one < other);
}

// The place in `keys` of the name `dst`, `names_count` keys in order, by a binary search. The answer is the place that
// the key holds, or FONT_BASE where no key has the name. The name fills FONT_PROGRAM_NAME bytes, 0 after its end
typedef struct
{
    const FontNameKey *keys;
    unsigned int count;
    const FontNameKey *sought;
} FontKeyCtx;
EMBED_INLINE unsigned int font_key_found(const FontKeyCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = font_name_order(&args->keys[middle], args->sought);
        if (order == 0)
        {
            return args->keys[middle].glyph;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return FONT_BASE;
}

// The place of the glyph of the base named by the word, or FONT_BASE where none has the name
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
    return EMBED_CALL(font_key_found, FontKeyCtx, .keys = program->by_name, .count = program->named, .sought = &sought);
}

// Each word from `from` a range of characters of the category of the block. The count takes one record for each, and
// the fill writes it
EMBED_INLINE unsigned int font_ranges_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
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
            reader->program->range[reader->ranges] = (FontRange){first, last, reader->category};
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

// An edge of the outline of the last stroke of the glyph of the block: `edge`, its kind and its points. The kind is a
// line, a quadratic curve or a cubic curve. The edges of a stroke close its outline, and the nonzero rule gives its
// inside. The count counts it, and the fill writes it after the stroke's other edges
EMBED_INLINE unsigned int font_edge_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    static const char *const s_kinds[3] = {"line", "quad", "cubic"};
    static const unsigned int s_points[3] = {2u, 3u, 4u};
    if (args->count < 2u)
    {
        return FONT_WORDS;
    }
    const unsigned int kind =
        EMBED_CALL(font_word_among, FontReadCtx, .word = &args->words[1], .names = s_kinds, .names_count = 3u);
    if (kind == 3u)
    {
        return FONT_UNKNOWN;
    }
    const unsigned int points = s_points[kind];
    if (args->count != 2u + (2u * points))
    {
        return FONT_WORDS;
    }
    FontEdge edge;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &edge, .val = 0, .bytes = sizeof(edge));
    edge.kind = kind;
    for (unsigned int point = 0u; point < points; point += 1u)
    {
        unsigned int answer =
            EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[2u + (2u * point)],
                       .low = -FONT_PROGRAM_REACH, .high = FONT_PROGRAM_REACH, .value_out = &edge.x[point]);
        answer = (answer == FONT_READ)
                     ? EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[3u + (2u * point)],
                                  .low = -FONT_PROGRAM_REACH, .high = FONT_PROGRAM_REACH, .value_out = &edge.y[point])
                     : answer;
        if (answer != FONT_READ)
        {
            return answer;
        }
    }
    if (reader->pass == FONT_PASS_FILL)
    {
        FontProgram *const program = reader->program;
        const FontGlyph *const glyph = &program->glyph[reader->glyph];
        if (glyph->stroke_count == 0u)
        {
            return FONT_EDGE_ALONE;
        }
        FontStroke *const stroke = &program->stroke[reader->strokes - 1u];
        if (stroke->edges >= FONT_PROGRAM_EDGES)
        {
            return FONT_STROKES_MANY;
        }
        stroke->edge_first = (stroke->edges == 0u) ? reader->edges : stroke->edge_first;
        stroke->edges += 1u;
        program->edge[reader->edges] = edge;
    }
    reader->edges += 1u;
    return FONT_READ;
}

// A component of the glyph of the block: `use`, the name of a glyph of the base before it, and its move. One scale in
// percent can follow, which goes across and down. Two scales give the scale across, then the scale down
EMBED_INLINE unsigned int font_use_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if ((args->count < 4u) || (args->count > 6u))
    {
        return FONT_WORDS;
    }
    FontUse use = {0u, 0u, 0, 0, 100, 100};
    unsigned int answer = EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[2], .low = -FONT_PROGRAM_REACH,
                                     .high = FONT_PROGRAM_REACH, .value_out = &use.dx);
    answer = (answer == FONT_READ)
                 ? EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[3], .low = -FONT_PROGRAM_REACH,
                              .high = FONT_PROGRAM_REACH, .value_out = &use.dy)
                 : answer;
    answer = ((answer == FONT_READ) && (args->count >= 5u))
                 ? EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[4], .low = 1, .high = 1000,
                              .value_out = &use.scale_x)
                 : answer;
    use.scale_y = use.scale_x;
    answer = ((answer == FONT_READ) && (args->count == 6u))
                 ? EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[5], .low = 1, .high = 1000,
                              .value_out = &use.scale_y)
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
        layer->step = FONT_DIRECTION_NONE;
        layer->line = FONT_DIRECTION_NONE;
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

// A statement of the head: `font` and its name, `em`, `baseline` or `pen` and its units, or `compose hangul`
EMBED_INLINE unsigned int font_head_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    FontProgram *const program = reader->program;
    if (args->count != 2u)
    {
        return FONT_WORDS;
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[0], .text = "compose"))
    {
        program->hangul = 1;
        return EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[1], .text = "hangul") ? FONT_READ
                                                                                                : FONT_UNKNOWN;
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

// A category begins: `category`, its dot chain, and the ranges of its characters. Each link of the chain holds bytes of
// s_chain_bytes, and no link is empty. The names pass keeps the category and its key, with each fact unset
EMBED_INLINE unsigned int font_category_begun(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if (args->count < 2u)
    {
        return FONT_WORDS;
    }
    const FontWord *const chain = &args->words[1];
    if (chain->length >= FONT_PROGRAM_NAME)
    {
        return FONT_TEXT_LONG;
    }
    for (unsigned int at = 0u; at < chain->length;)
    {
        const unsigned int link = (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = chain->text + at,
                                                           .cap = chain->length - at, .other = s_chain_bytes);
        at += link;
        // a link is not empty, and a dot comes between two links
        if ((link == 0u) || ((at < chain->length) && ((chain->text[at] != '.') || (at + 1u == chain->length))))
        {
            return FONT_UNKNOWN;
        }
        at += (at < chain->length) ? 1u : 0u;
    }
    if (chain->length == 0u)
    {
        return FONT_UNKNOWN;
    }
    if (reader->pass == FONT_PASS_NAMES)
    {
        FontProgram *const program = reader->program;
        FontCategory *const category = &program->category[reader->categories];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = category, .val = 0, .bytes = sizeof(*category));
        (void)EMBED_CALL(font_word_copy, FontReadCtx, .word = chain, .dst = category->name,
                         .capacity = FONT_PROGRAM_NAME);
        category->width = FONT_UNSET;
        category->step = FONT_UNSET;
        category->joins = FONT_UNSET;
        category->onto = FONT_UNSET;
        category->line = reader->line;
        FontNameKey *const key = &program->by_category[reader->categories];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->name, .src = category->name, .bytes = FONT_PROGRAM_NAME);
        key->glyph = reader->categories;
    }
    reader->category = reader->categories;
    reader->categories += 1u;
    reader->block = FONT_IN_CATEGORY;
    return EMBED_CALL(font_ranges_read, FontReadCtx, .reader = reader, .words = args->words, .count = args->count,
                      .from = 2u);
}

// A fact of the category of the block: `width` and 1 or 2, or `step` and a neighbor. Or `joins` and the neighbors that
// its glyphs join, or `onto` and the neighbor whose cell a mark draws onto. A fact given twice is a refusal
EMBED_INLINE unsigned int font_category_fact(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    static const char *const s_facts[4] = {"width", "step", "joins", "onto"};
    const unsigned int which =
        EMBED_CALL(font_word_among, FontReadCtx, .word = &args->words[0], .names = s_facts, .names_count = 4u);
    if (which == 4u)
    {
        return FONT_UNKNOWN;
    }
    if ((args->count < 2u) || ((which != 2u) && (args->count != 2u)))
    {
        return FONT_WORDS;
    }
    unsigned int value = 0u;
    if (which == 0u)
    {
        int width = 0;
        const unsigned int answer = EMBED_CALL(font_word_number, FontReadCtx, .word = &args->words[1], .low = 1,
                                               .high = 2, .value_out = &width);
        if (answer != FONT_READ)
        {
            return answer;
        }
        // the width is 1 or 2
        value = (unsigned int)width;
    }
    for (unsigned int at = 1u; (which != 0u) && (at < args->count); at += 1u)
    {
        const unsigned int direction = EMBED_CALL(font_word_among, FontReadCtx, .word = &args->words[at],
                                                  .names = s_directions, .names_count = FONT_DIRECTIONS);
        if (direction == FONT_DIRECTIONS)
        {
            return FONT_UNKNOWN;
        }
        value = (which == 2u) ? (value | (1u << direction)) : direction;
    }
    if (reader->pass == FONT_PASS_FILL)
    {
        FontCategory *const category = &reader->program->category[reader->category];
        unsigned int *const facts[4] = {&category->width, &category->step, &category->joins, &category->onto};
        if (*facts[which] != FONT_UNSET)
        {
            return FONT_TWICE;
        }
        *facts[which] = value;
    }
    return FONT_READ;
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

// `step`, the neighbor that the cursor steps to from cell to cell, and the one that it steps to from line to line. The
// two do not lie on one axis. At the top they are the font's, and in a layer they are the layer's
EMBED_INLINE unsigned int font_step_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if (args->count != 3u)
    {
        return FONT_WORDS;
    }
    const unsigned int step = EMBED_CALL(font_word_among, FontReadCtx, .word = &args->words[1], .names = s_directions,
                                         .names_count = FONT_DIRECTIONS);
    const unsigned int line = EMBED_CALL(font_word_among, FontReadCtx, .word = &args->words[2], .names = s_directions,
                                         .names_count = FONT_DIRECTIONS);
    if ((step == FONT_DIRECTIONS) || (line == FONT_DIRECTIONS))
    {
        return FONT_UNKNOWN;
    }
    if ((line == step) || (line == ((step + (FONT_DIRECTIONS / 2u)) % FONT_DIRECTIONS)))
    {
        return FONT_RANGE;
    }
    if (reader->block == FONT_IN_TOP)
    {
        reader->program->step = step;
        reader->program->line = line;
    }
    else if (reader->pass == FONT_PASS_FILL)
    {
        reader->program->layer[reader->layer].step = step;
        reader->program->layer[reader->layer].line = line;
    }
    return FONT_READ;
}

// 1 where the word is not empty and holds only bytes of `text`
EMBED_INLINE int font_word_of(const FontReadCtx *args)
{
    return (args->word->length != 0u) &&
           (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = args->word->text, .cap = args->word->length,
                       .other = args->text) == args->word->length);
}

// An input begins: `input`, its name, an optional BCP 47 tag, and an optional `source` with its text. The name holds
// bytes of s_chain_bytes. Two inputs must not share a name. The input's keys and pairs begin at the counts now
EMBED_INLINE unsigned int font_input_begun(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if ((args->count < 2u) || (args->count > 5u))
    {
        return FONT_WORDS;
    }
    const int sourced = (args->count >= 4u) &&
                        EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[args->count - 2u], .text = "source");
    const unsigned int tagged = args->count - (sourced ? 2u : 0u) - 2u;
    if (tagged > 1u)
    {
        return FONT_WORDS;
    }
    if (!EMBED_CALL(font_word_of, FontReadCtx, .word = &args->words[1], .text = s_chain_bytes) ||
        ((tagged == 1u) && !EMBED_CALL(font_word_of, FontReadCtx, .word = &args->words[2], .text = s_tag_bytes)))
    {
        return FONT_UNKNOWN;
    }
    unsigned int answer = FONT_READ;
    if (reader->pass == FONT_PASS_FILL)
    {
        FontProgram *const program = reader->program;
        FontInput *const input = &program->input[reader->inputs];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = input, .val = 0, .bytes = sizeof(*input));
        answer = EMBED_CALL(font_word_copy, FontReadCtx, .word = &args->words[1], .dst = input->name,
                            .capacity = FONT_PROGRAM_NAME);
        answer = ((answer == FONT_READ) && (tagged == 1u))
                     ? EMBED_CALL(font_word_copy, FontReadCtx, .word = &args->words[2], .dst = input->tag,
                                  .capacity = FONT_PROGRAM_TAG)
                     : answer;
        answer = ((answer == FONT_READ) && sourced)
                     ? EMBED_CALL(font_word_copy, FontReadCtx, .word = &args->words[args->count - 1u],
                                  .dst = input->source, .capacity = FONT_PROGRAM_SOURCE)
                     : answer;
        input->key_first = reader->keys;
        input->pair_first = reader->pairs;
        for (unsigned int earlier = 0u; (answer == FONT_READ) && (earlier < reader->inputs); earlier += 1u)
        {
            answer = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = program->input[earlier].name, .other = input->name,
                                 .bytes = FONT_PROGRAM_NAME) == 0)
                         ? FONT_TWICE
                         : answer;
        }
    }
    reader->input = reader->inputs;
    reader->inputs += 1u;
    reader->block = FONT_IN_INPUT;
    return answer;
}

// `key`, the keys typed, and the characters that they give. The keys are printable bytes of ASCII
EMBED_INLINE unsigned int font_key_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if ((args->count < 3u) || (args->count > (2u + FONT_PROGRAM_KEY_CODES)))
    {
        return FONT_WORDS;
    }
    if (!EMBED_CALL(font_word_of, FontReadCtx, .word = &args->words[1], .text = s_key_bytes))
    {
        return FONT_UNKNOWN;
    }
    FontKey key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .val = 0, .bytes = sizeof(key));
    key.input = reader->input;
    key.codes = args->count - 2u;
    unsigned int answer = EMBED_CALL(font_word_copy, FontReadCtx, .word = &args->words[1], .dst = key.keys,
                                     .capacity = FONT_PROGRAM_KEYS);
    for (unsigned int at = 0u; (answer == FONT_READ) && (at < key.codes); at += 1u)
    {
        answer = EMBED_CALL(font_word_code, FontReadCtx, .word = &args->words[2u + at], .code_out = &key.code[at]);
    }
    if ((answer == FONT_READ) && (reader->pass == FONT_PASS_FILL))
    {
        reader->program->key[reader->keys] = key;
        reader->program->input[reader->input].keys += 1u;
    }
    reader->keys += 1u;
    return answer;
}

// `pair`, two signs, and the sign that they join into
EMBED_INLINE unsigned int font_pair_read(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    if (args->count != 4u)
    {
        return FONT_WORDS;
    }
    FontPair pair = {reader->input, 0u, 0u, 0u};
    unsigned int answer = EMBED_CALL(font_word_code, FontReadCtx, .word = &args->words[1], .code_out = &pair.first);
    answer = (answer == FONT_READ)
                 ? EMBED_CALL(font_word_code, FontReadCtx, .word = &args->words[2], .code_out = &pair.second)
                 : answer;
    answer = (answer == FONT_READ)
                 ? EMBED_CALL(font_word_code, FontReadCtx, .word = &args->words[3], .code_out = &pair.joined)
                 : answer;
    if ((answer == FONT_READ) && (reader->pass == FONT_PASS_FILL))
    {
        reader->program->pair[reader->pairs] = pair;
        reader->program->input[reader->input].pairs += 1u;
    }
    reader->pairs += 1u;
    return answer;
}

// A statement of the input of the block: a key, a pair, `compose hangul`, or `dictionary` and the name of a file in
// the font's folder. A dictionary given twice is a refusal
EMBED_INLINE unsigned int font_input_statement(const FontReadCtx *args)
{
    FontReader *const reader = args->reader;
    const FontWord *const first = &args->words[0];
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "key"))
    {
        return EMBED_CALL(font_key_read, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "pair"))
    {
        return EMBED_CALL(font_pair_read, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
    }
    const int compose = EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "compose");
    if (!compose && !EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "dictionary"))
    {
        return FONT_UNKNOWN;
    }
    if (args->count != 2u)
    {
        return FONT_WORDS;
    }
    if (compose ? !EMBED_CALL(font_word_is, FontReadCtx, .word = &args->words[1], .text = "hangul")
                : (!EMBED_CALL(font_word_of, FontReadCtx, .word = &args->words[1], .text = s_file_bytes) ||
                   (args->words[1].text[0] == '.')))
    {
        return FONT_UNKNOWN;
    }
    if (reader->pass != FONT_PASS_FILL)
    {
        return FONT_READ;
    }
    FontInput *const input = &reader->program->input[reader->input];
    if (compose)
    {
        input->hangul = 1;
        return FONT_READ;
    }
    return (input->dictionary[0] != '\0') ? FONT_TWICE
                                          : EMBED_CALL(font_word_copy, FontReadCtx, .word = &args->words[1],
                                                       .dst = input->dictionary, .capacity = FONT_PROGRAM_FILE);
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
    if (reader->block == FONT_IN_CATEGORY)
    {
        return EMBED_CALL(font_category_fact, FontReadCtx, .reader = reader, .words = args->words,
                          .count = args->count);
    }
    if (reader->block == FONT_IN_INPUT)
    {
        return EMBED_CALL(font_input_statement, FontReadCtx, .reader = reader, .words = args->words,
                          .count = args->count);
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
        if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "edge"))
        {
            return EMBED_CALL(font_edge_read, FontReadCtx, .reader = reader, .words = args->words,
                              .count = args->count);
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
    static const char *const s_head[5] = {"font", "em", "baseline", "pen", "compose"};
    if (EMBED_CALL(font_word_among, FontReadCtx, .word = first, .names = s_head, .names_count = 5u) != 5u)
    {
        // the head is the count's, which reads it once
        return (reader->pass == FONT_PASS_COUNT) ? EMBED_CALL(font_head_read, FontReadCtx, .reader = reader,
                                                              .words = args->words, .count = args->count)
                                                 : FONT_READ;
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "category"))
    {
        return EMBED_CALL(font_category_begun, FontReadCtx, .reader = reader, .words = args->words,
                          .count = args->count);
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "glyph"))
    {
        return EMBED_CALL(font_glyph_begun, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "layer"))
    {
        return EMBED_CALL(font_layer_begun, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
    }
    if (EMBED_CALL(font_word_is, FontReadCtx, .word = first, .text = "input"))
    {
        return EMBED_CALL(font_input_begun, FontReadCtx, .reader = reader, .words = args->words, .count = args->count);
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
    const unsigned long long sizes[17] = {(unsigned long long)reader->glyphs * sizeof(FontGlyph),
                                          (unsigned long long)reader->strokes * sizeof(FontStroke),
                                          (unsigned long long)reader->uses * sizeof(FontUse),
                                          (unsigned long long)reader->orders * sizeof(FontOrder),
                                          (unsigned long long)reader->ranges * sizeof(FontRange),
                                          (unsigned long long)reader->kerns * sizeof(FontKern),
                                          (unsigned long long)reader->forms * sizeof(FontForms),
                                          (unsigned long long)reader->layers * sizeof(FontLayer),
                                          (unsigned long long)reader->rules * sizeof(FontRule),
                                          (unsigned long long)reader->named * sizeof(FontNameKey),
                                          (unsigned long long)reader->coded * sizeof(FontCodeKey),
                                          (unsigned long long)reader->categories * sizeof(FontCategory),
                                          (unsigned long long)reader->categories * sizeof(FontNameKey),
                                          (unsigned long long)reader->edges * sizeof(FontEdge),
                                          (unsigned long long)reader->inputs * sizeof(FontInput),
                                          (unsigned long long)reader->keys * sizeof(FontKey),
                                          (unsigned long long)reader->pairs * sizeof(FontPair)};
    unsigned long long place[17];
    unsigned long long at = 0ULL;
    for (unsigned int table = 0u; table < 17u; table += 1u)
    {
        place[table] = at;
        at += (sizes[table] + 7ULL) & ~7ULL;
    }
    // the sorts order the names, the characters, the categories, the kern pairs, the ranges, the keys and the pairs
    unsigned long long room = sizes[9];
    room = (sizes[10] > room) ? sizes[10] : room;
    room = (sizes[12] > room) ? sizes[12] : room;
    room = (sizes[5] > room) ? sizes[5] : room;
    room = (sizes[4] > room) ? sizes[4] : room;
    room = (sizes[15] > room) ? sizes[15] : room;
    room = (sizes[16] > room) ? sizes[16] : room;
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
        program->category = (FontCategory *)(void *)(base + place[11]);
        program->by_category = (FontNameKey *)(void *)(base + place[12]);
        program->edge = (FontEdge *)(void *)(base + place[13]);
        program->input = (FontInput *)(void *)(base + place[14]);
        program->key = (FontKey *)(void *)(base + place[15]);
        program->pair = (FontPair *)(void *)(base + place[16]);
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

// 1 where two ranges overlap, in ranges sorted by first character. The reader's line goes to the category of the later
EMBED_INLINE int font_ranges_overlap(const FontReadCtx *args)
{
    const FontProgram *const program = args->reader->program;
    for (unsigned int at = 1u; at < program->ranges; at += 1u)
    {
        if (program->range[at - 1u].last >= program->range[at].first)
        {
            args->reader->line = program->category[program->range[at].category].line;
            return 1;
        }
    }
    return 0;
}

// Each fact that a category leaves out, taken from the category of its chain before its last dot, then before the dot
// before that. A link of the chain that names no category passes to the next. A fact that no category of the chain
// gives takes its default: width 1, the font's step, no joins and no cell to draw onto
EMBED_INLINE void font_categories_resolved(const FontReadCtx *args)
{
    FontProgram *const program = args->reader->program;
    for (unsigned int at = 0u; at < program->categories; at += 1u)
    {
        FontCategory *const category = &program->category[at];
        unsigned int *const facts[4] = {&category->width, &category->step, &category->joins, &category->onto};
        FontNameKey parent;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = parent.name, .src = category->name, .bytes = FONT_PROGRAM_NAME);
        const char *dot =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = parent.name, .cap = FONT_PROGRAM_NAME, .byte = '.');
        while (dot != NULL)
        {
            // the dot lies inside the name, and the bytes from it to the end become 0
            const size_t cut = (size_t)(dot - parent.name);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = parent.name + cut, .val = 0, .bytes = FONT_PROGRAM_NAME - cut);
            const unsigned int found = EMBED_CALL(font_key_found, FontKeyCtx, .keys = program->by_category,
                                                  .count = program->categories, .sought = &parent);
            if (found != FONT_BASE)
            {
                const FontCategory *const above = &program->category[found];
                const unsigned int given[4] = {above->width, above->step, above->joins, above->onto};
                for (unsigned int fact = 0u; fact < 4u; fact += 1u)
                {
                    *facts[fact] = (*facts[fact] == FONT_UNSET) ? given[fact] : *facts[fact];
                }
            }
            dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = parent.name, .cap = cut, .byte = '.');
        }
    }
    // the defaults go in after every chain is whole, so that no default hides a fact further up a chain
    for (unsigned int at = 0u; at < program->categories; at += 1u)
    {
        FontCategory *const category = &program->category[at];
        category->width = (category->width == FONT_UNSET) ? 1u : category->width;
        category->step = (category->step == FONT_UNSET) ? FONT_DIRECTION_NONE : category->step;
        category->joins = (category->joins == FONT_UNSET) ? 0u : category->joins;
        category->onto = (category->onto == FONT_UNSET) ? FONT_DIRECTION_NONE : category->onto;
    }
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

const FontCategory *font_program_category(const FontProgram *program, unsigned int code)
{
    // the ranges go by first character, and the search finds the last range that begins at or before the character
    unsigned int low = 0u;
    unsigned int high = program->ranges;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = program->range[middle].first <= code;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    const FontRange *const range = (low > 0u) ? &program->range[low - 1u] : NULL;
    return ((range != NULL) && (range->last >= code)) ? &program->category[range->category] : NULL;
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
    twice = EMBED_CALL(font_sorted_twice, FontSortCtx, .dst = program->by_category, .scratch = scratch,
                       .count = program->categories, .size = sizeof(FontNameKey), .order = font_name_order);
    if (twice != 0u)
    {
        reader->line = program->category[program->by_category[twice].glyph].line;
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
    // The keys and the pairs of each input lie together, as its block holds them, and each input sorts its own. Two
    // keys of the same bytes, and two pairs of the same two signs, are a refusal
    for (unsigned int at = 0u; at < program->inputs; at += 1u)
    {
        const FontInput *const input = &program->input[at];
        if ((EMBED_CALL(font_sorted_twice, FontSortCtx, .dst = &program->key[input->key_first], .scratch = scratch,
                        .count = input->keys, .size = sizeof(FontKey), .order = font_key_order) != 0u) ||
            (EMBED_CALL(font_sorted_twice, FontSortCtx, .dst = &program->pair[input->pair_first], .scratch = scratch,
                        .count = input->pairs, .size = sizeof(FontPair), .order = font_pair_order) != 0u))
        {
            return FONT_TWICE;
        }
    }
    EMBED_CALL(font_categories_resolved, FontReadCtx, .reader = reader);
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
    program->step = FONT_DIRECTION_E;
    program->line = FONT_DIRECTION_S;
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
    // A kept program takes the persistent tier. Its tables hold pointers into its own cell, and a pen face reads them
    // at each draw. Thus the cell must not move, and it outlives every call that reads it
    program->cell = args->kept ? g_platform_guard->persistent_buf_alloc(bytes, args->owner)
                               : g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (program->cell == NULL)
    {
        return FONT_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = program->cell, .val = 0, .bytes = bytes);
    (void)EMBED_CALL(font_tables_placed, FontReadCtx, .reader = &reader, .bytes_out = &tables);
    program->glyphs = reader.glyphs;
    program->strokes = reader.strokes;
    program->edges = reader.edges;
    program->uses = reader.uses;
    program->orders = reader.orders;
    program->ranges = reader.ranges;
    program->kerns = reader.kerns;
    program->forms_count = reader.forms;
    program->layers = reader.layers;
    program->rules = reader.rules;
    program->inputs = reader.inputs;
    program->keys = reader.keys;
    program->pairs = reader.pairs;
    program->named = reader.named;
    program->coded = reader.coded;
    program->categories = reader.categories;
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
