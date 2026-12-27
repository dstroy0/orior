// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_edit_slot.c: the edits of the slots, the constraints and the events
#include "skeleton_edit.h"

void skeleton_edit_constraint_picks_states(const SkeletonEditCfg *args)
{
    const unsigned long long picks = args->state->constraint_picks->picks;
    // one constraint alone lights by the cursor, and one among rows of other kinds does not
    if (((picks & (picks - 1ULL)) != 0ULL) || skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}) ||
        skeleton_read_rows_taken(&(SkeletonReadCfg){.state = args->state}))
    {
        EMBED_CALL(r2d_skeleton_constraint_picks.lit, R2dSkeletonConstraintPicksCfg,
                   .rows_out = args->state->tree->tree, .count = args->state->tree->rows,
                   .places_read = args->state->tree->tree_places, .picks_read = args->state->constraint_picks);
    }
}

void skeleton_edit_deform_moved(const SkeletonEditCfg *args)
{
    const unsigned int shown = args->pose->slots[args->made_read->slot].attachment;
    const unsigned int target =
        (shown < args->skeleton->count.attachments)
            ? EMBED_CALL(r2d_skeleton_deform.keyer, R2dSkeletonDeformCfg, .skeleton = args->skeleton, .at = shown)
            : REDDO2D_NONE;
    if ((target >= REDDO2D_ATTACHMENTS) ||
        (EMBED_CALL(r2d_skeleton_deform.numbers, R2dSkeletonDeformCfg, .skeleton = args->skeleton, .at = target) !=
         args->made_read->numbers) ||
        !skeleton_work_deform_room_taken(&(SkeletonWorkCfg){
            .state = args->state,
            .owns = args->owns,
            .count = EMBED_CALL(r2d_skeleton_deform.first, R2dSkeletonDeformCfg, .skeleton = args->skeleton,
                                .at = args->skeleton->count.attachments)}))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg,
               .dst = args->owns->deform->cell + EMBED_CALL(r2d_skeleton_deform.first, R2dSkeletonDeformCfg,
                                                            .skeleton = args->skeleton, .at = target),
               .src = args->made_read->number, .bytes = (embed_word)args->made_read->numbers * EMBED_SIZEOF(float));
    args->owns->deform->changed[target / 64u] |= 1ULL << (target % 64u);
    // a change of another frame went with that frame
    args->owns->changes->change_at = skeleton_read_place(&(SkeletonReadCfg){.state = args->state});
    args->owns->changes->change_serial += 1ULL;
}

void skeleton_edit_deform_taken(const SkeletonEditCfg *args)
{
    R2dSkeletonVertexRead *const read = (R2dSkeletonVertexRead *)args->context;
    if (read->at >= args->skeleton->count.attachments)
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == EMBED_NULL)
    {
        return;
    }
    const unsigned int slot = args->skeleton->attachments[read->at].slot;
    const unsigned int shown = (slot < args->skeleton->count.slots) ? pose->slots[slot].attachment : REDDO2D_NONE;
    if ((shown < args->skeleton->count.attachments) &&
        (EMBED_CALL(r2d_skeleton_deform.keyer, R2dSkeletonDeformCfg, .skeleton = args->skeleton, .at = shown) ==
         read->at) &&
        EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose, .slot = slot,
                   .vertices_out = args->owns->deform_taken))
    {
        skeleton_edit_deform_moved(&(SkeletonEditCfg){.state = args->state,
                                                      .owns = args->owns,
                                                      .skeleton = args->skeleton,
                                                      .pose = pose,
                                                      .made_read = args->owns->deform_taken});
        read->answer = EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->owns->deform->changed,
                                  .words = R2D_SKELETON_DEFORM_WORDS, .at = read->at)
                           ? 1u
                           : 0u;
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_edit_deform_taken_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonEditCfg own = *(const SkeletonEditCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_edit_deform_taken(&own);
}

void skeleton_edit_event_states(const SkeletonEditCfg *args)
{
    const int animates = skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state});
    for (unsigned int at = 0u; at < args->owns->tree->rows; at += 1u)
    {
        if (args->owns->tree->tree[at].kind != REDDO2D_TREE_EVENT)
        {
            continue;
        }
        const unsigned int event = args->owns->tree->tree_places[at];
        const unsigned int keyed =
            EMBED_CALL(r2d_skeleton_timeline_key.held, R2dSkeletonTimelineKeyCfg, .keys_read = args->owns->event->keys,
                       .count = args->owns->event->key_count, .target = event,
                       .frame = skeleton_read_place(&(SkeletonReadCfg){.state = args->state}), .parts = 1u)
                ? R2D_SKELETON_EDITOR_KEY_KEYED
                : R2D_SKELETON_EDITOR_KEY_NONE;
        const unsigned int held = (skeleton_work_event_change_found(&(SkeletonWorkCfg){
                                       .state = args->state, .owns = args->owns, .event = event}) != EMBED_NULL)
                                      ? R2D_SKELETON_EDITOR_KEY_CHANGED
                                      : keyed;
        args->owns->tree->tree[at].key_state = animates ? held : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}
