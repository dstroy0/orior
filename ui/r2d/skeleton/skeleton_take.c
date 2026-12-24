// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_take.c: the take of the keys of an animation, and the edits of its keys
#include "skeleton_take.h"

#include "../../../includes/platform/platform.h"
#include "skeleton_bits.h"
#include "skeleton_sorted.h"

#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// the bytes of a `time` of a write at most: its word, its time, and a curve with four handles
#define TAKE_TIME 160u
// the bytes of a curve of its own of a write at most: its words, four handles of 24 bytes for each curve, and the
// states
#define TAKE_CURVE (40u + (REDDO2D_CURVES * 4u * 24u))

// A selected key for the sort of Shift: its timeline and its time. The timeline comes first, and a search of the sorted
// records reads it as the name
typedef struct
{
    unsigned int group;
    double time;
} TakeFirst;

int r2d_skeleton_take_filled(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    const Reddo2dSkeleton *const skeleton = args->skeleton;
    take->count = 0u;
    take->fps = 0.0;
    unsigned int count = 0u;
    if ((args->animation == REDDO2D_NONE) ||
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                    .animation = args->animation, .text = args->text, .length = args->length, .body_out = &take->body,
                    .entries_out = take->entries, .entries_room = R2D_SKELETON_TAKE_KEYS, .entries_count_out = &count,
                    .owner = args->owner) != REDDO2D_READ) ||
        (take->body.bytes > R2D_SKELETON_TAKE_BYTES))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = take->text, .src = args->text + take->body.from,
               .bytes = take->body.bytes);
    double least = skeleton->animations[args->animation].duration;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        Reddo2dDopesheetEntry *const entry = &take->entries[at];
        // a search gives 1 or 0
        entry->selected = (unsigned int)EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg,
                                                   .src = args->lines_read, .count = args->lines_count,
                                                   .bytes = sizeof(unsigned int), .name = entry->statement);
        least = ((entry->selected != 0u) && (entry->time < least)) ? entry->time : least;
    }
    take->count = count;
    take->wrapped = 0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = take->carried, .val = 0u, .bytes = sizeof(take->carried));
    take->length = take->body.bytes;
    take->fps = skeleton->fps;
    take->least = least;
    take->lines = take->body.lines;
    return 1;
}

unsigned int r2d_skeleton_take_found(const R2dSkeletonTakeCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    unsigned int low = 0u;
    unsigned int high = take->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = take->entries[middle].statement < args->line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return ((low < take->count) && (take->entries[low].statement == args->line)) ? low : REDDO2D_NONE;
}

// the order of two selected keys for Shift: by timeline, then by time
static int take_first_order(const void *left, const void *right)
{
    const TakeFirst *const one = (const TakeFirst *)left;
    const TakeFirst *const other = (const TakeFirst *)right;
    const int timeline = (int)(one->group > other->group) - (int)(one->group < other->group);
    return (timeline != 0) ? timeline : ((int)(one->time > other->time) - (int)(one->time < other->time));
}

void r2d_skeleton_take_marked(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = take->carried, .val = 0u, .bytes = sizeof(take->carried));
    // the room of one record for each key of the take, and one more so that an empty take has a cell too
    TakeFirst *const firsts =
        g_platform_guard->temporary_buf_alloc(((size_t)take->count + 1u) * sizeof(TakeFirst), args->owner);
    if (firsts == NULL)
    {
        return;
    }
    unsigned int selected = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        firsts[selected] = (TakeFirst){take->entries[at].group, take->entries[at].time};
        // a selected key adds its record, and another key adds nothing
        selected += (unsigned int)(take->entries[at].selected != 0u);
    }
    selected = EMBED_CALL(r2d_skeleton_sorted.made, R2dSkeletonSortedCfg, .dst = firsts, .count = selected,
                          .bytes = sizeof(TakeFirst), .order = take_first_order, .owner = args->owner);
    // the first record of each timeline stays, with the time of its first selected key
    unsigned int groups = 0u;
    for (unsigned int at = 0u; at < selected; at += 1u)
    {
        const TakeFirst first = firsts[at];
        const int other = (groups == 0u) || (firsts[groups - 1u].group != first.group);
        firsts[groups] = other ? first : firsts[groups];
        // the first key of a timeline adds the timeline, and each other key adds nothing
        groups += (unsigned int)other;
    }
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &take->entries[at];
        const unsigned int place = EMBED_CALL(r2d_skeleton_sorted.place, R2dSkeletonSortedCfg, .src = firsts,
                                              .count = groups, .bytes = sizeof(TakeFirst), .name = entry->group);
        const int after =
            (place < groups) && (firsts[place].group == entry->group) && (entry->time > firsts[place].time);
        // a key after the first selected key of its timeline gets the mark, where the selection does not hold it
        take->carried[at] = (unsigned char)(after && (entry->selected == 0u));
    }
    g_platform_guard->buf_release(firsts, args->owner);
}

void r2d_skeleton_take_carried(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const int carried = take->carried[at] != 0u;
        // a key with the mark moves as `carries` gives, and each other key keeps its state
        take->entries[at].selected = carried ? (unsigned int)(args->carries != 0) : take->entries[at].selected;
    }
}

void r2d_skeleton_take_kept(const R2dSkeletonTakeCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->kept->entries, .src = take->entries,
               .bytes = (size_t)take->count * sizeof(Reddo2dDopesheetEntry));
    args->kept->count = take->count;
    args->kept->length = take->length;
}

void r2d_skeleton_take_restored(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    const R2dSkeletonTakeKept *const kept = args->kept_read;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = take->entries, .src = kept->entries,
               .bytes = (size_t)kept->count * sizeof(Reddo2dDopesheetEntry));
    take->count = kept->count;
    take->length = kept->length;
    take->wrapped = 0;
}

// the frame `frame` at the nearest whole frame, unless `free`
static double take_frame(double frame, int free)
{
    // a drag across a timeline is far inside a long long
    const double whole = (double)(long long)(frame + ((frame < 0.0) ? -0.5 : 0.5));
    return (free != 0) ? frame : whole;
}

double r2d_skeleton_take_shift(const R2dSkeletonTakeCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    const double moved = take_frame(args->frames, args->free) / take->fps;
    return ((args->wraps != 0) || ((take->least + moved) >= 0.0)) ? moved : -take->least;
}

double r2d_skeleton_take_factor(const R2dSkeletonTakeCfg *args)
{
    return (take_frame(args->moving + args->frames, args->free) - args->pivot) / (args->moving - args->pivot);
}

int r2d_skeleton_take_offset(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    take->wrapped = 1;
    return EMBED_CALL(reddo2d_dopesheet.offset, Reddo2dDopesheetCfg, .entries = take->entries,
                      .entries_count = take->count, .entries_room = R2D_SKELETON_TAKE_KEYS,
                      .entries_count_out = &take->count, .text_out = take->text, .length = take->length,
                      .text_room = R2D_SKELETON_TAKE_BYTES, .length_out = &take->length, .shift = args->shift,
                      .owner = args->owner, .loop_from = args->loop_from, .loop_to = args->loop_to);
}

int r2d_skeleton_take_adjusted(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    const R2dSkeletonBonesSet *const set = args->set;
    int adjusted = 0;
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        const int changed =
            EMBED_CALL(reddo2d_dopesheet.adjusted, Reddo2dDopesheetCfg, .skeleton_read = args->skeleton,
                       .animation = args->animation, .bone = set->bones[at], .tool = args->tool,
                       .values_read = &set->values[at], .values_before = &set->from[at], .entries = take->entries,
                       .entries_count = take->count, .text_out = take->text, .length = take->length,
                       .text_room = R2D_SKELETON_TAKE_BYTES, .length_out = &take->length);
        adjusted = adjusted || changed;
    }
    return adjusted;
}

int r2d_skeleton_take_curved(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    unsigned int curved = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        // a selected key with a curve adds 1, and each other key 0
        curved += (take->entries[at].selected != 0u) &&
                  (unsigned int)EMBED_CALL(reddo2d_dopesheet.curved, Reddo2dDopesheetCfg, .entries = take->entries,
                                           .entries_count = take->count, .entry = at, .curve = args->curve);
    }
    return curved != 0u;
}

int r2d_skeleton_take_shaped(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    unsigned int shaped = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        // a selected key with a curve adds 1, and each other key 0
        shaped += (take->entries[at].selected != 0u) && (take->entries[at].curves != 0u);
    }
    return (shaped != 0u) && EMBED_CALL(reddo2d_dopesheet.shaped, Reddo2dDopesheetCfg, .entries = take->entries,
                                        .entries_count = take->count, .preset = args->preset, .owner = args->owner);
}

int r2d_skeleton_take_copied(const R2dSkeletonTakeCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    R2dSkeletonTakeClip *const clip = args->clip;
    // the keys and the bytes that the copy keeps, counted before the clipboard changes
    unsigned int count = 0u;
    unsigned int bytes = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const int selected = take->entries[at].selected != 0u;
        // a selected key adds 1 and its bytes, and another key adds nothing
        count += (unsigned int)selected;
        bytes += selected ? take->entries[at].bytes : 0u;
    }
    if ((count == 0u) || (bytes > R2D_SKELETON_TAKE_BYTES))
    {
        return 0;
    }
    clip->count = 0u;
    clip->length = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &take->entries[at];
        if (entry->selected == 0u)
        {
            continue;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = clip->text + clip->length, .src = take->text + entry->from,
                   .bytes = entry->bytes);
        clip->keys[clip->count] = *entry;
        clip->keys[clip->count].from = clip->length;
        clip->length += entry->bytes;
        clip->count += 1u;
    }
    clip->first = take->least;
    return 1;
}

// The kind of REDDO2D_SKELETON_* of the record that a key of the timeline `timeline` can go onto, REDDO2D_NONE where
// the key stays on its own record
static unsigned int take_kind(unsigned int timeline)
{
    const int bone = timeline <= REDDO2D_TIMELINE_SHEAR_Y;
    const int slot = (timeline >= REDDO2D_TIMELINE_ATTACHMENT) && (timeline <= REDDO2D_TIMELINE_RGB2);
    return bone ? REDDO2D_SKELETON_BONE : (slot ? REDDO2D_SKELETON_SLOT : REDDO2D_NONE);
}

int r2d_skeleton_take_pasted(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    const R2dSkeletonTakeClip *const clip = args->clip_read;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        take->entries[at].selected = 0u;
    }
    int put = 1;
    for (unsigned int at = 0u; put && (at < clip->count); at += 1u)
    {
        const Reddo2dDopesheetEntry *const key = &clip->keys[at];
        const unsigned int kind = take_kind(key->timeline);
        const int onto = (kind != REDDO2D_NONE) && (kind == args->kind) && (args->record[0] != '\0');
        put = EMBED_CALL(reddo2d_dopesheet.pasted, Reddo2dDopesheetCfg, .entries = take->entries,
                         .entries_count = take->count, .entries_room = R2D_SKELETON_TAKE_KEYS,
                         .entries_count_out = &take->count, .text = clip->text, .text_out = take->text,
                         .length = take->length, .text_room = R2D_SKELETON_TAKE_BYTES, .length_out = &take->length,
                         .pasted = key, .entry = at, .seconds = args->seconds + (key->time - clip->first),
                         .record = onto ? args->record : NULL);
    }
    return put;
}

int r2d_skeleton_take_separated(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    const Reddo2dSkeleton *const skeleton = args->skeleton;
    const unsigned int length = take->length;
    int put = 1;
    for (unsigned int bone = 0u; put && (bone < skeleton->count.bones); bone += 1u)
    {
        if (EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->bones_read,
                       .words = REDDO2D_POSE_BONE_WORDS, .at = bone))
        {
            put = EMBED_CALL(reddo2d_dopesheet.separated, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                             .animation = args->animation, .bone = bone, .tool = args->tool, .separate = args->separate,
                             .entries = take->entries, .entries_count = take->count,
                             .entries_room = R2D_SKELETON_TAKE_KEYS, .entries_count_out = &take->count,
                             .text_out = take->text, .length = take->length, .text_room = R2D_SKELETON_TAKE_BYTES,
                             .length_out = &take->length, .owner = args->owner);
        }
    }
    if (args->slot < skeleton->count.slots)
    {
        put = EMBED_CALL(reddo2d_dopesheet.faded, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                         .animation = args->animation, .slot = args->slot, .separate = args->separate,
                         .entries = take->entries, .entries_count = take->count, .entries_room = R2D_SKELETON_TAKE_KEYS,
                         .entries_count_out = &take->count, .text_out = take->text, .length = take->length,
                         .text_room = R2D_SKELETON_TAKE_BYTES, .length_out = &take->length, .owner = args->owner);
    }
    return put && (take->length != length);
}

int r2d_skeleton_take_written(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    size_t owned = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &take->entries[at];
        // A key with a curve of its own or a state, in the text or now, adds 1, and each other key 0. An automatic key
        // can give the key before it a curve of its own, and it adds 1 more
        owned += (size_t)((entry->owned | entry->automatic | entry->separate | entry->said) != 0u) +
                 (size_t)(entry->automatic != 0u);
    }
    // a key and its moved copy each put their curve of their own again
    const size_t room =
        (2u * (size_t)take->length) + (((2u * (size_t)take->count) + 1u) * TAKE_TIME) + (2u * owned * TAKE_CURVE);
    char *const cell = g_platform_guard->temporary_buf_alloc(room, args->owner);
    if (cell == NULL)
    {
        return 0;
    }
    VerbaLinea out = mmgr_line_over(cell, room);
    unsigned int lines = 0u;
    if (!EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &take->body, .text = take->text,
                    .entries = take->entries, .entries_count = take->count, .write = args->write, .shift = args->shift,
                    .pivot = args->pivot, .factor = args->factor, .shape = args->shape, .out = &out,
                    .lines_out = &lines, .owner = args->owner))
    {
        g_platform_guard->buf_release(cell, args->owner);
        return 0;
    }
    *args->body_out = (R2dSkeletonTakeBody){cell, out.at, lines};
    return 1;
}

unsigned int r2d_skeleton_take_lines(const R2dSkeletonTakeCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &take->entries[at];
        args->lines_out[count] = take->body.line + entry->line;
        // a selected key that the write keeps adds its new line, and a key that Shift carries adds nothing
        count += (unsigned int)((entry->selected != 0u) && (entry->line != REDDO2D_NONE) && (take->carried[at] == 0u));
    }
    return count;
}

int r2d_skeleton_take_value_kept(const R2dSkeletonTakeCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    const unsigned int entry = r2d_skeleton_take_found(args);
    if (entry == REDDO2D_NONE)
    {
        return 0;
    }
    *args->value_out =
        (R2dSkeletonTakeValue){entry, args->value, take->entries[entry].from, take->entries[entry].bytes, {0.0f}};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->value_out->values, .src = take->entries[entry].values,
               .bytes = sizeof(args->value_out->values));
    return 1;
}

void r2d_skeleton_take_value_back(const R2dSkeletonTakeCfg *args)
{
    const R2dSkeletonTakeValue *const value = args->value_read;
    Reddo2dDopesheetEntry *const entry = &args->take->entries[value->entry];
    entry->from = value->from;
    entry->bytes = value->bytes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->values, .src = value->values, .bytes = sizeof(value->values));
}

int r2d_skeleton_take_value_put(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    return EMBED_CALL(reddo2d_dopesheet.valued, Reddo2dDopesheetCfg, .entries = take->entries,
                      .entries_count = take->count, .entry = args->value_read->entry, .value = args->value_read->value,
                      .number = args->number, .text_out = take->text, .length = take->length,
                      .text_room = R2D_SKELETON_TAKE_BYTES, .length_out = &take->length);
}
