// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// metrics.c: the numbers of the Metrics view of Spine. The attachments on show count in the draw order, and thus a clip
// counts the triangles of the slots from its own to its end. A region is four vertices and two triangles.
//
// The keys of the animation sort once by their timelines. A timeline of Spine is one property of one record. The keys
// of the draw order are one timeline, and so are the keys of the events. The keys of the draw order at one time are one
// key
#include "metrics.h"

#include "../../base/arith/arith.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "draw_order.h"
#include "hull.h"
#include "memoria_operor/memoria_operor.h"

// the numbers of the count: its record, the two sets of numbers, their areas, and the clip that is open
typedef struct
{
    const Reddo2dMetricsCfg *args;
    unsigned int counts[REDDO2D_METRICS_COUNT];
    unsigned int picked[REDDO2D_METRICS_COUNT];
    float area;
    float picked_area;
    Reddo2dMetricsClip clip;
    unsigned int clip_end;
    unsigned int inverse;
} Metrics;

// the attachment that has the vertices of `own`: the parent of a linked mesh, else `own`
static const Reddo2dAttachment *metrics_source(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *own)
{
    const int linked = (own->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (own->parent < skeleton->count.attachments);
    return linked ? &skeleton->attachments[own->parent] : own;
}

// The clip `own` with its outline `outline` parted. A clip with `convex` or `inverse` is the hull of its polygon, which
// is one part
static void metrics_clip_begun(Metrics *metrics, const Reddo2dAttachment *own, const Reddo2dBakeOutline *outline)
{
    const float *const places = &metrics->args->places_read[2u * outline->first];
    metrics->inverse = (own->value[REDDO2D_ATTACHMENT_INVERSE] != 0.0) ? 1u : 0u;
    const int hulled = (metrics->inverse != 0u) || (own->value[REDDO2D_ATTACHMENT_CONVEX] != 0.0);
    if (!hulled || (outline->count > REDDO2D_METRICS_CLIP_VERTICES))
    {
        metrics_clip_parted(&metrics->clip, places, outline->count);
        return;
    }
    float corners[2u * REDDO2D_METRICS_CLIP_VERTICES];
    const unsigned int first =
        EMBED_CALL(reddo2d_hull.first, Reddo2dHullCfg, .places_read = places, .count = outline->count);
    unsigned int at = first;
    unsigned int count = 0u;
    do
    {
        corners[2u * count] = places[2u * at];
        corners[(2u * count) + 1u] = places[(2u * at) + 1u];
        count += 1u;
        at = EMBED_CALL(reddo2d_hull.next, Reddo2dHullCfg, .places_read = places, .count = outline->count, .at = at);
    } while ((at != first) && (count < outline->count));
    metrics_clip_parted(&metrics->clip, corners, count);
}

// The triangle with its corners at `corners` counted: its area, and 1 where the open clip cuts it. A clip with
// `inverse` cuts each triangle, as the runtimes of Spine count it. The answer is the area
static float metrics_triangle(Metrics *metrics, const float *corners)
{
    const float cross = ((corners[2] - corners[0]) * (corners[5] - corners[1])) -
                        ((corners[3] - corners[1]) * (corners[4] - corners[0]));
    const int cuts =
        (metrics->clip_end != REDDO2D_NONE) && ((metrics->inverse != 0u) || metrics_clip_cuts(&metrics->clip, corners));
    metrics->counts[REDDO2D_METRICS_CLIPPED_TRIANGLES] += cuts ? 1u : 0u;
    return 0.5f * arith_abs_f32(cross);
}

// The triangles of the image of `outline` counted. A mesh takes its triangles from `source`, and a region has two. The
// answer is the area of them all
static float metrics_triangles(Metrics *metrics, const Reddo2dAttachment *source, const Reddo2dBakeOutline *outline)
{
    static const float s_region[6] = {0.0f, 1.0f, 2.0f, 2.0f, 3.0f, 0.0f};
    const Reddo2dSkeleton *const skeleton = metrics->args->skeleton_read;
    const float *const places = &metrics->args->places_read[2u * outline->first];
    const int region = source->type == REDDO2D_ATTACHMENT_REGION;
    // the vertices of the triangles of a mesh are numbers of the skeleton
    const float *const triangle = region ? s_region : &skeleton->numbers[source->first_triangle];
    const unsigned int count = region ? 6u : source->triangles;
    float area = 0.0f;
    for (unsigned int at = 0u; (at + 3u) <= count; at += 3u)
    {
        float corners[6];
        int inside = 1;
        for (unsigned int corner = 0u; corner < 3u; corner += 1u)
        {
            // the read refuses a triangle whose number is not whole and below the count of the vertices
            const unsigned int vertex = (unsigned int)triangle[at + corner];
            inside = inside && (vertex < outline->count);
            corners[2u * corner] = inside ? places[2u * vertex] : 0.0f;
            corners[(2u * corner) + 1u] = inside ? places[(2u * vertex) + 1u] : 0.0f;
        }
        area += inside ? metrics_triangle(metrics, corners) : 0.0f;
    }
    return area;
}

// The attachment `own` of the `slot` `slot` counted, with its outline `outline`, EMBED_NULL for an attachment with none
static void metrics_attachment(Metrics *metrics, unsigned int slot, const Reddo2dAttachment *own,
                               const Reddo2dBakeOutline *outline)
{
    const Reddo2dMetricsCfg *const args = metrics->args;
    const Reddo2dAttachment *const source = metrics_source(args->skeleton_read, own);
    const int region = source->type == REDDO2D_ATTACHMENT_REGION;
    const int mesh = source->type == REDDO2D_ATTACHMENT_MESH;
    const unsigned int vertices = region ? 4u : source->vertices;
    // a weighted vertex has the count of its bones, and three numbers for each of them
    const unsigned int bones = (source->weighted != 0u) ? ((source->numbers - source->vertices) / 3u) : vertices;
    const unsigned int numbers[4] = {1u, vertices, region ? 4u : bones,
                                     region ? 2u : (mesh ? (source->triangles / 3u) : 0u)};
    const float area =
        ((region || mesh) && (outline != EMBED_NULL)) ? metrics_triangles(metrics, source, outline) : 0.0f;
    const int picked =
        (args->slots_read != EMBED_NULL) && (((args->slots_read[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        metrics->counts[REDDO2D_METRICS_VISIBLE + at] += numbers[at];
        metrics->picked[REDDO2D_METRICS_VISIBLE + at] += picked ? numbers[at] : 0u;
    }
    metrics->area += area;
    metrics->picked_area += picked ? area : 0.0f;
}

// the outline of each `slot` that has one, as its place among the outlines, REDDO2D_NONE for none
static void metrics_outlines_found(const Reddo2dMetricsCfg *args, unsigned int *found)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = found, .val = 0xff, .bytes = REDDO2D_SLOTS * EMBED_SIZEOF(unsigned int));
    for (unsigned int at = 0u; at < args->outlines; at += 1u)
    {
        found[args->outlines_read[at].slot % REDDO2D_SLOTS] = at;
    }
}

// the attachments on show counted in the draw order, with the clips
static void metrics_slots_counted(Metrics *metrics)
{
    const Reddo2dMetricsCfg *const args = metrics->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int found[REDDO2D_SLOTS];
    metrics_outlines_found(args, found);
    for (unsigned int place = 0u; place < skeleton->count.slots; place += 1u)
    {
        const unsigned int slot = args->pose_read->order[place];
        const unsigned int at = args->pose_read->slots[slot].attachment;
        if (at >= skeleton->count.attachments)
        {
            // the clip ends at its end `slot`, which can show nothing
            metrics->clip_end = (slot == metrics->clip_end) ? REDDO2D_NONE : metrics->clip_end;
            continue;
        }
        const Reddo2dAttachment *const own = &skeleton->attachments[at];
        const Reddo2dBakeOutline *const outline =
            (found[slot] != REDDO2D_NONE) ? &args->outlines_read[found[slot]] : EMBED_NULL;
        if ((own->type == REDDO2D_ATTACHMENT_CLIPPING) && (metrics->clip_end == REDDO2D_NONE) &&
            (outline != EMBED_NULL) && (outline->count >= 3u))
        {
            metrics_clip_begun(metrics, own, outline);
            metrics->counts[REDDO2D_METRICS_CLIPPING_POLYGONS] += metrics->clip.parts;
            // a clip with no end goes up to the last `slot`
            metrics->clip_end = (own->end_slot == REDDO2D_NONE) ? REDDO2D_SLOTS : own->end_slot;
        }
        metrics_attachment(metrics, slot, own, outline);
        metrics->clip_end = (slot == metrics->clip_end) ? REDDO2D_NONE : metrics->clip_end;
    }
}

// the order of two numbers: -1, 0 or 1
static int metrics_numbers_order(unsigned int one, unsigned int other)
{
    return (int)(one > other) - (int)(one < other);
}

// the record of the key `key`: one for all of the draw order and one for all of the events
static unsigned int metrics_record(const Reddo2dKey *key)
{
    const int shared = (key->timeline == REDDO2D_TIMELINE_DRAWORDER) || (key->timeline == REDDO2D_TIMELINE_EVENT);
    return shared ? REDDO2D_NONE : key->target;
}

// The order of the timelines of two keys, 0 where they are one timeline. The keys of a deform and of a sequence have a
// timeline for each attachment. Those of a folder of the draw order have one for its slots
static int metrics_timelines_order(const Reddo2dKey *one, const Reddo2dKey *other)
{
    const int timelines = metrics_numbers_order(one->timeline, other->timeline);
    const int records = metrics_numbers_order(metrics_record(one), metrics_record(other));
    const int attached = REDDO2D_TIMELINE_ATTACHED(one->timeline);
    const int skins = attached ? metrics_numbers_order(one->skin, other->skin) : 0;
    const int known = (timelines != 0) ? timelines : ((records != 0) ? records : skins);
    if ((known == 0) && (one->timeline == REDDO2D_TIMELINE_FOLDER))
    {
        return draw_order_folder_order(one, other);
    }
    if ((known != 0) || !attached ||
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one->name, .other = other->name, .cap = REDDO2D_CHAIN_BYTES))
    {
        return known;
    }
    const embed_word differs = EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = one->name, .other = other->name,
                                          .cap = REDDO2D_CHAIN_BYTES - 1u);
    // the order takes a byte of a name without its sign
    return ((unsigned char)one->name[differs] < (unsigned char)other->name[differs]) ? -1 : 1;
}

// the order of two keys: by their timelines, then by their times
static int metrics_keys_order(const void *left, const void *right)
{
    const Reddo2dKey *const one = *(const Reddo2dKey *const *)left;
    const Reddo2dKey *const other = *(const Reddo2dKey *const *)right;
    const int timelines = metrics_timelines_order(one, other);
    const int times = (int)(one->time > other->time) - (int)(one->time < other->time);
    return (timelines != 0) ? timelines : times;
}

// the vertices of the attachment of the deform key `key`
static unsigned int metrics_deformed(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    const unsigned int at =
        EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .skin = key->skin,
                   .slot = REDDO2D_SKELETON_INDEX(key->target), .name = key->name);
    return (at < skeleton->count.attachments) ? metrics_source(skeleton, &skeleton->attachments[at])->vertices : 0u;
}

// The keys of the animation counted. 1, or 0 where the pool gives no cell for their sort
static int metrics_keys_counted(Metrics *metrics)
{
    const Reddo2dMetricsCfg *const args = metrics->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (args->animation >= skeleton->count.animations)
    {
        return 1;
    }
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    const unsigned int count = animation->keys;
    if (count == 0u)
    {
        return 1;
    }
    // the second half of the cell is the scratch of the sort
    const Reddo2dKey **const keys =
        g_platform_guard->temporary_buf_alloc(2u * (embed_word)count * EMBED_SIZEOF(const Reddo2dKey *), args->owner);
    if (keys == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        keys[at] = &skeleton->keys[animation->first_key + at];
    }
    if (count > 1u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(keys[0]), .scratch = keys + count,
                         .count = count, .order = metrics_keys_order);
    }
    unsigned int *const counts = metrics->counts;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dKey *const key = keys[at];
        const int begins = (at == 0u) || (metrics_timelines_order(keys[at - 1u], key) != 0);
        const int goes = ((at + 1u) < count) && (metrics_timelines_order(key, keys[at + 1u]) == 0);
        const int again =
            !begins && (key->timeline == REDDO2D_TIMELINE_DRAWORDER) && (keys[at - 1u]->time == key->time);
        const unsigned int curve = (key->owned != 0u) ? key->own : key->curve;
        // the last key of a timeline has no curve after it
        const int curved = goes && (curve == REDDO2D_CURVE_BEZIER);
        counts[REDDO2D_METRICS_TIMELINES] += begins ? 1u : 0u;
        counts[REDDO2D_METRICS_KEYS] += again ? 0u : 1u;
        counts[REDDO2D_METRICS_BEZIERS] +=
            curved ? EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .key_read = key)
                   : 0u;
        counts[REDDO2D_METRICS_DEFORM_VERTICES] +=
            (begins && (key->timeline == REDDO2D_TIMELINE_DEFORM)) ? metrics_deformed(skeleton, key) : 0u;
    }
    g_platform_guard->buf_release(keys, args->owner);
    return 1;
}

int reddo2d_metrics_counted(const Reddo2dMetricsCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    Metrics metrics = {.args = args, .clip_end = REDDO2D_NONE};
    metrics.counts[REDDO2D_METRICS_BONES] = skeleton->count.bones;
    metrics.counts[REDDO2D_METRICS_BONE_TRANSFORMS] = args->pose_read->transforms;
    metrics.counts[REDDO2D_METRICS_CONSTRAINTS] = skeleton->count.constraints;
    metrics.counts[REDDO2D_METRICS_SLOTS] = skeleton->count.slots;
    metrics.counts[REDDO2D_METRICS_TOTAL] = skeleton->count.attachments;
    metrics_slots_counted(&metrics);
    // the area of a skeleton is a few million units, far inside an unsigned int
    metrics.counts[REDDO2D_METRICS_AREA] = (unsigned int)arith_round_f32(metrics.area);
    metrics.picked[REDDO2D_METRICS_AREA] = (unsigned int)arith_round_f32(metrics.picked_area);
    const int counted = metrics_keys_counted(&metrics);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->counts_out, .src = metrics.counts,
               .bytes = EMBED_SIZEOF(metrics.counts));
    if (args->picked_out != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->picked_out, .src = metrics.picked,
                   .bytes = EMBED_SIZEOF(metrics.picked));
    }
    return counted;
}
