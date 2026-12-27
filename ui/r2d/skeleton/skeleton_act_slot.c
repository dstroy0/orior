// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_act_slot.c: the changes of the slots, the constraints and the events
#include "skeleton_act.h"

void skeleton_act_constraint_picks_followed(const SkeletonActCfg *args)
{
    (*args->owns->constraint_picks_last) = (*args->owns->constraint_picks);
    EMBED_CALL(r2d_skeleton_constraint_picks.followed, R2dSkeletonConstraintPicksCfg, .skeleton_read = args->skeleton,
               .picks_read = args->owns->constraint_picks_last, .picks_out = args->owns->constraint_picks);
}

void skeleton_act_deform_states(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int animate = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->span.frames != 0u);
    for (unsigned int row = 0u; row < args->owns->tree->rows; row += 1u)
    {
        const unsigned int shape = args->owns->tree->tree_shapes[row];
        const int keyed = skeleton_read_mark_held(&(SkeletonReadCfg){
            .state = args->state,
            .mark = R2D_SKELETON_DEFORM_MARK(shape, skeleton_read_place(&(SkeletonReadCfg){.state = args->state}))});
        const unsigned int held = keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
        const unsigned int state =
            EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->state->deform->changed,
                       .words = R2D_SKELETON_DEFORM_WORDS, .at = shape)
                ? R2D_SKELETON_EDITOR_KEY_CHANGED
                : held;
        args->owns->tree->tree[row].key_state =
            (animate && (shape != REDDO2D_NONE)) ? state : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

void skeleton_act_drawn_laid(const SkeletonActCfg *args)
{
    SkeletonDrawn *const drawn = args->owns->drawn;
    if (drawn->row >= args->state->tree->rows)
    {
        return;
    }
    unsigned int order[REDDO2D_SLOTS];
    skeleton_read_drawn_order_shown(&(SkeletonReadCfg){.state = args->state, .order = order});
    const embed_word bytes = (embed_word)drawn->slots * EMBED_SIZEOF(order[0]);
    // the answer of a compare is 0 for the same bytes
    if ((bytes == 0u) ||
        ((int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = order, .other = drawn->laid, .bytes = bytes) == 0))
    {
        return;
    }
    // a text that does not read keeps its rows, and the next view does not read it again
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = drawn->laid, .src = order, .bytes = bytes);
    if ((skeleton_read_drawn_rows_end(&(SkeletonReadCfg){.state = args->state}) - (drawn->row + 1u)) == drawn->slots)
    {
        EMBED_CALL(r2d_skeleton_drawn_row.ordered, R2dSkeletonDrawnRowCfg, .rows = args->state->tree->tree,
                   .places = args->state->tree->tree_places, .first = drawn->row, .slots = drawn->slots,
                   .order_read = order);
        return;
    }
    // another order can part a folder or make one whole, and that is another count of rows
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
}

void skeleton_act_slot_shown(const SkeletonActCfg *args)
{
    skeleton_call_slot_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    *args->shown_out_slot_shown = (R2dSkeletonSlotShown){0};
    const unsigned int slot = args->state->picked->slot_picked;
    if (slot >= args->owns->slot->count)
    {
        return;
    }
    args->shown_out_slot_shown->offered = 1;
    args->shown_out_slot_shown->color =
        EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg, .channels = args->owns->slot->now[slot],
                   .count = R2D_SKELETON_SLOT_LIGHTS);
    args->shown_out_slot_shown->dark = EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg,
                                                  .channels = &args->owns->slot->now[slot][R2D_SKELETON_SLOT_LIGHTS],
                                                  .count = R2D_SKELETON_SLOT_CHANNELS - R2D_SKELETON_SLOT_LIGHTS);
    args->shown_out_slot_shown->tinted = args->owns->slot->tinted[slot] != 0u;
    args->shown_out_slot_shown->blend = args->owns->slot->blend[slot];
    const int animates = skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state});
    const int separate =
        animates && skeleton_read_separate_faded(&(SkeletonReadCfg){.state = args->state, .slot = slot});
    args->shown_out_slot_shown->animates = animates;
    // animate mode with no animation takes no change at all
    args->shown_out_slot_shown->locked = args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP;
    args->shown_out_slot_shown->separate = separate;
    for (unsigned int part = 0u; part < R2D_SKELETON_SLOT_PARTS; part += 1u)
    {
        args->shown_out_slot_shown->states[part] =
            animates ? skeleton_read_slot_state(
                           &(SkeletonReadCfg){.state = args->state, .slot = slot, .part = part, .separate = separate})
                     : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

void skeleton_act_visible_states(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int animate = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->span.frames != 0u);
    for (unsigned int row = 0u; row < args->owns->tree->rows; row += 1u)
    {
        R2dSkeletonTreeRow *const held = &args->owns->tree->tree[row];
        const unsigned int place = args->owns->tree->tree_places[row];
        const int attached = (held->kind == REDDO2D_TREE_ATTACHMENT) && (place < REDDO2D_ATTACHMENTS) &&
                             (args->state->visible->slot_of[place] < args->state->visible->slots);
        const int shown =
            attached && (skeleton_read_visible_shown(&(SkeletonReadCfg){
                             .state = args->state, .slot = args->state->visible->slot_of[place]}) == place);
        const unsigned int clip = shown ? R2D_SKELETON_TREE_CLIP_ON : R2D_SKELETON_TREE_CLIP_OFF;
        held->clip = attached ? clip : R2D_SKELETON_TREE_CLIP_NONE;
        if (animate && (held->kind == REDDO2D_TREE_BONE) && (place < REDDO2D_BONES))
        {
            held->key_state = (args->state->changes->changed[place] != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED
                                                                           : R2D_SKELETON_EDITOR_KEY_OFF;
        }
        const int slotted = (held->kind == REDDO2D_TREE_SLOT) || (held->kind == REDDO2D_TREE_DRAWN);
        if (animate && slotted && (place < args->state->visible->slots))
        {
            const R2dSkeletonTimelineKey *const key =
                skeleton_read_visible_key(&(SkeletonReadCfg){.state = args->state, .slot = place});
            const unsigned int keyed =
                ((key != EMBED_NULL) && (key->frame == skeleton_read_place(&(SkeletonReadCfg){.state = args->state})))
                    ? R2D_SKELETON_EDITOR_KEY_KEYED
                    : R2D_SKELETON_EDITOR_KEY_NONE;
            held->key_state =
                EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->state->visible->changed,
                           .words = VISIBLE_WORDS, .at = place)
                    ? R2D_SKELETON_EDITOR_KEY_CHANGED
                    : keyed;
        }
    }
}
