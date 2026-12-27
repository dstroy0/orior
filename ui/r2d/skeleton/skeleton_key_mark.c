// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_key_mark.c: a mark for each key of an animation, and a name that finds a key again after an edit
#include "skeleton_key_mark.h"

#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "skeleton_key_put.h"
#include "skeleton_sorted.h"

// the record, the timeline and the frame of a key in one name, with the frame kept under 2^24
#define KEY_NAME(target_, timeline_, frame_)                                                                           \
    (((unsigned long long)(target_) << 32u) | ((unsigned long long)((timeline_) & 0xFFu) << 24u) |                     \
     (unsigned long long)(((frame_) < 0xFFFFFFu) ? (frame_) : 0xFFFFFFu))

// The mark of the key `key` of `skeleton` at the frame `frame` into `mark_out`. 1, or 0 for a key with no mark
static int key_marked(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key, unsigned int frame,
                      unsigned long long *mark_out)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(key->target);
    const unsigned int place = REDDO2D_SKELETON_INDEX(key->target);
    const unsigned int tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = key->timeline);
    if ((kind == REDDO2D_SKELETON_BONE) && (tool != REDDO2D_NONE))
    {
        *mark_out = R2D_SKELETON_BONE_MARK(place, frame, tool, R2D_SKELETON_KEY_AXIS(key->timeline));
        return 1;
    }
    if ((key->timeline == REDDO2D_TIMELINE_DEFORM) && (kind == REDDO2D_SKELETON_SLOT))
    {
        // the key keys the attachment of its name in its skin
        const unsigned int at = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                           .skin = key->skin, .slot = place, .name = key->name);
        *mark_out = R2D_SKELETON_DEFORM_MARK(at, frame);
        return at != REDDO2D_NONE;
    }
    *mark_out = R2D_SKELETON_SLOT_MARK(place, frame, key->timeline);
    return (key->timeline >= REDDO2D_TIMELINE_RGBA) && (key->timeline <= REDDO2D_TIMELINE_RGB2);
}

unsigned int r2d_skeleton_key_mark_made(const R2dSkeletonKeyMarkCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const held = &skeleton->animations[args->animation];
    const unsigned int count = (held->keys < args->room) ? held->keys : args->room;
    unsigned int marks = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        const unsigned int frame =
            EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg, .seconds = key->time, .fps = skeleton->fps);
        // a key has one mark at most, and thus the marks fit the room of the names
        marks += (unsigned int)key_marked(skeleton, key, frame, &args->marks_out[marks]);
        args->names_out[at] = (R2dSkeletonKeyName){key->line, KEY_NAME(key->target, key->timeline, frame)};
    }
    *args->names_count_out = count;
    return EMBED_CALL(r2d_skeleton_sorted.made, R2dSkeletonSortedCfg, .dst = args->marks_out, .count = marks,
                      .bytes = EMBED_SIZEOF(unsigned long long), .order = r2d_skeleton_sorted.name_order,
                      .owner = args->owner);
}

unsigned int r2d_skeleton_key_mark_selected(const R2dSkeletonKeyMarkCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->names; at += 1u)
    {
        const R2dSkeletonKeyName *const each = &args->names_read[at];
        args->selected_out[count] = (R2dSkeletonKeySelected){each->name, each->line, 0u};
        // a selected key adds 1, and another key 0
        count +=
            (unsigned int)EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = args->lines_read,
                                     .count = args->lines, .bytes = EMBED_SIZEOF(unsigned int), .name = each->line);
    }
    return EMBED_CALL(r2d_skeleton_sorted.made, R2dSkeletonSortedCfg, .dst = args->selected_out, .count = count,
                      .bytes = EMBED_SIZEOF(R2dSkeletonKeySelected), .order = r2d_skeleton_sorted.name_order,
                      .owner = args->owner);
}

unsigned int r2d_skeleton_key_mark_carried(const R2dSkeletonKeyMarkCfg *args)
{
    R2dSkeletonKeySelected *const selected = args->selected_out;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; (at < args->names) && (kept < args->room); at += 1u)
    {
        const unsigned int place =
            EMBED_CALL(r2d_skeleton_sorted.place, R2dSkeletonSortedCfg, .src = selected, .count = args->count,
                       .bytes = EMBED_SIZEOF(R2dSkeletonKeySelected), .name = args->names_read[at].name, .wide = 1);
        const int found = (place < args->count) && (selected[place].name == args->names_read[at].name);
        selected[found ? place : 0u].found |= found ? 1u : 0u;
        args->lines_out[kept] = args->names_read[at].line;
        // a key with the name of a selected key adds its line, and another key adds nothing
        kept += (unsigned int)found;
    }
    for (unsigned int at = 0u; (at < args->count) && (kept < args->room); at += 1u)
    {
        args->lines_out[kept] = selected[at].line;
        const int stands =
            EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = args->names_read, .count = args->names,
                       .bytes = EMBED_SIZEOF(R2dSkeletonKeyName), .name = selected[at].line);
        // a selected key with no name after the edit adds its line, or nothing
        kept += (unsigned int)(args->stays && (selected[at].found == 0u) && stands);
    }
    return kept;
}
