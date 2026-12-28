// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// treebank.c: one walk of the file counts its words, its sentences and the bytes of their texts. A second puts them
// in one cell. A sort of the texts then puts equal ones together, and each takes the number of its run
#include "treebank.h"
#include "../unicode_class/unicode_class.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "text/utf8/utf8.h"

// the fields of a line that a word needs: its number, its form, its lemma, its part of speech and its features
#define TREEBANK_FIELDS 6u
#define TREEBANK_NUMBER 0u
#define TREEBANK_FORM 1u
#define TREEBANK_LEMMA 2u
#define TREEBANK_KIND 3u
#define TREEBANK_FEATURES 5u
// the capital sigma, whose lower case at the end of a word is a letter of its own
#define TREEBANK_SIGMA 0x03A3u
#define TREEBANK_FINAL_SIGMA 0x03C2u

typedef struct
{
    const char *bytes;
    unsigned int length;
} TreebankField;

// a text, and the place that takes its number
typedef struct
{
    const char *bytes;
    unsigned int length;
    unsigned int slot;
} TreebankText;

// A walk of the file. With no `texts` it counts. With them it keeps the texts of the words in `bytes`: the folded forms
// first, then the written ones, then the readings, `words` apart
typedef struct
{
    const TreebankCfg *args;
    char *bytes;
    unsigned long long byte_count;
    TreebankText *texts;
    unsigned int words;
    unsigned int *starts;
    unsigned int word_count;
    unsigned int sentence_count;
} TreebankWalk;

static const char *treebank_byte(const char *bytes, unsigned long long length, char byte)
{
    // Explicit cast of a character of ASCII to the byte that the search takes
    return (length != 0ULL) ? (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = bytes, .bytes = (embed_word)length,
                                                       .val = (embed_u8)byte)
                            : EMBED_NULL;
}

// a text put at the end of the cell of a walk that has one, and counted in both walks
static void treebank_put(TreebankWalk *walk, const char *bytes, unsigned int length)
{
    if ((walk->bytes != EMBED_NULL) && (length != 0u))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &walk->bytes[walk->byte_count], .src = bytes,
                   .bytes = (embed_word)length);
    }
    walk->byte_count += length;
}

// 1 where the character at `at` of a field is a letter
static int treebank_letter(const TreebankField *field, unsigned long long at)
{
    if (at >= field->length)
    {
        return 0;
    }
    return unicode_class(utf8_character(&(Utf8AtCfg){.text = field->bytes, .at = at, .size = field->length,
                                                     .length = &(unsigned long long){0ULL}}))
               .type == UNICODE_TYPE_LETTER;
}

static void treebank_lowered(TreebankWalk *walk, const TreebankField *field)
{
    int letter = 0;
    for (unsigned long long at = 0ULL; at < field->length;)
    {
        unsigned long long taken = 0ULL;
        const unsigned int symbol = utf8_character(
            &(Utf8AtCfg){.text = field->bytes, .at = at, .size = field->length, .length = &taken});
        unsigned int lower[2];
        unsigned int count = unicode_lower(symbol, lower);
        at += taken;
        if ((symbol == TREEBANK_SIGMA) && letter && !treebank_letter(field, at))
        {
            lower[0] = TREEBANK_FINAL_SIGMA;
        }
        for (unsigned int one = 0u; one < count; one += 1u)
        {
            char bytes[4];
            const unsigned int length = unicode_encoded(lower[one], bytes);
            treebank_put(walk, bytes, length);
        }
        letter = unicode_class(symbol).type == UNICODE_TYPE_LETTER;
    }
}

// The fields of a line of a word. 1, or 0 where the line is no word. That is a comment, a word of several parts, a word
// that is not in the text, or a line with too few fields
static int treebank_fields(const char *line, unsigned long long length, TreebankField *fields)
{
    unsigned long long at = 0ULL;
    if ((length == 0ULL) || (line[0] < '0') || (line[0] > '9'))
    {
        return 0;
    }
    for (unsigned int field = 0u; field < TREEBANK_FIELDS; field += 1u)
    {
        const char *const tab = treebank_byte(&line[at], length - at, '\t');
        if ((tab == EMBED_NULL) && (field != (TREEBANK_FIELDS - 1u)))
        {
            return 0;
        }
        const unsigned long long end = (tab != EMBED_NULL) ? (unsigned long long)(tab - line) : length;
        // Explicit cast of a length of a line, which no treebank has past 2^32
        fields[field] = (TreebankField){.bytes = &line[at], .length = (unsigned int)(end - at)};
        at = end + 1ULL;
    }
    const TreebankField *const number = &fields[TREEBANK_NUMBER];
    return (treebank_byte(number->bytes, number->length, '-') == EMBED_NULL) &&
           (treebank_byte(number->bytes, number->length, '.') == EMBED_NULL);
}

// the text from `start` to the end of the cell, kept at `slot` where the walk keeps texts
static void treebank_kept(TreebankWalk *walk, unsigned long long start, unsigned int slot)
{
    if (walk->texts != EMBED_NULL)
    {
        walk->texts[slot] = (TreebankText){.bytes = &walk->bytes[start],
                                           .length = (unsigned int)(walk->byte_count - start),
                                           .slot = slot};
    }
}

static void treebank_word(TreebankWalk *walk, const TreebankField *fields, unsigned int word)
{
    unsigned long long start = walk->byte_count;
    treebank_lowered(walk, &fields[TREEBANK_FORM]);
    treebank_kept(walk, start, word);
    start = walk->byte_count;
    treebank_put(walk, fields[TREEBANK_FORM].bytes, fields[TREEBANK_FORM].length);
    treebank_kept(walk, start, walk->words + word);
    start = walk->byte_count;
    treebank_lowered(walk, &fields[TREEBANK_LEMMA]);
    treebank_put(walk, "|", 1u);
    treebank_put(walk, fields[TREEBANK_KIND].bytes, fields[TREEBANK_KIND].length);
    treebank_put(walk, "|", 1u);
    treebank_put(walk, fields[TREEBANK_FEATURES].bytes, fields[TREEBANK_FEATURES].length);
    treebank_kept(walk, start, (2u * walk->words) + word);
}

// The file walked by its lines. An empty line ends a sentence. A walk that keeps texts stops at the sentences that the
// first one counted. Thus it never passes the room of its cells
static void treebank_walked(TreebankWalk *walk, const char *file, unsigned long long size, unsigned int sentences)
{
    unsigned long long at = 0ULL;
    unsigned int building = 0u;
    unsigned long long held = 0ULL;
    while ((at <= size) && (walk->sentence_count < sentences))
    {
        const char *const line = &file[at];
        const char *const end = (at < size) ? treebank_byte(line, size - at, '\n') : EMBED_NULL;
        unsigned long long length = (end != EMBED_NULL) ? (unsigned long long)(end - line) : (size - at);
        const int last = end == EMBED_NULL;
        at += length + 1ULL;
        length -= ((length != 0ULL) && (line[length - 1ULL] == '\r')) ? 1ULL : 0ULL;
        unsigned long long blank = 0ULL;
        while ((blank < length) && ((line[blank] == ' ') || (line[blank] == '\t')))
        {
            blank += 1ULL;
        }
        TreebankField fields[TREEBANK_FIELDS];
        if ((blank != length) && treebank_fields(line, length, fields))
        {
            held = (building == 0u) ? walk->byte_count : held;
            treebank_word(walk, fields, walk->word_count + building);
            building += 1u;
        }
        if (((blank != length) && !last) || (building == 0u))
        {
            continue;
        }
        if ((walk->args->cap != 0u) && ((walk->word_count + building) > walk->args->cap))
        {
            // the sentence that passes the cap goes out with its bytes
            walk->byte_count = held;
            return;
        }
        if (walk->starts != EMBED_NULL)
        {
            walk->starts[walk->sentence_count] = walk->word_count;
        }
        walk->word_count += building;
        walk->sentence_count += 1u;
        building = 0u;
    }
}

static int treebank_text_order(const void *left, const void *right)
{
    const TreebankText *const one = (const TreebankText *)left;
    const TreebankText *const other = (const TreebankText *)right;
    if (one->length != other->length)
    {
        return (one->length < other->length) ? -1 : 1;
    }
    if (one->length == 0u)
    {
        return 0;
    }
    const embed_iword differs =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->bytes, .other = other->bytes, .bytes = (embed_word)one->length);
    return (differs == 0) ? 0 : ((differs < 0) ? -1 : 1);
}

// One number for each distinct text of `count`, into the slot of each. The distinct texts go to the start of `texts`,
// in the order of their numbers. The count of them
static unsigned int treebank_numbered(TreebankText *texts, unsigned int count, TreebankText *spare,
                                      unsigned int *numbers)
{
    unsigned int distinct = 0u;
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = texts, .bytes = EMBED_SIZEOF(TreebankText), .scratch = spare,
                     .count = (embed_word)count, .order = treebank_text_order);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const TreebankText text = texts[at];
        if ((distinct == 0u) || (treebank_text_order(&texts[distinct - 1u], &text) != 0))
        {
            texts[distinct] = text;
            distinct += 1u;
        }
        numbers[text.slot] = distinct - 1u;
    }
    return distinct;
}

// the part of speech of each distinct reading, between the first two bars of its text
static void treebank_kinds(TreebankText *texts, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        TreebankText *const text = &texts[at];
        const char *const start = treebank_byte(text->bytes, text->length, '|') + 1;
        const unsigned long long rest = text->length - (unsigned long long)(start - text->bytes);
        const char *const end = treebank_byte(start, rest, '|');
        *text = (TreebankText){.bytes = start, .length = (unsigned int)(end - start), .slot = at};
    }
}

void treebank_released(Treebank *treebank)
{
    const unsigned int place = treebank->place;
    platform_cell_released(treebank->kinds, place);
    platform_cell_released(treebank->starts, place);
    // one cell holds the forms and the readings
    platform_cell_released(treebank->folded, place);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = treebank, .bytes = EMBED_SIZEOF(*treebank), .val = 0u);
    treebank->place = place;
}

// the numbers of the texts of a walk, into a treebank whose cells are there but for the kinds
static int treebank_filled(Treebank *treebank, TreebankWalk *walk)
{
    const unsigned int words = treebank->word_count;
    TreebankText *const spare = &walk->texts[3ULL * words];
    TreebankText *const readings = &walk->texts[2ULL * words];
    // the slot of a text is its place in the one cell of the numbers
    treebank->form_count = treebank_numbered(walk->texts, 2u * words, spare, treebank->folded);
    treebank->reading_count = treebank_numbered(readings, words, spare, treebank->folded);
    // The kinds last as long as the treebank, past this call: the persistent tier
    treebank->kinds = (unsigned int *)platform_cell_cleared((unsigned long long)treebank->reading_count + 1ULL,
                                                            EMBED_SIZEOF(unsigned int), treebank->place,
                                                            PLATFORM_TIER_PERSISTENT);
    if (treebank->kinds == EMBED_NULL)
    {
        return 0;
    }
    treebank_kinds(readings, treebank->reading_count);
    treebank->kind_count = treebank_numbered(readings, treebank->reading_count, spare, treebank->kinds);
    return 1;
}

int treebank_read(const TreebankCfg *args)
{
    Treebank *const treebank = args->treebank;
    unsigned long long size = 0ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = treebank, .bytes = EMBED_SIZEOF(*treebank), .val = 0u);
    treebank->place = args->place;
    const unsigned char *const file = platform_file_mapped(args->path, &size);
    if (file == EMBED_NULL)
    {
        return 0;
    }
    TreebankWalk count = {.args = args};
    treebank_walked(&count, (const char *)file, size, 0xFFFFFFFFu);
    const unsigned long long words = count.word_count;
    treebank->word_count = count.word_count;
    treebank->sentence_count = count.sentence_count;
    // The numbers last as long as the treebank, past this call: the persistent tier. One more keeps a cell of no words
    // from no bytes
    treebank->folded = (unsigned int *)platform_cell_cleared((3ULL * words) + 1ULL, EMBED_SIZEOF(unsigned int),
                                                             args->place, PLATFORM_TIER_PERSISTENT);
    treebank->starts = (unsigned int *)platform_cell_cleared((unsigned long long)count.sentence_count + 1ULL,
                                                             EMBED_SIZEOF(unsigned int), args->place,
                                                             PLATFORM_TIER_PERSISTENT);
    char *const bytes =
        (char *)platform_cell_taken(count.byte_count + 1ULL, args->place, PLATFORM_TIER_TEMPORARY);
    // the texts, and the room of their longest sort, which is that of the two forms of each word
    TreebankText *const texts = (TreebankText *)platform_cell_taken(
        ((5ULL * words) + 1ULL) * EMBED_SIZEOF(TreebankText), args->place, PLATFORM_TIER_TEMPORARY);
    int ok = (treebank->folded != EMBED_NULL) && (treebank->starts != EMBED_NULL) && (bytes != EMBED_NULL) &&
             (texts != EMBED_NULL);
    if (ok)
    {
        treebank->written = &treebank->folded[words];
        treebank->readings = &treebank->folded[2ULL * words];
        TreebankWalk kept = {.args = args,
                             .bytes = bytes,
                             .texts = texts,
                             .words = count.word_count,
                             .starts = treebank->starts};
        treebank_walked(&kept, (const char *)file, size, count.sentence_count);
        treebank->starts[count.sentence_count] = count.word_count;
        ok = treebank_filled(treebank, &kept);
    }
    platform_cell_released(texts, args->place);
    platform_cell_released(bytes, args->place);
    platform_file_unmapped(file, size);
    if (!ok)
    {
        treebank_released(treebank);
    }
    return ok;
}

static int treebank_pair_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one == other) ? 0 : ((one < other) ? -1 : 1);
}

int treebank_distinct(const TreebankDistinctCfg *args)
{
    unsigned long long *const pairs = (unsigned long long *)platform_cell_taken(
        ((2ULL * args->count) + 1ULL) * EMBED_SIZEOF(unsigned long long), args->place, PLATFORM_TIER_TEMPORARY);
    if (pairs == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        pairs[at] = ((unsigned long long)args->keys[at] << 32u) | args->values[at];
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = pairs, .bytes = EMBED_SIZEOF(unsigned long long),
                     .scratch = &pairs[args->count], .count = (embed_word)args->count, .order = treebank_pair_order);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->distinct,
               .bytes = (embed_word)args->key_count * EMBED_SIZEOF(unsigned int), .val = 0u);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        args->distinct[pairs[at] >> 32u] += ((at == 0u) || (pairs[at] != pairs[at - 1u])) ? 1u : 0u;
    }
    platform_cell_released(pairs, args->place);
    return 1;
}
