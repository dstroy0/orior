// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_make_bone.c: the split of a bone, and the end of a drag of a mesh
#include "skeleton_make.h"

// the most bones that fit, into the pane
static void split_most_found(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    // Explicit cast reads the context as the records that the read of the text got
    const SkeletonMakeCfg *const own = (const SkeletonMakeCfg *)call;
    (void)context;
    own->owns->split->most = EMBED_CALL(
        reddo2d_edit_bone.splits, Reddo2dEditCfg, .skeleton_read = skeleton, .vertex_picks = own->owns->split->picks,
        .options = skeleton_read_split_options(&(SkeletonReadCfg){.state = own->state}), .owner = g_skeleton_owner);
}

void skeleton_make_split_most(const SkeletonMakeCfg *own)
{
    BoneSplitRead read = {.use = EMBED_NULL};
    own->owns->split->most = 0u;
    skeleton_text_used(&(SkeletonTextCfg){.key = own->state->editor->key,
                                          .use = skeleton_text_use,
                                          .context = &(SkeletonTextUse){split_most_found, own, &read},
                                          .run = &read.run,
                                          .lined = 1});
}

// the run of the split in `skeleton`
static void split_made(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    // Explicit cast reads the context as the records that the read of the text got
    const SkeletonMakeCfg *const own = (const SkeletonMakeCfg *)call;
    BoneSplitRead *const read = (BoneSplitRead *)context;
    // a text that changed since the last read of the tree splits nothing
    if (skeleton->count.bones != skeleton_read_bone_count(&(SkeletonReadCfg){.state = own->state}))
    {
        return;
    }
    Reddo2dPose *const pose =
        skeleton_work_pose_made(&(SkeletonWorkCfg){.state = own->state, .owns = own->owns, .skeleton = skeleton});
    if (pose != EMBED_NULL)
    {
        EMBED_CALL(r2d_skeleton_bone_change.split, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
                   .run = &read->run, .pose = pose,
                   .bone = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = own->state}),
                   .count = skeleton_read_split_count(&(SkeletonReadCfg){.state = own->state}),
                   .options = skeleton_read_split_options(&(SkeletonReadCfg){.state = own->state}),
                   .picks_read = own->state->split->picks, .picks_out = read->picks);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

unsigned int skeleton_make_split_put(const SkeletonMakeCfg *own, const R2dSkeletonEditorCfg *args)
{
    if (!skeleton_work_split_kept(&(SkeletonWorkCfg){.state = own->state, .owns = own->owns}))
    {
        return 0u;
    }
    BoneSplitRead read = {.use = EMBED_NULL};
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key,
                                          .use = skeleton_text_use,
                                          .context = &(SkeletonTextUse){split_made, own, &read},
                                          .run = &read.run,
                                          .setup = 1});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = own->state, .key = args->key, .run = &read.run});
    own->owns->split->open = 0;
    if (line != 0u)
    {
        skeleton_step_bone_row_picked(&(SkeletonStepCfg){.state = own->state, .key = args->key, .line = line});
        skeleton_act_picks_put(
            &(SkeletonActCfg){.state = own->state, .owns = own->owns, .picks = read.picks, .line_u64 = line});
    }
    return line;
}

// A new vertex at the end of the edge, and the edge from the vertex of `args` to it. The shares of the vertices are
// those that the new vertex gives, as an edge changes no vertex
static int mesh_edge_drawn(const void *call, const Reddo2dEditCfg *args)
{
    // Explicit cast reads the context as the records that the read of the text got
    const SkeletonMakeCfg *const own = (const SkeletonMakeCfg *)call;
    unsigned int made = 0u;
    Reddo2dEditCfg step = *args;
    step.mesh_out = own->owns->mesh_step;
    step.lines_out = &made;
    if (!reddo2d_edit_mesh.vertex_made(&step))
    {
        return 0;
    }
    step = *args;
    step.mesh_read = own->owns->mesh_step;
    // a new vertex of the hull moves each vertex after it on by one place
    step.vertex = args->vertex + ((args->vertex >= made) ? 1u : 0u);
    step.vertex_to = made;
    if (reddo2d_edit_mesh.edge_made(&step))
    {
        return 1;
    }
    // two vertices that follow each other on the hull have their edge already, and the vertex stays
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->mesh_out, .src = own->owns->mesh_step,
               .bytes = EMBED_SIZEOF(Reddo2dEditMesh));
    return 1;
}

void skeleton_make_mesh_released(const SkeletonMakeCfg *own)
{
    SkeletonMeshEdit *const edit = own->owns->mesh_edit;
    const unsigned int drag = edit->drag;
    const int moved = edit->moved;
    int written = edit->written;
    edit->drag = SKELETON_MESH_DRAG_NONE;
    edit->moved = 0;
    edit->written = 0;
    const int ends = (drag == SKELETON_MESH_DRAG_EDGE) && moved && (edit->target != edit->vertex);
    if (ends)
    {
        const int joins = edit->target != REDDO2D_NONE;
        float image[2] = {0.0f, 0.0f};
        (void)skeleton_read_mesh_image_at(&(SkeletonReadCfg){
            .state = own->state, .mesh = &edit->mesh, .x = edit->end[0], .y = edit->end[1], .image_out = image});
        const Reddo2dEditCfg edits = {
            .vertex = edit->vertex, .vertex_to = edit->target, .x = image[0], .y = image[1], .grip = edit->grip};
        // the vertex of the press and its edge undo as one step
        const int made =
            skeleton_act_mesh_changed(&(SkeletonActCfg){.state = own->state,
                                                        .owns = own->owns,
                                                        .change_out = joins ? reddo2d_edit_mesh.edge_made : EMBED_NULL,
                                                        .changed_out = joins ? EMBED_NULL : mesh_edge_drawn,
                                                        .call = own,
                                                        .args_read = &edits,
                                                        .drag = written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
        written = written || made;
        skeleton_work_mesh_picks_put(
            &(SkeletonWorkCfg){.state = own->state, .owns = own->owns, .vertex = made ? REDDO2D_NONE : edit->vertex});
    }
    if (written)
    {
        // the rows after the mesh take their new lines
        job_ring_run(own->state->jobs->ring, own->state->jobs->tree_read, EMBED_NULL);
    }
}
