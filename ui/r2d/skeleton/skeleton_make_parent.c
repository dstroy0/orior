// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_make_parent.c: Set Parent of a bone, a `slot`, an attachment and an image of the tree
#include "skeleton_make.h"

// An attachment that goes to another `slot`, or to a new `slot` on a bone. It keeps its place in the world. The `slot`
// shows it where it shows nothing else, and the old `slot` shows it no longer.
//
// The run of the attachment at its place in the world, in `skeleton`. A linked mesh has its vertices in its parent
static void attachment_parent_placed(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    // Explicit cast reads the context as the records that the read of the text got
    const SkeletonMakeCfg *const own = (const SkeletonMakeCfg *)call;
    R2dSkeletonAttachmentMove *const read = (R2dSkeletonAttachmentMove *)context;
    const unsigned int at = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                       .kind = REDDO2D_LINE_ATTACHMENT, .line = read->line);
    const unsigned int bone = skeleton->slots[read->slot].bone;
    if ((at == REDDO2D_NONE) || (bone == read->rode))
    {
        return;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    SlotParentRead placed = {.run = read->run,
                             .bone = bone,
                             .line = read->line,
                             .options = REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_ALONE,
                             .attachment =
                                 (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? attachment->parent : at};
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        placed.rode[slot] = (slot == read->slot) ? read->rode : skeleton->slots[slot].bone;
    }
    skeleton_call_slot_parent_placed(
        &(SkeletonCallCfg){.state = own->state, .owns = own->owns, .skeleton = skeleton, .context = &placed});
    read->run = placed.run;
}

unsigned int skeleton_make_parent_attachment_put(const SkeletonMakeCfg *own, const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = own->state->editor;
    if ((editor->mode != R2D_SKELETON_EDITOR_SETUP) ||
        !skeleton_read_attachment_held(&(SkeletonReadCfg){.state = own->state}) || (args->at >= own->state->tree->rows))
    {
        return 0u;
    }
    const unsigned int kind = own->state->tree->tree[args->at].kind;
    if ((kind == REDDO2D_TREE_PLACEHOLDER) || (kind == REDDO2D_TREE_VACANT))
    {
        return skeleton_read_skinned(&(SkeletonReadCfg){.state = own->state})
                   ? skeleton_edit_parent_moved(
                         &(SkeletonEditCfg){.state = own->state, .owns = own->owns, .key = args->key, .row = args->at})
                   : 0u;
    }
    const int renews = kind == REDDO2D_TREE_BONE;
    if (!renews && (kind != REDDO2D_TREE_SLOT) && (kind != REDDO2D_TREE_DRAWN))
    {
        return 0u;
    }
    R2dSkeletonAttachmentMove read = {.line = own->state->tree->tree[own->owns->picked->attachment_row].line,
                                      .bone = renews ? own->state->tree->tree[args->at].bone : REDDO2D_NONE,
                                      .slot = renews ? REDDO2D_NONE : own->state->tree->tree_places[args->at]};
    if (renews)
    {
        const unsigned int slotted =
            skeleton_act_attachment_parent_put(&(SkeletonActCfg){.state = own->state,
                                                                 .key = args->key,
                                                                 .use = r2d_skeleton_attachment_change_goes_slotted,
                                                                 .read_out = &read,
                                                                 .joins = 0});
        if (slotted == 0u)
        {
            return 0u;
        }
        // the new `slot` stands before the skins, and thus the attachment goes down by a line
        read.line += 1u;
    }
    const unsigned int moved =
        skeleton_act_attachment_parent_put(&(SkeletonActCfg){.state = own->state,
                                                             .key = args->key,
                                                             .use = r2d_skeleton_attachment_change_goes_moved,
                                                             .read_out = &read,
                                                             .joins = renews});
    if (moved == 0u)
    {
        return 0u;
    }
    read.line = moved;
    const unsigned int placed = skeleton_act_attachment_parent_put(&(SkeletonActCfg){.state = own->state,
                                                                                     .key = args->key,
                                                                                     .used = attachment_parent_placed,
                                                                                     .call = own,
                                                                                     .read_out = &read,
                                                                                     .joins = 1});
    read.line = (placed != 0u) ? placed : read.line;
    (void)skeleton_act_attachment_parent_put(&(SkeletonActCfg){.state = own->state,
                                                               .key = args->key,
                                                               .use = r2d_skeleton_attachment_change_goes_shown,
                                                               .read_out = &read,
                                                               .joins = 1});
    (void)skeleton_act_attachment_parent_put(&(SkeletonActCfg){.state = own->state,
                                                               .key = args->key,
                                                               .use = r2d_skeleton_attachment_change_goes_hidden,
                                                               .read_out = &read,
                                                               .joins = 1});
    own->owns->picked->parenting = 0;
    own->owns->picked->attachment_row = REDDO2D_NONE;
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = own->state, .key = args->key, .line_u64 = read.line});
    job_ring_run(own->state->jobs->ring, own->state->jobs->tree_read, EMBED_NULL);
    return read.line;
}

unsigned int skeleton_make_parent_put(const SkeletonMakeCfg *own, const R2dSkeletonEditorCfg *args)
{
    if (skeleton_read_image_parenting(&(SkeletonReadCfg){.state = own->state}))
    {
        return skeleton_step_files_dropped_called(
            &(SkeletonStepCfg){.state = own->state, .owns = own->owns, .args = args});
    }
    if (skeleton_read_slot_parenting(&(SkeletonReadCfg){.state = own->state}))
    {
        return skeleton_step_parent_slots_put_called(
            &(SkeletonStepCfg){.state = own->state, .owns = own->owns, .args = args});
    }
    if (skeleton_read_bone_parenting(&(SkeletonReadCfg){.state = own->state}))
    {
        return skeleton_step_parent_bone_put_called(
            &(SkeletonStepCfg){.state = own->state, .owns = own->owns, .args = args});
    }
    if (!skeleton_read_parenting(&(SkeletonReadCfg){.state = own->state}) || (args->at >= own->state->tree->rows))
    {
        return 0u;
    }
    const unsigned int kind = own->state->tree->tree[args->at].kind;
    if ((kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_SLOT) || (kind == REDDO2D_TREE_DRAWN))
    {
        return skeleton_make_parent_attachment_put(own, args);
    }
    // the attachments of each skin follow their placeholder, and those of the skin `default` follow their `slot`
    unsigned int above = args->at;
    while ((above > 0u) && ((own->state->tree->tree[above].kind == REDDO2D_TREE_ATTACHMENT) ||
                            (own->state->tree->tree[above].kind == REDDO2D_TREE_VACANT)))
    {
        above -= 1u;
    }
    const int under =
        (kind == REDDO2D_TREE_ATTACHMENT) && (own->state->tree->tree[above].kind == REDDO2D_TREE_PLACEHOLDER);
    if (!skeleton_read_skinned(&(SkeletonReadCfg){.state = own->state}) ||
        ((kind != REDDO2D_TREE_PLACEHOLDER) && (kind != REDDO2D_TREE_VACANT) && !under))
    {
        return 0u;
    }
    return skeleton_edit_parent_moved(
        &(SkeletonEditCfg){.state = own->state, .owns = own->owns, .key = args->key, .row = args->at});
}
