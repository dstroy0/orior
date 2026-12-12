// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// font_input.c: an input of a font program turns keys into text (font_input.h).
//
// The keys of an input are sorted by their bytes, and its pairs by their two signs (font_program.c). A binary search
// finds each. A dictionary file holds a line for each code, sorted by the bytes of the code. A line is the code, a tab,
// and its candidates with a space between two of them. A binary search over the bytes of the file finds the line of a
// code. Thus the dictionary does not stay in memory, and the state holds only the line of the code typed.
//
// The caller owns the state, and the state holds every text at a fixed bound. A key that would pass a bound is a
// refusal: the input takes it and changes nothing
#include "font_input.h"
#include "../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The first Hangul syllable, and the counts of its vowels and of its last consonants with none. Then the first
// consonant and the first vowel of the compatibility jamo, and the count of each
#define FONT_HANGUL_FIRST 0xAC00u
#define FONT_HANGUL_VOWELS 21u
#define FONT_HANGUL_LASTS 28u
#define FONT_JAMO_CONSONANT 0x3131u
#define FONT_JAMO_CONSONANTS 30u
#define FONT_JAMO_VOWEL 0x314Fu
#define FONT_JAMO_VOWELS 21u
// the mark of a consonant with no place as a first or a last consonant of a syllable
#define FONT_JAMO_NONE 0xffu

// The place of each compatibility consonant, from U+3131, as the first consonant of a syllable. Then its place as the
// last consonant, from 1. The order is the one of the Unicode standard, chapter 3.12
static const unsigned char s_jamo_first[FONT_JAMO_CONSONANTS] = {0u,
                                                                 1u,
                                                                 FONT_JAMO_NONE,
                                                                 2u,
                                                                 FONT_JAMO_NONE,
                                                                 FONT_JAMO_NONE,
                                                                 3u,
                                                                 4u,
                                                                 5u,
                                                                 FONT_JAMO_NONE,
                                                                 FONT_JAMO_NONE,
                                                                 FONT_JAMO_NONE,
                                                                 FONT_JAMO_NONE,
                                                                 FONT_JAMO_NONE,
                                                                 FONT_JAMO_NONE,
                                                                 FONT_JAMO_NONE,
                                                                 6u,
                                                                 7u,
                                                                 8u,
                                                                 FONT_JAMO_NONE,
                                                                 9u,
                                                                 10u,
                                                                 11u,
                                                                 12u,
                                                                 13u,
                                                                 14u,
                                                                 15u,
                                                                 16u,
                                                                 17u,
                                                                 18u};
static const unsigned char s_jamo_last[FONT_JAMO_CONSONANTS] = {1u,
                                                                2u,
                                                                3u,
                                                                4u,
                                                                5u,
                                                                6u,
                                                                7u,
                                                                FONT_JAMO_NONE,
                                                                8u,
                                                                9u,
                                                                10u,
                                                                11u,
                                                                12u,
                                                                13u,
                                                                14u,
                                                                15u,
                                                                16u,
                                                                17u,
                                                                FONT_JAMO_NONE,
                                                                18u,
                                                                19u,
                                                                20u,
                                                                21u,
                                                                22u,
                                                                FONT_JAMO_NONE,
                                                                23u,
                                                                24u,
                                                                25u,
                                                                26u,
                                                                27u};

// the parts of the jamo of a syllable in the state: the first consonant, the vowel in two and the last in two
#define FONT_JAMO_L 0u
#define FONT_JAMO_V1 1u
#define FONT_JAMO_V2 2u
#define FONT_JAMO_T1 3u
#define FONT_JAMO_T2 4u

typedef struct
{
    FontInputState *state;
    const char *bytes;
    unsigned int length;
    unsigned int first;
    unsigned int second;
    unsigned int code;
    char *dst;
    unsigned long long *length_out;
    unsigned long long capacity;
    const FontInputSource *source;
    unsigned long long from;
    unsigned long long *got;
    int final;
} InputCtx;

// The bytes of the dictionary from its byte `from` read into `dst`, FONT_INPUT_LINE of them at most, their count into
// `got`. A read past the end gives fewer. The answer is 1, or 0 where the file does not read
EMBED_INLINE int input_read(const InputCtx *args)
{
    const FontInputSource *const source = args->source;
    if (source->bytes == NULL)
    {
        return platform_file_read_at(source->path, args->from, args->dst, FONT_INPUT_LINE, args->got);
    }
    const unsigned long long rest = (args->from < source->size) ? (source->size - args->from) : 0ULL;
    *args->got = (rest < FONT_INPUT_LINE) ? rest : FONT_INPUT_LINE;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->dst, .src = source->bytes + args->from, .bytes = *args->got);
    return 1;
}

EMBED_INLINE const FontInput *input_of(const FontInputState *state)
{
    return &state->program->input[state->input];
}

// The place among the input's keys of the first key whose bytes are not before `bytes`, `length` of them. The keys
// fill FONT_PROGRAM_KEYS bytes with 0 after their end. Thus a key comes before every longer key that begins with it
EMBED_INLINE unsigned int input_key_lower(const InputCtx *args)
{
    const FontInput *const input = input_of(args->state);
    const FontKey *const keys = &args->state->program->key[input->key_first];
    char sought[FONT_PROGRAM_KEYS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sought, .val = 0, .bytes = sizeof(sought));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sought, .src = args->bytes, .bytes = args->length);
    unsigned int low = 0u;
    unsigned int high = input->keys;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = EMBED_CALL(memor.cmp, MemoriaCfg, .src = keys[middle].keys, .other = sought,
                                      .bytes = FONT_PROGRAM_KEYS) < 0;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

// The key of the bytes `bytes`, `length` of them, or NULL where the input has none. A run of more bytes than a key
// holds has no key
EMBED_INLINE const FontKey *input_key_exact(const InputCtx *args)
{
    if ((args->length == 0u) || (args->length >= FONT_PROGRAM_KEYS))
    {
        return NULL;
    }
    const FontInput *const input = input_of(args->state);
    const unsigned int at =
        EMBED_CALL(input_key_lower, InputCtx, .state = args->state, .bytes = args->bytes, .length = args->length);
    const FontKey *const key = &args->state->program->key[input->key_first + at];
    return ((at < input->keys) && (key->keys[args->length] == '\0') &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = key->keys, .other = args->bytes, .bytes = args->length) == 0))
               ? key
               : NULL;
}

// 1 where a key longer than `length` bytes begins with the bytes `bytes`. The first such key comes at the lower place,
// or just after the key of the bytes themselves
EMBED_INLINE int input_key_extends(const InputCtx *args)
{
    if (args->length >= (FONT_PROGRAM_KEYS - 1u))
    {
        return 0;
    }
    const FontInput *const input = input_of(args->state);
    unsigned int at =
        EMBED_CALL(input_key_lower, InputCtx, .state = args->state, .bytes = args->bytes, .length = args->length);
    int extends = 0;
    for (unsigned int step = 0u; !extends && (step < 2u) && (at < input->keys); step += 1u, at += 1u)
    {
        const FontKey *const key = &args->state->program->key[input->key_first + at];
        extends = (key->keys[args->length] != '\0') && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = key->keys,
                                                                   .other = args->bytes, .bytes = args->length) == 0);
    }
    return extends;
}

// the sign that the signs `first` and `second` join into, 0 where the input has no such pair
EMBED_INLINE unsigned int input_pair(const InputCtx *args)
{
    const FontInput *const input = input_of(args->state);
    const FontPair *const pairs = &args->state->program->pair[input->pair_first];
    unsigned int low = 0u;
    unsigned int high = input->pairs;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const FontPair *const pair = &pairs[middle];
        if ((pair->first == args->first) && (pair->second == args->second))
        {
            return pair->joined;
        }
        const int before =
            (pair->first < args->first) || ((pair->first == args->first) && (pair->second < args->second));
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return 0u;
}

// The character `code` put in UTF-8 after the `*length_out` bytes at `dst`, with an end after it. The answer is 1, or 0
// where it does not fit in `capacity` bytes with its end, and nothing changes
EMBED_INLINE int input_put(const InputCtx *args)
{
    const unsigned int code = args->code;
    const unsigned long long bytes =
        (code < 0x80u) ? 1ULL : ((code < 0x800u) ? 2ULL : ((code < 0x10000u) ? 3ULL : 4ULL));
    const unsigned long long at = *args->length_out;
    if ((at + bytes + 1ULL) > args->capacity)
    {
        return 0;
    }
    // each byte of UTF-8 holds 6 bits of the character at most, after the bits of its lead
    unsigned char *const out = (unsigned char *)args->dst + at;
    static const unsigned char s_lead[5] = {0x00u, 0x00u, 0xC0u, 0xE0u, 0xF0u};
    unsigned int rest = code;
    for (unsigned long long place = bytes - 1ULL; place > 0ULL; place -= 1ULL)
    {
        out[place] = (unsigned char)(0x80u | (rest & 0x3Fu));
        rest >>= 6u;
    }
    out[0] = (unsigned char)((bytes == 1ULL) ? rest : (s_lead[bytes] | rest));
    out[bytes] = 0u;
    *args->length_out = at + bytes;
    return 1;
}

// The keys typed turned into signs, put in UTF-8 at `dst`, `capacity` bytes with the end. A run of keys that begins a
// longer key waits, unless the turn is `final`. Each run takes the longest key that it begins with, and a byte with no
// key stays itself. The answer is the count of keys that wait at the end, or FONT_INPUT_RAW where the text passes its
// bound
EMBED_INLINE unsigned int input_turned(const InputCtx *args)
{
    FontInputState *const state = args->state;
    *args->length_out = 0ULL;
    args->dst[0] = '\0';
    unsigned int at = 0u;
    while (at < state->raw_length)
    {
        const unsigned int rest = state->raw_length - at;
        if (!args->final &&
            EMBED_CALL(input_key_extends, InputCtx, .state = state, .bytes = state->raw + at, .length = rest))
        {
            return rest;
        }
        const FontKey *key = NULL;
        unsigned int length = (rest < (FONT_PROGRAM_KEYS - 1u)) ? rest : (FONT_PROGRAM_KEYS - 1u);
        while ((key == NULL) && (length > 0u))
        {
            key = EMBED_CALL(input_key_exact, InputCtx, .state = state, .bytes = state->raw + at, .length = length);
            length -= (key == NULL) ? 1u : 0u;
        }
        int fit = 1;
        if (key == NULL)
        {
            // a typed key is a printable byte of ASCII, a character of its own
            fit = EMBED_CALL(input_put, InputCtx, .code = (unsigned char)state->raw[at], .dst = args->dst,
                             .length_out = args->length_out, .capacity = args->capacity);
            length = 1u;
        }
        for (unsigned int sign = 0u; fit && (key != NULL) && (sign < key->codes); sign += 1u)
        {
            fit = EMBED_CALL(input_put, InputCtx, .code = key->code[sign], .dst = args->dst,
                             .length_out = args->length_out, .capacity = args->capacity);
        }
        if (!fit)
        {
            return FONT_INPUT_RAW;
        }
        at += length;
    }
    return 0u;
}

// The syllable of the jamo of the state, put in UTF-8 at `dst`. A first consonant and a vowel make a syllable, with
// the last consonant where there is one. A jamo alone stays itself
EMBED_INLINE void input_syllable(const InputCtx *args)
{
    FontInputState *const state = args->state;
    const unsigned int *const jamo = state->jamo;
    *args->length_out = 0ULL;
    args->dst[0] = '\0';
    const unsigned int vowel = (jamo[FONT_JAMO_V2] != 0u)
                                   ? EMBED_CALL(input_pair, InputCtx, .state = state, .first = jamo[FONT_JAMO_V1],
                                                .second = jamo[FONT_JAMO_V2])
                                   : jamo[FONT_JAMO_V1];
    const unsigned int last = (jamo[FONT_JAMO_T2] != 0u)
                                  ? EMBED_CALL(input_pair, InputCtx, .state = state, .first = jamo[FONT_JAMO_T1],
                                               .second = jamo[FONT_JAMO_T2])
                                  : jamo[FONT_JAMO_T1];
    unsigned int code = (jamo[FONT_JAMO_L] != 0u) ? jamo[FONT_JAMO_L] : vowel;
    if ((jamo[FONT_JAMO_L] != 0u) && (vowel != 0u))
    {
        // the jamo of a syllable are compatibility jamo, each in its range, as the key statements give them
        const unsigned int first = s_jamo_first[jamo[FONT_JAMO_L] - FONT_JAMO_CONSONANT];
        const unsigned int final = (last != 0u) ? s_jamo_last[last - FONT_JAMO_CONSONANT] : 0u;
        code = FONT_HANGUL_FIRST + (((first * FONT_HANGUL_VOWELS) + (vowel - FONT_JAMO_VOWEL)) * FONT_HANGUL_LASTS) +
               final;
    }
    if (code != 0u)
    {
        (void)EMBED_CALL(input_put, InputCtx, .code = code, .dst = args->dst, .length_out = args->length_out,
                         .capacity = args->capacity);
    }
}

// the candidates of the state let go
EMBED_INLINE void input_unlisted(FontInputState *state)
{
    state->items = 0u;
    state->page = 0u;
    state->selected = 0u;
}

// The line of the code `bytes`, `length` of them, read from the dictionary `source` into the state's line. Its
// candidates go into the state. The answer is 1 where the dictionary has the line, and 0 where it has none, or where
// the line passes its bound or holds more candidates than the state does
EMBED_INLINE int input_looked_up(const InputCtx *args)
{
    FontInputState *const state = args->state;
    const FontInputSource *const source = args->source;
    input_unlisted(state);
    unsigned long long size = (source != NULL) ? source->size : 0ULL;
    if ((source == NULL) || (args->length == 0u) ||
        ((source->bytes == NULL) && ((source->path == NULL) || !platform_file_size(source->path, &size))))
    {
        return 0;
    }
    char *const line = state->line;
    unsigned long long low = 0ULL;
    unsigned long long high = size;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        unsigned long long start = middle;
        unsigned long long got = 0ULL;
        if (middle != 0ULL)
        {
            // the line before the middle ends at the first newline from the byte before the middle
            if (!EMBED_CALL(input_read, InputCtx, .source = source, .from = middle - 1ULL, .dst = line, .got = &got))
            {
                return 0;
            }
            const char *const newline = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = got, .byte = '\n');
            // the newline, where found, lies inside the bytes read
            start = (newline != NULL) ? (middle + (unsigned long long)(newline - line)) : high;
        }
        if (start >= high)
        {
            high = middle;
            continue;
        }
        if (!EMBED_CALL(input_read, InputCtx, .source = source, .from = start, .dst = line, .got = &got))
        {
            return 0;
        }
        const char *const newline = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = got, .byte = '\n');
        const char *const tab = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = got, .byte = '\t');
        if ((newline == NULL) || (tab == NULL) || (tab > newline))
        {
            return 0;
        }
        // the tab and the newline lie inside the line read, which is below FONT_INPUT_LINE bytes
        const unsigned int code = (unsigned int)(tab - line);
        const unsigned int end = (unsigned int)(newline - line);
        const unsigned int common = (code < args->length) ? code : args->length;
        int order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = args->bytes, .bytes = common);
        order = (order != 0) ? order : ((code > args->length) - (code < args->length));
        if (order < 0)
        {
            low = start + end + 1ULL;
        }
        else if (order > 0)
        {
            high = middle;
        }
        else
        {
            unsigned int at = code + 1u;
            while (at < end)
            {
                const char *const space =
                    EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line + at, .cap = end - at, .byte = ' ');
                // the space, where found, lies inside the line
                const unsigned int stop = (space != NULL) ? (unsigned int)(space - line) : end;
                if (state->items == FONT_INPUT_ITEMS)
                {
                    input_unlisted(state);
                    return 0;
                }
                // a place in a line is below FONT_INPUT_LINE, inside an unsigned short
                state->item[state->items] = (unsigned short)at;
                state->item_length[state->items] = (unsigned short)(stop - at);
                state->items += (stop > at) ? 1u : 0u;
                at = stop + 1u;
            }
            return state->items != 0u;
        }
    }
    return 0;
}

// The composition of the state made again from its keys or its jamo, and the candidates of a dictionary looked up. The
// answer holds the bits of what changed, or 0 where the composition passes its bound
EMBED_INLINE unsigned int input_composed(const InputCtx *args)
{
    FontInputState *const state = args->state;
    const FontInput *const input = input_of(state);
    const unsigned int listed = state->items;
    if (input->hangul)
    {
        EMBED_CALL(input_syllable, InputCtx, .state = state, .dst = state->compose,
                   .length_out = &state->compose_length, .capacity = FONT_INPUT_TEXT);
        return FONT_INPUT_COMPOSED;
    }
    const unsigned int waiting =
        EMBED_CALL(input_turned, InputCtx, .state = state, .dst = state->compose, .length_out = &state->compose_length,
                   .capacity = FONT_INPUT_TEXT, .final = input->dictionary[0] != '\0');
    if (waiting == FONT_INPUT_RAW)
    {
        return 0u;
    }
    if (input->dictionary[0] != '\0')
    {
        // the composition is below FONT_INPUT_TEXT bytes, inside an unsigned int
        (void)EMBED_CALL(input_looked_up, InputCtx, .state = state, .bytes = state->compose,
                         .length = (unsigned int)state->compose_length, .source = args->source);
        return FONT_INPUT_COMPOSED | (((listed != 0u) || (state->items != 0u)) ? FONT_INPUT_LISTED : 0u);
    }
    // An input with neither commits each sign as soon as no longer key waits for it. The turn stops at the keys that
    // wait, and thus its text is the commit. The keys that wait stay, and they show as the composition
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = state->commit, .src = state->compose,
               .bytes = state->compose_length + 1ULL);
    state->commit_length = state->compose_length;
    const unsigned int from = state->raw_length - waiting;
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = state->raw, .src = state->raw + from, .bytes = waiting);
    state->raw_length = waiting;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = state->compose, .src = state->raw, .bytes = waiting);
    state->compose[waiting] = '\0';
    state->compose_length = waiting;
    return FONT_INPUT_COMPOSED | ((state->commit_length != 0ULL) ? FONT_INPUT_COMMITTED : 0u);
}

// The composition put into the text to commit, and the state let go. The commit is the text of the composition. A
// dictionary input commits its keys turned whole
EMBED_INLINE unsigned int input_flushed(const InputCtx *args)
{
    FontInputState *const state = args->state;
    const FontInput *const input = input_of(state);
    if (input->hangul)
    {
        EMBED_CALL(input_syllable, InputCtx, .state = state, .dst = state->commit, .length_out = &state->commit_length,
                   .capacity = FONT_INPUT_TEXT);
    }
    else
    {
        (void)EMBED_CALL(input_turned, InputCtx, .state = state, .dst = state->commit,
                         .length_out = &state->commit_length, .capacity = FONT_INPUT_TEXT, .final = 1);
    }
    const unsigned int listed = (state->items != 0u) ? FONT_INPUT_LISTED : 0u;
    state->raw_length = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = state->jamo, .val = 0, .bytes = sizeof(state->jamo));
    state->compose_length = 0ULL;
    state->compose[0] = '\0';
    input_unlisted(state);
    return ((state->commit_length != 0ULL) ? FONT_INPUT_COMMITTED : 0u) | FONT_INPUT_COMPOSED | listed;
}

// 1 where the state holds a composition
EMBED_INLINE int input_composing(const FontInputState *state)
{
    return (state->raw_length != 0u) || (state->jamo[FONT_JAMO_L] != 0u) || (state->jamo[FONT_JAMO_V1] != 0u);
}

// The jamo `code` given to the syllable of the state. A consonant takes the first place, then the last place, and
// joins a last consonant by a pair. A vowel takes the vowel place and joins a vowel by a pair. A vowel after a last
// consonant takes that consonant as the first of the next syllable. A jamo that the syllable cannot take commits the
// syllable and begins the next. The answer holds the bits of what changed
EMBED_INLINE unsigned int input_jamo(const InputCtx *args)
{
    FontInputState *const state = args->state;
    unsigned int *const jamo = state->jamo;
    const unsigned int code = args->code;
    const int consonant = (code >= FONT_JAMO_CONSONANT) && (code < (FONT_JAMO_CONSONANT + FONT_JAMO_CONSONANTS));
    unsigned int changed = 0u;
    if (consonant)
    {
        const unsigned int place = code - FONT_JAMO_CONSONANT;
        unsigned int last = 0u;
        if ((jamo[FONT_JAMO_L] != 0u) && (jamo[FONT_JAMO_V1] != 0u) && (jamo[FONT_JAMO_T1] != 0u) &&
            (jamo[FONT_JAMO_T2] == 0u))
        {
            last = EMBED_CALL(input_pair, InputCtx, .state = state, .first = jamo[FONT_JAMO_T1], .second = code);
            last = ((last >= FONT_JAMO_CONSONANT) && (last < (FONT_JAMO_CONSONANT + FONT_JAMO_CONSONANTS)) &&
                    (s_jamo_last[last - FONT_JAMO_CONSONANT] != FONT_JAMO_NONE))
                       ? last
                       : 0u;
        }
        if ((jamo[FONT_JAMO_L] == 0u) && (jamo[FONT_JAMO_V1] == 0u))
        {
            jamo[FONT_JAMO_L] = code;
        }
        else if ((jamo[FONT_JAMO_L] != 0u) && (jamo[FONT_JAMO_V1] != 0u) && (jamo[FONT_JAMO_T1] == 0u) &&
                 (s_jamo_last[place] != FONT_JAMO_NONE))
        {
            jamo[FONT_JAMO_T1] = code;
        }
        else if (last != 0u)
        {
            jamo[FONT_JAMO_T2] = code;
        }
        else
        {
            changed = EMBED_CALL(input_flushed, InputCtx, .state = state);
            jamo[FONT_JAMO_L] = code;
        }
        return changed | FONT_INPUT_COMPOSED;
    }
    if (jamo[FONT_JAMO_T1] != 0u)
    {
        const unsigned int part = (jamo[FONT_JAMO_T2] != 0u) ? FONT_JAMO_T2 : FONT_JAMO_T1;
        const unsigned int carried = jamo[part];
        jamo[part] = 0u;
        changed = EMBED_CALL(input_flushed, InputCtx, .state = state);
        jamo[FONT_JAMO_L] = carried;
        jamo[FONT_JAMO_V1] = code;
        return changed | FONT_INPUT_COMPOSED;
    }
    if (jamo[FONT_JAMO_V1] == 0u)
    {
        jamo[FONT_JAMO_V1] = code;
    }
    else if ((jamo[FONT_JAMO_V2] == 0u) &&
             (EMBED_CALL(input_pair, InputCtx, .state = state, .first = jamo[FONT_JAMO_V1], .second = code) != 0u))
    {
        jamo[FONT_JAMO_V2] = code;
    }
    else
    {
        changed = EMBED_CALL(input_flushed, InputCtx, .state = state);
        jamo[FONT_JAMO_V1] = code;
    }
    return changed | FONT_INPUT_COMPOSED;
}

void font_input_begin(const FontInputCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->state, .val = 0, .bytes = sizeof(*args->state));
    args->state->program = args->program;
    args->state->input = args->input;
}

unsigned int font_input_items(const FontInputCfg *args)
{
    const FontInputState *const state = args->state_read;
    const unsigned int first = state->page * FONT_INPUT_PAGE;
    const unsigned int rest = (state->items > first) ? (state->items - first) : 0u;
    return (rest < FONT_INPUT_PAGE) ? rest : FONT_INPUT_PAGE;
}

void font_input_item(const FontInputCfg *args)
{
    const FontInputState *const state = args->state_read;
    const unsigned int at = (state->page * FONT_INPUT_PAGE) + args->at;
    *args->text_out = state->line + state->item[at];
    *args->length_out = state->item_length[at];
}

// The candidate `at` of the page put into the text to commit, and the state let go
EMBED_INLINE unsigned int input_chosen(const FontInputCfg *args)
{
    FontInputState *const state = args->state;
    const char *text = NULL;
    unsigned long long length = 0ULL;
    font_input_item(&(FontInputCfg){.state_read = state, .at = args->at, .text_out = &text, .length_out = &length});
    // a candidate lies in a line below FONT_INPUT_LINE bytes, and a commit holds FONT_INPUT_TEXT
    if (length >= FONT_INPUT_TEXT)
    {
        return FONT_INPUT_TAKEN;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = state->commit, .src = text, .bytes = length);
    state->commit[length] = '\0';
    state->commit_length = length;
    state->raw_length = 0u;
    state->compose_length = 0ULL;
    state->compose[0] = '\0';
    input_unlisted(state);
    return FONT_INPUT_TAKEN | FONT_INPUT_COMMITTED | FONT_INPUT_COMPOSED | FONT_INPUT_LISTED;
}

// A key that moves in the candidates: up and down by one, and the page keys by a page. A move past the page shows the
// page next to it. The answer holds the bits of what changed
EMBED_INLINE unsigned int input_moved(const FontInputCfg *args)
{
    FontInputState *const state = args->state;
    const unsigned int pages = (state->items + FONT_INPUT_PAGE - 1u) / FONT_INPUT_PAGE;
    const unsigned int place = (state->page * FONT_INPUT_PAGE) + state->selected;
    unsigned int next = place;
    if (args->kind == FONT_INPUT_UP)
    {
        next = (place > 0u) ? (place - 1u) : place;
    }
    else if (args->kind == FONT_INPUT_DOWN)
    {
        next = ((place + 1u) < state->items) ? (place + 1u) : place;
    }
    else if (args->kind == FONT_INPUT_PAGE_UP)
    {
        next = (state->page > 0u) ? ((state->page - 1u) * FONT_INPUT_PAGE) : place;
    }
    else
    {
        next = ((state->page + 1u) < pages) ? ((state->page + 1u) * FONT_INPUT_PAGE) : place;
    }
    const unsigned int page = next / FONT_INPUT_PAGE;
    const unsigned int changed = (page != state->page) ? FONT_INPUT_LISTED : 0u;
    state->page = page;
    state->selected = next % FONT_INPUT_PAGE;
    return FONT_INPUT_TAKEN | changed | ((next != place) ? FONT_INPUT_SELECTED : 0u);
}

// A typed key: a digit of the page takes its candidate. A key of the input goes on the keys typed, and a byte that no
// key begins with commits the composition and goes to the view
EMBED_INLINE unsigned int input_typed(const FontInputCfg *args)
{
    FontInputState *const state = args->state;
    const FontInput *const input = input_of(state);
    const char byte = args->byte;
    const unsigned int shown = font_input_items(&(FontInputCfg){.state_read = state});
    if ((byte >= '1') && (byte <= '9') && ((unsigned int)(byte - '1') < shown))
    {
        // the digit is 1 to 9, a place on the page from 0
        return EMBED_CALL(input_chosen, FontInputCfg, .state = state, .at = (unsigned int)(byte - '1'));
    }
    if (input->hangul)
    {
        const FontKey *const key = EMBED_CALL(input_key_exact, InputCtx, .state = state, .bytes = &byte, .length = 1u);
        const int jamo = (key != NULL) && (key->codes == 1u) && (key->code[0] >= FONT_JAMO_CONSONANT) &&
                         (key->code[0] < (FONT_JAMO_VOWEL + FONT_JAMO_VOWELS));
        if (!jamo)
        {
            return input_composing(state) ? EMBED_CALL(input_flushed, InputCtx, .state = state) : 0u;
        }
        const unsigned int changed = EMBED_CALL(input_jamo, InputCtx, .state = state, .code = key->code[0]);
        return FONT_INPUT_TAKEN | changed |
               EMBED_CALL(input_composed, InputCtx, .state = state, .source = args->source);
    }
    // a byte begins a code where the input has a key that begins with it, or where it has no keys and the byte is a
    // small letter
    const int begins =
        (input->keys == 0u)
            ? ((byte >= 'a') && (byte <= 'z')) || (input_composing(state) && (byte == '\''))
            : (EMBED_CALL(input_key_extends, InputCtx, .state = state, .bytes = &byte, .length = 1u) ||
               (EMBED_CALL(input_key_exact, InputCtx, .state = state, .bytes = &byte, .length = 1u) != NULL) ||
               input_composing(state));
    if (!begins)
    {
        return input_composing(state) ? EMBED_CALL(input_flushed, InputCtx, .state = state) : 0u;
    }
    if ((state->raw_length + 1u) >= FONT_INPUT_RAW)
    {
        return FONT_INPUT_TAKEN;
    }
    state->raw[state->raw_length] = byte;
    state->raw_length += 1u;
    const unsigned int changed = EMBED_CALL(input_composed, InputCtx, .state = state, .source = args->source);
    if (changed == 0u)
    {
        state->raw_length -= 1u;
        (void)EMBED_CALL(input_composed, InputCtx, .state = state, .source = args->source);
        return FONT_INPUT_TAKEN;
    }
    return FONT_INPUT_TAKEN | changed;
}

// Back takes away the last key typed, or the last jamo, and a composition left empty lets the list go
EMBED_INLINE unsigned int input_backed(const FontInputCfg *args)
{
    FontInputState *const state = args->state;
    if (input_of(state)->hangul)
    {
        static const unsigned int s_parts[5] = {FONT_JAMO_T2, FONT_JAMO_T1, FONT_JAMO_V2, FONT_JAMO_V1, FONT_JAMO_L};
        unsigned int part = 0u;
        while (state->jamo[s_parts[part]] == 0u)
        {
            part += 1u;
        }
        state->jamo[s_parts[part]] = 0u;
    }
    else
    {
        state->raw_length -= 1u;
    }
    if (!input_composing(state))
    {
        return FONT_INPUT_TAKEN | EMBED_CALL(input_flushed, InputCtx, .state = state);
    }
    return FONT_INPUT_TAKEN | EMBED_CALL(input_composed, InputCtx, .state = state, .source = args->source);
}

unsigned int font_input_key(const FontInputCfg *args)
{
    FontInputState *const state = args->state;
    state->commit_length = 0ULL;
    state->commit[0] = '\0';
    if (args->kind == FONT_INPUT_TYPED)
    {
        return EMBED_CALL(input_typed, FontInputCfg, .state = state, .byte = args->byte, .source = args->source);
    }
    if (!input_composing(state))
    {
        return 0u;
    }
    if (args->kind == FONT_INPUT_BACK)
    {
        return EMBED_CALL(input_backed, FontInputCfg, .state = state, .source = args->source);
    }
    if (args->kind == FONT_INPUT_ESCAPE)
    {
        const unsigned int listed = (state->items != 0u) ? FONT_INPUT_LISTED : 0u;
        state->raw_length = 0u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = state->jamo, .val = 0, .bytes = sizeof(state->jamo));
        state->compose_length = 0ULL;
        state->compose[0] = '\0';
        input_unlisted(state);
        return FONT_INPUT_TAKEN | FONT_INPUT_CANCELLED | listed;
    }
    const int listed = font_input_items(&(FontInputCfg){.state_read = state}) != 0u;
    if ((args->kind == FONT_INPUT_SPACE) && listed)
    {
        return EMBED_CALL(input_chosen, FontInputCfg, .state = state, .at = state->selected);
    }
    if (listed && (args->kind >= FONT_INPUT_UP) && (args->kind <= FONT_INPUT_PAGE_DOWN))
    {
        return EMBED_CALL(input_moved, FontInputCfg, .state = state, .kind = args->kind);
    }
    if ((args->kind == FONT_INPUT_LEFT) || (args->kind == FONT_INPUT_RIGHT) ||
        ((args->kind >= FONT_INPUT_UP) && (args->kind <= FONT_INPUT_PAGE_DOWN)))
    {
        return FONT_INPUT_TAKEN;
    }
    // Enter commits the composition as it shows and takes the key. Space with no list commits it and goes to the view
    const unsigned int flushed = EMBED_CALL(input_flushed, InputCtx, .state = state);
    return flushed | ((args->kind == FONT_INPUT_ENTER) ? FONT_INPUT_TAKEN : 0u);
}
