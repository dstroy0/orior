// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_paste.c: a key of a clipboard put among the keys of a take, as the Paste of Spine puts one. The key keeps
// its statement and its curve, and it goes to a new time. A key of the same timeline at that time goes.
//
// The words of a statement up to its bracket name its timeline, as `hero.rotate` names the rotate of hero. A key of
// that timeline in the take gives its group to the new key. Else the new key gets a group past each group of a take.
//
// A `time` takes the curve of its first key after a write (dopesheet_write.c). Where that first key has another
// curve, the new key takes its curve as a curve of its own.
//
// A paste onto another record puts the whole name of that record in place of the record of the statement
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"
#include "memoria_operor/memoria_operor.h"

// The first group of a pasted key of a new timeline. It is past each group that a key of the pose gives
// (dopesheet_key.c)
#define DOPESHEET_PASTE_GROUP (REDDO2D_KEYFRAMES + (REDDO2D_BONES * REDDO2D_TOOLS))

// The first byte of the statement of the key `entry` in `text`, after the lines that its `time` leads to
static unsigned int dopesheet_paste_start(const char *text, const Reddo2dDopesheetEntry *entry)
{
    const unsigned int end = entry->from + entry->bytes;
    unsigned int walk = entry->from;
    for (unsigned int lead = 0u; lead < entry->lead; lead += 1u)
    {
        walk = statement_line(text, end, walk).next;
    }
    return walk;
}

// the words of the statement of the key `entry` in `text` up to its bracket, the whole statement where it has none
static StatementLine dopesheet_paste_timeline(const char *text, const Reddo2dDopesheetEntry *entry)
{
    StatementLine statement = statement_line(text, entry->from + entry->bytes, dopesheet_paste_start(text, entry));
    const char *const bracket =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = statement.text, .cap = statement.length, .byte = '(');
    // the bracket lies inside the statement, and so the words before it are fewer bytes than the statement
    statement.length = (bracket != NULL) ? (unsigned int)(bracket - statement.text) : statement.length;
    return statement;
}

// the time `time` kept at REDDO2D_DOPESHEET_TICKS places, as a write keeps it
static long long dopesheet_paste_tick(double time)
{
    const double away = (time < 0.0) ? -0.5 : 0.5;
    // a time of an animation is a few minutes at most, and far inside a long long at its places
    return (long long)((time * REDDO2D_DOPESHEET_TICKS) + away);
}

// 1 where the curve of the time of `one` is the curve of the time of `other`, else 0
static int dopesheet_paste_same_curve(const Reddo2dDopesheetEntry *one, const Reddo2dDopesheetEntry *other)
{
    const int bezier = one->curve == REDDO2D_CURVE_BEZIER;
    return (one->curve == other->curve) &&
           (!bezier || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->bezier, .other = other->bezier,
                                   .bytes = sizeof(one->bezier)) == 0));
}

// The bytes of the record of the statement of `pasted` in `text` that a paste onto the record `record` cuts. They run
// from the first byte of its statement to the dot before its timeline. 0 where `record` is NULL or the words have no
// dot
static unsigned int dopesheet_paste_cut(const char *text, const Reddo2dDopesheetEntry *pasted, const char *record)
{
    const unsigned int start = dopesheet_paste_start(text, pasted);
    const StatementLine words = dopesheet_paste_timeline(text, pasted);
    const char *const dot = (record != NULL) ? EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = words.text,
                                                          .cap = words.length, .byte = '.')
                                             : NULL;
    // the dot lies inside the statement, after its first byte
    return (dot != NULL) ? (unsigned int)(dot - (text + start)) : 0u;
}

int reddo2d_dopesheet_pasted(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dDopesheetEntry *const pasted = args->pasted;
    if ((pasted == NULL) || (args->seconds < 0.0) || (args->length > args->text_room))
    {
        return 0;
    }
    const unsigned int start = dopesheet_paste_start(args->text, pasted);
    const unsigned int bytes = pasted->from + pasted->bytes - start;
    const unsigned int cut = dopesheet_paste_cut(args->text, pasted, args->record);
    // a name of a record is at most REDDO2D_CHAIN_BYTES bytes, far inside an unsigned int
    const unsigned int named = (cut != 0u) ? (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->record,
                                                                      .cap = REDDO2D_CHAIN_BYTES)
                                           : 0u;
    const unsigned int written = named + bytes - cut;
    if (written > args->text_room - args->length)
    {
        return 0;
    }
    // The statement goes after the text first, with the name of `record` in place of its own record. No key holds
    // those bytes until the paste ends
    if (named != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->text_out + args->length, .src = args->record, .bytes = named);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->text_out + args->length + named, .src = args->text + start + cut,
               .bytes = bytes - cut);
    Reddo2dDopesheetEntry put = *pasted;
    put.from = args->length;
    put.bytes = written;
    put.lead = 0u;
    const StatementLine name = dopesheet_paste_timeline(args->text_out, &put);
    const long long tick = dopesheet_paste_tick(args->seconds);
    // The first pass changes no key. It finds the key that goes, the group of the timeline, and the first key that
    // stays at the time
    unsigned int gone = REDDO2D_NONE;
    unsigned int group = REDDO2D_NONE;
    unsigned int first = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->entries_count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &args->entries[at];
        const StatementLine other = dopesheet_paste_timeline(args->text_out, entry);
        const int same = (other.length == name.length) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = other.text,
                                                                      .other = name.text, .bytes = name.length) == 0);
        const int at_time = dopesheet_paste_tick(entry->time) == tick;
        const int goes = same && at_time && (gone == REDDO2D_NONE);
        gone = goes ? at : gone;
        group = (same && (group == REDDO2D_NONE)) ? entry->group : group;
        first = (at_time && !goes && (first == REDDO2D_NONE)) ? at : first;
    }
    if (args->entries_count - ((gone != REDDO2D_NONE) ? 1u : 0u) >= args->entries_room)
    {
        return 0;
    }
    const int curved = (first != REDDO2D_NONE) && !dopesheet_paste_same_curve(&args->entries[first], pasted);
    // the key that goes leaves its place, and each other key keeps its order
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < args->entries_count; at += 1u)
    {
        args->entries[kept] = args->entries[at];
        // the key that goes adds 0, and each other key 1
        kept += (unsigned int)(at != gone);
    }
    Reddo2dDopesheetEntry *const entry = &args->entries[kept];
    *entry = put;
    entry->time = args->seconds;
    entry->lines = pasted->lines - pasted->lead;
    entry->statement = 0u;
    entry->selected = 1u;
    entry->line = REDDO2D_NONE;
    entry->group = (group != REDDO2D_NONE) ? group : (DOPESHEET_PASTE_GROUP + args->entry);
    if (curved && (entry->owned == 0u) && (entry->curve == REDDO2D_CURVE_BEZIER))
    {
        dopesheet_curve_made(entry);
    }
    if (curved && (entry->owned == 0u))
    {
        entry->owned = 1u;
        entry->own = entry->curve;
    }
    *args->entries_count_out = kept + 1u;
    *args->length_out = args->length + written;
    return 1;
}
