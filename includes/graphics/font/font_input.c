// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_input.c: an input of a font program turns keys into text (font_input.h).
//
// The order of the keys of an input is that of their bytes, and the order of its pairs that of their two signs
// (font_program.c). A binary search finds each.
//
// The caller owns the state, and the state holds every text at a fixed bound. A key that would pass a bound is a
// refusal: the input takes it and changes nothing
#include "font_input.h"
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
// last consonant, from 1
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
    int final;
} InputCtx;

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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sought, .val = 0, .bytes = EMBED_SIZEOF(sought));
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

// The key of the bytes `bytes`, `length` of them, or EMBED_NULL where the input has none. A run of more bytes than a
// key holds has no key
EMBED_INLINE const FontKey *input_key_exact(const InputCtx *args)
{
    if ((args->length == 0u) || (args->length >= FONT_PROGRAM_KEYS))
    {
        return EMBED_NULL;
    }
    const FontInput *const input = input_of(args->state);
    const unsigned int at =
        EMBED_CALL(input_key_lower, InputCtx, .state = args->state, .bytes = args->bytes, .length = args->length);
    const FontKey *const key = &args->state->program->key[input->key_first + at];
    return ((at < input->keys) && (key->keys[args->length] == '\0') &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = key->keys, .other = args->bytes, .bytes = args->length) == 0))
               ? key
               : EMBED_NULL;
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
        const FontKey *key = EMBED_NULL;
        unsigned int length = (rest < (FONT_PROGRAM_KEYS - 1u)) ? rest : (FONT_PROGRAM_KEYS - 1u);
        while ((key == EMBED_NULL) && (length > 0u))
        {
            key = EMBED_CALL(input_key_exact, InputCtx, .state = state, .bytes = state->raw + at, .length = length);
            length -= (key == EMBED_NULL) ? 1u : 0u;
        }
        int fit = 1;
        if (key == EMBED_NULL)
        {
            // a typed key is a printable byte of ASCII, a character of its own
            fit = EMBED_CALL(input_put, InputCtx, .code = (unsigned char)state->raw[at], .dst = args->dst,
                             .length_out = args->length_out, .capacity = args->capacity);
            length = 1u;
        }
        for (unsigned int sign = 0u; fit && (key != EMBED_NULL) && (sign < key->codes); sign += 1u)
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

// The composition of the state made again from its keys or its jamo. The answer holds the bits of what changed, or 0
// where the composition passes its bound
EMBED_INLINE unsigned int input_composed(const InputCtx *args)
{
    FontInputState *const state = args->state;
    const FontInput *const input = input_of(state);
    if (input->hangul)
    {
        EMBED_CALL(input_syllable, InputCtx, .state = state, .dst = state->compose,
                   .length_out = &state->compose_length, .capacity = FONT_INPUT_TEXT);
        return FONT_INPUT_COMPOSED;
    }
    const unsigned int waiting =
        EMBED_CALL(input_turned, InputCtx, .state = state, .dst = state->compose, .length_out = &state->compose_length,
                   .capacity = FONT_INPUT_TEXT, .final = 0);
    if (waiting == FONT_INPUT_RAW)
    {
        return 0u;
    }
    // The input commits each sign as soon as no longer key waits for it. The turn stops at the keys that wait, and
    // thus its text is the commit. The keys that wait stay, and they show as the composition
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

// The composition put into the text to commit, and the state let go. The commit is the text of the composition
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
    state->raw_length = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = state->jamo, .val = 0, .bytes = EMBED_SIZEOF(state->jamo));
    state->compose_length = 0ULL;
    state->compose[0] = '\0';
    return ((state->commit_length != 0ULL) ? FONT_INPUT_COMMITTED : 0u) | FONT_INPUT_COMPOSED;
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->state, .val = 0, .bytes = EMBED_SIZEOF(*args->state));
    args->state->program = args->program;
    args->state->input = args->input;
}

// A typed key. A key of the input goes on the keys typed. A byte that no key begins with commits the composition
// and goes to the view
EMBED_INLINE unsigned int input_typed(const FontInputCfg *args)
{
    FontInputState *const state = args->state;
    const FontInput *const input = input_of(state);
    const char byte = args->byte;
    if (input->hangul)
    {
        const FontKey *const key = EMBED_CALL(input_key_exact, InputCtx, .state = state, .bytes = &byte, .length = 1u);
        const int jamo = (key != EMBED_NULL) && (key->codes == 1u) && (key->code[0] >= FONT_JAMO_CONSONANT) &&
                         (key->code[0] < (FONT_JAMO_VOWEL + FONT_JAMO_VOWELS));
        if (!jamo)
        {
            return input_composing(state) ? EMBED_CALL(input_flushed, InputCtx, .state = state) : 0u;
        }
        const unsigned int changed = EMBED_CALL(input_jamo, InputCtx, .state = state, .code = key->code[0]);
        return FONT_INPUT_TAKEN | changed | EMBED_CALL(input_composed, InputCtx, .state = state);
    }
    // a byte goes on the keys typed where the input has a key that begins with it, or where a composition waits
    const int begins =
        EMBED_CALL(input_key_extends, InputCtx, .state = state, .bytes = &byte, .length = 1u) ||
        (EMBED_CALL(input_key_exact, InputCtx, .state = state, .bytes = &byte, .length = 1u) != EMBED_NULL) ||
        input_composing(state);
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
    const unsigned int changed = EMBED_CALL(input_composed, InputCtx, .state = state);
    if (changed == 0u)
    {
        state->raw_length -= 1u;
        (void)EMBED_CALL(input_composed, InputCtx, .state = state);
        return FONT_INPUT_TAKEN;
    }
    return FONT_INPUT_TAKEN | changed;
}

// Back takes away the last key typed, or the last jamo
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
    return FONT_INPUT_TAKEN | EMBED_CALL(input_composed, InputCtx, .state = state);
}

unsigned int font_input_key(const FontInputCfg *args)
{
    FontInputState *const state = args->state;
    state->commit_length = 0ULL;
    state->commit[0] = '\0';
    if (args->kind == FONT_INPUT_TYPED)
    {
        return EMBED_CALL(input_typed, FontInputCfg, .state = state, .byte = args->byte);
    }
    if (!input_composing(state))
    {
        return 0u;
    }
    if (args->kind == FONT_INPUT_BACK)
    {
        return EMBED_CALL(input_backed, FontInputCfg, .state = state);
    }
    if (args->kind == FONT_INPUT_ESCAPE)
    {
        state->raw_length = 0u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = state->jamo, .val = 0, .bytes = EMBED_SIZEOF(state->jamo));
        state->compose_length = 0ULL;
        state->compose[0] = '\0';
        return FONT_INPUT_TAKEN | FONT_INPUT_CANCELLED;
    }
    if ((args->kind == FONT_INPUT_LEFT) || (args->kind == FONT_INPUT_RIGHT) ||
        ((args->kind >= FONT_INPUT_UP) && (args->kind <= FONT_INPUT_PAGE_DOWN)))
    {
        return FONT_INPUT_TAKEN;
    }
    // Enter commits the composition as it shows and takes the key. Space commits it and goes to the view
    const unsigned int flushed = EMBED_CALL(input_flushed, InputCtx, .state = state);
    return flushed | ((args->kind == FONT_INPUT_ENTER) ? FONT_INPUT_TAKEN : 0u);
}
