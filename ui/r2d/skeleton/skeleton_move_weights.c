// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_weights.c: the changes of the weights
#include "skeleton_move.h"

int skeleton_move_weights_clicked_called(const SkeletonMoveCfg *args)
{
    SkeletonWeightsTool *const tool = args->owns->weights_tool;
    if (tool->stroke != WEIGHTS_STROKE_PRESSED)
    {
        skeleton_step_weights_stroke_ended(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->args->key});
        return 1;
    }
    tool->stroke = WEIGHTS_STROKE_NONE;
    if (!skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state}))
    {
        return 0;
    }
    const R2dSkeletonEditorCfg press = {.x = tool->press[0], .y = tool->press[1], .grip = tool->press[2]};
    unsigned int slot = REDDO2D_NONE;
    unsigned int vertex = REDDO2D_NONE;
    skeleton_work_vertices_nearest(&(SkeletonWorkCfg){
        .state = args->state, .args = &press, .own_i32 = 1, .slot_out = &slot, .vertex_out = &vertex});
    if ((vertex < REDDO2D_EDIT_VERTICES) && tool->adds && tool->flips &&
        skeleton_work_soft_out(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .vertex = vertex}))
    {
        return 1;
    }
    if (vertex < REDDO2D_EDIT_VERTICES)
    {
        const unsigned long long bit = 1ULL << (vertex % 64u);
        if (!tool->adds)
        {
            skeleton_edit_paths_picks_put(
                &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
        }
        args->owns->shape->vertex_picks[vertex / 64u] ^= bit;
        skeleton_call_order_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
        return 1;
    }
    // with no vertex of the lead at the press, one of another attachment takes it
    skeleton_work_weights_nearest(
        &(SkeletonWorkCfg){.state = args->state, .args = &press, .slot_out = &slot, .vertex_out = &vertex});
    if (vertex < REDDO2D_EDIT_VERTICES)
    {
        if (!tool->adds)
        {
            skeleton_edit_paths_picks_put(
                &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .vertex = REDDO2D_NONE});
        }
        unsigned long long *const picks =
            skeleton_work_weights_vertices(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .slot = slot});
        if (picks != EMBED_NULL)
        {
            picks[vertex / 64u] ^= 1ULL << (vertex % 64u);
        }
        skeleton_call_order_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
        return 1;
    }
    if (tool->loops && skeleton_act_weights_loop_picked(
                           &(SkeletonActCfg){.state = args->state, .owns = args->owns, .press_editor_cfg = &press}))
    {
        return 1;
    }
    const unsigned long long line =
        skeleton_move_press_called(&(SkeletonMoveCfg){.state = args->state, .args = &press});
    for (unsigned int bone = 0u; (line != 0ULL) && (bone < args->owns->weights_table->bones); bone += 1u)
    {
        if (line == (unsigned long long)args->owns->weights_lines[bone])
        {
            const unsigned long long own = 1ULL << bone;
            args->owns->weights->picks = tool->adds ? (args->owns->weights->picks ^ own) : own;
            return 1;
        }
    }
    return 0;
}
