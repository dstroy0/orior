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
// A paste onto another record puts the whole name of that record in place of the record of the statement. A deform key
// and a sequence key name an attachment and its skin in their brackets, and the two are a part of the timeline. A paste
// onto another attachment puts the names of that one there. A key that the attachment cannot take stays out
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"
#include "edit_tree.h"
#include "memoria_operor/memoria_operor.h"

// The first group of a pasted key of a new timeline. It is past each group that a key of the pose gives
// (dopesheet_key.c)
#define DOPESHEET_PASTE_GROUP (REDDO2D_KEY_GROUPS + (REDDO2D_BONES * REDDO2D_TOOLS))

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

// The attachment that a key names in its brackets: its name and its skin. Then come the byte after the bracket, the
// byte after the two names, and the byte of the last bracket
typedef struct
{
    StatementWord name;
    StatementWord skin;
    unsigned int from;
    unsigned int end;
    unsigned int close;
} DopesheetPasteAttached;

// The attachment that the key `entry` of `text` names, into `held`. A key with no skin has the skin `default`. 1, or 0
// for a key of another timeline
static int dopesheet_paste_attached(const char *text, const Reddo2dDopesheetEntry *entry, DopesheetPasteAttached *held)
{
    static const char s_default[] = "default";
    if (!REDDO2D_TIMELINE_ATTACHED(entry->timeline))
    {
        return 0;
    }
    const StatementLine statement =
        statement_line(text, entry->from + entry->bytes, dopesheet_paste_start(text, entry));
    const char *const open =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = statement.text, .cap = statement.length, .byte = '(');
    const char *const close =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = statement.text, .cap = statement.length, .byte = ')');
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    // the brackets lie inside the statement, and so do the words between them
    if ((open == NULL) || (close == NULL) || (close < open) ||
        (statement_words_split(open + 1, (unsigned int)(close - open) - 1u, words, &count) != REDDO2D_READ) ||
        (count == 0u))
    {
        return 0;
    }
    const int skinned = (count > 2u) && statement_word_is(words[1], "skin");
    held->name = words[0];
    held->skin = skinned ? words[2] : (StatementWord){.text = s_default, .length = sizeof(s_default) - 1u};
    // the three places lie inside the text of the keys, which is far below an unsigned int
    held->from = (unsigned int)(open + 1 - text);
    held->end = (unsigned int)(statement_word_end(close, skinned ? words[2] : words[0]) - text);
    held->close = (unsigned int)(close - text);
    return 1;
}

// 1 where the words `one` and `other` have the same bytes
static int dopesheet_paste_same_word(StatementWord one, StatementWord other)
{
    return (one.length == other.length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one.text, .other = other.text, .bytes = one.length) == 0);
}

// 1 where the keys `one` and `other` of `text` are of one timeline
static int dopesheet_paste_same_timeline(const char *text, const Reddo2dDopesheetEntry *one,
                                         const Reddo2dDopesheetEntry *other)
{
    const StatementLine first = dopesheet_paste_timeline(text, one);
    const StatementLine second = dopesheet_paste_timeline(text, other);
    if ((first.length != second.length) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = first.text, .other = second.text, .bytes = first.length) != 0))
    {
        return 0;
    }
    DopesheetPasteAttached own;
    DopesheetPasteAttached held;
    const int attached = dopesheet_paste_attached(text, one, &own) && dopesheet_paste_attached(text, other, &held);
    return !attached ||
           (dopesheet_paste_same_word(own.name, held.name) && dopesheet_paste_same_word(own.skin, held.skin));
}

// 1 where the keys `one` and `other` of `text` hold one transform of one bone, and just one of them has X and Y apart
static int dopesheet_paste_parted(const char *text, const Reddo2dDopesheetEntry *one,
                                  const Reddo2dDopesheetEntry *other)
{
    const int moves = (one->timeline >= REDDO2D_TIMELINE_TRANSLATE) && (one->timeline <= REDDO2D_TIMELINE_SHEAR_Y) &&
                      (other->timeline >= REDDO2D_TIMELINE_TRANSLATE) && (other->timeline <= REDDO2D_TIMELINE_SHEAR_Y);
    // the timelines of a transform are three in a row: X and Y as one, then X, then Y
    const unsigned int first = one->timeline - REDDO2D_TIMELINE_TRANSLATE;
    const unsigned int second = other->timeline - REDDO2D_TIMELINE_TRANSLATE;
    if (!moves || ((first / 3u) != (second / 3u)) || (((first % 3u) == 0u) == ((second % 3u) == 0u)))
    {
        return 0;
    }
    const StatementLine own = dopesheet_paste_timeline(text, one);
    const StatementLine held = dopesheet_paste_timeline(text, other);
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = own.text, .cap = own.length, .byte = '.');
    const char *const end =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = held.text, .cap = held.length, .byte = '.');
    // each dot lies inside its statement
    const StatementWord bone = {.text = own.text, .length = (dot != NULL) ? (unsigned int)(dot - own.text) : 0u};
    const StatementWord kept = {.text = held.text, .length = (end != NULL) ? (unsigned int)(end - held.text) : 0u};
    return dopesheet_paste_same_word(bone, kept);
}

// The attachment that takes a key of a paste onto the attachment of `args`, NULL for none. A linked mesh with the keys
// of its parent gives its parent
static const Reddo2dAttachment *dopesheet_paste_target(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((skeleton == NULL) || (args->attachment >= skeleton->count.attachments) ||
        !REDDO2D_TIMELINE_ATTACHED(args->pasted->timeline))
    {
        return NULL;
    }
    const Reddo2dAttachment *const own = &skeleton->attachments[args->attachment];
    const int inherits =
        (own->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (own->value[REDDO2D_ATTACHMENT_TIMELINES] != 0.0);
    return inherits ? &skeleton->attachments[own->parent] : own;
}

// The place after the last offset of the deform key of `args`, whose brackets are `held`. That is its `offset` and the
// count of the numbers on its lines of `vertices`
static double dopesheet_paste_offsets(const Reddo2dDopesheetCfg *args, const DopesheetPasteAttached *held)
{
    const Reddo2dDopesheetEntry *const pasted = args->pasted;
    const unsigned int end = pasted->from + pasted->bytes;
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    double last = 0.0;
    const int placed =
        (statement_words_split(args->text + held->end, held->close - held->end, words, &count) == REDDO2D_READ) &&
        (count > 1u) && (statement_number(words[1], &last) == REDDO2D_READ);
    last = placed ? last : 0.0;
    unsigned int at = statement_line(args->text, end, dopesheet_paste_start(args->text, pasted)).next;
    while (at < end)
    {
        const StatementLine line = statement_line(args->text, end, at);
        const int split = statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ;
        last += (split && (count > 1u)) ? (double)(count - 1u) : 0.0;
        at = line.next;
    }
    return last;
}

// 1 where the attachment `target` can take the key of `args`, whose brackets are `held`. A sequence key needs a
// sequence, and a deform key needs a vertex for each of its offsets
static int dopesheet_paste_fits(const Reddo2dDopesheetCfg *args, const Reddo2dAttachment *target,
                                const DopesheetPasteAttached *held)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (args->pasted->timeline == REDDO2D_TIMELINE_SEQUENCE)
    {
        return (target->given & (1u << REDDO2D_ATTACHMENT_SEQUENCE_COUNT)) != 0u;
    }
    const Reddo2dAttachment *const mesh =
        (target->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? &skeleton->attachments[target->parent] : target;
    const int shaped = (mesh->type == REDDO2D_ATTACHMENT_MESH) || (mesh->type == REDDO2D_ATTACHMENT_PATH) ||
                       (mesh->type == REDDO2D_ATTACHMENT_BOUNDINGBOX) || (mesh->type == REDDO2D_ATTACHMENT_CLIPPING);
    const unsigned int values = (mesh->weighted != 0u) ? (2u * mesh->links) : mesh->numbers;
    return shaped && (dopesheet_paste_offsets(args, held) <= (double)values);
}

unsigned int reddo2d_dopesheet_paste_source(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const StatementLine words = dopesheet_paste_timeline(args->text, args->pasted);
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = words.text, .cap = words.length, .byte = '.');
    char name[REDDO2D_CHAIN_BYTES];
    // the dot lies inside the statement
    if ((dot == NULL) ||
        (statement_name_set(name, (StatementWord){.text = words.text, .length = (unsigned int)(dot - words.text)}) !=
         REDDO2D_READ))
    {
        return REDDO2D_NONE;
    }
    const unsigned int record =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name);
    DopesheetPasteAttached held;
    if ((record == REDDO2D_NONE) || !dopesheet_paste_attached(args->text, args->pasted, &held))
    {
        return record;
    }
    char skin[REDDO2D_CHAIN_BYTES];
    if ((statement_name_set(name, held.name) != REDDO2D_READ) || (statement_name_set(skin, held.skin) != REDDO2D_READ))
    {
        return REDDO2D_NONE;
    }
    const unsigned int skinned =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = skin);
    if ((skinned == REDDO2D_NONE) || (REDDO2D_SKELETON_KIND(skinned) != REDDO2D_SKELETON_SKIN))
    {
        return REDDO2D_NONE;
    }
    const unsigned int found =
        EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name,
                   .skin = REDDO2D_SKELETON_INDEX(skinned), .slot = REDDO2D_SKELETON_INDEX(record));
    return (found != REDDO2D_NONE) ? REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, found) : REDDO2D_NONE;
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

// The statement of the key of `args` and the lines under it, put onto `out`. It takes the name `record` where that is
// not NULL, and the names of the attachment `target` with its brackets `held` where that is not NULL
static void dopesheet_paste_put(const Reddo2dDopesheetCfg *args, const char *record, const Reddo2dAttachment *target,
                                const DopesheetPasteAttached *held, VerbaLinea *out)
{
    const Reddo2dDopesheetEntry *const pasted = args->pasted;
    const unsigned int cut = dopesheet_paste_cut(args->text, pasted, record);
    const unsigned int start = dopesheet_paste_start(args->text, pasted) + cut;
    const unsigned int end = pasted->from + pasted->bytes;
    mmgr_line_put(out, (cut != 0u) ? record : "");
    if (target != NULL)
    {
        const char *const skin = args->skeleton_read->skins[target->skin].name;
        (void)mmgr_line_put_n(out, args->text + start, (size_t)held->from - start);
        statement_name_put(out, target->name);
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skin, .other = "default", .cap = REDDO2D_CHAIN_BYTES) ==
            EMBED_FALSE)
        {
            mmgr_line_put(out, " skin ");
            statement_name_put(out, skin);
        }
    }
    const unsigned int from = (target != NULL) ? held->end : start;
    (void)mmgr_line_put_n(out, args->text + from, (size_t)end - from);
}

// whether the animation `animation` has a key of the timeline `timeline` of `target`. The table of keys goes by
// timeline, then by target
static int dopesheet_paste_keys(const Reddo2dSkeleton *skeleton, const Reddo2dAnimation *animation,
                                unsigned int timeline, unsigned int target)
{
    const Reddo2dKey *const keys = &skeleton->keys[animation->first_key];
    unsigned int low = 0u;
    unsigned int high = animation->keys;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const Reddo2dKey *const key = &keys[middle];
        const int below = (key->timeline < timeline) || ((key->timeline == timeline) && (key->target < target));
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return (low < animation->keys) && (keys[low].timeline == timeline) && (keys[low].target == target);
}

// Whether the keys of the bone `target` and the key of `args` hold X and Y of one transform in two ways. One of them
// has the two apart, and the other has them as one
static int dopesheet_paste_split(const Reddo2dDopesheetCfg *args, unsigned int target)
{
    const unsigned int timeline = args->pasted->timeline;
    if ((timeline < REDDO2D_TIMELINE_TRANSLATE) || (timeline > REDDO2D_TIMELINE_SHEAR_Y))
    {
        return 0;
    }
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    // the timelines of a transform are three in a row: X and Y as one, then X, then Y
    const unsigned int part = (timeline - REDDO2D_TIMELINE_TRANSLATE) % 3u;
    const unsigned int both = timeline - part;
    return (part != 0u) ? dopesheet_paste_keys(skeleton, animation, both, target)
                        : (dopesheet_paste_keys(skeleton, animation, both + 1u, target) ||
                           dopesheet_paste_keys(skeleton, animation, both + 2u, target));
}

// Whether `skeleton` has the event that the key `pasted` in `text` names, or each `slot` of a key of a folder of the
// draw order
static int dopesheet_paste_event(const Reddo2dSkeleton *skeleton, const char *text, const Reddo2dDopesheetEntry *pasted)
{
    const StatementLine line = statement_line(text, pasted->from + pasted->bytes, dopesheet_paste_start(text, pasted));
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    const int foldered = pasted->timeline == REDDO2D_TIMELINE_FOLDER;
    const unsigned int kind = foldered ? REDDO2D_SKELETON_SLOT : REDDO2D_SKELETON_EVENT;
    int named = (statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ) && (count > 1u);
    const unsigned int names = foldered ? count : 2u;
    for (unsigned int at = 1u; named && (at < names); at += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        const unsigned int place =
            (statement_name_set(name, words[at]) == REDDO2D_READ)
                ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name)
                : REDDO2D_NONE;
        named = (place != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(place) == kind);
    }
    return named;
}

int reddo2d_dopesheet_onto(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dDopesheetEntry *const pasted = args->pasted;
    // a key of a folder names its slots in its statement, as a key of an event names its event
    const int event = (pasted->timeline == REDDO2D_TIMELINE_EVENT) || (pasted->timeline == REDDO2D_TIMELINE_FOLDER);
    const unsigned int node =
        ((args->node != REDDO2D_NONE) || event) ? args->node : reddo2d_dopesheet_paste_source(args);
    const unsigned int kind = (node != REDDO2D_NONE) ? REDDO2D_SKELETON_KIND(node) : REDDO2D_NONE;
    const unsigned int place = REDDO2D_SKELETON_INDEX(node);
    const int stands = event ? dopesheet_paste_event(skeleton, args->text, pasted) : (node != REDDO2D_NONE);
    if (!stands || ((kind == REDDO2D_SKELETON_BONE) && dopesheet_paste_split(args, node)))
    {
        return REDDO2D_DOPESHEET_LEFT;
    }
    Reddo2dDopesheetCfg put = *args;
    put.attachment = (kind == REDDO2D_NODE_ATTACHMENT) ? place : REDDO2D_NONE;
    const Reddo2dAttachment *const target = dopesheet_paste_target(&put);
    DopesheetPasteAttached held = {.from = 0u};
    if ((target != NULL) &&
        (!dopesheet_paste_attached(args->text, pasted, &held) || !dopesheet_paste_fits(&put, target, &held)))
    {
        return REDDO2D_DOPESHEET_LEFT;
    }
    const char *record = (kind == REDDO2D_SKELETON_BONE) ? skeleton->bones[place].name : NULL;
    record = (kind == REDDO2D_SKELETON_SLOT) ? skeleton->slots[place].name : record;
    record = (target != NULL) ? skeleton->slots[target->slot].name : record;
    Reddo2dDopesheetEntry entry = *pasted;
    // a text of keys is below REDDO2D_FILE_BYTES, which an unsigned int holds
    entry.from = (unsigned int)platform_text_size(args->text_to);
    dopesheet_paste_put(&put, record, target, &held, &args->text_to->line);
    entry.bytes = (unsigned int)platform_text_size(args->text_to) - entry.from;
    entry.lines = pasted->lines - pasted->lead;
    entry.lead = 0u;
    entry.statement = REDDO2D_NONE;
    *args->entries_out = entry;
    return mmgr_line_ok(&args->text_to->line) ? 1 : 0;
}

int reddo2d_dopesheet_pasted(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dDopesheetEntry *const pasted = args->pasted;
    if ((pasted == NULL) || (args->seconds < 0.0) || (args->length > args->text_room))
    {
        return 0;
    }
    const Reddo2dAttachment *const target = dopesheet_paste_target(args);
    DopesheetPasteAttached held = {.from = 0u};
    if ((target != NULL) &&
        (!dopesheet_paste_attached(args->text, pasted, &held) || !dopesheet_paste_fits(args, target, &held)))
    {
        return REDDO2D_DOPESHEET_LEFT;
    }
    // the statement goes after the text first, and no key holds those bytes until the paste ends
    VerbaLinea out = mmgr_line_over(args->text_out + args->length, args->text_room - args->length);
    dopesheet_paste_put(args, (target != NULL) ? args->skeleton_read->slots[target->slot].name : args->record, target,
                        &held, &out);
    // the room is that of the take, far inside an unsigned int
    const unsigned int written = (unsigned int)out.at;
    if ((mmgr_line_ok(&out) == EMBED_FALSE) || (written == 0u))
    {
        return 0;
    }
    Reddo2dDopesheetEntry put = *pasted;
    put.from = args->length;
    put.bytes = written;
    put.lead = 0u;
    const long long tick = dopesheet_paste_tick(args->seconds);
    // The first pass changes no key. It finds the key that goes, the group of the timeline, and the first key that
    // stays at the time. It also finds a key of the same transform with X and Y apart where the new key has them as one
    int parted = 0;
    unsigned int gone = REDDO2D_NONE;
    unsigned int group = REDDO2D_NONE;
    unsigned int first = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->entries_count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &args->entries[at];
        const int same = dopesheet_paste_same_timeline(args->text_out, &put, entry);
        parted = parted || dopesheet_paste_parted(args->text_out, &put, entry);
        const int at_time = dopesheet_paste_tick(entry->time) == tick;
        const int goes = same && at_time && (gone == REDDO2D_NONE);
        gone = goes ? at : gone;
        group = (same && (group == REDDO2D_NONE)) ? entry->group : group;
        first = (at_time && !goes && (first == REDDO2D_NONE)) ? at : first;
    }
    if (parted)
    {
        return REDDO2D_DOPESHEET_LEFT;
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
