// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_internal.h: what the sources of the import of Spine share. A binary of Spine becomes its JSON first
// (spine_binary_internal.h). The import parses the JSON once (spine.c). It
// writes the head, the bones, the `slot` records, the constraints and the events (spine_record.c). The skins and their
// attachments follow (spine_skin.c), and the animations come last (spine_animation.c).
//
// The bones and the `slot` records of Spine lie in one table each, sorted once by their names in Spine. A find is a
// binary search. The reads of the values of a node and the writes of the words go through spine_value.c. The ruleset of
// the version gives each member of the JSON, each sign and each default (spine_rule.c)
#ifndef REDDO2D_SPINE_INTERNAL_H
#define REDDO2D_SPINE_INTERNAL_H
#include "../../formats/cfg_json/cfg_json.h"
#include "png_art.h"
#include "rules.h"
#include "skeleton.h"
#include "spine.h"
#include "statement.h"

// The version of Spine as one number: 100 times the major version, and the minor version
#define SPINE_VERSION(major_, minor_) ((100u * (major_)) + (minor_))

// the first and the last versions of Spine that the import reads
#define SPINE_VERSION_FIRST SPINE_VERSION(3u, 5u)
#define SPINE_VERSION_LAST SPINE_VERSION(4u, 3u)

// The count of the rows of a static table. The cast narrows an embed_word, and no table of the import holds 100 rows
#define SPINE_ROWS(rows_) (unsigned int)(EMBED_SIZEOF(rows_) / EMBED_SIZEOF((rows_)[0]))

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
// follows. That is the name of an attachment, an offset of the draw order, or the slots of a folder. Then comes its
// target, a place in the table of the records of its timeline.
//
// Then comes the node of the skin of a deform key. Each node is 0 where the key has none. Last are the place of the
// rule of its timeline in the ruleset, and the count of the rows after that rule.
//
// `turns` is the degrees that the angle of the key and that of the next key take on. A version before 4.0 turns the
// shorter way round between two keys, and reddo2d turns by the difference of their angles.
//
// `delay` is the seconds of an image of a sequence key. A key that gives none has those of the key before it
typedef struct
{
    double time;
    double turns[2];
    double delay;
    unsigned int walk;
    unsigned int timeline;
    unsigned int node;
    unsigned int next;
    unsigned int data;
    unsigned int target;
    unsigned int skin;
    unsigned int rule;
    unsigned int rows;
} SpineKey;

// A member of the JSON that the import does not know. It holds the bytes of its name in the text with their count, and
// the place of its table among the tables of the walk. Last is the node of its name
typedef struct
{
    const char *word;
    unsigned int length;
    unsigned int table;
    unsigned int node;
} SpineUnknown;

// The tables of the walk of the members. They are the file itself, the head, the bones, the `slot` records and the
// constraints of each kind. Then come the events, the skins, the attachments of each type, the animations and the keys
// of an event
#define SPINE_MEMBERS_FILE 0u
#define SPINE_MEMBERS_HEAD 1u
#define SPINE_MEMBERS_BONE 2u
#define SPINE_MEMBERS_SLOT 3u
#define SPINE_MEMBERS_CONSTRAINT 4u
#define SPINE_MEMBERS_EVENT (SPINE_MEMBERS_CONSTRAINT + REDDO2D_CONSTRAINT_KINDS)
#define SPINE_MEMBERS_SKIN (SPINE_MEMBERS_EVENT + 1u)
#define SPINE_MEMBERS_ATTACHMENT (SPINE_MEMBERS_SKIN + 1u)
#define SPINE_MEMBERS_ANIMATION (SPINE_MEMBERS_ATTACHMENT + 7u)
#define SPINE_MEMBERS_EVENT_KEY (SPINE_MEMBERS_ANIMATION + 1u)

// An import. It holds the text of the JSON with its tokens, and whether a binary gave that text. Then come the line of
// the text that it writes, the version of the shape that it reads, and the version that the file gives. A version of a
// form that does not read counts as one after the last. Then come the tables of the records, each with its count. For
// each place in the order of the file, the order of a table holds the place of its record.
//
// Then come the keys of one animation with their count, and the owner of the cells. Then comes the node of the last
// read, for the line of a refusal. Last are the text of the notes, EMBED_NULL for none, and the table of the unknown
// members with their count. The walk of the members counts them where the table is EMBED_NULL. `boxed` gets whether the
// head has its place and its size, EMBED_NULL where the caller does not close the head.
//
// `parts` takes the images of the attachments, EMBED_NULL where the caller takes none. `rules` is the ruleset of the
// version
typedef struct
{
    const char *text;
    const CfgJsonToken *tokens;
    embed_bool binary;
    VerbaLinea *out;
    unsigned int version;
    unsigned int given;
    SpineRecord *records[SPINE_TABLES];
    unsigned int *orders[SPINE_TABLES];
    unsigned int counts[SPINE_TABLES];
    SpineKey *keys;
    unsigned int keys_count;
    const CellOwner *owner;
    unsigned int node;
    PlatformText *notes;
    SpineUnknown *unknown;
    unsigned int unknown_count;
    unsigned int *boxed;
    PlatformText *parts;
    const Reddo2dRules *rules;
} SpineImport;

// the words of the kinds of a constraint, in the order of skeleton.h. Each is the name of its record in the ruleset
static const char *const spine_kind_words[REDDO2D_CONSTRAINT_KINDS] = {"ik", "transform", "path", "physics", "slider"};

// the rules of a record of the ruleset, but the timelines and their rows
typedef struct
{
    const Reddo2dRule *rows;
    unsigned int count;
} SpineRules;

// The members of a record that the import knows: the members of its rules, and more members that other records of the
// ruleset hold. A ruleset gives an animation two names for each of its timelines at most
#define SPINE_MEMBERS_MORE 32u
typedef struct
{
    SpineRules rules;
    const char *more[SPINE_MEMBERS_MORE];
    unsigned int more_count;
} SpineMembers;

// The kinds of a text of Spine. A text holds any byte but a double quote, and a name also holds no blank and no
// bracket. A link of a chain also holds no dot
#define SPINE_TEXT 0u
#define SPINE_NAME 1u
#define SPINE_LINK 2u

// the numbers of a list that change sign: the numbers at the even places (0) or at the odd places (1), or none
#define SPINE_FLIP_ODD 1u
#define SPINE_FLIP_NONE 2u

// The node of the member `name` of the object `node`, 0 where it has none
unsigned int spine_member(const SpineImport *import, unsigned int node, const char *name);
// The count of the elements of the array or of the members of the object `node`, 0 for another node or the node 0
unsigned int spine_count(const SpineImport *import, unsigned int node);
// The member `name` of the object `node` read as a number into `value`, or the node `node` itself where `name` is
// EMBED_NULL. A number in quotes reads as the same number. The value stays where the node has no such member. The
// answer is REDDO2D_READ, or REDDO2D_NUMBER for a value that is no finite number
unsigned int spine_number(SpineImport *import, unsigned int node, const char *name, double *value);
// The member `name` read as a truth into `value`, in quotes or not, as above
unsigned int spine_truth(SpineImport *import, unsigned int node, const char *name, embed_bool *value);
// The member `name` read as a text of the kind `kind` into `out` of `room` bytes, or the node itself where `name` is
// EMBED_NULL. A node with no such member gives an empty text. The answer is REDDO2D_READ, REDDO2D_UNKNOWN for a byte
// that the kind does not hold, or REDDO2D_TEXT_LONG
unsigned int spine_text(SpineImport *import, unsigned int node, const char *name, unsigned int kind, char *out,
                        unsigned int room);
// The place of the record of the name `name` among the `count` records of `table`, sorted by name, or REDDO2D_NONE
// where none has it. The name fills REDDO2D_CHAIN_BYTES bytes, with zeros after its end
unsigned int spine_found(const SpineRecord *table, unsigned int count, const char *name);
// The place in the table `table` of the record that the member `name` names, or the node itself where `name` is
// EMBED_NULL, into `place`. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN, or a refusal of spine_text
unsigned int spine_record_named(SpineImport *import, unsigned int node, const char *name, unsigned int table,
                                unsigned int *place);
// whether the terminated words `one` and `other` are the same
embed_bool spine_same(const char *one, const char *other);
// The ruleset of the version of the import read into `rules` and given to the import. Its tables take a cell from the
// owner of the import into `cell`, which the caller gives back. The answer is REDDO2D_READ, or a refusal of
// reddo2d_rules.bundled (spine_rule.c)
unsigned int spine_rules_begun(SpineImport *import, Reddo2dRules *rules, void **cell);
// The place of the record `name` of the type `type` in the ruleset, REDDO2D_NONE for none. A type of EMBED_NULL takes
// each
unsigned int spine_ruled(const SpineImport *import, const char *name, const char *type);
// the rules of the record `record`, none for the record REDDO2D_NONE
SpineRules spine_record_rules(const SpineImport *import, unsigned int record);
// the rule of the key `key` of reddo2d among `rules`, EMBED_NULL for none
const Reddo2dRule *spine_rule_found(SpineRules rules, const char *key);
// The node of the member of the rule `rule` in the object `node`, by its first name or its second. The answer is 0
// where the object has none and for a rule of EMBED_NULL
unsigned int spine_ruled_member(const SpineImport *import, unsigned int node, const Reddo2dRule *rule);
// the node of the member of the key `key` among `rules`, as above
unsigned int spine_key_member(const SpineImport *import, unsigned int node, SpineRules rules, const char *key);
// the node of the member of the object `node` that holds the record `record` of the ruleset, as above
unsigned int spine_record_member(const SpineImport *import, unsigned int node, unsigned int record);
// The members of the object `node` that the ruleset refuses. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN for one
// that is there, is not false and is not empty
unsigned int spine_refused(SpineImport *import, unsigned int node, SpineRules rules);
// The row `rule` of the object `node` put on the line as its key and its value. The object gives its member, or the row
// is `given` and puts its default. The answer is REDDO2D_READ, or a refusal of a read
unsigned int spine_rule_put(SpineImport *import, unsigned int node, const Reddo2dRule *rule);
// each row of `rules` put as above, but the rows of the `own_count` keys `own`
unsigned int spine_rules_put(SpineImport *import, unsigned int node, SpineRules rules, const char *const *own,
                             unsigned int own_count);
// A space and the number `number` put on `out` as a decimal with no exponent, to 9 significant digits, which a float
// reads back whole
void spine_number_put(VerbaLinea *out, double number);
// A space and the word `word` put on `out`, in double quotes where it holds a blank
void spine_word_put(VerbaLinea *out, const char *word);
// The `count` numbers of the array `array` from its element `first` put on the lines of the word `word`, a few on each
// line. The numbers whose place in the list is even or odd as `flip` gives change sign. Each number is `scale` times
// the number that goes out. The answer is REDDO2D_READ, or a refusal of spine_number
unsigned int spine_list_put(SpineImport *import, const char *word, unsigned int array, unsigned int first,
                            unsigned int count, unsigned int flip, double scale);

// The line of the JSON that holds the node `node`, from 1
unsigned int spine_line(const SpineImport *import, unsigned int node);
// A note put on the notes as one line: the line of the node `node`, the text `text`, and the bytes of the node `word`
// in the JSON. The note names no word where `word` is 0 or is no text and no number. The line is 0 for a binary, as a
// line of its JSON names no line of the file. A call with no notes puts none
void spine_note_put(const SpineImport *import, unsigned int node, const char *text, unsigned int word);
// A note for each member that the import does not know, one for each name of a table, at the first record that has it.
// The notes go out in the order of the file (spine_note.c). The answer is REDDO2D_READ or REDDO2D_NO_CELL
unsigned int spine_unknown_noted(SpineImport *import);
// The walk of the members of the object `node`, a record of the table `table`. The call adds one to the count of the
// unknown members for each member that `known` does not have. It also fills the table of them, where that table is
// there. The walk of the import runs once to count and once to fill, and so each member fits
void spine_members_walked(SpineImport *import, unsigned int table, unsigned int node, const SpineMembers *known);
// the members that hold each record of the ruleset whose name is one of the `count` names `names`, added to `known`
void spine_members_gathered(const SpineImport *import, const char *const *names, unsigned int count,
                            SpineMembers *known);
// The walks of the members of each record. The first takes the head, the bones, the `slot` records, the constraints and
// the events. The second takes the skins with their attachments, and the third the animations with their event keys
void spine_records_members(SpineImport *import);
void spine_skins_members(SpineImport *import);
void spine_animations_members(SpineImport *import);

// The head, the bones, the `slot` records, the constraints and the events of the import, the skeleton named `name`.
// The answer is REDDO2D_READ or a refusal of reddo2d_spine_imported
unsigned int spine_records_written(SpineImport *import, const char *name);
// The skins and their attachments, as above
unsigned int spine_skins_written(SpineImport *import);
// The file `file` of the folder of the art, terminated and with no `.png`, as its part into `part_out`. The answer is
// that of reddo2d_png_part_named. A file is below REDDO2D_CHAIN_BYTES bytes, as reddo2d_spine_image_named gives it
// (spine_cut.c)
unsigned int spine_file_part(const char *file, Reddo2dPngPart *part_out);
// The most keys of one animation of the import into `most_keys`, for the room of its keys. The answer is
// REDDO2D_READ, or a refusal of the walk of the timelines
unsigned int spine_keys_counted(SpineImport *import, unsigned int *most_keys);
// The animations, as above, each through the room of the keys
unsigned int spine_animations_written(SpineImport *import);

#endif
