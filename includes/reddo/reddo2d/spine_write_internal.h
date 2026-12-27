// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_write_internal.h: what the sources of the export to Spine share. A source holds the values of one record of the
// skeleton under the keys of reddo2d. The write of the rows takes each row of the ruleset, finds its key in the source,
// and puts its member on the JSON (spine_write_row.c). The export's own sources alone include this
#ifndef REDDO2D_SPINE_WRITE_INTERNAL_H
#define REDDO2D_SPINE_WRITE_INTERNAL_H
#include "pose.h"
#include "skeleton_internal.h"
#include "spine_write.h"

// the most texts, lists of links and lists of numbers of one source
#define SPINE_WRITE_TEXTS 5u
#define SPINE_WRITE_LINKS 6u
#define SPINE_WRITE_LISTS 4u

// The name of a bone or a `slot` in Spine. `links` is the count of the last links of the chain that it takes, and
// `place` is the place of its record
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int links;
    unsigned int place;
} SpineName;

// the most things that one export leaves out with a note
#define SPINE_WRITE_LOST 64u

// a thing that an export leaves out: its record in the ruleset and its word
typedef struct
{
    const char *table;
    const char *word;
} SpineWriteLost;

// An export: the skeleton, the ruleset, and the line of the JSON. `first` is 1 where the next member is the first of
// its bracket. Then come the names of the bones and of the `slot` records. Last are the line of the record that it
// writes, and the first refusal.
//
// `data_format` is one of the formats REDDO2D_DATA_JSON to REDDO2D_DATA_MINIMAL. `essential` is 1 where the values that
// the ruleset marks as `nonessential` stay out.
//
// `notes` is the line of the notes, EMBED_NULL for an export that refuses what the version does not hold. `newest` is
// the ruleset of the newest version. `lost` has each thing that has its note, with their count.
//
// `pose` is the setup pose with each bone active, which measures a path with no `lengths`. It is EMBED_NULL up to the
// first of those paths, and `owner` owns its cell.
//
// Where `pretty` is 1, each member has a line of its own, with a tab for each bracket round it. `depth` is the count of
// the open brackets. `nested` is 1 where the last element of the open bracket is a bracket. A list of numbers stays on
// one line
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    const Reddo2dRules *rules;
    VerbaLinea *out;
    int first;
    const SpineName *bones;
    const SpineName *slots;
    unsigned int line;
    unsigned int answer;
    const Reddo2dRules *newest;
    VerbaLinea *notes;
    SpineWriteLost lost[SPINE_WRITE_LOST];
    unsigned int lost_count;
    unsigned int data_format;
    int essential;
    int pretty;
    unsigned int depth;
    int nested;
    Reddo2dPose *pose;
    const CellOwner *owner;
} SpineWrite;

// a text of a source under its key, with its length. An EMBED_NULL text is not there
typedef struct
{
    const char *key;
    const char *text;
    unsigned int length;
} SpineWriteText;

// links of a source under their key: places of the table of names, as skeleton.h gives them
typedef struct
{
    const char *key;
    const unsigned int *links;
    unsigned int count;
} SpineWriteLinks;

// numbers of a source under their key. `skipped` is the count of the numbers before the first, for the sign of each
typedef struct
{
    const char *key;
    const float *numbers;
    unsigned int count;
    unsigned int skipped;
} SpineWriteList;

// A source. It holds the keys of its record in reddo2d, with the row of its values and the bits of the values that it
// gives. A key that is a digit is the place of a value itself. `extra` is one more number under the key `extra_key`.
//
// Then come its texts, its links and its lists. `weighted` is the attachment of a list of `vertices` with weights,
// EMBED_NULL for none. `held` is a key that the record has beside its values, such as `shape`, EMBED_NULL for none
typedef struct
{
    const StatementKey *keys;
    unsigned int keys_count;
    const double *value;
    unsigned int given;
    const char *extra_key;
    double extra;
    SpineWriteText texts[SPINE_WRITE_TEXTS];
    SpineWriteLinks links[SPINE_WRITE_LINKS];
    SpineWriteList lists[SPINE_WRITE_LISTS];
    const Reddo2dAttachment *weighted;
    const char *held;
} SpineSource;

// the length of the terminated word `word` of a ruleset or of a name
unsigned int spine_write_length(const char *word);
// the text of the terminated `name` under the key `key`
SpineWriteText spine_write_named(const char *key, const char *name);
// the refusal `answer` kept where `refused` holds and no refusal came before it
void spine_write_refused(SpineWrite *write, int refused, unsigned int answer);
// The thing `word` of the record `table` left out, with one note at the line of the record that the write is at. An
// export with no notes refuses it (spine_write_lost.c)
void spine_write_lost(SpineWrite *write, const char *table, const char *word);
// 1 where the value `value` of the key `key` of the record `record` is its default in the newest version
int spine_write_rested(const SpineWrite *write, unsigned int record, const char *key, double value);
// a note for each text of `source` that the record `record` has no row for, and that the newest version has one for
void spine_write_texts_checked(SpineWrite *write, unsigned int record, const SpineSource *source);
// the value `value` of reddo2d in the units of the file, by the sign and the scale of `rule`
double spine_write_turned(const Reddo2dRule *rule, double value);
// The member `name` begun, or an element where `name` is EMBED_NULL: the comma before it, and its name of `length`
// bytes
void spine_write_member(SpineWrite *write, const char *name, unsigned int length);
// the member `name` begun as above, and its bracket `bracket` opened
void spine_write_opened(SpineWrite *write, const char *name, char bracket);
// the bracket `bracket` closed
void spine_write_closed(SpineWrite *write, char bracket);
// The `length` bytes at `text` as a text of the JSON. It is in double quotes, but where the format needs none. Each
// byte that a JSON text does not hold goes out as an escape
void spine_write_string(SpineWrite *write, const char *text, unsigned int length);
// the number `number` in the fewest digits that a float reads back whole
void spine_write_number(SpineWrite *write, double number);
// The place of the record `name` of the ruleset at the member `at` with the type `type`. A ruleset with none leaves the
// record out as spine_write_lost gives it, and the place is then REDDO2D_NONE
unsigned int spine_write_record(SpineWrite *write, const char *name, const char *at, const char *type);
// the rows of the record `record` of the ruleset put from `source`, but the rows of its timelines
void spine_write_record_put(SpineWrite *write, unsigned int record, const SpineSource *source);
// the `count` rules from `first` put from `source`
void spine_write_rows(SpineWrite *write, unsigned int first, unsigned int count, const SpineSource *source);
// 1 where the curve `channel` of the timeline whose rows begin at `first`, `count` of them, changes its sign
int spine_write_flipped(const SpineWrite *write, unsigned int first, unsigned int count, unsigned int channel);
// the constraints of the skeleton (spine_write_constraint.c)
void spine_write_constraints(SpineWrite *write);
// The animations of the skeleton. The order of the keys takes one cell from `owner` (spine_write_animation.c)
void spine_write_animations(SpineWrite *write, const CellOwner *owner);

#endif
