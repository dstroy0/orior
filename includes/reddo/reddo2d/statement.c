// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// statement.c: the words of a statement of a skeleton or a game, and the read of each word and of the keys of a record.
// The split jumps over the blanks and over each word with one span. A quoted word ends at the next quote. The tables
// of words and of keys are short, and a find walks them as the atlas walks its words (atlas_read.c)
#include "statement.h"
#include "../../base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the blanks between two words, the bytes of a number, the digits, and the hex digits
static const char s_blanks[] = " \t\r";
static const char s_number[] = "+-.0123456789";
static const char s_digits[] = "0123456789";
static const char s_hex[] = "0123456789abcdefABCDEF";

// the bytes of the longest number
#define STATEMENT_NUMBER_BYTES 32u

StatementLine statement_line(const char *text, unsigned int length, unsigned int at)
{
    const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = length - at, .byte = '\n');
    // the line end lies inside the text
    const unsigned int stop = (end != EMBED_NULL) ? (unsigned int)(end - text) : length;
    const unsigned int front =
        (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = stop - at, .other = s_blanks);
    const unsigned int back =
        ((at + front) == stop) ? 0u
                               : (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text + at + front,
                                                          .cap = stop - at - front, .other = s_blanks);
    return (StatementLine){.text = text + at + front, .length = stop - at - front - back, .at = at, .next = stop + 1u};
}

unsigned int statement_sorted(void *records, unsigned int count, unsigned long long size,
                              int (*order)(const void *left, const void *right), const CellOwner *owner)
{
    if (count < 2u)
    {
        return 0u;
    }
    void *const spare = g_platform_guard->temporary_buf_alloc((unsigned long long)count * size, owner);
    if (spare == EMBED_NULL)
    {
        return REDDO2D_NONE;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = records, .bytes = size, .scratch = spare, .count = count,
                     .order = order);
    g_platform_guard->buf_release(spare, owner);
    const unsigned char *const bytes = (const unsigned char *)records;
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        if (order(bytes + ((at - 1u) * size), bytes + (at * size)) == 0)
        {
            return at;
        }
    }
    return 0u;
}

unsigned int statement_words_split(const char *text, unsigned int length, StatementWord *words, unsigned int *count)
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
        // a comment is one word to the end of the line, and thus it has no bound of words
        if ((*count == 0u) && (text[at] == ';'))
        {
            words[0] = (StatementWord){.text = text + at, .length = length - at};
            *count = 1u;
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
            if (close == EMBED_NULL)
            {
                return REDDO2D_UNKNOWN;
            }
            // the quote lies inside the line
            const unsigned int end = (unsigned int)(close - text);
            words[*count] = (StatementWord){.text = text + at + 1u, .length = end - at - 1u};
            *count += 1u;
            at = end + 1u;
            continue;
        }
        // a word is no longer than the line, which is below REDDO2D_STATEMENT bytes
        const unsigned int word = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at,
                                                           .cap = length - at, .other = s_blanks);
        words[*count] = (StatementWord){.text = text + at, .length = word};
        *count += 1u;
        at += word;
    }
}

int statement_word_is(StatementWord word, const char *other)
{
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = other, .cap = (embed_word)word.length + 1u) ==
            word.length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = word.text, .other = other, .bytes = word.length) == 0);
}

int statement_begins(StatementLine line, const char *word)
{
    // the first word is no longer than the line
    const StatementWord first = {.text = line.text,
                                 .length = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line.text,
                                                                    .cap = line.length, .other = s_blanks)};
    return statement_word_is(first, word);
}

void statement_name_put(VerbaLinea *out, const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    const int split = (length == 0u) || (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name, .cap = length,
                                                    .other = " \t,()") != length);
    (void)mmgr_line_put_n(out, "\"", split ? 1u : 0u);
    (void)mmgr_line_put_n(out, name, length);
    (void)mmgr_line_put_n(out, "\"", split ? 1u : 0u);
}

unsigned int statement_fixed(double number, embed_i32 *value)
{
    if ((number < -32768.0) || (number > 32767.0))
    {
        return REDDO2D_RANGE;
    }
    // a number from -32768 to 32767 times 65536 lies inside 32 bits
    *value = (embed_i32)arith_round_whole(number * 65536.0);
    return REDDO2D_READ;
}

unsigned int statement_number(StatementWord word, double *value)
{
    char digits[STATEMENT_NUMBER_BYTES];
    const unsigned int sign = ((word.length != 0u) && ((word.text[0] == '-') || (word.text[0] == '+'))) ? 1u : 0u;
    if ((word.length == sign) || (word.length >= STATEMENT_NUMBER_BYTES) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word.text, .cap = word.length, .other = s_number) !=
         word.length) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word.text + sign, .cap = word.length - sign,
                    .other = s_digits) == 0u))
    {
        return REDDO2D_NUMBER;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = word.text, .bytes = word.length);
    digits[word.length] = '\0';
    const char *end = EMBED_NULL;
    const double read = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = digits, .end = &end);
    if (end != (digits + word.length))
    {
        return REDDO2D_NUMBER;
    }
    *value = read;
    return REDDO2D_READ;
}

unsigned int statement_truth(StatementWord word, double *value)
{
    const int truth = statement_word_is(word, "true");
    if (!truth && !statement_word_is(word, "false"))
    {
        return REDDO2D_NUMBER;
    }
    *value = truth ? 1.0 : 0.0;
    return REDDO2D_READ;
}

unsigned int statement_color(StatementWord word, unsigned int digits, double *value)
{
    char hex[STATEMENT_NUMBER_BYTES];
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

unsigned int statement_code(StatementWord word, const StatementWords *table, unsigned int *code)
{
    for (unsigned int at = 0u; at < table->count; at += 1u)
    {
        if (statement_word_is(word, table->words[at]))
        {
            *code = at;
            return REDDO2D_READ;
        }
    }
    return REDDO2D_UNKNOWN;
}

unsigned int statement_name_set(char *name, StatementWord word)
{
    if (word.length >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .val = 0, .bytes = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = word.text, .bytes = word.length);
    return REDDO2D_READ;
}

// the row of the key of the word among the keys of the record, EMBED_NULL where none has it
static const StatementKey *statement_key_found(const StatementRecord *record, StatementWord word)
{
    for (unsigned int at = 0u; at < record->keys_count; at += 1u)
    {
        if (statement_word_is(word, record->keys[at].word))
        {
            return &record->keys[at];
        }
    }
    return EMBED_NULL;
}

// The words from `at` up to the next key put in the table of links, each as the place of the word in the text `text`.
// `row` is the row of the key of the list, which a record with `links_keyed` puts past the place.
// The answer is REDDO2D_READ, REDDO2D_WORD_COUNT for a list with no word, or REDDO2D_TABLE_FULL
static unsigned int statement_list_read(const char *text, const StatementWord *words, unsigned int count,
                                        unsigned int *at, const StatementRecord *record, unsigned int row)
{
    const unsigned int first = *at;
    while ((*at < count) && (statement_key_found(record, words[*at]) == EMBED_NULL))
    {
        if (*record->links_count == record->links_room)
        {
            return REDDO2D_TABLE_FULL;
        }
        *record->first_link = (*record->link_count == 0u) ? *record->links_count : *record->first_link;
        // the word lies inside the text, which is below REDDO2D_FILE_BYTES
        record->links[*record->links_count] =
            (unsigned int)(words[*at].text - text) | ((record->links_keyed ? row : 0u) << (STATEMENT_LINK_BITS));
        *record->links_count += 1u;
        *record->link_count += 1u;
        *at += 1u;
    }
    return (*at > first) ? REDDO2D_READ : REDDO2D_WORD_COUNT;
}

// The value of one key of the type of `key` read from the word `word` into the record. The answer is REDDO2D_READ, or
// the refusal of the word
static unsigned int statement_value_read(const char *text, const StatementWords *tables, const StatementKey *key,
                                         StatementWord word, const StatementRecord *record)
{
    double *const value = &record->value[key->place];
    unsigned int code = 0u;
    unsigned int answer = REDDO2D_READ;
    switch (key->type)
    {
    case STATEMENT_NUMBER:
        answer = statement_number(word, value);
        break;
    case STATEMENT_BOUND:
        answer = statement_number(word, value);
        if (answer != REDDO2D_READ)
        {
            // the word lies inside the text, which is below REDDO2D_FILE_BYTES
            record->bound[2u * key->place] = (unsigned int)(word.text - text);
            record->bound[(2u * key->place) + 1u] = word.length;
            return REDDO2D_READ;
        }
        break;
    case STATEMENT_TRUTH:
        answer = statement_truth(word, value);
        break;
    case STATEMENT_COLOR:
        answer = statement_color(word, 8u, value);
        break;
    case STATEMENT_DARK:
        answer = statement_color(word, 6u, value);
        break;
    case STATEMENT_WORD:
        answer = statement_code(word, &tables[key->words], &code);
        *value = (double)code;
        break;
    case STATEMENT_NAME:
        return statement_name_set(record->name, word);
    default:
        // the word lies inside the text, which is below REDDO2D_FILE_BYTES
        record->text[2u * key->place] = (unsigned int)(word.text - text);
        record->text[(2u * key->place) + 1u] = word.length;
        return REDDO2D_READ;
    }
    record->given[key->place / 32u] |= (answer == REDDO2D_READ) ? (1u << (key->place % 32u)) : 0u;
    return answer;
}

unsigned int statement_keys_read(const char *text, const StatementWords *tables, const StatementWord *words,
                                 unsigned int count, const StatementRecord *record)
{
    unsigned int at = 0u;
    embed_u64 seen = 0u;
    while (at < count)
    {
        const StatementKey *const key = statement_key_found(record, words[at]);
        if (key == EMBED_NULL)
        {
            return REDDO2D_UNKNOWN;
        }
        // a key is a row of a table of STATEMENT_KEYS_MOST rows at most, as STATEMENT_KEYS holds
        const embed_u64 bit = 1ULL << (unsigned int)(key - record->keys);
        if ((seen & bit) != 0u)
        {
            return REDDO2D_TWICE;
        }
        seen |= bit;
        at += 1u;
        if (key->type == STATEMENT_LIST)
        {
            const unsigned int answer =
                statement_list_read(text, words, count, &at, record, (unsigned int)(key - record->keys));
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
        const unsigned int answer = statement_value_read(text, tables, key, words[at], record);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        at += 1u;
    }
    return REDDO2D_READ;
}

// the places after the point that a value keeps, as a factor
#define STATEMENT_PLACES 10000.0
// The digits that a float holds, and the first value past the values that they write whole. A value from there on takes
// the digits of a double
#define STATEMENT_DIGITS 7u
#define STATEMENT_GREAT 1000000.0
#define STATEMENT_DIGITS_GREAT 15u
// the digits of the seconds of an image
#define STATEMENT_DIGITS_SECONDS 9u
// the digits of a float that a short number starts with, the digits that give each float back, and the bytes of them
#define STATEMENT_FLOAT_LEAST 6u
#define STATEMENT_FLOAT_MOST 9u
#define STATEMENT_FLOAT_BYTES 48u

void statement_seconds_put(VerbaLinea *out, double seconds)
{
    mmgr_line_general(out, seconds, STATEMENT_DIGITS_SECONDS, 0u, EMBED_FALSE);
}

void statement_float_put(VerbaLinea *out, double value)
{
    char digits[STATEMENT_FLOAT_BYTES];
    int whole = 0;
    double read = 0.0;
    for (unsigned int count = STATEMENT_FLOAT_LEAST; !whole && (count <= STATEMENT_FLOAT_MOST); count += 1u)
    {
        VerbaLinea line = mmgr_line_over(digits, EMBED_SIZEOF(digits));
        // a sum with 0 gives a zero with no sign
        mmgr_line_general(&line, value + 0.0, count, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&line);
        const char *end = EMBED_NULL;
        // Spine holds each number as a float, and so the narrow of the read is the test of the digits
        read = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = digits, .end = &end);
        whole = (float)read == (float)value;
    }
    // a value below the last digit is 0
    mmgr_line_put(out, (read == 0.0) ? "0" : digits);
}

void statement_value_put(VerbaLinea *out, double value)
{
    const double away = (value < 0.0) ? -0.5 : 0.5;
    // a value of a bone is far inside a long long at its places
    const double kept = ((double)(long long)((value * STATEMENT_PLACES) + away) / STATEMENT_PLACES) + 0.0;
    const int great = (kept >= STATEMENT_GREAT) || (kept <= -STATEMENT_GREAT);
    mmgr_line_general(out, kept, great ? STATEMENT_DIGITS_GREAT : STATEMENT_DIGITS, 0u, EMBED_FALSE);
}
