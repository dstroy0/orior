// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_take.c: the take of the keys of an animation, and the edits of its keys
#include "skeleton_take.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "skeleton_bits.h"
#include "skeleton_sorted.h"

#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// A selected key for the sort of Shift: its timeline and its time. The timeline comes first, and a search of the sorted
// records reads it as the name
typedef struct
{
    unsigned int group;
    double time;
} TakeFirst;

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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = take->carried, .val = 0u, .bytes = EMBED_SIZEOF(take->carried));
    // the room of one record for each key of the take, and one more so that an empty take has a cell too
    TakeFirst *const firsts =
        g_platform_guard->temporary_buf_alloc(((embed_word)take->count + 1u) * EMBED_SIZEOF(TakeFirst), args->owner);
    if (firsts == EMBED_NULL)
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
                          .bytes = EMBED_SIZEOF(TakeFirst), .order = take_first_order, .owner = args->owner);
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
                                              .count = groups, .bytes = EMBED_SIZEOF(TakeFirst), .name = entry->group);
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

int r2d_skeleton_take_twinned(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    unsigned int selected = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        selected += (take->entries[at].selected != 0u) ? 1u : 0u;
    }
    if (selected > (R2D_SKELETON_TAKE_KEYS - take->count))
    {
        return 0;
    }
    unsigned int end = take->count;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const int twinned = take->entries[at].selected != 0u;
        args->lines_out[at] = twinned ? end : at;
        if (!twinned)
        {
            continue;
        }
        take->entries[end] = take->entries[at];
        take->entries[at].selected = 0u;
        // the last lines keep the take in the order of its lines
        take->entries[end].statement = REDDO2D_NONE;
        take->carried[end] = 0u;
        end += 1u;
    }
    take->count = end;
    return 1;
}

void r2d_skeleton_take_kept(const R2dSkeletonTakeCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->kept->entries, .src = take->entries,
               .bytes = (embed_word)take->count * EMBED_SIZEOF(Reddo2dDopesheetEntry));
    args->kept->count = take->count;
    args->kept->length = take->length;
}

void r2d_skeleton_take_restored(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    const R2dSkeletonTakeKept *const kept = args->kept_read;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = take->entries, .src = kept->entries,
               .bytes = (embed_word)kept->count * EMBED_SIZEOF(Reddo2dDopesheetEntry));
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

// The place of the key before the one selected key of `take`, where that key is the last of its timeline. REDDO2D_NONE
// for another selection, and for a timeline with one key
static unsigned int take_before_last(const R2dSkeletonTake *take)
{
    unsigned int selected = 0u;
    unsigned int last = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const int held = take->entries[at].selected != 0u;
        // a selected key adds 1, and each other key 0
        selected += (unsigned int)held;
        last = held ? at : last;
    }
    if (selected != 1u)
    {
        return REDDO2D_NONE;
    }
    const Reddo2dDopesheetEntry *const key = &take->entries[last];
    unsigned int before = REDDO2D_NONE;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const other = &take->entries[at];
        if ((other->group != key->group) || (at == last))
        {
            continue;
        }
        if (other->time > key->time)
        {
            return REDDO2D_NONE;
        }
        before = ((before == REDDO2D_NONE) || (other->time > take->entries[before].time)) ? at : before;
    }
    return before;
}

int r2d_skeleton_take_curved(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    const unsigned int before = take_before_last(take);
    if (before != REDDO2D_NONE)
    {
        return EMBED_CALL(reddo2d_dopesheet.curved, Reddo2dDopesheetCfg, .entries = take->entries,
                          .entries_count = take->count, .entry = before, .curve = args->curve);
    }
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
    for (unsigned int slot = 0u; put && (args->slots_read != EMBED_NULL) && (slot < skeleton->count.slots); slot += 1u)
    {
        if (EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->slots_read,
                       .words = REDDO2D_SLOTS / 64u, .at = slot))
        {
            put = EMBED_CALL(reddo2d_dopesheet.faded, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                             .animation = args->animation, .slot = slot, .separate = args->separate,
                             .entries = take->entries, .entries_count = take->count,
                             .entries_room = R2D_SKELETON_TAKE_KEYS, .entries_count_out = &take->count,
                             .text_out = take->text, .length = take->length, .text_room = R2D_SKELETON_TAKE_BYTES,
                             .length_out = &take->length, .owner = args->owner);
        }
    }
    return put && (take->length != length);
}

unsigned int r2d_skeleton_take_lines(const R2dSkeletonTakeCfg *args)
{
    const R2dSkeletonTake *const take = args->take_read;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &take->entries[at];
        args->lines_out[count] = entry->line;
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
               .bytes = EMBED_SIZEOF(args->value_out->values));
    return 1;
}

void r2d_skeleton_take_value_back(const R2dSkeletonTakeCfg *args)
{
    const R2dSkeletonTakeValue *const value = args->value_read;
    Reddo2dDopesheetEntry *const entry = &args->take->entries[value->entry];
    entry->from = value->from;
    entry->bytes = value->bytes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->values, .src = value->values, .bytes = EMBED_SIZEOF(value->values));
}

int r2d_skeleton_take_value_put(const R2dSkeletonTakeCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    return EMBED_CALL(reddo2d_dopesheet.valued, Reddo2dDopesheetCfg, .entries = take->entries,
                      .entries_count = take->count, .entry = args->value_read->entry, .value = args->value_read->value,
                      .number = args->number, .text_out = take->text, .length = take->length,
                      .text_room = R2D_SKELETON_TAKE_BYTES, .length_out = &take->length);
}
