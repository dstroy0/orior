// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_pack_internal.h: what the sources of the export to the binary of Spine share. The export parses its own JSON,
// and the reads of the import give each value of it (spine_internal.h). The records `bytes` of the ruleset give the
// bytes of each value in their order (rules.h). The export's own sources alone include this
#ifndef REDDO2D_SPINE_PACK_INTERNAL_H
#define REDDO2D_SPINE_PACK_INTERNAL_H
#include "spine_internal.h"
#include "spine_write.h"

// The passes of the export over the JSON. The first counts the texts of the table of texts, and the second fills that
// table. The last writes the bytes, with the place of each text
#define SPINE_PACK_COUNTED 0u
#define SPINE_PACK_FILLED 1u
#define SPINE_PACK_WRITTEN 2u

// A name of the JSON: its bytes with their count. Then come the place of the record `bytes` whose list holds it, its
// place in the order of that list, and its node. A text of the table of texts has a list and a place of 0
typedef struct
{
    const char *text;
    unsigned int length;
    unsigned int list;
    unsigned int place;
    unsigned int node;
} SpinePackName;

// An export: the JSON with its ruleset, and the line of the binary. Then come the names of the records, sorted, and the
// table of texts, sorted from the last pass on, each with its count. `flags` is the last byte of flags. `essential` is
// whether the fields that the ruleset marks as `nonessential` stay out, and `answer` is the first refusal
typedef struct
{
    SpineImport json;
    VerbaLinea *out;
    const SpinePackName *names;
    unsigned int names_count;
    SpinePackName *strings;
    unsigned int strings_count;
    unsigned int pass;
    unsigned int flags;
    embed_bool essential;
    unsigned int answer;
} SpinePack;

// A record whose bytes go out. `rows` is its rows of the JSON, and `node` is its object. `name` is the node of its name
// where a member of that name holds it, and 0 for none. `first` is whether it is the first of its list. An attachment
// has the node of the name of its `slot` in `above` and that of its skin in `skin`, 0 for another record.
//
// A key has the values of its event where it leaves them out. `keyed` is whether it is a key. `base` is the event with
// its rows `base_rows`, 0 for none. `past` is the key before it in its timeline, 0 for none, and `curves` is the count
// of the curves of that timeline
typedef struct
{
    SpineRules rows;
    unsigned int node;
    unsigned int name;
    embed_bool first;
    embed_bool keyed;
    unsigned int base;
    SpineRules base_rows;
    unsigned int past;
    unsigned int curves;
    unsigned int above;
    unsigned int skin;
} SpinePackItem;

// the refusal `answer` kept where `refused` holds and no refusal came before it
void spine_pack_refused(SpinePack *pack, embed_bool refused, unsigned int answer);
// one byte
void spine_pack_byte(SpinePack *pack, unsigned int value);
// `value` as a varint: 7 bits in each byte, the low bits first
void spine_pack_varint(SpinePack *pack, unsigned int value);
// The place of the record `bytes` at `at` of the type `type` in the ruleset. An empty `type` is a record with none. The
// answer is REDDO2D_NONE where the ruleset has none
unsigned int spine_pack_record(const SpinePack *pack, const char *at, const char *type);
// The record `bytes` of the list `name`, or that of the type `name`
unsigned int spine_pack_list(const SpinePack *pack, const char *name);
// the rules of the record `record` whole, none for REDDO2D_NONE
SpineRules spine_pack_rules(const SpinePack *pack, unsigned int record);
// The type of the curve that begins at the key `node`: 0 for none, 1 for a step and 2 for a curve with handles. A node
// of 0 has none
unsigned int spine_pack_curve(const SpinePack *pack, unsigned int node);
// the bytes of the fields `fields` of the record `item`
void spine_pack_fields(SpinePack *pack, SpineRules fields, SpinePackItem *item);
// The place of the name at the node `node` among the records of the list `list`, a record of the ruleset. A name that
// the list does not have is REDDO2D_NAME_UNKNOWN
unsigned int spine_pack_placed(SpinePack *pack, const char *list, unsigned int node);
// the count of the timelines of the animation `node` (spine_pack_key.c)
unsigned int spine_pack_timelines_counted(const SpinePack *pack, unsigned int node);
// the bytes of the timelines of the animation `node`, in the order of the groups of the ruleset
void spine_pack_timelines(SpinePack *pack, unsigned int node);
// The order of two names by their list and then by their bytes, for a sort
int spine_pack_order(const void *left, const void *right);
// The place in the sorted table `table` of `count` names of the `length` bytes at `text` in the list `list`. The answer
// is REDDO2D_NONE where it has none
unsigned int spine_pack_found(const SpinePackName *table, unsigned int count, const char *text, unsigned int length,
                              unsigned int list);

#endif
