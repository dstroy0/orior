// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_internal.h: what the sources of the read of a skeleton share. That is the words of a statement, and the
// read of one word as a number, a truth, a color or a code. Then it is the read of the keys of a record through its
// table of keys. The sources of the skeleton alone include this (skeleton.c, skeleton_words.c,
// skeleton_statement.c, skeleton_attachment.c, skeleton_resolve.c, skeleton_animation.c)
#ifndef REDDO2D_SKELETON_INTERNAL_H
#define REDDO2D_SKELETON_INTERNAL_H
#include "skeleton.h"

// the bits of `given` hold one value each
_Static_assert(REDDO2D_CONSTRAINT_VALUES <= 32u, "the values of a record must fit the bits of `given`");

// A word of a statement: its bytes in the text of the file, without the quotes of a quoted word
typedef struct
{
    const char *text;
    unsigned int length;
} SkeletonWord;

// The types of the value of a key: a number, a truth, a color of 8 digits, and a dark color of 6 digits. Then a word
// of a table of words, a name, the names up to the next key, and a text of the file
#define SKELETON_NUMBER 0u
#define SKELETON_TRUTH 1u
#define SKELETON_COLOR 2u
#define SKELETON_DARK 3u
#define SKELETON_WORD 4u
#define SKELETON_NAME 5u
#define SKELETON_LIST 6u
#define SKELETON_TEXT 7u

// The tables of words of SKELETON_WORD, by their place in s_word_tables of skeleton_words.c
#define SKELETON_WORDS_INHERIT 0u
#define SKELETON_WORDS_BLEND 1u
#define SKELETON_WORDS_POSITION 2u
#define SKELETON_WORDS_SPACING 3u
#define SKELETON_WORDS_ROTATE 4u
#define SKELETON_WORDS_TYPE 5u
#define SKELETON_WORDS_SHAPE 6u
#define SKELETON_WORDS_DIRECTION 7u
#define SKELETON_WORDS_CURVE 8u
#define SKELETON_WORDS_TABLES 9u

// A key of a record: its word, and the place of its value in the row of the record. Then the type of its value, and
// the table of words of a SKELETON_WORD. For a SKELETON_NAME, a SKELETON_LIST or a SKELETON_TEXT, `place` names which
// field of the record takes it
typedef struct
{
    const char *word;
    unsigned char place;
    unsigned char type;
    unsigned char words;
} SkeletonKey;

// The keys of a record, as the read of the keys gives them to it. `value` and `given` are its row. `name` takes its
// SKELETON_NAME. The list takes each word of a SKELETON_LIST as the place of the word in the text, in the table of
// links from `links_count`. `text` takes each SKELETON_TEXT as a place and a length, two for each place
typedef struct
{
    const SkeletonKey *keys;
    unsigned int keys_count;
    double *value;
    unsigned int *given;
    char *name;
    unsigned int *links;
    unsigned int links_room;
    unsigned int *links_count;
    unsigned int *first_link;
    unsigned int *link_count;
    unsigned int *text;
} SkeletonRecord;

// The state of the read across the lines. It holds the skeleton, the walk, and the line. Then it holds the block that
// is open, and the records that the open block puts things into. Then come the time and the curve of the keys. Last is
// the deform key that a line of `vertices` adds to, REDDO2D_NONE where the line before was no deform key
typedef struct
{
    Reddo2dSkeleton *skeleton;
    const char *text;
    unsigned int walk;
    unsigned int line;
    int headed;
    unsigned int block;
    unsigned int skin;
    unsigned int attachment;
    unsigned int animation;
    int timed;
    double time;
    unsigned int curve;
    float bezier[4];
    unsigned int deform;
} SkeletonRead;

// the blocks that a line can lie in: the top, a skin, the body of an attachment that can begin, that body, an animation
#define SKELETON_TOP 0u
#define SKELETON_SKIN 1u
#define SKELETON_ATTACHMENT 2u
#define SKELETON_BODY 3u
#define SKELETON_ANIMATION 4u

// The words of the `length` bytes at `text` into `words`, which holds REDDO2D_WORDS, and their count into `count`. The
// answer is REDDO2D_READ, REDDO2D_WORD_COUNT past REDDO2D_WORDS, or REDDO2D_UNKNOWN for a quote that does not close
unsigned int skeleton_words_split(const char *text, unsigned int length, SkeletonWord *words, unsigned int *count);
// whether the word is the terminated `other`
int skeleton_word_is(SkeletonWord word, const char *other);
// The word read as a number into `value`: REDDO2D_READ, or REDDO2D_NUMBER
unsigned int skeleton_number(SkeletonWord word, double *value);
// The word read as a truth, a color of `digits` hex digits, or a code of the table `table`, into `value`. The answer is
// REDDO2D_READ, REDDO2D_NUMBER for a truth or a color that does not read, or REDDO2D_UNKNOWN for a word of no row
unsigned int skeleton_truth(SkeletonWord word, double *value);
unsigned int skeleton_color(SkeletonWord word, unsigned int digits, double *value);
unsigned int skeleton_code(SkeletonWord word, unsigned int table, unsigned int *code);
// The word into `name` of REDDO2D_CHAIN_BYTES, 0 after its end: REDDO2D_READ, or REDDO2D_TEXT_LONG
unsigned int skeleton_name_set(char *name, SkeletonWord word);
// The `count` words at `words` read as keys and values into `record`, with each key at most once. The answer is
// REDDO2D_READ, or a refusal of skeleton_format.md
unsigned int skeleton_keys_read(const SkeletonRead *read, const SkeletonWord *words, unsigned int count,
                                const SkeletonRecord *record);
// The name of a new record from the second word. The answer is REDDO2D_READ, REDDO2D_WORD_COUNT for a statement with
// no name, or REDDO2D_TEXT_LONG
EMBED_INLINE unsigned int skeleton_named(const SkeletonWord *words, unsigned int count, char *name)
{
    return (count < 2u) ? REDDO2D_WORD_COUNT : skeleton_name_set(name, words[1]);
}

// a record whose keys the read of the keys gives, with only a row of values
EMBED_INLINE SkeletonRecord skeleton_record(const SkeletonKey *keys, unsigned int keys_count, double *value,
                                            unsigned int *given)
{
    return (SkeletonRecord){.keys = keys, .keys_count = keys_count, .value = value, .given = given};
}

// the table of keys `table_` and the count of its rows
#define SKELETON_KEYS(table_) (table_), (unsigned int)(sizeof(table_) / sizeof((table_)[0]))

// An attachment of the open skin, with its keys, and a statement of the body of the open attachment. The answer of
// the body is REDDO2D_NONE for a statement that is no part of it. Each other answer is REDDO2D_READ, or a refusal
// (skeleton_attachment.c)
unsigned int skeleton_attachment_read(SkeletonRead *read, const SkeletonWord *words, unsigned int count);
unsigned int skeleton_body_read(SkeletonRead *read, const SkeletonWord *words, unsigned int count);
// The statement of the words of one line read in the first walk. `at` is the place of the line in the text, and
// `next` the place of the line after it. The answer is REDDO2D_READ, or a refusal of skeleton_format.md
unsigned int skeleton_statement_read(SkeletonRead *read, const SkeletonWord *words, unsigned int count, unsigned int at,
                                     unsigned int next);
// The statement of one line of an animation read in the second walk: its words, and the `length` bytes of the line
// at `line`. The answer is REDDO2D_READ, or a refusal of skeleton_format.md
unsigned int skeleton_animation_read(SkeletonRead *read, const SkeletonWord *words, unsigned int count,
                                     const char *line, unsigned int length);
// whether the rows of the timelines are in the order of their verbs: 1, or 0
int skeleton_timelines_sorted(void);
// The names of the first walk found: the parents of the bones, and the bones of the `slot` records. Then the links,
// the targets, and the `slot` of each attachment. Then each value left out takes its value. The answer is
// REDDO2D_READ, or a refusal at the line in `line_out` (skeleton_resolve.c)
unsigned int skeleton_resolved(Reddo2dSkeleton *skeleton, unsigned int *line_out);
// The parent mesh of each linked mesh, found after the sort of the attachments. The parent is the mesh of the name
// `parent` in the same `slot` and in the skin `skin`, `default` where it names none. The answer is REDDO2D_READ, or a
// refusal at the line in `line_out` (skeleton_resolve.c)
unsigned int skeleton_linked_resolved(Reddo2dSkeleton *skeleton, unsigned int *line_out);
// Each deform key checked against its mesh or its path: the attachment of its name in its `slot`, in the first skin
// that has one. Its offsets lie inside the values of the vertices of the attachment. The answer is REDDO2D_READ, or a
// refusal at the line in `line_out` (skeleton_resolve.c)
unsigned int skeleton_deforms_resolved(const Reddo2dSkeleton *skeleton, unsigned int *line_out);

#endif
