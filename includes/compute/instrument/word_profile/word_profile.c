// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// word_profile.c: the texts as bytes of one case, and every word of them as a record. One sort puts equal words
// together, and a second one orders the distinct words by their counts
#include "word_profile.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// the two code points past ASCII whose lower case starts with a letter of ASCII
#define WORD_PROFILE_KELVIN 0x212Au
#define WORD_PROFILE_DOTTED 0x0130u

// a word: its bytes, its text, and its place among the words of every text
typedef struct
{
    const char *bytes;
    unsigned int length;
    unsigned int text;
    unsigned int at;
} WordProfileWord;

// a run of equal words: the first record of it, its count, and the place of the first word
typedef struct
{
    unsigned int first;
    unsigned int count;
    unsigned int at;
} WordProfileRun;

// the byte of a symbol in a word, or 0 where the symbol is in no word
static char word_profile_byte(unsigned int symbol)
{
    if ((symbol >= 'A') && (symbol <= 'Z'))
    {
        // Explicit cast of a letter of ASCII, which a char holds
        return (char)(symbol | 0x20u);
    }
    if (((symbol >= 'a') && (symbol <= 'z')) || (symbol == '\''))
    {
        return (char)symbol;
    }
    return (symbol == WORD_PROFILE_KELVIN) ? 'k' : ((symbol == WORD_PROFILE_DOTTED) ? 'i' : '\0');
}

static int word_profile_word_order(const void *left, const void *right)
{
    const WordProfileWord *const one = (const WordProfileWord *)left;
    const WordProfileWord *const other = (const WordProfileWord *)right;
    if (one->length != other->length)
    {
        return (one->length < other->length) ? -1 : 1;
    }
    const embed_iword differs =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->bytes, .other = other->bytes, .bytes = (embed_word)one->length);
    return (differs == 0) ? 0 : ((differs < 0) ? -1 : 1);
}

static int word_profile_run_order(const void *left, const void *right)
{
    const WordProfileRun *const one = (const WordProfileRun *)left;
    const WordProfileRun *const other = (const WordProfileRun *)right;
    if (one->count != other->count)
    {
        return (one->count > other->count) ? -1 : 1;
    }
    return (one->at < other->at) ? -1 : 1;
}

// The bytes of every text into `bytes`, one after another with a 0 after each. With `words` it also keeps each word.
// The count of the words
static unsigned int word_profile_cut(const WordProfileCfg *args, char *bytes, WordProfileWord *words)
{
    unsigned int count = 0u;
    char *put = bytes;
    for (unsigned int text = 0u; text < args->text_count; text += 1u)
    {
        unsigned int length = 0u;
        const unsigned int before = count;
        for (unsigned int at = 0u; at <= args->texts[text].count; at += 1u)
        {
            const unsigned int symbol = (at < args->texts[text].count) ? args->texts[text].symbols[at] : 0u;
            const char byte = word_profile_byte(symbol);
            *put = byte;
            put += 1;
            length += (byte != '\0') ? 1u : 0u;
            // the lower case of U+0130 is an i and a dot above, and the dot ends the word
            if ((length == 0u) || ((byte != '\0') && (symbol != WORD_PROFILE_DOTTED)))
            {
                continue;
            }
            if (words != EMBED_NULL)
            {
                const char *const end = (byte != '\0') ? put : &put[-1];
                words[count] = (WordProfileWord){.bytes = end - length, .length = length, .text = text, .at = count};
            }
            count += 1u;
            length = 0u;
        }
        args->words[text] = count - before;
    }
    return count;
}

// The profiles from the sorted words. The room of the sort is free after it, and holds the runs
static void word_profile_shared(const WordProfileCfg *args, const WordProfileWord *words, unsigned int count,
                                WordProfileRun *runs, WordProfileRun *spare)
{
    unsigned int run_count = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((at == 0u) || (word_profile_word_order(&words[at - 1u], &words[at]) != 0))
        {
            runs[run_count] = (WordProfileRun){.first = at, .at = words[at].at};
            run_count += 1u;
        }
        runs[run_count - 1u].count += 1u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = runs, .bytes = EMBED_SIZEOF(WordProfileRun), .scratch = spare,
                     .count = (embed_word)run_count, .order = word_profile_run_order);
    for (unsigned int word = 0u; (word < args->vocabulary) && (word < run_count); word += 1u)
    {
        for (unsigned int at = 0u; at < runs[word].count; at += 1u)
        {
            const unsigned int text = words[runs[word].first + at].text;
            args->profiles[((unsigned long long)text * args->vocabulary) + word] += 1.0;
        }
    }
    for (unsigned int text = 0u; text < args->text_count; text += 1u)
    {
        for (unsigned int word = 0u; (args->words[text] != 0u) && (word < args->vocabulary); word += 1u)
        {
            args->profiles[((unsigned long long)text * args->vocabulary) + word] /= (double)args->words[text];
        }
    }
}

int word_profile_made(const WordProfileCfg *args)
{
    unsigned long long symbols = 1ULL;
    for (unsigned int text = 0u; text < args->text_count; text += 1u)
    {
        symbols += (unsigned long long)args->texts[text].count + 1ULL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->profiles,
               .bytes = (embed_word)args->text_count * args->vocabulary * EMBED_SIZEOF(double), .val = 0u);
    // Each cell goes back at the end of this call: the temporary tier
    char *const bytes = (char *)platform_cell_taken(symbols, args->place, PLATFORM_TIER_TEMPORARY);
    const unsigned int count = (bytes != EMBED_NULL) ? word_profile_cut(args, bytes, EMBED_NULL) : 0u;
    // the records and the room of their sort. The runs and the room of theirs take that room after it
    WordProfileWord *const words =
        (bytes != EMBED_NULL)
            ? (WordProfileWord *)platform_cell_taken(((unsigned long long)count + 1ULL) * 2ULL *
                                                         EMBED_SIZEOF(WordProfileWord),
                                                     args->place, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    WordProfileRun *const runs =
        (words != EMBED_NULL)
            ? (WordProfileRun *)platform_cell_cleared(((unsigned long long)count + 1ULL) * 2ULL,
                                                      EMBED_SIZEOF(WordProfileRun), args->place,
                                                      PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    const int ok = runs != EMBED_NULL;
    if (ok)
    {
        (void)word_profile_cut(args, bytes, words);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = words, .bytes = EMBED_SIZEOF(WordProfileWord),
                         .scratch = &words[count + 1u], .count = (embed_word)count,
                         .order = word_profile_word_order);
        word_profile_shared(args, words, count, runs, &runs[count + 1u]);
    }
    platform_cell_released(runs, args->place);
    platform_cell_released(words, args->place);
    platform_cell_released(bytes, args->place);
    return ok;
}
