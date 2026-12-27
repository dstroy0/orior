// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// regexp_characters.c: a character's Unicode properties and its case, as the matcher reads them. ASCII matches exactly.
// Past it, the blocks below match: the Latin, Greek, Cyrillic, Armenian, Georgian and fullwidth cases. Also the
// characters and numbers of the scripts in the tables. A character of a block not listed has no property and no
// other case
#include "regexp.h"

typedef struct
{
    unsigned int first;
    unsigned int last;
    unsigned int offset;
    unsigned int parity;
} RegexpCaseBlock;
// A block whose capitals each have their small character `offset` above. It is every one from `first` to `last`, or
// the even or the odd of them where the cases alternate
enum
{
    REGEXP_CASE_ALL,
    REGEXP_CASE_EVEN,
    REGEXP_CASE_ODD
};

static const RegexpCaseBlock s_case_blocks[] = {
    {'A', 'Z', 32u, REGEXP_CASE_ALL},           {0xc0u, 0xd6u, 32u, REGEXP_CASE_ALL},
    {0xd8u, 0xdeu, 32u, REGEXP_CASE_ALL},       {0x100u, 0x12fu, 1u, REGEXP_CASE_EVEN},
    {0x132u, 0x137u, 1u, REGEXP_CASE_EVEN},     {0x139u, 0x148u, 1u, REGEXP_CASE_ODD},
    {0x14au, 0x177u, 1u, REGEXP_CASE_EVEN},     {0x179u, 0x17eu, 1u, REGEXP_CASE_ODD},
    {0x386u, 0x386u, 38u, REGEXP_CASE_ALL},     {0x388u, 0x38au, 37u, REGEXP_CASE_ALL},
    {0x38cu, 0x38cu, 64u, REGEXP_CASE_ALL},     {0x38eu, 0x38fu, 63u, REGEXP_CASE_ALL},
    {0x391u, 0x3a1u, 32u, REGEXP_CASE_ALL},     {0x3a3u, 0x3abu, 32u, REGEXP_CASE_ALL},
    {0x400u, 0x40fu, 80u, REGEXP_CASE_ALL},     {0x410u, 0x42fu, 32u, REGEXP_CASE_ALL},
    {0x460u, 0x481u, 1u, REGEXP_CASE_EVEN},     {0x48au, 0x4bfu, 1u, REGEXP_CASE_EVEN},
    {0x4d0u, 0x52fu, 1u, REGEXP_CASE_EVEN},     {0x531u, 0x556u, 48u, REGEXP_CASE_ALL},
    {0x10a0u, 0x10c5u, 7264u, REGEXP_CASE_ALL}, {0x1e00u, 0x1e95u, 1u, REGEXP_CASE_EVEN},
    {0x1ea0u, 0x1effu, 1u, REGEXP_CASE_EVEN},   {0x2160u, 0x216fu, 16u, REGEXP_CASE_ALL},
    {0x24b6u, 0x24cfu, 26u, REGEXP_CASE_ALL},   {0xff21u, 0xff3au, 32u, REGEXP_CASE_ALL}};

// The cases no block above covers. First comes a capital and the small character it takes. Then comes a small
// character and the capital it takes, where the two do not go back the same way
static const unsigned int s_lowered[][2] = {{0x178u, 0xffu}, {0x130u, 'i'}};

static const unsigned int s_raised[][2] = {{0xffu, 0x178u}, {0x131u, 'I'}, {0x3c2u, 0x3a3u}, {0xb5u, 0x39cu}};

// the characters past ASCII, then the numbers, each a range of the blocks listed
static const unsigned int s_characters[][2] = {
    {0xaau, 0xaau},     {0xb5u, 0xb5u},     {0xbau, 0xbau},      {0xc0u, 0xd6u},     {0xd8u, 0xf6u},
    {0xf8u, 0x2c1u},    {0x370u, 0x374u},   {0x376u, 0x37du},    {0x37fu, 0x37fu},   {0x386u, 0x386u},
    {0x388u, 0x3ffu},   {0x400u, 0x481u},   {0x48au, 0x52fu},    {0x531u, 0x556u},   {0x561u, 0x587u},
    {0x5d0u, 0x5eau},   {0x620u, 0x64au},   {0x671u, 0x6d3u},    {0x904u, 0x939u},   {0xe01u, 0xe30u},
    {0x10a0u, 0x10ffu}, {0x1100u, 0x11ffu}, {0x1e00u, 0x1fffu},  {0x2160u, 0x2188u}, {0x3041u, 0x3096u},
    {0x30a1u, 0x30fau}, {0x3400u, 0x4dbfu}, {0x4e00u, 0x9fffu},  {0xac00u, 0xd7a3u}, {0xf900u, 0xfaffu},
    {0xff21u, 0xff3au}, {0xff41u, 0xff5au}, {0x20000u, 0x2fa1fu}};

static const unsigned int s_numbers[][2] = {{'0', '9'},         {0xb2u, 0xb3u},    {0xb9u, 0xb9u},   {0xbcu, 0xbeu},
                                            {0x660u, 0x669u},   {0x6f0u, 0x6f9u},  {0x966u, 0x96fu}, {0x2160u, 0x2188u},
                                            {0x2460u, 0x249bu}, {0xff10u, 0xff19u}};

typedef struct
{
    const RegexpCaseBlock *block;
    unsigned int capital;
    const unsigned int (*ranges)[2];
    unsigned int count;
    unsigned int character;
} RegexpLettersCtx;
EMBED_INLINE int regexp_case_contains(const RegexpLettersCtx *args)
{
    if ((args->capital < args->block->first) || (args->capital > args->block->last))
    {
        return 0;
    }
    return (args->block->parity == REGEXP_CASE_ALL) ||
           ((args->capital % 2u) == ((args->block->parity == REGEXP_CASE_EVEN) ? 0u : 1u));
}

unsigned int regexp_lower(const RegexpLetterCfg *args)
{
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_lowered) / EMBED_SIZEOF(s_lowered[0])); at += 1u)
    {
        if (args->character == s_lowered[at][0])
        {
            return s_lowered[at][1];
        }
    }
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_case_blocks) / EMBED_SIZEOF(s_case_blocks[0])); at += 1u)
    {
        if (EMBED_CALL(regexp_case_contains, RegexpLettersCtx, .block = &s_case_blocks[at], .capital = args->character))
        {
            return args->character + s_case_blocks[at].offset;
        }
    }
    return args->character;
}

unsigned int regexp_upper(const RegexpLetterCfg *args)
{
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_raised) / EMBED_SIZEOF(s_raised[0])); at += 1u)
    {
        if (args->character == s_raised[at][0])
        {
            return s_raised[at][1];
        }
    }
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_case_blocks) / EMBED_SIZEOF(s_case_blocks[0])); at += 1u)
    {
        const unsigned int offset = s_case_blocks[at].offset;
        if ((args->character >= offset) && EMBED_CALL(regexp_case_contains, RegexpLettersCtx,
                                                      .block = &s_case_blocks[at], .capital = args->character - offset))
        {
            return args->character - offset;
        }
    }
    return args->character;
}

EMBED_INLINE int regexp_on_range(const RegexpLettersCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if ((args->character >= args->ranges[at][0]) && (args->character <= args->ranges[at][1]))
        {
            return 1;
        }
    }
    return 0;
}

int regexp_property(const RegexpLetterCfg *args)
{
    switch (args->property)
    {
    case REGEXP_CHARACTER:
        return ((args->character >= 'a') && (args->character <= 'z')) ||
               ((args->character >= 'A') && (args->character <= 'Z')) ||
               EMBED_CALL(regexp_on_range, RegexpLettersCtx, .ranges = s_characters,
                          .count = EMBED_SIZEOF(s_characters) / EMBED_SIZEOF(s_characters[0]),
                          .character = args->character);
    case REGEXP_NUMBER:
        return EMBED_CALL(regexp_on_range, RegexpLettersCtx, .ranges = s_numbers,
                          .count = EMBED_SIZEOF(s_numbers) / EMBED_SIZEOF(s_numbers[0]), .character = args->character);
    case REGEXP_UPPER:
        return regexp_character.lower(args) != args->character;
    default:
        // the small characters with no capital: the sharp s, kra, the n after an apostrophe and the ordinal marks
        return (regexp_character.upper(args) != args->character) || (args->character == 0xdfu) ||
               (args->character == 0x138u) || (args->character == 0x149u) || (args->character == 0xaau) ||
               (args->character == 0xbau);
    }
}
