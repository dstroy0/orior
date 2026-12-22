// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_internal.h: what the sources of the import of Spine share. A binary of Spine becomes its JSON first
// (spine_binary_internal.h). The import parses the JSON once (spine.c). It
// writes the head, the bones, the `slot` records, the constraints and the events (spine_record.c). The skins and their
// attachments follow (spine_skin.c), and the animations come last (spine_animation.c).
//
// The bones and the `slot` records of Spine lie in one table each, sorted once by their names in Spine. A find is a
// binary search. The reads of the values of a node and the writes of the words go through spine_value.c
#ifndef REDDO2D_SPINE_INTERNAL_H
#define REDDO2D_SPINE_INTERNAL_H
#include "../../formats/cfg_json/cfg_json.h"
#include "skeleton.h"
#include "spine.h"
#include "statement.h"

// The version of Spine as one number: 100 times the major version, and the minor version
#define SPINE_VERSION(major_, minor_) ((100u * (major_)) + (minor_))

// the first and the last versions of Spine that the import reads
#define SPINE_VERSION_FIRST SPINE_VERSION(3u, 5u)
#define SPINE_VERSION_LAST SPINE_VERSION(4u, 3u)

// The count of the rows of a static table. The cast narrows a size_t, and no table of the import holds 100 rows
#define SPINE_ROWS(rows_) (unsigned int)(sizeof(rows_) / sizeof((rows_)[0]))

// A bone, a `slot` or a constraint of Spine. It holds its name in Spine and its chain in the text. It holds its place
// in the order of the file, and its node in the JSON. Then come the kind of a constraint, as skeleton.h numbers it, and
// 0 for another record. Last are the mixes of a transform that act, as bits in the order of its mixes
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    char chain[REDDO2D_CHAIN_BYTES];
    unsigned int order;
    unsigned int node;
    unsigned int kind;
    unsigned int mapped;
} SpineRecord;

// The tables of the records of an import: the bones, the `slot` records and the constraints
#define SPINE_BONES 0u
#define SPINE_SLOTS 1u
#define SPINE_CONSTRAINTS 2u
#define SPINE_TABLES 3u

// A key of an animation. It holds its time, its place in the walk of the timelines, and its timeline as skeleton.h
// numbers it. Then come its node in the JSON and the node of the next key of its timeline. A node of its own data
// follows: the name of a mesh, or an offset of the draw order. Then comes its target, a place in the table of the
// records of its timeline.
//
// Last is the node of the skin of a deform key. Each node is 0 where the key has none
typedef struct
{
    double time;
    unsigned int walk;
    unsigned int timeline;
    unsigned int node;
    unsigned int next;
    unsigned int data;
    unsigned int target;
    unsigned int skin;
} SpineKey;

// An import. It holds the text of the JSON with its tokens, the line of the text that it writes, and the version of
// Spine. Then come the tables of the records, each with its count. For each place in the order of the file, the order
// of a table holds the place of its record. Then come the keys of one animation with their count, and the owner of
// the cells. Last is the node of the last read, for the line of a refusal
typedef struct
{
    const char *text;
    const CfgJsonToken *tokens;
    VerbaLinea *out;
    unsigned int version;
    SpineRecord *records[SPINE_TABLES];
    unsigned int *orders[SPINE_TABLES];
    unsigned int counts[SPINE_TABLES];
    SpineKey *keys;
    unsigned int keys_count;
    const CellOwner *owner;
    unsigned int node;
} SpineImport;

// The kinds of a value of a row. They are a number, a truth, a word, and a text in double quotes where it holds a
// blank. Then come the chain of a bone, the chain of a `slot`, and the chains of a list of bones
#define SPINE_ROW_NUMBER 0u
#define SPINE_ROW_TRUTH 1u
#define SPINE_ROW_WORD 2u
#define SPINE_ROW_TEXT 3u
#define SPINE_ROW_BONE 4u
#define SPINE_ROW_SLOT 5u
#define SPINE_ROW_BONES 6u

// The marks of a row. The first changes the sign of a number or the truth. The second puts the default into the text
// where the member is absent
#define SPINE_ROW_NEGATE 1u
#define SPINE_ROW_ALWAYS 2u

// A row of a record. It holds the member of the JSON, the key of the text, the kind of its value and its marks. Last
// is the default of Spine where the member is absent
typedef struct
{
    const char *member;
    const char *word;
    unsigned int kind;
    unsigned int marks;
    double fallback;
} SpineRow;

// The kinds of a text of Spine. A text holds any byte but a double quote, and a name also holds no blank and no
// bracket. A link of a chain also holds no dot
#define SPINE_TEXT 0u
#define SPINE_NAME 1u
#define SPINE_LINK 2u

// The numbers of a list that change sign: none, or the numbers at the even places or at the odd places. With
// SPINE_FLIP_HALF each number goes out at its half, as Spine gives each end of an edge at twice its vertex
#define SPINE_FLIP_NONE 2u
#define SPINE_FLIP_HALF 3u

// The node of the member `name` of the object `node`, 0 where it has none
unsigned int spine_member(const SpineImport *import, unsigned int node, const char *name);
// The count of the elements of the array or of the members of the object `node`, 0 for another node or the node 0
unsigned int spine_count(const SpineImport *import, unsigned int node);
// The member `name` of the object `node` read as a number into `value`, or the node `node` itself where `name` is NULL.
// The value stays where the node has no such member. The answer is REDDO2D_READ, or REDDO2D_NUMBER
unsigned int spine_number(SpineImport *import, unsigned int node, const char *name, double *value);
// The member `name` read as a truth into `value`, as above
unsigned int spine_truth(SpineImport *import, unsigned int node, const char *name, embed_bool *value);
// The member `name` read as a text of the kind `kind` into `out` of `room` bytes, or the node itself where `name` is
// NULL. A node with no such member gives an empty text. The answer is REDDO2D_READ, REDDO2D_UNKNOWN for a byte that
// the kind does not hold, or REDDO2D_TEXT_LONG
unsigned int spine_text(SpineImport *import, unsigned int node, const char *name, unsigned int kind, char *out,
                        unsigned int room);
// The place of the record of the name `name` among the `count` records of `table`, sorted by name, or REDDO2D_NONE
// where none has it. The name fills REDDO2D_CHAIN_BYTES bytes, with zeros after its end
unsigned int spine_found(const SpineRecord *table, unsigned int count, const char *name);
// The place in the table `table` of the record that the member `name` names, or the node itself where `name` is NULL,
// into `place`. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN, or a refusal of spine_text
unsigned int spine_record_named(SpineImport *import, unsigned int node, const char *name, unsigned int table,
                                unsigned int *place);
// The `count` rows `rows` of the object `node` put on the line, each member that the object gives and each row marked
// SPINE_ROW_ALWAYS. The answer is REDDO2D_READ, or a refusal of a read
unsigned int spine_rows_put(SpineImport *import, unsigned int node, const SpineRow *rows, unsigned int count);
// A space and the number `number` put on `out` as a decimal with no exponent, to 9 significant digits, which a float
// reads back whole
void spine_number_put(VerbaLinea *out, double number);
// A space and the word `word` put on `out`, in double quotes where it holds a blank
void spine_word_put(VerbaLinea *out, const char *word);
// The `count` numbers of the array `array` from its element `first` put on the lines of the word `word`, a few on each
// line. The numbers whose place in the list is even or odd as `flip` gives change sign. The answer is REDDO2D_READ, or
// a refusal of spine_number
unsigned int spine_list_put(SpineImport *import, const char *word, unsigned int array, unsigned int first,
                            unsigned int count, unsigned int flip);

// The head, the bones, the `slot` records, the constraints and the events of the import, the skeleton named `name`.
// The answer is REDDO2D_READ or a refusal of reddo2d_spine_imported
unsigned int spine_records_written(SpineImport *import, const char *name);
// The skins and their attachments, as above
unsigned int spine_skins_written(SpineImport *import);
// The most keys of one animation of the import into `most_keys`, for the room of its keys. The answer is
// REDDO2D_READ, or a refusal of the walk of the timelines
unsigned int spine_keys_counted(SpineImport *import, unsigned int *most_keys);
// The animations, as above, each through the room of the keys
unsigned int spine_animations_written(SpineImport *import);

#endif
