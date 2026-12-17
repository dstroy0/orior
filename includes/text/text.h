// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// text.h: a text of UTF-8, read character by character. Its whitespace as Unicode reads it, a text without it, and a
// text cut into words at it. Also the count of the characters and UTF-16 units of a text (text.c)
#ifndef TEXT_H
#define TEXT_H
#include "../bounds/bounds.h"
#include "../mmgr/src/verba_scribo/verba_linea.h"
#include "embed_dispatch_layout.h"

typedef struct CliTextSizeAtCfg CliTextSizeAtCfg;
typedef struct CliTextSizeCfg CliTextSizeCfg;
typedef struct CliTextAtSizeClassesCfg CliTextAtSizeClassesCfg;
typedef struct CliTextClassesCfg CliTextClassesCfg;
typedef struct CliTextSizeSetCfg CliTextSizeSetCfg;
typedef struct CliTextAtSizeFirstCfg CliTextAtSizeFirstCfg;
typedef struct CliTextSizeLengthCfg CliTextSizeLengthCfg;
typedef struct CliTextSizeFromU64sCfg CliTextSizeFromU64sCfg;
typedef struct CliTextAtCfg CliTextAtCfg;
typedef struct CliTextAtSizeCfg CliTextAtSizeCfg;
typedef struct CliTextOutNameCfg CliTextOutNameCfg;
typedef struct CliTextSetCfg CliTextSetCfg;
typedef struct CliTextFromCfg CliTextFromCfg;
typedef struct CliTextSizeFromCfg CliTextSizeFromCfg;
typedef struct CliTextSizeByteCfg CliTextSizeByteCfg;
typedef struct CliTextSizeSuffixCfg CliTextSizeSuffixCfg;
typedef struct CliTextByteCfg CliTextByteCfg;
typedef struct CliTextLengthCfg CliTextLengthCfg;
typedef struct CliTextOutCapacityCfg CliTextOutCapacityCfg;
typedef struct CliTextSizeOneCfg CliTextSizeOneCfg;
typedef struct CliTextSizePrefixCfg CliTextSizePrefixCfg;
typedef struct CliTextPathsCfg CliTextPathsCfg;
typedef struct CliTextSizeTypeCfg CliTextSizeTypeCfg;
typedef struct CliTextCfg CliTextCfg;

// A line of a text: where it stops, at its "\n" or the end of the text. Where it stops without a "\r" before its
// "\n". Where the next starts, past its "\n" or at the end of the text
typedef struct
{
    unsigned long long stop;
    unsigned long long cut;
    unsigned long long next;
} CliTextLine;

// the line of `size` bytes of `text` that starts at `at`
CliTextLine cli_text_line_at(const CliTextAtCfg *args);
// the character at `at` of `size` bytes of `text` and the bytes it takes into `length`; and the character that ends
// before `end` and the bytes it takes
unsigned int cli_text_character(const CliTextAtCfg *args);
unsigned int cli_text_character_before(const CliTextLengthCfg *args);

// whether a character is whitespace, as Unicode reads it. Also whether it is alphabetic, and alphanumeric, as Rust's
// char defines, by the Unicode properties that the regular expressions read
int cli_text_white(const CliTextCfg *args);
int cli_text_alphabetic(const CliTextCfg *args);
int cli_text_alphanumeric(const CliTextCfg *args);

// `size` bytes of `text` with each byte `from` made `to`, and with each capital made small; how many of them are
// `byte`; and whether every one is below 0x80. Each a word at a time
void cli_text_swap(const CliTextSizeFromCfg *args);
void cli_text_lower(const CliTextSizeFromCfg *args);
// the small characters of `size` bytes made capitals; and `text` copied into `out`, sized for `capacity`, in lower
// case: its length, the copy ended with a NUL
void cli_text_raise(const CliTextSizeFromCfg *args);
unsigned long long cli_text_lowered_into(const CliTextOutCapacityCfg *args);
// `size` bytes with each byte neither of `classes` nor of `set` made `other`
void cli_text_save(const CliTextSizeCfg *args);
unsigned long long cli_text_count(const CliTextSizeByteCfg *args);
int cli_text_ascii(const CliTextSizeByteCfg *args);
// the text in `out`: with each byte `from` as `to`, which returns the bytes of the text. With `mark` before each byte
// of `set`, with `with` in the place of each byte of `set`, and with `value` in the place of each `name`
unsigned long long cli_text_append_swap(const CliTextFromCfg *args);
void cli_text_append_mark(const CliTextSizeSetCfg *args);
void cli_text_append_replace(const CliTextSetCfg *args);
void cli_text_append_fill(const CliTextOutNameCfg *args);
// the text in `out`: `size` bytes of it with `mark` before each byte of `set`, or with each byte of `set` twice. In
// lower case, or with `other` for each byte of neither `classes` nor `set`. `size` bytes of it with each %xx as the
// byte that it writes
void cli_text_append_marked_n(const CliTextSizeSetCfg *args);
void cli_text_append_double(const CliTextSetCfg *args);
void cli_text_append_lower(const CliTextOutNameCfg *args);
void cli_text_append_save(const CliTextClassesCfg *args);
void cli_text_append_unescaped(const CliTextSizeSetCfg *args);

// the ASCII whitespace, a set of bytes for the walks below
#define CLI_TEXT_WHITE " \t\n\v\f\r"
// the types of byte that a class walk passes over: ASCII characters, decimal digits and the bytes past ASCII. Also the
// capitals, the small characters and the control bytes below the space
#define CLI_TEXT_CHARACTERS 1u
#define CLI_TEXT_DIGITS 2u
#define CLI_TEXT_END_ASCII 4u
#define CLI_TEXT_UPPER 8u
#define CLI_TEXT_LOWER 16u
#define CLI_TEXT_CONTROLS 32u

// the first place from `at` below `size` whose byte the set `set` holds, and whose byte it does not. `size` where there
// is none, and `at` where it is at or past `size`. The place past the last byte before `at` that the set holds, and
// that it does not: 0 where there is none. A set is at max 16 bytes. Each walks the widest lane of the build, then a
// word at a time, and reads no byte past its bounds
unsigned long long cli_text_to_any(const CliTextAtSizeClassesCfg *args);
unsigned long long cli_text_end_any(const CliTextAtSizeClassesCfg *args);
unsigned long long cli_text_back_any(const CliTextAtSizeClassesCfg *args);
unsigned long long cli_text_back_end(const CliTextAtSizeClassesCfg *args);
// the first place from `at` below `size` whose byte is of `classes` or of the set `set`, `size` where there is none.
// The first place from `at` below `size` whose byte is of neither, `size` where there is none. The place past the last
// such byte before `at`, 0 where there is none. The first place from `at` with `first` and then `second`, `size` where
// there is none. The number that the decimal digits from `at` below `size` write, all ones past 19 digits, with the
// place past them in `end` where it is not NULL. Each walks a word at a time
unsigned long long cli_text_to_class(const CliTextAtSizeClassesCfg *args);
unsigned long long cli_text_end_class(const CliTextAtSizeClassesCfg *args);
unsigned long long cli_text_back_end_class(const CliTextAtSizeClassesCfg *args);
unsigned long long cli_text_to_pair(const CliTextAtSizeFirstCfg *args);
unsigned long long cli_text_number(const CliTextAtSizeCfg *args);
// the byte of `size` bytes of `text` where the UTF-16 unit `at` starts, `size` where the unit is past the text. The
// read goes a word at a time to the word of the unit, and a byte at a time inside it
unsigned long long cli_text_unit_byte(const CliTextAtSizeCfg *args);
// the number that the hex digits from `at` below `size` write, in either case, all ones past 16 digits. The place past
// them goes into `end` where it is not NULL
unsigned long long cli_text_hex(const CliTextAtSizeCfg *args);

// the bytes of `size` bytes of `text` its whitespace at the start takes; and the length of the text with its
// whitespace at the end taken off
unsigned long long cli_text_prefix(const CliTextSizeFromU64sCfg *args);
unsigned long long cli_text_trimmed_end(const CliTextSizeByteCfg *args);
// the bounds of `size` bytes of `text` with the whitespace at both ends taken off
void cli_text_trim(const CliTextSizeFromU64sCfg *args);

// the next word of `size` bytes of `text` from `*at`, a run of characters between whitespace. Its start and its size go
// into `word` and `length`, and `*at` moves past it: 1, or 0 where there is none
int cli_text_word(const CliTextSizeLengthCfg *args);

// the characters `size` bytes of `text` contain, and the UTF-16 units
unsigned long long cli_text_characters(const CliTextSizeByteCfg *args);
unsigned long long cli_text_units(const CliTextSizeByteCfg *args);
// whether `size` bytes are whole UTF-8, each byte at the start or inside of a character. A word of ASCII bytes passes
// in one test, and the call reads a word with a high bit character by character (text.c)
int cli_text_utf8_valid(const CliTextSizeTypeCfg *args);

// whether `size` bytes of `text` start with `prefix`, and end with `suffix`
int cli_text_starts(const CliTextSizePrefixCfg *args);
int cli_text_ends(const CliTextSizeSuffixCfg *args);

// the first place of `size` bytes of `required` in `length` bytes of `text`: 1 with it into `at`, or 0 where it is not
// there; and the last
int cli_text_find(const CliTextSizeAtCfg *args);
int cli_text_find_last(const CliTextSizeAtCfg *args);

// the end of a quoted text that starts at `at` of `size` bytes of `text`, past its closing quote. A text in three
// quotes, """ or ''', runs to the three that close it. A text in one quote runs to the quote that closes it on its
// line, and a backslash takes the byte after it. A text that no quote closes runs to the end of the line, or of the
// bytes. 1 with the end in `end`, or 0 where no quote starts at `at`
int cli_text_quoted_end(const CliTextAtSizeCfg *args);

// the last place of `byte` in `length` bytes of `text`, or NULL where it is not there; and the value of the hex digit
// `byte`, 16 where it is none
const char *cli_text_last(const CliTextByteCfg *args);
unsigned int cli_text_hex_digit(const CliTextByteCfg *args);

// the order of the texts `one` and `other`, byte by byte as unsigned through the terminator of `one`. Below 0 where
// `one` comes first, 0 where they are the same, above 0 where `other` comes first
int cli_text_order(const CliTextSizeOneCfg *args);
// `count` paths put in the order cli_text_order gives their bytes (text.c)
void cli_paths_sort(const CliTextPathsCfg *args);

// whether the first `size` bytes of `one` and `other` are the same bytes. Whether `size` bytes of `one` are the
// terminated word `other`, with no regard to ASCII case. Whether the text `one` sorts before the text `other`, with no
// regard to ASCII case
int cli_text_same(const CliTextSizeOneCfg *args);
int cli_text_same_folded(const CliTextSizeOneCfg *args);
int cli_text_before_folded(const CliTextSizeOneCfg *args);

// the bytes of the text `text` before the first that the text `set` contains, or before its terminator; and the bytes
// at its start that `set` contains
unsigned long long cli_text_upto(const CliTextSetCfg *args);
unsigned long long cli_text_over(const CliTextSetCfg *args);

struct CliTextSizeAtCfg
{
    const char *text;
    unsigned long long size;
    unsigned long long *at_pointer;
    unsigned long long length_value;
    const char *required;
};

struct CliTextSizeCfg
{
    unsigned long long size;
    char *text_out;
    unsigned int classes;
    const char *set;
    char other;
};

struct CliTextAtSizeClassesCfg
{
    const char *text;
    unsigned long long at;
    unsigned long long size;
    unsigned int classes;
    const char *set;
};

struct CliTextClassesCfg
{
    const char *text;
    unsigned int classes;
    const char *set;
    char other;
    VerbaLinea *out;
};

struct CliTextSizeSetCfg
{
    const char *text;
    unsigned long long size;
    const char *set;
    VerbaLinea *out;
    char mark;
};

struct CliTextAtSizeFirstCfg
{
    const char *text;
    unsigned long long at;
    unsigned long long size;
    char first;
    char second;
};

struct CliTextSizeLengthCfg
{
    const char *text;
    unsigned long long size;
    unsigned long long *length;
    unsigned long long *at_pointer;
    unsigned long long *word_text;
};

struct CliTextSizeFromU64sCfg
{
    const char *text;
    unsigned long long size;
    unsigned long long *from_u64s;
    unsigned long long *to_u64s;
};

struct CliTextAtCfg
{
    const char *text;
    unsigned long long at;
    unsigned long long size;
    unsigned long long *length;
};

struct CliTextAtSizeCfg
{
    const char *text;
    unsigned long long at;
    unsigned long long size;
    unsigned long long *end;
};

struct CliTextOutNameCfg
{
    const char *text;
    VerbaLinea *out;
    const char *name;
    const char *value;
};

struct CliTextSetCfg
{
    const char *text;
    const char *set;
    VerbaLinea *out;
    const char *with;
};

struct CliTextFromCfg
{
    const char *text;
    char from;
    char to;
    VerbaLinea *out;
};

struct CliTextSizeFromCfg
{
    unsigned long long size;
    char *text_out;
    char from;
    char to;
};

struct CliTextSizeByteCfg
{
    const char *text;
    unsigned long long size;
    char byte;
};

struct CliTextSizeSuffixCfg
{
    const char *text;
    unsigned long long size;
    const char *suffix;
};

struct CliTextByteCfg
{
    const char *text;
    char byte;
    unsigned long long length_value;
};

struct CliTextLengthCfg
{
    const char *text;
    unsigned long long *length;
    unsigned long long end_value;
};

struct CliTextOutCapacityCfg
{
    const char *text;
    char *out_capacity;
    unsigned long long capacity;
};

struct CliTextSizeOneCfg
{
    unsigned long long size;
    const char *one;
    const char *other_pointer;
};

struct CliTextSizePrefixCfg
{
    const char *text;
    unsigned long long size;
    const char *prefix;
};

struct CliTextPathsCfg
{
    char (*paths)[CLI_PATH_MAX_LEN];
    unsigned int count;
};

struct CliTextSizeTypeCfg
{
    unsigned long long size;
    const unsigned char *text_bytes;
};

struct CliTextCfg
{
    unsigned int character;
};

typedef struct
{
    CliTextLine (*line_at)(const CliTextAtCfg *args);
    unsigned int (*character)(const CliTextAtCfg *args);
} CliTextAtNs;
EMBED_TABLE_LAYOUT(CliTextAtNs, line_at, character);
EMBED_TABLE_STORAGE CliTextAtNs cli_text_at EMBED_UNUSED = {
    .line_at = cli_text_line_at,
    .character = cli_text_character,
};

typedef struct
{
    unsigned int (*character_before)(const CliTextLengthCfg *args);
} CliTextLengthNs;
EMBED_TABLE_LAYOUT(CliTextLengthNs, character_before);
EMBED_TABLE_STORAGE CliTextLengthNs cli_text_length EMBED_UNUSED = {
    .character_before = cli_text_character_before,
};

typedef struct
{
    int (*white)(const CliTextCfg *args);
    int (*alphabetic)(const CliTextCfg *args);
    int (*alphanumeric)(const CliTextCfg *args);
} CliTextNs;
EMBED_TABLE_LAYOUT(CliTextNs, white, alphabetic, alphanumeric);
EMBED_TABLE_STORAGE CliTextNs cli_text_table EMBED_UNUSED = {
    .white = cli_text_white,
    .alphabetic = cli_text_alphabetic,
    .alphanumeric = cli_text_alphanumeric,
};

typedef struct
{
    void (*swap)(const CliTextSizeFromCfg *args);
    void (*lower)(const CliTextSizeFromCfg *args);
    void (*raise)(const CliTextSizeFromCfg *args);
} CliTextSizeFromNs;
EMBED_TABLE_LAYOUT(CliTextSizeFromNs, swap, lower, raise);
EMBED_TABLE_STORAGE CliTextSizeFromNs cli_text_size_from EMBED_UNUSED = {
    .swap = cli_text_swap,
    .lower = cli_text_lower,
    .raise = cli_text_raise,
};

typedef struct
{
    unsigned long long (*lowered_into)(const CliTextOutCapacityCfg *args);
} CliTextOutCapacityNs;
EMBED_TABLE_LAYOUT(CliTextOutCapacityNs, lowered_into);
EMBED_TABLE_STORAGE CliTextOutCapacityNs cli_text_out_capacity EMBED_UNUSED = {
    .lowered_into = cli_text_lowered_into,
};

typedef struct
{
    void (*save)(const CliTextSizeCfg *args);
} CliTextSizeNs;
EMBED_TABLE_LAYOUT(CliTextSizeNs, save);
EMBED_TABLE_STORAGE CliTextSizeNs cli_text_size EMBED_UNUSED = {
    .save = cli_text_save,
};

typedef struct
{
    unsigned long long (*count)(const CliTextSizeByteCfg *args);
    int (*all_ascii)(const CliTextSizeByteCfg *args);
    unsigned long long (*trimmed_end)(const CliTextSizeByteCfg *args);
    unsigned long long (*characters)(const CliTextSizeByteCfg *args);
    unsigned long long (*units)(const CliTextSizeByteCfg *args);
} CliTextSizeByteNs;
EMBED_TABLE_LAYOUT(CliTextSizeByteNs, count, all_ascii, trimmed_end, characters, units);
EMBED_TABLE_STORAGE CliTextSizeByteNs cli_text_size_byte EMBED_UNUSED = {
    .count = cli_text_count,
    .all_ascii = cli_text_ascii,
    .trimmed_end = cli_text_trimmed_end,
    .characters = cli_text_characters,
    .units = cli_text_units,
};

typedef struct
{
    unsigned long long (*append_swap)(const CliTextFromCfg *args);
} CliTextFromNs;
EMBED_TABLE_LAYOUT(CliTextFromNs, append_swap);
EMBED_TABLE_STORAGE CliTextFromNs cli_text_from EMBED_UNUSED = {
    .append_swap = cli_text_append_swap,
};

typedef struct
{
    void (*append_mark)(const CliTextSizeSetCfg *args);
    void (*append_marked_n)(const CliTextSizeSetCfg *args);
    void (*append_unescaped)(const CliTextSizeSetCfg *args);
} CliTextSizeSetNs;
EMBED_TABLE_LAYOUT(CliTextSizeSetNs, append_mark, append_marked_n, append_unescaped);
EMBED_TABLE_STORAGE CliTextSizeSetNs cli_text_size_set EMBED_UNUSED = {
    .append_mark = cli_text_append_mark,
    .append_marked_n = cli_text_append_marked_n,
    .append_unescaped = cli_text_append_unescaped,
};

typedef struct
{
    void (*append_replace)(const CliTextSetCfg *args);
    void (*append_double)(const CliTextSetCfg *args);
    unsigned long long (*upto)(const CliTextSetCfg *args);
    unsigned long long (*over)(const CliTextSetCfg *args);
} CliTextSetNs;
EMBED_TABLE_LAYOUT(CliTextSetNs, append_replace, append_double, upto, over);
EMBED_TABLE_STORAGE CliTextSetNs cli_text_set_table EMBED_UNUSED = {
    .append_replace = cli_text_append_replace,
    .append_double = cli_text_append_double,
    .upto = cli_text_upto,
    .over = cli_text_over,
};

typedef struct
{
    void (*append_fill)(const CliTextOutNameCfg *args);
    void (*append_lower)(const CliTextOutNameCfg *args);
} CliTextOutNameNs;
EMBED_TABLE_LAYOUT(CliTextOutNameNs, append_fill, append_lower);
EMBED_TABLE_STORAGE CliTextOutNameNs cli_text_out_name EMBED_UNUSED = {
    .append_fill = cli_text_append_fill,
    .append_lower = cli_text_append_lower,
};

typedef struct
{
    void (*append_save)(const CliTextClassesCfg *args);
} CliTextClassesNs;
EMBED_TABLE_LAYOUT(CliTextClassesNs, append_save);
EMBED_TABLE_STORAGE CliTextClassesNs cli_text_classes EMBED_UNUSED = {
    .append_save = cli_text_append_save,
};

typedef struct
{
    unsigned long long (*to_any)(const CliTextAtSizeClassesCfg *args);
    unsigned long long (*end_any)(const CliTextAtSizeClassesCfg *args);
    unsigned long long (*back_any)(const CliTextAtSizeClassesCfg *args);
    unsigned long long (*back_end)(const CliTextAtSizeClassesCfg *args);
    unsigned long long (*to_class)(const CliTextAtSizeClassesCfg *args);
    unsigned long long (*end_class)(const CliTextAtSizeClassesCfg *args);
    unsigned long long (*back_end_class)(const CliTextAtSizeClassesCfg *args);
} CliTextAtSizeClassesNs;
EMBED_TABLE_LAYOUT(CliTextAtSizeClassesNs, to_any, end_any, back_any, back_end, to_class, end_class, back_end_class);
EMBED_TABLE_STORAGE CliTextAtSizeClassesNs cli_text_at_size_classes EMBED_UNUSED = {
    .to_any = cli_text_to_any,
    .end_any = cli_text_end_any,
    .back_any = cli_text_back_any,
    .back_end = cli_text_back_end,
    .to_class = cli_text_to_class,
    .end_class = cli_text_end_class,
    .back_end_class = cli_text_back_end_class,
};

typedef struct
{
    unsigned long long (*to_pair)(const CliTextAtSizeFirstCfg *args);
} CliTextAtSizeFirstNs;
EMBED_TABLE_LAYOUT(CliTextAtSizeFirstNs, to_pair);
EMBED_TABLE_STORAGE CliTextAtSizeFirstNs cli_text_at_size_first EMBED_UNUSED = {
    .to_pair = cli_text_to_pair,
};

typedef struct
{
    unsigned long long (*number)(const CliTextAtSizeCfg *args);
    int (*quoted_end)(const CliTextAtSizeCfg *args);
    unsigned long long (*hex)(const CliTextAtSizeCfg *args);
    unsigned long long (*unit_byte)(const CliTextAtSizeCfg *args);
} CliTextAtSizeNs;
EMBED_TABLE_LAYOUT(CliTextAtSizeNs, number, quoted_end, hex, unit_byte);
EMBED_TABLE_STORAGE CliTextAtSizeNs cli_text_at_size EMBED_UNUSED = {
    .number = cli_text_number,
    .quoted_end = cli_text_quoted_end,
    .hex = cli_text_hex,
    .unit_byte = cli_text_unit_byte,
};

typedef struct
{
    unsigned long long (*lead)(const CliTextSizeFromU64sCfg *args);
    void (*trim)(const CliTextSizeFromU64sCfg *args);
} CliTextSizeFromU64sNs;
EMBED_TABLE_LAYOUT(CliTextSizeFromU64sNs, lead, trim);
EMBED_TABLE_STORAGE CliTextSizeFromU64sNs cli_text_size_from_u_64s EMBED_UNUSED = {
    .lead = cli_text_prefix,
    .trim = cli_text_trim,
};

typedef struct
{
    int (*word_text)(const CliTextSizeLengthCfg *args);
} CliTextSizeLengthNs;
EMBED_TABLE_LAYOUT(CliTextSizeLengthNs, word_text);
EMBED_TABLE_STORAGE CliTextSizeLengthNs cli_text_size_length EMBED_UNUSED = {
    .word_text = cli_text_word,
};

typedef struct
{
    int (*utf8_valid)(const CliTextSizeTypeCfg *args);
} CliTextSizeTypeNs;
EMBED_TABLE_LAYOUT(CliTextSizeTypeNs, utf8_valid);
EMBED_TABLE_STORAGE CliTextSizeTypeNs cli_text_size_type EMBED_UNUSED = {
    .utf8_valid = cli_text_utf8_valid,
};

typedef struct
{
    int (*starts)(const CliTextSizePrefixCfg *args);
} CliTextSizePrefixNs;
EMBED_TABLE_LAYOUT(CliTextSizePrefixNs, starts);
EMBED_TABLE_STORAGE CliTextSizePrefixNs cli_text_size_prefix EMBED_UNUSED = {
    .starts = cli_text_starts,
};

typedef struct
{
    int (*ends)(const CliTextSizeSuffixCfg *args);
} CliTextSizeSuffixNs;
EMBED_TABLE_LAYOUT(CliTextSizeSuffixNs, ends);
EMBED_TABLE_STORAGE CliTextSizeSuffixNs cli_text_size_suffix EMBED_UNUSED = {
    .ends = cli_text_ends,
};

typedef struct
{
    int (*find)(const CliTextSizeAtCfg *args);
    int (*find_last)(const CliTextSizeAtCfg *args);
} CliTextSizeAtNs;
EMBED_TABLE_LAYOUT(CliTextSizeAtNs, find, find_last);
EMBED_TABLE_STORAGE CliTextSizeAtNs cli_text_size_at EMBED_UNUSED = {
    .find = cli_text_find,
    .find_last = cli_text_find_last,
};

typedef struct
{
    const char *(*last)(const CliTextByteCfg *args);
    unsigned int (*hex_digit)(const CliTextByteCfg *args);
} CliTextByteNs;
EMBED_TABLE_LAYOUT(CliTextByteNs, last, hex_digit);
EMBED_TABLE_STORAGE CliTextByteNs cli_text_byte EMBED_UNUSED = {
    .last = cli_text_last,
    .hex_digit = cli_text_hex_digit,
};

typedef struct
{
    int (*order)(const CliTextSizeOneCfg *args);
    int (*same)(const CliTextSizeOneCfg *args);
    int (*same_folded)(const CliTextSizeOneCfg *args);
    int (*before_folded)(const CliTextSizeOneCfg *args);
} CliTextSizeOneNs;
EMBED_TABLE_LAYOUT(CliTextSizeOneNs, order, same, same_folded, before_folded);
EMBED_TABLE_STORAGE CliTextSizeOneNs cli_text_size_one EMBED_UNUSED = {
    .order = cli_text_order,
    .same = cli_text_same,
    .same_folded = cli_text_same_folded,
    .before_folded = cli_text_before_folded,
};

typedef struct
{
    void (*paths_sort)(const CliTextPathsCfg *args);
} CliTextPathsNs;
EMBED_TABLE_LAYOUT(CliTextPathsNs, paths_sort);
EMBED_TABLE_STORAGE CliTextPathsNs cli_text_paths EMBED_UNUSED = {
    .paths_sort = cli_paths_sort,
};

#endif
