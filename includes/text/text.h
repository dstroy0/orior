// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// text.h: a text of UTF-8, read character by character. Its whitespace as Unicode reads it, a text without it, and a
// text cut into words at it. Also the count of the characters and UTF-16 units of a text (text.c)
#ifndef TEXT_H
#define TEXT_H
#include "../../deps/mmgr/src/verba_scribo/verba_linea.h"
#include "../base/bounds/bounds.h"
#include "embed_dispatch_layout.h"

typedef struct TextSizeAtCfg TextSizeAtCfg;
typedef struct TextSizeCfg TextSizeCfg;
typedef struct TextAtSizeClassesCfg TextAtSizeClassesCfg;
typedef struct TextClassesCfg TextClassesCfg;
typedef struct TextSizeSetCfg TextSizeSetCfg;
typedef struct TextAtSizeFirstCfg TextAtSizeFirstCfg;
typedef struct TextSizeLengthCfg TextSizeLengthCfg;
typedef struct TextSizeFromU64sCfg TextSizeFromU64sCfg;
typedef struct TextAtCfg TextAtCfg;
typedef struct TextAtSizeCfg TextAtSizeCfg;
typedef struct TextOutNameCfg TextOutNameCfg;
typedef struct TextSetCfg TextSetCfg;
typedef struct TextFromCfg TextFromCfg;
typedef struct TextSizeFromCfg TextSizeFromCfg;
typedef struct TextSizeByteCfg TextSizeByteCfg;
typedef struct TextSizeSuffixCfg TextSizeSuffixCfg;
typedef struct TextByteCfg TextByteCfg;
typedef struct TextLengthCfg TextLengthCfg;
typedef struct TextOutCapacityCfg TextOutCapacityCfg;
typedef struct TextSizeOneCfg TextSizeOneCfg;
typedef struct TextSizePrefixCfg TextSizePrefixCfg;
typedef struct TextPathsCfg TextPathsCfg;
typedef struct TextSizeTypeCfg TextSizeTypeCfg;
typedef struct TextCfg TextCfg;

// A line of a text: where it stops, at its "\n" or the end of the text. Where it stops without a "\r" before its
// "\n". Where the next starts, past its "\n" or at the end of the text
typedef struct
{
    unsigned long long stop;
    unsigned long long cut;
    unsigned long long next;
} TextLine;

// the line of `size` bytes of `text` that starts at `at`
TextLine text_line_at(const TextAtCfg *args);
// the character at `at` of `size` bytes of `text` and the bytes it takes into `length`; and the character that ends
// before `end` and the bytes it takes
unsigned int platform_text_character(const TextAtCfg *args);
unsigned int text_character_before(const TextLengthCfg *args);

// whether a character is whitespace, as Unicode reads it. Also whether it is alphabetic, and alphanumeric, as Rust's
// char defines, by the Unicode properties that the regular expressions read
int text_white(const TextCfg *args);
int text_alphabetic(const TextCfg *args);
int text_alphanumeric(const TextCfg *args);

// `size` bytes of `text` with each byte `from` made `to`, and with each capital made small; how many of them are
// `byte`; and whether every one is below 0x80. Each a word at a time
void text_swap(const TextSizeFromCfg *args);
void text_lower(const TextSizeFromCfg *args);
// the small characters of `size` bytes made capitals; and `text` copied into `out`, sized for `capacity`, in lower
// case: its length, the copy ended with a NUL
void text_raise(const TextSizeFromCfg *args);
unsigned long long text_lowered_into(const TextOutCapacityCfg *args);
// `size` bytes with each byte neither of `classes` nor of `set` made `other`
void text_save(const TextSizeCfg *args);
unsigned long long text_text_count(const TextSizeByteCfg *args);
int text_ascii(const TextSizeByteCfg *args);
// the text in `out`: with each byte `from` as `to`, which returns the bytes of the text. With `mark` before each byte
// of `set`, with `with` in the place of each byte of `set`, and with `value` in the place of each `name`
unsigned long long text_append_swap(const TextFromCfg *args);
void text_append_mark(const TextSizeSetCfg *args);
void text_append_replace(const TextSetCfg *args);
void text_append_fill(const TextOutNameCfg *args);
// the text in `out`: `size` bytes of it with `mark` before each byte of `set`, or with each byte of `set` twice. In
// lower case, or with `other` for each byte of neither `classes` nor `set`. `size` bytes of it with each %xx as the
// byte that it writes
void text_append_marked_n(const TextSizeSetCfg *args);
void text_append_double(const TextSetCfg *args);
void text_append_lower(const TextOutNameCfg *args);
void text_append_save(const TextClassesCfg *args);
void text_append_unescaped(const TextSizeSetCfg *args);

// the ASCII whitespace, a set of bytes for the walks below
#define TEXT_WHITE " \t\n\v\f\r"
// the types of byte that a class walk passes over: ASCII characters, decimal digits and the bytes past ASCII. Also the
// capitals, the small characters and the control bytes below the space
#define TEXT_CHARACTERS 1u
#define TEXT_DIGITS 2u
#define TEXT_END_ASCII 4u
#define TEXT_UPPER 8u
#define TEXT_LOWER 16u
#define TEXT_CONTROLS 32u

// the first place from `at` below `size` whose byte the set `set` holds, and whose byte it does not. `size` where there
// is none, and `at` where it is at or past `size`. The place past the last byte before `at` that the set holds, and
// that it does not: 0 where there is none. A set is at max 16 bytes. Each walks the widest lane of the build, then a
// word at a time, and reads no byte past its bounds
unsigned long long text_to_any(const TextAtSizeClassesCfg *args);
unsigned long long text_end_any(const TextAtSizeClassesCfg *args);
unsigned long long text_back_any(const TextAtSizeClassesCfg *args);
unsigned long long text_back_end(const TextAtSizeClassesCfg *args);
// the first place from `at` below `size` whose byte is of `classes` or of the set `set`, `size` where there is none.
// The first place from `at` below `size` whose byte is of neither, `size` where there is none. The place past the last
// such byte before `at`, 0 where there is none. The first place from `at` with `first` and then `second`, `size` where
// there is none. The number that the decimal digits from `at` below `size` write, all ones past 19 digits, with the
// place past them in `end` where it is not EMBED_NULL. Each walks a word at a time
unsigned long long text_to_class(const TextAtSizeClassesCfg *args);
unsigned long long text_end_class(const TextAtSizeClassesCfg *args);
unsigned long long text_back_end_class(const TextAtSizeClassesCfg *args);
unsigned long long text_to_pair(const TextAtSizeFirstCfg *args);
unsigned long long text_text_number(const TextAtSizeCfg *args);
// the byte of `size` bytes of `text` where the UTF-16 unit `at` starts, `size` where the unit is past the text. The
// read goes a word at a time to the word of the unit, and a byte at a time inside it
unsigned long long text_unit_byte(const TextAtSizeCfg *args);
// the number that the hex digits from `at` below `size` write, in either case, all ones past 16 digits. The place past
// them goes into `end` where it is not EMBED_NULL
unsigned long long text_text_hex(const TextAtSizeCfg *args);

// the bytes of `size` bytes of `text` its whitespace at the start takes; and the length of the text with its
// whitespace at the end taken off
unsigned long long text_prefix(const TextSizeFromU64sCfg *args);
unsigned long long text_trimmed_end(const TextSizeByteCfg *args);
// the bounds of `size` bytes of `text` with the whitespace at both ends taken off
void text_trim(const TextSizeFromU64sCfg *args);

// the next word of `size` bytes of `text` from `*at`, a run of characters between whitespace. Its start and its size go
// into `word` and `length`, and `*at` moves past it: 1, or 0 where there is none
int text_word(const TextSizeLengthCfg *args);

// the characters `size` bytes of `text` contain, and the UTF-16 units
unsigned long long text_characters(const TextSizeByteCfg *args);
unsigned long long text_units(const TextSizeByteCfg *args);
// whether `size` bytes are whole UTF-8, each byte at the start or inside of a character. A word of ASCII bytes passes
// in one test, and the call reads a word with a high bit character by character (text.c)
int text_utf8_valid(const TextSizeTypeCfg *args);

// whether `size` bytes of `text` start with `prefix`, and end with `suffix`
int text_text_starts(const TextSizePrefixCfg *args);
int text_text_ends(const TextSizeSuffixCfg *args);

// the first place of `size` bytes of `required` in `length` bytes of `text`: 1 with it into `at`, or 0 where it is not
// there; and the last
int text_find(const TextSizeAtCfg *args);
int text_find_last(const TextSizeAtCfg *args);

// the end of a quoted text that starts at `at` of `size` bytes of `text`, past its closing quote. A text in three
// quotes, """ or ''', runs to the three that close it. A text in one quote runs to the quote that closes it on its
// line, and a backslash takes the byte after it. A text that no quote closes runs to the end of the line, or of the
// bytes. 1 with the end in `end`, or 0 where no quote starts at `at`
int text_quoted_end(const TextAtSizeCfg *args);

// the last place of `byte` in `length` bytes of `text`, or EMBED_NULL where it is not there; and the value of the hex
// digit `byte`, 16 where it is none
const char *text_last(const TextByteCfg *args);
unsigned int text_hex_digit(const TextByteCfg *args);

// the order of the texts `one` and `other`, byte by byte as unsigned through the terminator of `one`. Below 0 where
// `one` comes first, 0 where they are the same, above 0 where `other` comes first
int text_text_order(const TextSizeOneCfg *args);
// `count` paths put in the order text_text_order gives their bytes (text.c)
void text_paths_sort(const TextPathsCfg *args);

// whether the first `size` bytes of `one` and `other` are the same bytes. Whether `size` bytes of `one` are the
// terminated word `other`, with no regard to ASCII case. Whether the text `one` sorts before the text `other`, with no
// regard to ASCII case
int text_text_same(const TextSizeOneCfg *args);
int text_same_folded(const TextSizeOneCfg *args);
int text_before_folded(const TextSizeOneCfg *args);

// the bytes of the text `text` before the first that the text `set` contains, or before its terminator; and the bytes
// at its start that `set` contains
unsigned long long text_upto(const TextSetCfg *args);
unsigned long long text_over(const TextSetCfg *args);

struct TextSizeAtCfg
{
    const char *text;
    unsigned long long size;
    unsigned long long *at_pointer;
    unsigned long long length_value;
    const char *required;
};

struct TextSizeCfg
{
    unsigned long long size;
    char *text_out;
    unsigned int classes;
    const char *set;
    char other;
};

struct TextAtSizeClassesCfg
{
    const char *text;
    unsigned long long at;
    unsigned long long size;
    unsigned int classes;
    const char *set;
};

struct TextClassesCfg
{
    const char *text;
    unsigned int classes;
    const char *set;
    char other;
    VerbaLinea *out;
};

struct TextSizeSetCfg
{
    const char *text;
    unsigned long long size;
    const char *set;
    VerbaLinea *out;
    char mark;
};

struct TextAtSizeFirstCfg
{
    const char *text;
    unsigned long long at;
    unsigned long long size;
    char first;
    char second;
};

struct TextSizeLengthCfg
{
    const char *text;
    unsigned long long size;
    unsigned long long *length;
    unsigned long long *at_pointer;
    unsigned long long *word_text;
};

struct TextSizeFromU64sCfg
{
    const char *text;
    unsigned long long size;
    unsigned long long *from_u64s;
    unsigned long long *to_u64s;
};

struct TextAtCfg
{
    const char *text;
    unsigned long long at;
    unsigned long long size;
    unsigned long long *length;
};

struct TextAtSizeCfg
{
    const char *text;
    unsigned long long at;
    unsigned long long size;
    unsigned long long *end;
};

struct TextOutNameCfg
{
    const char *text;
    VerbaLinea *out;
    const char *name;
    const char *value;
};

struct TextSetCfg
{
    const char *text;
    const char *set;
    VerbaLinea *out;
    const char *with;
};

struct TextFromCfg
{
    const char *text;
    char from;
    char to;
    VerbaLinea *out;
};

struct TextSizeFromCfg
{
    unsigned long long size;
    char *text_out;
    char from;
    char to;
};

struct TextSizeByteCfg
{
    const char *text;
    unsigned long long size;
    char byte;
};

struct TextSizeSuffixCfg
{
    const char *text;
    unsigned long long size;
    const char *suffix;
};

struct TextByteCfg
{
    const char *text;
    char byte;
    unsigned long long length_value;
};

struct TextLengthCfg
{
    const char *text;
    unsigned long long *length;
    unsigned long long end_value;
};

struct TextOutCapacityCfg
{
    const char *text;
    char *out_capacity;
    unsigned long long capacity;
};

struct TextSizeOneCfg
{
    unsigned long long size;
    const char *one;
    const char *other_pointer;
};

struct TextSizePrefixCfg
{
    const char *text;
    unsigned long long size;
    const char *prefix;
};

struct TextPathsCfg
{
    char (*paths)[PATH_MAX_LEN];
    unsigned int count;
};

struct TextSizeTypeCfg
{
    unsigned long long size;
    const unsigned char *text_bytes;
};

struct TextCfg
{
    unsigned int character;
};

typedef struct
{
    TextLine (*line_at)(const TextAtCfg *args);
    unsigned int (*character)(const TextAtCfg *args);
} TextAtNs;
EMBED_TABLE_LAYOUT(TextAtNs, line_at, character);
EMBED_TABLE_STORAGE TextAtNs platform_text_at EMBED_UNUSED = {
    .line_at = text_line_at,
    .character = platform_text_character,
};

typedef struct
{
    unsigned int (*character_before)(const TextLengthCfg *args);
} TextLengthNs;
EMBED_TABLE_LAYOUT(TextLengthNs, character_before);
EMBED_TABLE_STORAGE TextLengthNs text_text_length EMBED_UNUSED = {
    .character_before = text_character_before,
};

typedef struct
{
    int (*white)(const TextCfg *args);
    int (*alphabetic)(const TextCfg *args);
    int (*alphanumeric)(const TextCfg *args);
} TextNs;
EMBED_TABLE_LAYOUT(TextNs, white, alphabetic, alphanumeric);
EMBED_TABLE_STORAGE TextNs text_table EMBED_UNUSED = {
    .white = text_white,
    .alphabetic = text_alphabetic,
    .alphanumeric = text_alphanumeric,
};

typedef struct
{
    void (*swap)(const TextSizeFromCfg *args);
    void (*lower)(const TextSizeFromCfg *args);
    void (*raise)(const TextSizeFromCfg *args);
} TextSizeFromNs;
EMBED_TABLE_LAYOUT(TextSizeFromNs, swap, lower, raise);
EMBED_TABLE_STORAGE TextSizeFromNs text_size_from EMBED_UNUSED = {
    .swap = text_swap,
    .lower = text_lower,
    .raise = text_raise,
};

typedef struct
{
    unsigned long long (*lowered_into)(const TextOutCapacityCfg *args);
} TextOutCapacityNs;
EMBED_TABLE_LAYOUT(TextOutCapacityNs, lowered_into);
EMBED_TABLE_STORAGE TextOutCapacityNs text_out_capacity EMBED_UNUSED = {
    .lowered_into = text_lowered_into,
};

typedef struct
{
    void (*save)(const TextSizeCfg *args);
} TextSizeNs;
EMBED_TABLE_LAYOUT(TextSizeNs, save);
EMBED_TABLE_STORAGE TextSizeNs text_text_size EMBED_UNUSED = {
    .save = text_save,
};

typedef struct
{
    unsigned long long (*count)(const TextSizeByteCfg *args);
    int (*all_ascii)(const TextSizeByteCfg *args);
    unsigned long long (*trimmed_end)(const TextSizeByteCfg *args);
    unsigned long long (*characters)(const TextSizeByteCfg *args);
    unsigned long long (*units)(const TextSizeByteCfg *args);
} TextSizeByteNs;
EMBED_TABLE_LAYOUT(TextSizeByteNs, count, all_ascii, trimmed_end, characters, units);
EMBED_TABLE_STORAGE TextSizeByteNs text_size_byte EMBED_UNUSED = {
    .count = text_text_count,
    .all_ascii = text_ascii,
    .trimmed_end = text_trimmed_end,
    .characters = text_characters,
    .units = text_units,
};

typedef struct
{
    unsigned long long (*append_swap)(const TextFromCfg *args);
} TextFromNs;
EMBED_TABLE_LAYOUT(TextFromNs, append_swap);
EMBED_TABLE_STORAGE TextFromNs command_line_text_from EMBED_UNUSED = {
    .append_swap = text_append_swap,
};

typedef struct
{
    void (*append_mark)(const TextSizeSetCfg *args);
    void (*append_marked_n)(const TextSizeSetCfg *args);
    void (*append_unescaped)(const TextSizeSetCfg *args);
} TextSizeSetNs;
EMBED_TABLE_LAYOUT(TextSizeSetNs, append_mark, append_marked_n, append_unescaped);
EMBED_TABLE_STORAGE TextSizeSetNs text_size_set EMBED_UNUSED = {
    .append_mark = text_append_mark,
    .append_marked_n = text_append_marked_n,
    .append_unescaped = text_append_unescaped,
};

typedef struct
{
    void (*append_replace)(const TextSetCfg *args);
    void (*append_double)(const TextSetCfg *args);
    unsigned long long (*upto)(const TextSetCfg *args);
    unsigned long long (*over)(const TextSetCfg *args);
} TextSetNs;
EMBED_TABLE_LAYOUT(TextSetNs, append_replace, append_double, upto, over);
EMBED_TABLE_STORAGE TextSetNs text_set_table EMBED_UNUSED = {
    .append_replace = text_append_replace,
    .append_double = text_append_double,
    .upto = text_upto,
    .over = text_over,
};

typedef struct
{
    void (*append_fill)(const TextOutNameCfg *args);
    void (*append_lower)(const TextOutNameCfg *args);
} TextOutNameNs;
EMBED_TABLE_LAYOUT(TextOutNameNs, append_fill, append_lower);
EMBED_TABLE_STORAGE TextOutNameNs text_out_name EMBED_UNUSED = {
    .append_fill = text_append_fill,
    .append_lower = text_append_lower,
};

typedef struct
{
    void (*append_save)(const TextClassesCfg *args);
} TextClassesNs;
EMBED_TABLE_LAYOUT(TextClassesNs, append_save);
EMBED_TABLE_STORAGE TextClassesNs text_classes EMBED_UNUSED = {
    .append_save = text_append_save,
};

typedef struct
{
    unsigned long long (*to_any)(const TextAtSizeClassesCfg *args);
    unsigned long long (*end_any)(const TextAtSizeClassesCfg *args);
    unsigned long long (*back_any)(const TextAtSizeClassesCfg *args);
    unsigned long long (*back_end)(const TextAtSizeClassesCfg *args);
    unsigned long long (*to_class)(const TextAtSizeClassesCfg *args);
    unsigned long long (*end_class)(const TextAtSizeClassesCfg *args);
    unsigned long long (*back_end_class)(const TextAtSizeClassesCfg *args);
} TextAtSizeClassesNs;
EMBED_TABLE_LAYOUT(TextAtSizeClassesNs, to_any, end_any, back_any, back_end, to_class, end_class, back_end_class);
EMBED_TABLE_STORAGE TextAtSizeClassesNs text_at_size_classes EMBED_UNUSED = {
    .to_any = text_to_any,
    .end_any = text_end_any,
    .back_any = text_back_any,
    .back_end = text_back_end,
    .to_class = text_to_class,
    .end_class = text_end_class,
    .back_end_class = text_back_end_class,
};

typedef struct
{
    unsigned long long (*to_pair)(const TextAtSizeFirstCfg *args);
} TextAtSizeFirstNs;
EMBED_TABLE_LAYOUT(TextAtSizeFirstNs, to_pair);
EMBED_TABLE_STORAGE TextAtSizeFirstNs text_at_size_first EMBED_UNUSED = {
    .to_pair = text_to_pair,
};

typedef struct
{
    unsigned long long (*number)(const TextAtSizeCfg *args);
    int (*quoted_end)(const TextAtSizeCfg *args);
    unsigned long long (*hex)(const TextAtSizeCfg *args);
    unsigned long long (*unit_byte)(const TextAtSizeCfg *args);
} TextAtSizeNs;
EMBED_TABLE_LAYOUT(TextAtSizeNs, number, quoted_end, hex, unit_byte);
EMBED_TABLE_STORAGE TextAtSizeNs text_at_size EMBED_UNUSED = {
    .number = text_text_number,
    .quoted_end = text_quoted_end,
    .hex = text_text_hex,
    .unit_byte = text_unit_byte,
};

typedef struct
{
    unsigned long long (*lead)(const TextSizeFromU64sCfg *args);
    void (*trim)(const TextSizeFromU64sCfg *args);
} TextSizeFromU64sNs;
EMBED_TABLE_LAYOUT(TextSizeFromU64sNs, lead, trim);
EMBED_TABLE_STORAGE TextSizeFromU64sNs text_size_from_u_64s EMBED_UNUSED = {
    .lead = text_prefix,
    .trim = text_trim,
};

typedef struct
{
    int (*word_text)(const TextSizeLengthCfg *args);
} TextSizeLengthNs;
EMBED_TABLE_LAYOUT(TextSizeLengthNs, word_text);
EMBED_TABLE_STORAGE TextSizeLengthNs text_size_length EMBED_UNUSED = {
    .word_text = text_word,
};

typedef struct
{
    int (*utf8_valid)(const TextSizeTypeCfg *args);
} TextSizeTypeNs;
EMBED_TABLE_LAYOUT(TextSizeTypeNs, utf8_valid);
EMBED_TABLE_STORAGE TextSizeTypeNs text_size_type EMBED_UNUSED = {
    .utf8_valid = text_utf8_valid,
};

typedef struct
{
    int (*starts)(const TextSizePrefixCfg *args);
} TextSizePrefixNs;
EMBED_TABLE_LAYOUT(TextSizePrefixNs, starts);
EMBED_TABLE_STORAGE TextSizePrefixNs text_size_prefix EMBED_UNUSED = {
    .starts = text_text_starts,
};

typedef struct
{
    int (*ends)(const TextSizeSuffixCfg *args);
} TextSizeSuffixNs;
EMBED_TABLE_LAYOUT(TextSizeSuffixNs, ends);
EMBED_TABLE_STORAGE TextSizeSuffixNs text_size_suffix EMBED_UNUSED = {
    .ends = text_text_ends,
};

typedef struct
{
    int (*find)(const TextSizeAtCfg *args);
    int (*find_last)(const TextSizeAtCfg *args);
} TextSizeAtNs;
EMBED_TABLE_LAYOUT(TextSizeAtNs, find, find_last);
EMBED_TABLE_STORAGE TextSizeAtNs text_size_at EMBED_UNUSED = {
    .find = text_find,
    .find_last = text_find_last,
};

typedef struct
{
    const char *(*last)(const TextByteCfg *args);
    unsigned int (*hex_digit)(const TextByteCfg *args);
} TextByteNs;
EMBED_TABLE_LAYOUT(TextByteNs, last, hex_digit);
EMBED_TABLE_STORAGE TextByteNs text_byte EMBED_UNUSED = {
    .last = text_last,
    .hex_digit = text_hex_digit,
};

typedef struct
{
    int (*order)(const TextSizeOneCfg *args);
    int (*same)(const TextSizeOneCfg *args);
    int (*same_folded)(const TextSizeOneCfg *args);
    int (*before_folded)(const TextSizeOneCfg *args);
} TextSizeOneNs;
EMBED_TABLE_LAYOUT(TextSizeOneNs, order, same, same_folded, before_folded);
EMBED_TABLE_STORAGE TextSizeOneNs text_size_one EMBED_UNUSED = {
    .order = text_text_order,
    .same = text_text_same,
    .same_folded = text_same_folded,
    .before_folded = text_before_folded,
};

typedef struct
{
    void (*paths_sort)(const TextPathsCfg *args);
} TextPathsNs;
EMBED_TABLE_LAYOUT(TextPathsNs, paths_sort);
EMBED_TABLE_STORAGE TextPathsNs text_paths EMBED_UNUSED = {
    .paths_sort = text_paths_sort,
};

#endif
