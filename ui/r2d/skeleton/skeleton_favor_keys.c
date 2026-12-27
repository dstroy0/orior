// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_favor_keys.c: the keys of the Favor slider of the Graph, and the values that the slider gives them
#include "skeleton_favor_keys.h"

#include "../../../includes/platform/platform.h"
#include "skeleton_sorted.h"

// the distance from its value within which a key still has the value that the slider gave it
#define FAVOR_ROUND 0.006f

// The keys of a curve around its selected keys. Each key holds its frame and its value. First comes the key before the
// first selected key, then the first and the last selected keys, then the key after the last. A key of the ends
// that the curve does not have takes the nearest selected key. `beside` is 1 for each key of the ends that it has
typedef struct
{
    float before[2];
    float first[2];
    float last[2];
    float after[2];
    int beside[2];
} FavorRun;

// a key of the slider for the sort by frame, with its place among the keys
typedef struct
{
    float frame;
    unsigned int at;
} FavorPlace;

// the count of the keys of the curve of `row` that the slider can move, 0 for a deform and for a curve not on show
static unsigned int favor_moves(const R2dSkeletonGraphRow *row)
{
    const int moves =
        (row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u) && (row->timeline != REDDO2D_TIMELINE_DEFORM);
    return moves ? row->keys : 0u;
}

// the share `part` of `whole`, 1 where `whole` is not above 0
static float favor_share(float part, float whole)
{
    return (whole > 0.0f) ? (part / whole) : 1.0f;
}

// the value of the key `key` with the slider at `place`
static float favor_value(const R2dSkeletonFavorKey *key, float place)
{
    const int right = place >= 0.0f;
    const float end = key->ends[right ? 1u : 0u];
    return key->middle + ((right ? place : -place) * (end - key->middle));
}

// The ends of the key `key` of the run `run` of the row `row` for the mode of the slider. Average (frame) and Average
// (all) take their targets after each curve gives its keys
static void favor_ends(const R2dSkeletonFavorKeysCfg *args, R2dSkeletonFavorKey *key, const FavorRun *run,
                       const R2dSkeletonGraphRow *row)
{
    const float middle = key->middle;
    const float frame = key->frame;
    const float before = run->before[1];
    const float after = run->after[1];
    float left = middle;
    float right = middle;
    float target = middle;
    const float across = run->after[0] - run->before[0];
    switch (args->mode)
    {
    case R2D_SKELETON_FAVOR_FAVOR:
        // a key further from the key that it moves toward moves more slowly
        left = middle + (favor_share(run->after[0] - frame, run->after[0] - run->first[0]) * (before - middle));
        right = middle + (favor_share(frame - run->before[0], run->last[0] - run->before[0]) * (after - middle));
        break;
    case R2D_SKELETON_FAVOR_BLEND:
        left = before;
        right = after;
        break;
    case R2D_SKELETON_FAVOR_SHIFT:
        left = middle + (before - run->first[1]);
        right = middle + (after - run->last[1]);
        break;
    case R2D_SKELETON_FAVOR_LINEAR:
        target = (across > 0.0f) ? (before + ((after - before) * (frame - run->before[0]) / across)) : before;
        break;
    case R2D_SKELETON_FAVOR_AVERAGE_CURVE:
        target = 0.5f * (before + after);
        break;
    case R2D_SKELETON_FAVOR_DEFAULT:
    case R2D_SKELETON_FAVOR_SETUP:
        target = row->rest[args->mode - R2D_SKELETON_FAVOR_DEFAULT];
        break;
    case R2D_SKELETON_FAVOR_STORE:
        target = EMBED_CALL(r2d_skeleton_graph_store.value, R2dSkeletonGraphStoreCfg, .curves_read = args->store,
                            .row = row, .frame = frame, .value = middle);
        break;
    default:
        break;
    }
    const int targeted = args->mode > R2D_SKELETON_FAVOR_SHIFT;
    // a key with no key before it, or after it, stays at that end in the modes of the keys beside it
    key->ends[0] = targeted ? ((2.0f * middle) - target) : (run->beside[0] ? left : middle);
    key->ends[1] = targeted ? target : (run->beside[1] ? right : middle);
}

// the run of a curve of `count` keys at `keys`, from its first selected key `first` to its last `last`
static FavorRun favor_run(const R2dSkeletonGraphKey *keys, unsigned int count, unsigned int first, unsigned int last)
{
    const int before = first > 0u;
    const int after = last + 1u < count;
    const R2dSkeletonGraphKey *const ahead = &keys[before ? (first - 1u) : first];
    const R2dSkeletonGraphKey *const behind = &keys[after ? (last + 1u) : last];
    return (FavorRun){{ahead->frame, ahead->value},
                      {keys[first].frame, keys[first].value},
                      {keys[last].frame, keys[last].value},
                      {behind->frame, behind->value},
                      {before, after}};
}

// the order of two keys of the slider by their frames
static int favor_order(const void *left, const void *right)
{
    const float one = ((const FavorPlace *)left)->frame;
    const float other = ((const FavorPlace *)right)->frame;
    return (int)(one > other) - (int)(one < other);
}

// The targets of Average (frame) and of Average (all) for the `count` keys of the slider. A target of Average (frame)
// is the average of the keys of its frame. Average (all) takes `whole`, the average of the keys around the selected
// keys of each curve. 1, or 0 where the pool has no room
static int favor_averaged(const R2dSkeletonFavorKeysCfg *args, unsigned int count, float whole)
{
    FavorPlace *const places =
        g_platform_guard->temporary_buf_alloc(((embed_word)count + 1u) * EMBED_SIZEOF(FavorPlace), args->owner);
    if (places == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        places[at] = (FavorPlace){args->keys_out[at].frame, at};
    }
    const unsigned int sorted =
        EMBED_CALL(r2d_skeleton_sorted.made, R2dSkeletonSortedCfg, .dst = places, .count = count,
                   .bytes = EMBED_SIZEOF(FavorPlace), .order = favor_order, .owner = args->owner);
    // each run of keys of one frame takes the average of its values
    unsigned int start = 0u;
    while (start < sorted)
    {
        unsigned int end = start;
        float sum = 0.0f;
        while ((end < sorted) && (places[end].frame == places[start].frame))
        {
            sum += args->keys_out[places[end].at].middle;
            end += 1u;
        }
        // a run holds the keys of the slider at most, far inside the places of a float
        const float target = (args->mode == R2D_SKELETON_FAVOR_AVERAGE_ALL) ? whole : (sum / (float)(end - start));
        for (unsigned int at = start; at < end; at += 1u)
        {
            R2dSkeletonFavorKey *const key = &args->keys_out[places[at].at];
            key->ends[0] = (2.0f * key->middle) - target;
            key->ends[1] = target;
        }
        start = end;
    }
    g_platform_guard->buf_release(places, args->owner);
    return sorted == count;
}

unsigned int r2d_skeleton_favor_keys_keyed(const R2dSkeletonFavorKeysCfg *args)
{
    unsigned int count = 0u;
    float sum = 0.0f;
    unsigned int summed = 0u;
    for (unsigned int at = 0u; at < args->rows_count; at += 1u)
    {
        const R2dSkeletonGraphRow *const row = &args->rows[at];
        const R2dSkeletonGraphKey *const keys = args->keys + row->first_key;
        const unsigned int moves = favor_moves(row);
        unsigned int first = REDDO2D_NONE;
        unsigned int last = 0u;
        for (unsigned int key = 0u; key < moves; key += 1u)
        {
            const int selected = keys[key].selected != 0u;
            first = (selected && (first == REDDO2D_NONE)) ? key : first;
            last = selected ? key : last;
        }
        if (first == REDDO2D_NONE)
        {
            continue;
        }
        const FavorRun run = favor_run(keys, row->keys, first, last);
        sum += run.before[1] + run.after[1];
        summed += 2u;
        for (unsigned int key = first; (key <= last) && (count < R2D_SKELETON_GRAPH_KEYS); key += 1u)
        {
            if (keys[key].selected == 0u)
            {
                continue;
            }
            args->keys_out[count] = (R2dSkeletonFavorKey){
                .line = keys[key].line, .value = row->value, .frame = keys[key].frame, .middle = keys[key].value};
            favor_ends(args, &args->keys_out[count], &run, row);
            count += 1u;
        }
    }
    const int averages =
        (args->mode == R2D_SKELETON_FAVOR_AVERAGE_FRAME) || (args->mode == R2D_SKELETON_FAVOR_AVERAGE_ALL);
    // the sum counts two keys for each curve at most, far inside the places of a float
    const float whole = (summed != 0u) ? (sum / (float)summed) : 0.0f;
    return (!averages || favor_averaged(args, count, whole)) ? count : 0u;
}

int r2d_skeleton_favor_keys_matched(const R2dSkeletonFavorKeysCfg *args)
{
    unsigned int at = 0u;
    int matched = 1;
    for (unsigned int index = 0u; matched && (index < args->rows_count); index += 1u)
    {
        const R2dSkeletonGraphRow *const row = &args->rows[index];
        const R2dSkeletonGraphKey *const keys = args->keys + row->first_key;
        const unsigned int moves = favor_moves(row);
        for (unsigned int key = 0u; matched && (key < moves); key += 1u)
        {
            if (keys[key].selected == 0u)
            {
                continue;
            }
            const R2dSkeletonFavorKey *const own = &args->favor_read[at];
            const float apart = (at < args->count) ? (keys[key].value - favor_value(own, args->place)) : 1.0f;
            matched = (at < args->count) && (own->line == keys[key].line) && (own->value == row->value) &&
                      (apart <= FAVOR_ROUND) && (apart >= -FAVOR_ROUND);
            at += 1u;
        }
    }
    return matched && (at == args->count);
}

int r2d_skeleton_favor_keys_taken(const R2dSkeletonFavorKeysCfg *args)
{
    int taken = 1;
    for (unsigned int at = 0u; taken && (at < args->count); at += 1u)
    {
        R2dSkeletonFavorKey *const key = &args->favor[at];
        taken = EMBED_CALL(r2d_skeleton_take.value_kept, R2dSkeletonTakeCfg, .take_read = args->take_read,
                           .line = key->line, .value = key->value, .value_out = &key->held);
    }
    return taken;
}

int r2d_skeleton_favor_keys_put(const R2dSkeletonFavorKeysCfg *args)
{
    // each key goes back to its bytes of the press first, as two curves of one key can both move
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_take.value_back, R2dSkeletonTakeCfg, .take = args->take,
                   .value_read = &args->favor_read[at].held);
    }
    int put = 1;
    for (unsigned int at = 0u; put && (at < args->count); at += 1u)
    {
        const R2dSkeletonFavorKey *const key = &args->favor_read[at];
        put = EMBED_CALL(r2d_skeleton_take.value_put, R2dSkeletonTakeCfg, .take = args->take, .value_read = &key->held,
                         .number = (double)favor_value(key, args->place));
    }
    return put;
}
