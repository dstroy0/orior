// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work_tree.c: the changes of the panes of the tree
#include "skeleton_work.h"

void skeleton_work_choose_ended(const SkeletonWorkCfg *args)
{
    args->own_choose->mode = R2D_SKELETON_CHOOSE_NONE;
}

R2dSkeletonChooseRead skeleton_work_choose_read_begun(const SkeletonWorkCfg *args)
{
    return (R2dSkeletonChooseRead){.mode = args->own_choose->mode,
                                   .list = &args->own_choose->list,
                                   .kind = args->own_choose->kind,
                                   .constraint = args->state->editor->constraint_picked};
}

void skeleton_work_row_sets_chosen(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int drawn = editor->group_picked == REDDO2D_TREE_DRAW_ORDER;
    // a cursor on a key or inside a block gives no node, and the last selection stays
    if ((args->nodes_read->nodes == NULL) || ((args->nodes_read->count == 0u) && !drawn && !editor->deselected))
    {
        return;
    }
    EMBED_CALL(r2d_skeleton_row_set.chosen, R2dSkeletonRowSetCfg, .skeleton_read = args->skeleton,
               .rows_read = editor->tree, .tree_places_read = editor->tree_places, .rows = editor->rows,
               .nodes_read = args->nodes_read->nodes, .nodes_count = args->nodes_read->count, .drawn = drawn ? 1u : 0u,
               .set = &args->own_row_sets->chosen);
}

int skeleton_work_row_set_followed(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    R2dSkeletonRowSet *const shown = &args->own_row_sets->shown[args->foot];
    const int changed =
        !editor->locked[args->foot] && !EMBED_CALL(r2d_skeleton_row_set.same, R2dSkeletonRowSetCfg,
                                                   .set_read = &args->own_row_sets->chosen, .other_read = shown);
    if (changed)
    {
        *shown = args->own_row_sets->chosen;
    }
    const int first = !args->own_row_sets->known[args->foot];
    args->own_row_sets->known[args->foot] = 1;
    EMBED_CALL(r2d_skeleton_row_set.placed, R2dSkeletonRowSetCfg, .skeleton_read = args->skeleton,
               .rows_read = editor->tree, .tree_places_read = editor->tree_places, .rows = editor->rows,
               .set_read = shown, .places_out = &args->own_row_sets->places[args->foot], .owner = g_skeleton_owner);
    return changed || first;
}

R2dSkeletonTreeEditRead skeleton_work_tree_edit_read_begun(const SkeletonWorkCfg *args)
{
    return (R2dSkeletonTreeEditRead){.action = args->action_u32,
                                     .at = args->state->tree_edit->at,
                                     .options = args->state->tree_edit->options,
                                     .plain = args->state->editor->skin_plain,
                                     .name = args->state->tree_edit->name,
                                     .typed = args->state->tree_edit->typed,
                                     .offers = args->state->tree_edit->offers};
}

void skeleton_work_tree_name_typed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_tree_edit->typed, .src = args->text,
               .cap = REDDO2D_CHAIN_BYTES);
}

int skeleton_work_tree_names_equal(const SkeletonWorkCfg *args)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->one_read, .other = args->other_read,
                      .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE;
}

void skeleton_work_replace_aged(const SkeletonWorkCfg *args)
{
    args->own_replace->aged = 1;
}

R2dSkeletonReplaceRead skeleton_work_replace_read_begun(const SkeletonWorkCfg *args)
{
    return (R2dSkeletonReplaceRead){.settings = &args->own_replace->settings,
                                    .off = args->own_replace->off,
                                    .missing = args->own_replace->missing,
                                    .refused = args->own_replace->refused,
                                    .puts = args->puts,
                                    .nodes = args->nodes,
                                    .count = args->count,
                                    .matches = &args->own_replace->matches};
}

void skeleton_work_selects_slots_moved(const SkeletonWorkCfg *args)
{
    for (unsigned int at = 0u; at < args->own_selects->count; at += 1u)
    {
        skeleton_read_selects_moved(&(SkeletonReadCfg){.state = args->state,
                                                       .select_out = &args->own_selects->history[at],
                                                       .places = args->places,
                                                       .count = args->count});
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_SELECT_GROUPS; at += 1u)
    {
        skeleton_read_selects_moved(&(SkeletonReadCfg){.state = args->state,
                                                       .select_out = &args->own_selects->groups[at],
                                                       .places = args->places,
                                                       .count = args->count});
    }
}

void skeleton_work_skins_foreign(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_skins->foreign, .val = 0,
               .bytes = sizeof(args->own_skins->foreign));
    for (unsigned int at = 0u; at < args->skeleton->count.attachments; at += 1u)
    {
        const unsigned int skin = args->skeleton->attachments[at].skin;
        const unsigned long long foreign = ((skin != editor->skin) && (skin != editor->skin_plain)) ? 1ULL : 0ULL;
        args->own_skins->foreign[at / 64u] |= foreign << (at % 64u);
    }
}

unsigned int skeleton_work_attachment_slot(const SkeletonWorkCfg *args)
{
    const unsigned int slot =
        (args->attachment < REDDO2D_ATTACHMENTS) ? args->state->visible->slot_of[args->attachment] : REDDO2D_NONE;
    return ((slot < args->state->visible->slots) &&
            (skeleton_read_visible_shown(&(SkeletonReadCfg){.state = args->state, .slot = slot}) == args->attachment))
               ? slot
               : REDDO2D_NONE;
}
