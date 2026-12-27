// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// statement.h: the statements of the two grammars of reddo2d, the skeleton and the game. A statement is the words of
// one line. A word reads as a number, a truth, a color, a code of a table of words, or a name. Then the words after the
// first read as the keys of a record, each through its row of the table of keys of the record.
//
// The sources of the two grammars alone include this, with the tools that write a statement (statement.c, edit.c)
#ifndef REDDO2D_STATEMENT_H
#define REDDO2D_STATEMENT_H
#include "../../platform/platform_pool.h"
#include "reddo2d.h"
#include "verba_scribo/verba_linea.h"

// A word of a statement: its bytes in the text of the file, without the quotes of a quoted word
typedef struct
{
    const char *text;
    unsigned int length;
} StatementWord;

// A table of words: each word in the order of its code, and the count of the words
typedef struct
{
    const char *const *words;
    unsigned int count;
} StatementWords;

// The types of the value of a key: a number, a truth, a color of 8 digits, and a dark color of 6 digits. Then a word
// of a table of words, a name, the names up to the next key, and a text of the file. Last, a number or the name of a
// variable
#define STATEMENT_NUMBER 0u
#define STATEMENT_TRUTH 1u
#define STATEMENT_COLOR 2u
#define STATEMENT_DARK 3u
#define STATEMENT_WORD 4u
#define STATEMENT_NAME 5u
#define STATEMENT_LIST 6u
#define STATEMENT_TEXT 7u
#define STATEMENT_BOUND 8u

// The bits of a link that hold the place of a word in a text, which is below REDDO2D_FILE_BYTES, and their mask
#define STATEMENT_LINK_BITS 26u
#define STATEMENT_LINK_PLACE 0x3ffffffu
_Static_assert(REDDO2D_FILE_BYTES <= (STATEMENT_LINK_PLACE + 1u), "a link holds each place of a text");

// A key of a record: its word, and the place of its value in the row of the record. Then the type of its value, and
// the table of words of a STATEMENT_WORD among the tables of its grammar. For a STATEMENT_NAME, a STATEMENT_LIST or a
// STATEMENT_TEXT, `place` names which field of the record takes it
typedef struct
{
    const char *word;
    unsigned char place;
    unsigned char type;
    unsigned char words;
} StatementKey;

// The keys of a record, as the read of the keys gives them to it. `value` and `given` are its row. `given` has a word
// for each 32 places of the table of keys. `name` takes its STATEMENT_NAME.
//
// The list takes each word of a STATEMENT_LIST as the place of the word in the text, in the table of links from
// `links_count`. With `links_keyed` at 1, the bits past STATEMENT_LINK_BITS have the row of its key. `text` takes each
// STATEMENT_TEXT as a place and a length, two for each place. `bound` takes the name of a STATEMENT_BOUND in the same
// way, and the value of that key then keeps its default
typedef struct
{
    const StatementKey *keys;
    unsigned int keys_count;
    double *value;
    unsigned int *given;
    char *name;
    unsigned int *links;
    unsigned int links_room;
    unsigned int *links_count;
    unsigned int *first_link;
    unsigned int *link_count;
    int links_keyed;
    unsigned int *text;
    unsigned int *bound;
} StatementRecord;

// A line of a text: its bytes without the blanks at its ends, its place, and the place after its line end
typedef struct
{
    const char *text;
    unsigned int length;
    unsigned int at;
    unsigned int next;
} StatementLine;

// The line that begins at `at` of the `length` bytes at `text`, its line end found by a jump to it
StatementLine statement_line(const char *text, unsigned int length, unsigned int at);
// The `count` records of `size` bytes at `records` sorted by `order`, through a cell from `owner`. The answer is the
// place after the first of two records that the order holds as one, 0 where none, or REDDO2D_NONE with no cell
unsigned int statement_sorted(void *records, unsigned int count, unsigned long long size,
                              int (*order)(const void *left, const void *right), const CellOwner *owner);
// The words of the `length` bytes at `text` into `words`, which holds REDDO2D_WORDS, and their count into `count`. The
// answer is REDDO2D_READ, REDDO2D_WORD_COUNT past REDDO2D_WORDS, or REDDO2D_UNKNOWN for a quote that does not close
unsigned int statement_words_split(const char *text, unsigned int length, StatementWord *words, unsigned int *count);
// whether the word is the terminated `other`
int statement_word_is(StatementWord word, const char *other);
// whether the first word of the line `line` is the terminated `word`
int statement_begins(StatementLine line, const char *word);
// The bytes that `out` took from its first write on. A line of a text that grows passes its bytes on, and its `at` then
// counts from 0 again. Thus a place in that text comes from here
EMBED_INLINE embed_word statement_put_bytes(const VerbaLinea *out)
{
    return out->flushed + out->at;
}
// The name `name` onto `out`, in double quotes where it is empty, or where it has a blank, a comma or a bracket
void statement_name_put(VerbaLinea *out, const char *name);
// The word read as a number into `value`: REDDO2D_READ, or REDDO2D_NUMBER
unsigned int statement_number(StatementWord word, double *value);
// The number `number` as 16.16 into `value`. The answer is REDDO2D_READ, or REDDO2D_RANGE for a number past -32768
// to 32767
unsigned int statement_fixed(double number, embed_i32 *value);
// the whole number nearest to the number `fixed` of 16.16. A half goes up
EMBED_INLINE embed_i32 statement_fixed_whole(embed_i32 fixed)
{
    // the sum has 64 bits, and thus it does not wrap. Its whole part fits 32 bits, and the shift goes down
    return (embed_i32)(((embed_i64)fixed + 32768) >> REDDO2D_FIXED_SHIFT);
}
// The word read as a truth, a color of `digits` hex digits, or a code of the table `table`, into `value`. The answer
// is REDDO2D_READ, REDDO2D_NUMBER for a truth or a color that does not read, or REDDO2D_UNKNOWN for a word of no row
unsigned int statement_truth(StatementWord word, double *value);
unsigned int statement_color(StatementWord word, unsigned int digits, double *value);
unsigned int statement_code(StatementWord word, const StatementWords *table, unsigned int *code);
// The word into `name` of REDDO2D_CHAIN_BYTES, 0 after its end: REDDO2D_READ, or REDDO2D_TEXT_LONG
unsigned int statement_name_set(char *name, StatementWord word);
// The `count` words at `words` read as keys and values into `record`, with each key at most once. `text` is the text
// of the file, and `tables` the tables of words of the grammar. The answer is REDDO2D_READ, or a refusal of the format
unsigned int statement_keys_read(const char *text, const StatementWords *tables, const StatementWord *words,
                                 unsigned int count, const StatementRecord *record);

// the first byte of the word `word` of `text`, the quote before it for a quoted word
EMBED_INLINE const char *statement_word_from(const char *text, StatementWord word)
{
    const int quoted = (word.text > text) && (word.text[-1] == '"');
    return quoted ? (word.text - 1) : word.text;
}

// the byte past the word `word` of the text that ends at `end`, past the quote after it for a quoted word
EMBED_INLINE const char *statement_word_end(const char *end, StatementWord word)
{
    const char *const past = word.text + word.length;
    const int quoted = (past < end) && (*past == '"');
    return quoted ? (past + 1) : past;
}

// The name of a new record from the second word. The answer is REDDO2D_READ, REDDO2D_WORD_COUNT for a statement with
// no name, or REDDO2D_TEXT_LONG
EMBED_INLINE unsigned int statement_named(const StatementWord *words, unsigned int count, char *name)
{
    return (count < 2u) ? REDDO2D_WORD_COUNT : statement_name_set(name, words[1]);
}

// a record whose keys the read of the keys gives, with only a row of values
EMBED_INLINE StatementRecord statement_record(const StatementKey *keys, unsigned int keys_count, double *value,
                                              unsigned int *given)
{
    return (StatementRecord){.keys = keys, .keys_count = keys_count, .value = value, .given = given};
}

// The value `value` of a bone onto `out`, as a number of the grammar. It keeps four places after the point and the
// digits that a float holds, with no sign of a rounded 0
void statement_value_put(VerbaLinea *out, double value);
// The seconds `seconds` of an image of a sequence, or of a slider, onto `out`, with nine digits. The share of a second
// that a count of frames gives, as a third, thus gives that count back
void statement_seconds_put(VerbaLinea *out, double seconds);
// The number `value` onto `out` with the fewest digits that read back as the same float, as Spine writes a number
void statement_float_put(VerbaLinea *out, double value);

// The rows of a table of keys at most. The read of the keys marks each row that it saw with one bit of a 64-bit word
#define STATEMENT_KEYS_MOST 64u

// The table of keys `table_` and the count of its rows. A table of more than STATEMENT_KEYS_MOST rows does not compile
#define STATEMENT_KEYS(table_)                                                                                         \
    (table_),                                                                                                          \
        (unsigned int)((EMBED_SIZEOF(table_) / EMBED_SIZEOF((table_)[0])) +                                            \
                       (0u * EMBED_SIZEOF(struct {                                                                     \
                            _Static_assert((EMBED_SIZEOF(table_) / EMBED_SIZEOF((table_)[0])) <= STATEMENT_KEYS_MOST,  \
                                           "a table of keys holds STATEMENT_KEYS_MOST rows at most");                  \
                            unsigned int rows;                                                                         \
                        })))

#endif
