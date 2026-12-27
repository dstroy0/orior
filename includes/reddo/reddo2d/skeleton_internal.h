// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_internal.h: what the sources of the read of a skeleton share. That is the state of the read across
// the lines, and the tables of words of Spine. The words of a statement and the read of the keys of a record come
// from statement.h. The sources of the skeleton alone include this (skeleton.c, skeleton_rules.c,
// skeleton_statement.c, skeleton_attachment.c, skeleton_resolve.c, skeleton_animation.c)
#ifndef REDDO2D_SKELETON_INTERNAL_H
#define REDDO2D_SKELETON_INTERNAL_H
#include "rules.h"
#include "skeleton.h"
#include "statement.h"

// the bits of `given` hold one value each
_Static_assert(REDDO2D_CONSTRAINT_VALUES <= 32u, "the values of a record must fit the bits of `given`");

// The tables of words of STATEMENT_WORD, by their place in skeleton_words()
#define SKELETON_WORDS_INHERIT 0u
#define SKELETON_WORDS_BLEND 1u
#define SKELETON_WORDS_POSITION 2u
#define SKELETON_WORDS_SPACING 3u
#define SKELETON_WORDS_ROTATE 4u
#define SKELETON_WORDS_TYPE 5u
#define SKELETON_WORDS_SHAPE 6u
#define SKELETON_WORDS_DIRECTION 7u
#define SKELETON_WORDS_CURVE 8u
#define SKELETON_WORDS_SEQUENCE 9u
#define SKELETON_WORDS_PROPERTY 10u
#define SKELETON_WORDS_SCALE 11u
#define SKELETON_WORDS_TABLES 12u
// the numbers of a map of a transform constraint
#define SKELETON_MAP_NUMBERS 4u

// The records of the ruleset of a skeleton (rulesets/skeleton.rrs). The constraints stand in the order of their kinds,
// and the types of an attachment from SKELETON_RULES_REGION in the order of their codes. SKELETON_RULES_KEYED is the
// key of an event in an animation, and SKELETON_RULES_ATTACHMENT has the values that each type of attachment shares
#define SKELETON_RULES_BONE 0u
#define SKELETON_RULES_SLOT 1u
#define SKELETON_RULES_IK 2u
#define SKELETON_RULES_EVENT (SKELETON_RULES_IK + REDDO2D_CONSTRAINT_KINDS)
#define SKELETON_RULES_KEYED 8u
#define SKELETON_RULES_SKIN 9u
#define SKELETON_RULES_TAG 10u
#define SKELETON_RULES_PAINT 11u
#define SKELETON_RULES_ATTACHMENT 12u
#define SKELETON_RULES_REGION 13u
#define SKELETON_RULES_PSD 20u
#define SKELETON_RULES 21u
_Static_assert(REDDO2D_CONSTRAINT_VALUES <= REDDO2D_RULE_VALUES, "the values of a record must fit those of a ruleset");

// The rules of a record, in the tables of the ruleset (rules.h). First are its keys with their count, and then the
// default of each of its values. Last is the place of the value that each one takes where the text leaves it out
typedef struct
{
    const StatementKey *keys;
    unsigned int count;
    const double *defaults;
    const unsigned char *taken;
} SkeletonRules;

// whether the program has the ruleset of a skeleton: 1, or 0 (skeleton_rules.c)
int skeleton_rules_ready(void);
// the rules of the record `record`, a SKELETON_RULES_* (skeleton_rules.c)
const SkeletonRules *skeleton_rules(unsigned int record);
// the keys of the record `record_` and their count, as two arguments
#define SKELETON_RULED(record_) skeleton_rules(record_)->keys, skeleton_rules(record_)->count
// the tables of words of the skeleton (skeleton_rules.c)
const StatementWords *skeleton_words(void);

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

// An attachment of the open skin, with its keys, and a statement of the body of the open attachment. The answer of
// the body is REDDO2D_NONE for a statement that is no part of it. Each other answer is REDDO2D_READ, or a refusal
// (skeleton_attachment.c)
unsigned int skeleton_attachment_read(SkeletonRead *read, const StatementWord *words, unsigned int count);
// A skin placeholder of a `placeholder` statement, as an attachment with no skin and no keys. The answer is
// REDDO2D_READ, or a refusal (skeleton_attachment.c)
unsigned int skeleton_placeholder_read(SkeletonRead *read, const StatementWord *words, unsigned int count);
unsigned int skeleton_body_read(SkeletonRead *read, const StatementWord *words, unsigned int count);
// The statement of the words of one line read in the first walk. `at` is the place of the line in the text, and
// `next` the place of the line after it. The answer is REDDO2D_READ, or a refusal of skeleton_format.md
unsigned int skeleton_statement_read(SkeletonRead *read, const StatementWord *words, unsigned int count,
                                     unsigned int at, unsigned int next);
// The statement of one line of an animation read in the second walk: its words, and the `length` bytes of the line
// at `line`. The answer is REDDO2D_READ, or a refusal of skeleton_format.md
unsigned int skeleton_animation_read(SkeletonRead *read, const StatementWord *words, unsigned int count,
                                     const char *line, unsigned int length);
// The curve of its own and the states of the handles that the statement of `key` gives, from the `count` words after
// its brackets. The answer is REDDO2D_READ, or a refusal (skeleton_curve.c)
unsigned int skeleton_curve_read(const SkeletonRead *read, Reddo2dKey *key, const StatementWord *words,
                                 unsigned int count);
// The lines of the text of `read` from the byte `at` to before `to`, each given to the walk of `read`. The first line
// comes after `read->line`, and the walk moves that on. The answer is REDDO2D_READ, or the refusal of a line
// (skeleton.c)
unsigned int skeleton_walked(SkeletonRead *read, unsigned int at, unsigned int to);
// The string of a record put into the table of strings of `skeleton`, from its place `at` in the text `text`, with its
// new place in `at`. A place of 0 is no text. 1, or 0 where the table has no room (skeleton.c)
int skeleton_string_put(Reddo2dSkeleton *skeleton, const char *text, unsigned int *at, unsigned int length);
// The start of the statement of a key: its name, its timeline and its bracket. `kind` is the kind of a constraint that
// stands before the name, REDDO2D_NONE for none. The name goes from `from` to before `end`, with its quotes, and `name`
// has its bytes. `verb` is the first byte of the timeline, and `rest` is the count of the bytes from there on
typedef struct
{
    unsigned int kind;
    const char *from;
    const char *end;
    const char *verb;
    unsigned int rest;
    char name[REDDO2D_CHAIN_BYTES];
} SkeletonKeyLine;
// The start of the statement of the `length` bytes at `text` into `line`. A statement with no name has an empty one.
// The answer is REDDO2D_READ, REDDO2D_TEXT_LONG, or REDDO2D_UNKNOWN for a blank before the bracket
// (skeleton_key_line.c)
unsigned int skeleton_key_line(const char *text, unsigned int length, SkeletonKeyLine *line);
// the bracket after the timeline of the key `line`, EMBED_NULL for none (skeleton_key_line.c)
const char *skeleton_key_bracket(StatementLine line);
// The place of the thing that the key `line` is about. It is REDDO2D_NONE where its name or its timeline names none. It
// is REDDO2D_NONE too where the name alone names two constraints (skeleton_animation.c)
unsigned int skeleton_key_target(const Reddo2dSkeleton *skeleton, const SkeletonKeyLine *line);
// The kind of the constraint of the key `key`, which is physics for a key of each global one (skeleton_curve.c)
unsigned int skeleton_key_constraint_kind(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
// The word of the kind `kind` of a constraint, and the kind of the word `word`, REDDO2D_NONE for another word
// (skeleton_key_line.c)
const char *skeleton_constraint_word(unsigned int kind);
unsigned int skeleton_constraint_kind(StatementWord word);
// the scope of the name of the thing at `place` (skeleton_key_line.c)
unsigned int skeleton_scope(const Reddo2dSkeleton *skeleton, unsigned int place);
// whether a constraint of another kind has the name of the constraint `constraint` (skeleton_key_line.c)
int skeleton_constraint_shared(const Reddo2dSkeleton *skeleton, unsigned int constraint);
// The name of the constraint `constraint` onto `out` as a key gives it. Its kind comes first where another kind has the
// name too (skeleton_key_line.c)
void skeleton_constraint_put(VerbaLinea *out, const Reddo2dSkeleton *skeleton, unsigned int constraint);
// the order of two keys of the table of names: by name, then by scope (skeleton.c)
int skeleton_name_order(const void *left, const void *right);
// The place of the thing of the kind `kind` that the longest front of `name` names, REDDO2D_NONE where none. The front
// ends before a dot, and `cut_out` takes the length of the front (skeleton_resolve.c)
unsigned int skeleton_front(const Reddo2dSkeleton *skeleton, const char *name, unsigned int kind,
                            unsigned int *cut_out);
// The records of a run of lines resolved against the names of `skeleton`. That is each bone, `slot` and constraint of
// its tables, which have those of the run alone. The answer is REDDO2D_READ, or a refusal (skeleton_resolve.c)
unsigned int skeleton_run_resolved(Reddo2dSkeleton *skeleton, const char *text);
// The parent of each bone and the bone of each `slot` found again by the names. The answer is REDDO2D_READ, or a
// refusal with its line in `line_out` (skeleton_resolve.c)
unsigned int skeleton_parents_resolved(Reddo2dSkeleton *skeleton, unsigned int *line_out);
// The values that the keys of the event or of the constraint at `place` leave out, taken from that record again. The
// read of a key takes them so (skeleton_animation.c)
void skeleton_keys_filled(Reddo2dSkeleton *skeleton, unsigned int place);
// The order of two keys in the table of keys: by timeline, then by target and time. The keys of the draw order and of
// the events go by time, then by target (skeleton.c)
int skeleton_key_order(const void *left, const void *right);
// The `slot` of the attachment `attachment`, its name in the `slot`, its image, the end of a clip, and the values that
// it leaves out. The answer is REDDO2D_READ, or a refusal (skeleton_resolve.c)
unsigned int skeleton_attachment_headed(const Reddo2dSkeleton *skeleton, Reddo2dAttachment *attachment);
// The same for each attachment of the tables, with the lists of its body checked and its bones found. The answer is
// REDDO2D_READ, or a refusal at the line in `line_out` (skeleton_resolve.c)
unsigned int skeleton_attachments_resolved(Reddo2dSkeleton *skeleton, const char *text, unsigned int *line_out);
// The attachments put in their order after a change of the table. The answer is REDDO2D_READ, or a refusal (skeleton.c)
unsigned int skeleton_attachments_ordered(Reddo2dSkeleton *skeleton, const CellOwner *owner);
// The same, with the parent of each linked mesh found again. The
// answer is REDDO2D_READ, or a refusal (skeleton.c)
unsigned int skeleton_attachments_sorted(Reddo2dSkeleton *skeleton, const CellOwner *owner);
// The links of the constraints and of the skin of `made` put in the place of those between the two places `links` of
// the table of `skeleton`. Each later link moves by the links that this adds (skeleton_put.c)
void skeleton_links_replaced(Reddo2dSkeleton *skeleton, Reddo2dSkeleton *made, const unsigned int *links);
// The skin or the animation whose statement is at the line `line`, a REDDO2D_SKELETON_PLACE, REDDO2D_NONE for none.
// Then the run of `args` put in the place of that statement, through the tables of `made`, which hold no record. The
// answer is that of reddo2d_skeleton_put (skeleton_put_head.c)
unsigned int skeleton_put_head_found(const Reddo2dSkeleton *skeleton, unsigned int line);
unsigned int skeleton_put_headed(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made, unsigned int place);
// The skin or the animation whose block is the `lines` lines from the line `line` on, a REDDO2D_SKELETON_PLACE,
// REDDO2D_NONE for none. Then the block at `place` taken from the tables with its records, but the lines after it stay.
// 1, or 0 where a key needs it (skeleton_put_block.c)
unsigned int skeleton_put_block_found(const Reddo2dSkeleton *skeleton, unsigned int line, unsigned int lines);
int skeleton_put_block_taken(Reddo2dSkeleton *skeleton, unsigned int place);
// The lines of `args`, which are one whole animation, put into the tables of its skeleton before the line `line`. The
// answer is that of reddo2d_skeleton_put (skeleton_put_block.c)
unsigned int skeleton_put_animation_come(const Reddo2dSkeletonCfg *args);
// the same for one whole skin
unsigned int skeleton_put_skin_come(const Reddo2dSkeletonCfg *args);
// The shapes, the numbers and the links of the attachments of `made` put after those of `skeleton`, which has room for
// them. The attachments then have the places there (skeleton_put_skin.c)
void skeleton_bodies_added(Reddo2dSkeleton *skeleton, const Reddo2dSkeleton *made);
// The links of each skin of the tables found. The answer is REDDO2D_READ, or a refusal at the line in `line_out`
// (skeleton_resolve.c)
unsigned int skeleton_skins_resolved(Reddo2dSkeleton *skeleton, const char *text, unsigned int *line_out);
// each line of a record of `skeleton` from the line `from` on moved by `added` lines (skeleton_put.c)
void skeleton_lines_moved(Reddo2dSkeleton *skeleton, unsigned int from, unsigned int added);
// The skin that has the `lines` lines from the line `line` on inside of its block, REDDO2D_NONE for none. Then the run
// of `args` put into that skin, through the tables of `made`, which hold no record. With REDDO2D_NONE for the skin, the
// run has statements of skin placeholders at the top. The answer is that of
// reddo2d_skeleton_put (skeleton_put_skin.c)
unsigned int skeleton_put_skin_found(const Reddo2dSkeleton *skeleton, unsigned int line, unsigned int lines);
unsigned int skeleton_put_skinned(const Reddo2dSkeletonCfg *args, Reddo2dSkeleton *made, unsigned int skin);
// The attachments and the keys of a skeleton put in their order again after a change of the places that they hold. A
// table that is in order stays as it is. The answer is REDDO2D_READ. Else the skeleton is not whole, and only a read of
// the text makes it so (skeleton.c)
unsigned int skeleton_places_sorted(Reddo2dSkeleton *skeleton, const CellOwner *owner);
// whether the rows of the timelines are in the order of their verbs: 1, or 0
int skeleton_timelines_sorted(void);
// The names of the first walk found in the text `text`: the parents of the bones, and the bones of the `slot` records.
// Then the links, the targets, and the `slot` of each attachment. Then each value left out takes its value. The answer
// is REDDO2D_READ, or a refusal at the line in `line_out` (skeleton_resolve.c)
unsigned int skeleton_resolved(Reddo2dSkeleton *skeleton, const char *text, unsigned int *line_out);
// The parent mesh of each linked mesh, found after the sort of the attachments. The parent is the mesh of the name
// `parent` in the same `slot` and in the skin `skin`, `default` where it names none. The answer is REDDO2D_READ, or a
// refusal at the line in `line_out` (skeleton_resolve.c)
unsigned int skeleton_linked_resolved(Reddo2dSkeleton *skeleton, const char *text, unsigned int *line_out);
// Each deform key checked against its mesh or its path: the attachment of its name in its `slot`, in the first skin
// that has one. Its offsets lie inside the values of the vertices of the attachment. The attachment of each sequence
// key has a sequence. The answer is REDDO2D_READ, or a refusal at the line in `line_out`
// (skeleton_resolve.c)
unsigned int skeleton_deforms_resolved(const Reddo2dSkeleton *skeleton, unsigned int *line_out);

// The keys of the record of the kind `kind`, REDDO2D_SKELETON_BONE, _SLOT, _EVENT or _CONSTRAINT, with their count into
// `count`. A constraint is of the kind `constraint`. The export to another program finds the value of a key by them
// (skeleton_rules.c)
const StatementKey *skeleton_record_keys(unsigned int kind, unsigned int constraint, unsigned int *count);
// the keys of an attachment of the type `type`, with their count into `count` (skeleton_rules.c)
const StatementKey *skeleton_attachment_keys(unsigned int type, unsigned int *count);

#endif
