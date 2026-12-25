// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// utf8.h: a text of UTF-8 read character by character, and walked by a set of bytes. It gives the character at a place
// and the one before a place, each with its bytes. Where the bytes at a place are no well-formed character of RFC 3629,
// the read gives the place's one byte as its value. It gives the bytes of the well-formed character at a place, 0
// where none is there.
//
// It gives the first place from a place whose byte a set holds or does not hold. That walk reads the widest lane that
// the build has, then a word. It gives the place past the last such byte before a place, a word at a time (utf8.c)
#ifndef UTF8_H
#define UTF8_H
#include "embed_dispatch_layout.h"
#include "embed_lane.h"

typedef struct Utf8AtCfg Utf8AtCfg;
typedef struct Utf8EndCfg Utf8EndCfg;
typedef struct Utf8SetCfg Utf8SetCfg;
typedef struct Utf8SetFillCfg Utf8SetFillCfg;
typedef struct Utf8WordCfg Utf8WordCfg;

// the max bytes of a set a walk tests for
#define UTF8_SET_MAX 16u

// A set's bytes each filled across a word, and across the target's lane
typedef struct
{
    unsigned int count;
    embed_word word_text[UTF8_SET_MAX];
    embed_lane lane_at[UTF8_SET_MAX];
} Utf8Set;

// The character at `at` of `size` bytes of `text`, and the bytes it takes into `length`. The value is always a Unicode
// scalar value where `length` is past 1. Where utf8_whole finds no well-formed character at `at`, the value is the
// byte at `at` and `length` is 1. Thus a value from 0x80 to 0xff with `length` 1 is a byte, and the caller that must
// tell it from U+0080 to U+00FF asks utf8_whole.
//
// Then the character that ends before `end`, and the bytes it takes, read the same way. At an `end` of 0, no byte comes
// before it: the value is 0, and `length` is 0
unsigned int utf8_character(const Utf8AtCfg *args);
unsigned int utf8_character_before(const Utf8EndCfg *args);
// the bytes of the character at `at` of `size` bytes of `text`, 0 where they are no well-formed character of RFC 3629.
// A byte that leads none fails, and so does a character that `size` cuts or a byte that does not continue it. A
// surrogate fails, and so do a code point past U+10FFFF and a form longer than its shortest. The read of a character
// takes those as a byte of their own. This call leaves `length` unread
unsigned long long utf8_whole(const Utf8AtCfg *args);
// the first place from `at` below `size` whose byte the set `set` holds, `size` where none is; the first whose byte it
// does not hold. The place past the last byte before `at` the set holds, and the place past the last it does not hold,
// 0 where none is. A set is a zero-ended string of at max UTF8_SET_MAX bytes. Thus it cannot hold the byte 0x00. A walk
// is for delimiters of text, and not for any set of binary bytes. No walk reads a byte past the bounds that the caller
// gives
unsigned long long utf8_to_any(const Utf8SetCfg *args);
unsigned long long utf8_end_any(const Utf8SetCfg *args);
unsigned long long utf8_back_any(const Utf8SetCfg *args);
unsigned long long utf8_back_end(const Utf8SetCfg *args);
// `set`'s bytes filled across the words and lanes of `filled_out`; and the lanes of the word `loaded` that `filled`
// holds, for a walk of the caller's own
void utf8_set_fill(const Utf8SetFillCfg *args);
embed_word utf8_word_in(const Utf8WordCfg *args);

struct Utf8AtCfg
{
    const char *text;
    unsigned long long at;
    unsigned long long size;
    unsigned long long *length;
};

struct Utf8EndCfg
{
    const char *text;
    unsigned long long end;
    unsigned long long *length;
};

struct Utf8SetCfg
{
    const char *text;
    unsigned long long at;
    unsigned long long size;
    const char *set;
};

struct Utf8SetFillCfg
{
    Utf8Set *filled_out;
    const char *set;
};

struct Utf8WordCfg
{
    embed_word loaded;
    const Utf8Set *filled;
};

typedef struct
{
    unsigned int (*character)(const Utf8AtCfg *args);
    unsigned long long (*whole)(const Utf8AtCfg *args);
} Utf8AtNs;
EMBED_TABLE_LAYOUT(Utf8AtNs, character, whole);
EMBED_TABLE_STORAGE Utf8AtNs utf8_at EMBED_UNUSED = {
    .character = utf8_character,
    .whole = utf8_whole,
};

typedef struct
{
    unsigned int (*character_before)(const Utf8EndCfg *args);
} Utf8EndNs;
EMBED_TABLE_LAYOUT(Utf8EndNs, character_before);
EMBED_TABLE_STORAGE Utf8EndNs utf8_end EMBED_UNUSED = {
    .character_before = utf8_character_before,
};

typedef struct
{
    unsigned long long (*to_any)(const Utf8SetCfg *args);
    unsigned long long (*end_any)(const Utf8SetCfg *args);
    unsigned long long (*back_any)(const Utf8SetCfg *args);
    unsigned long long (*back_end)(const Utf8SetCfg *args);
} Utf8SetNs;
EMBED_TABLE_LAYOUT(Utf8SetNs, to_any, end_any, back_any, back_end);
EMBED_TABLE_STORAGE Utf8SetNs utf8_set EMBED_UNUSED = {
    .to_any = utf8_to_any,
    .end_any = utf8_end_any,
    .back_any = utf8_back_any,
    .back_end = utf8_back_end,
};

typedef struct
{
    void (*fill)(const Utf8SetFillCfg *args);
} Utf8SetFillNs;
EMBED_TABLE_LAYOUT(Utf8SetFillNs, fill);
EMBED_TABLE_STORAGE Utf8SetFillNs utf8_set_fill_table EMBED_UNUSED = {
    .fill = utf8_set_fill,
};

typedef struct
{
    embed_word (*in)(const Utf8WordCfg *args);
} Utf8WordNs;
EMBED_TABLE_LAYOUT(Utf8WordNs, in);
EMBED_TABLE_STORAGE Utf8WordNs utf8_word EMBED_UNUSED = {
    .in = utf8_word_in,
};

#endif
