// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_words.c: the words of a statement of a skeleton, and the read of each word and of the keys of a record. The
// split jumps over the blanks and over each word with one span. A quoted word ends at the next quote. The tables of
// words are short, and a find walks them as the atlas walks its words (atlas_read.c)
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// the blanks between two words, the bytes of a number, the digits, and the hex digits
static const char s_blanks[] = " \t\r";
static const char s_number[] = "+-.0123456789";
static const char s_digits[] = "0123456789";
static const char s_hex[] = "0123456789abcdefABCDEF";

// the bytes of the longest number
#define SKELETON_NUMBER_BYTES 32u

// The words of each table of SKELETON_WORD, each in the order of its codes, and the count of each
static const char *const s_inherit[] = {"normal", "onlyTranslation", "noRotationOrReflection", "noScale",
                                        "noScaleOrReflection"};
static const char *const s_blend[] = {"normal", "additive", "multiply", "screen"};
static const char *const s_position[] = {"fixed", "percent"};
static const char *const s_spacing[] = {"length", "fixed", "percent", "proportional"};
static const char *const s_rotate[] = {"tangent", "chain", "chainScale"};
static const char *const s_type[] = {"region", "boundingbox", "point", "clipping", "mesh", "linkedmesh", "path"};
static const char *const s_shape[] = {"line", "quad", "cubic", "dot", "rect", "circle", "ellipse", "path"};
static const char *const s_direction[] = {"forward", "reverse", "pingpong"};
static const char *const s_curve[] = {"linear", "stepped", "bezier"};
static const char *const *const s_word_tables[SKELETON_WORDS_TABLES] = {
    s_inherit, s_blend, s_position, s_spacing, s_rotate, s_type, s_shape, s_direction, s_curve};
static const unsigned int s_word_counts[SKELETON_WORDS_TABLES] = {5u, 4u, 2u, 4u, 3u, 7u, 8u, 3u, 3u};

unsigned int skeleton_words_split(const char *text, unsigned int length, SkeletonWord *words, unsigned int *count)
{
    *count = 0u;
    unsigned int at = 0u;
    for (;;)
    {
        // a span is no longer than the line, which is below REDDO2D_STATEMENT bytes
        at += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = length - at,
                                       .other = s_blanks);
        if (at >= length)
        {
            return REDDO2D_READ;
        }
        if (*count == REDDO2D_WORDS)
        {
            return REDDO2D_WORD_COUNT;
        }
        if (text[at] == '"')
        {
            const char *const close =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at + 1u, .cap = length - at - 1u, .byte = '"');
            if (close == NULL)
            {
                return REDDO2D_UNKNOWN;
            }
            // the quote lies inside the line
            const unsigned int end = (unsigned int)(close - text);
            words[*count] = (SkeletonWord){.text = text + at + 1u, .length = end - at - 1u};
            *count += 1u;
            at = end + 1u;
            continue;
        }
        // a word is no longer than the line, which is below REDDO2D_STATEMENT bytes
        const unsigned int word = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at,
                                                           .cap = length - at, .other = s_blanks);
        words[*count] = (SkeletonWord){.text = text + at, .length = word};
        *count += 1u;
        at += word;
    }
}

int skeleton_word_is(SkeletonWord word, const char *other)
{
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = other, .cap = (size_t)word.length + 1u) == word.length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = word.text, .other = other, .bytes = word.length) == 0);
}

unsigned int skeleton_number(SkeletonWord word, double *value)
{
    char digits[SKELETON_NUMBER_BYTES];
    const unsigned int sign = ((word.length != 0u) && ((word.text[0] == '-') || (word.text[0] == '+'))) ? 1u : 0u;
    if ((word.length == sign) || (word.length >= SKELETON_NUMBER_BYTES) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word.text, .cap = word.length, .other = s_number) !=
         word.length) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word.text + sign, .cap = word.length - sign,
                    .other = s_digits) == 0u))
    {
        return REDDO2D_NUMBER;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = word.text, .bytes = word.length);
    digits[word.length] = '\0';
    const char *end = NULL;
    const double read = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = digits, .end = &end);
    if (end != (digits + word.length))
    {
        return REDDO2D_NUMBER;
    }
    *value = read;
    return REDDO2D_READ;
}

unsigned int skeleton_truth(SkeletonWord word, double *value)
{
    const int truth = skeleton_word_is(word, "true");
    if (!truth && !skeleton_word_is(word, "false"))
    {
        return REDDO2D_NUMBER;
    }
    *value = truth ? 1.0 : 0.0;
    return REDDO2D_READ;
}

unsigned int skeleton_color(SkeletonWord word, unsigned int digits, double *value)
{
    char hex[SKELETON_NUMBER_BYTES];
    if ((word.length != digits) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word.text, .cap = word.length, .other = s_hex) != digits))
    {
        return REDDO2D_NUMBER;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = hex, .src = word.text, .bytes = digits);
    hex[digits] = '\0';
    // 8 hex digits are 32 bits at most
    *value = (double)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = hex, .base = 16u);
    return REDDO2D_READ;
}

unsigned int skeleton_code(SkeletonWord word, unsigned int table, unsigned int *code)
{
    for (unsigned int at = 0u; at < s_word_counts[table]; at += 1u)
    {
        if (skeleton_word_is(word, s_word_tables[table][at]))
        {
            *code = at;
            return REDDO2D_READ;
        }
    }
    return REDDO2D_UNKNOWN;
}

unsigned int skeleton_name_set(char *name, SkeletonWord word)
{
    if (word.length >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .val = 0, .bytes = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = word.text, .bytes = word.length);
    return REDDO2D_READ;
}

// the row of the key of the word among the keys of the record, NULL where none has it
static const SkeletonKey *skeleton_key_found(const SkeletonRecord *record, SkeletonWord word)
{
    for (unsigned int at = 0u; at < record->keys_count; at += 1u)
    {
        if (skeleton_word_is(word, record->keys[at].word))
        {
            return &record->keys[at];
        }
    }
    return NULL;
}

// The words from `at` up to the next key put in the table of links, each as the place of the word in the text. The
// answer is REDDO2D_READ, REDDO2D_WORD_COUNT for a list with no word, or REDDO2D_TABLE_FULL
static unsigned int skeleton_list_read(const SkeletonRead *read, const SkeletonWord *words, unsigned int count,
                                       unsigned int *at, const SkeletonRecord *record)
{
    const unsigned int first = *at;
    while ((*at < count) && (skeleton_key_found(record, words[*at]) == NULL))
    {
        if (*record->links_count == record->links_room)
        {
            return REDDO2D_TABLE_FULL;
        }
        *record->first_link = (*record->link_count == 0u) ? *record->links_count : *record->first_link;
        // the word lies inside the text, which is below REDDO2D_FILE_BYTES
        record->links[*record->links_count] = (unsigned int)(words[*at].text - read->text);
        *record->links_count += 1u;
        *record->link_count += 1u;
        *at += 1u;
    }
    return (*at > first) ? REDDO2D_READ : REDDO2D_WORD_COUNT;
}

// The value of one key of the type of `key` read from the word `word` into the record. The answer is REDDO2D_READ, or
// the refusal of the word
static unsigned int skeleton_value_read(const SkeletonRead *read, const SkeletonKey *key, SkeletonWord word,
                                        const SkeletonRecord *record)
{
    double *const value = &record->value[key->place];
    unsigned int code = 0u;
    unsigned int answer = REDDO2D_READ;
    switch (key->type)
    {
    case SKELETON_NUMBER:
        answer = skeleton_number(word, value);
        break;
    case SKELETON_TRUTH:
        answer = skeleton_truth(word, value);
        break;
    case SKELETON_COLOR:
        answer = skeleton_color(word, 8u, value);
        break;
    case SKELETON_DARK:
        answer = skeleton_color(word, 6u, value);
        break;
    case SKELETON_WORD:
        answer = skeleton_code(word, key->words, &code);
        *value = (double)code;
        break;
    case SKELETON_NAME:
        return skeleton_name_set(record->name, word);
    default:
        // the word lies inside the text, which is below REDDO2D_FILE_BYTES
        record->text[2u * key->place] = (unsigned int)(word.text - read->text);
        record->text[(2u * key->place) + 1u] = word.length;
        return REDDO2D_READ;
    }
    *record->given |= (answer == REDDO2D_READ) ? (1u << key->place) : 0u;
    return answer;
}

unsigned int skeleton_keys_read(const SkeletonRead *read, const SkeletonWord *words, unsigned int count,
                                const SkeletonRecord *record)
{
    unsigned int at = 0u;
    unsigned int seen = 0u;
    while (at < count)
    {
        const SkeletonKey *const key = skeleton_key_found(record, words[at]);
        if (key == NULL)
        {
            return REDDO2D_UNKNOWN;
        }
        // a key is a row of a table far below 32 rows
        const unsigned int bit = 1u << (unsigned int)(key - record->keys);
        if ((seen & bit) != 0u)
        {
            return REDDO2D_TWICE;
        }
        seen |= bit;
        at += 1u;
        if (key->type == SKELETON_LIST)
        {
            const unsigned int answer = skeleton_list_read(read, words, count, &at, record);
            if (answer != REDDO2D_READ)
            {
                return answer;
            }
            continue;
        }
        if (at == count)
        {
            return REDDO2D_WORD_COUNT;
        }
        const unsigned int answer = skeleton_value_read(read, key, words[at], record);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        at += 1u;
    }
    return REDDO2D_READ;
}
