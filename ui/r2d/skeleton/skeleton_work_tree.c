// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work_tree.c: the changes of the panes of the tree
#include "skeleton_work.h"

void skeleton_work_choose_ended(const SkeletonWorkCfg *args)
{
    args->owns->choose->mode = R2D_SKELETON_CHOOSE_NONE;
}

R2dSkeletonChooseRead skeleton_work_choose_read_begun(const SkeletonWorkCfg *args)
{
    return (R2dSkeletonChooseRead){.mode = args->owns->choose->mode,
                                   .list = &args->owns->choose->list,
                                   .kind = args->owns->choose->kind,
                                   .constraint = args->state->picked->constraint_picked};
}

void skeleton_work_row_sets_chosen(const SkeletonWorkCfg *args)
{
    const int drawn = args->state->picked->group_picked == REDDO2D_TREE_DRAW_ORDER;
    // a cursor on a key or inside a block gives no node, and the last selection stays
    if ((args->nodes_read->nodes == NULL) ||
        ((args->nodes_read->count == 0u) && !drawn && !args->state->picked->deselected))
    {
        return;
    }
    EMBED_CALL(r2d_skeleton_row_set.chosen, R2dSkeletonRowSetCfg, .skeleton_read = args->skeleton,
               .rows_read = args->state->tree->tree, .tree_places_read = args->state->tree->tree_places,
               .rows = args->state->tree->rows, .nodes_read = args->nodes_read->nodes,
               .nodes_count = args->nodes_read->count, .drawn = drawn ? 1u : 0u, .set = &args->owns->row_sets->chosen);
}

int skeleton_work_row_set_followed(const SkeletonWorkCfg *args)
{
    R2dSkeletonRowSet *const shown = &args->owns->row_sets->shown[args->foot];
    const int changed = !args->state->graph->locked[args->foot] &&
                        !EMBED_CALL(r2d_skeleton_row_set.same, R2dSkeletonRowSetCfg,
                                    .set_read = &args->owns->row_sets->chosen, .other_read = shown);
    if (changed)
    {
        *shown = args->owns->row_sets->chosen;
    }
    const int first = !args->owns->row_sets->known[args->foot];
    args->owns->row_sets->known[args->foot] = 1;
    EMBED_CALL(r2d_skeleton_row_set.placed, R2dSkeletonRowSetCfg, .skeleton_read = args->skeleton,
               .rows_read = args->state->tree->tree, .tree_places_read = args->state->tree->tree_places,
               .rows = args->state->tree->rows, .set_read = shown,
               .places_out = &args->owns->row_sets->places[args->foot], .owner = g_skeleton_owner);
    return changed || first;
}

R2dSkeletonTreeEditRead skeleton_work_tree_edit_read_begun(const SkeletonWorkCfg *args)
{
    return (R2dSkeletonTreeEditRead){.run = {.owner = g_skeleton_owner},
                                     .key = args->state->editor->key,
                                     .lines = skeleton_text_lines,
                                     .action = args->action_u32,
                                     .at = args->state->tree_edit->at,
                                     .options = args->state->tree_edit->options,
                                     .plain = args->state->tree->skin_plain,
                                     .name = args->state->tree_edit->name,
                                     .typed = args->state->tree_edit->typed,
                                     .offers = args->state->tree_edit->offers};
}

void skeleton_work_tree_name_typed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->tree_edit->typed, .src = args->text,
               .cap = REDDO2D_CHAIN_BYTES);
}

int skeleton_work_tree_names_equal(const SkeletonWorkCfg *args)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->one_read, .other = args->other_read,
                      .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE;
}

void skeleton_work_replace_aged(const SkeletonWorkCfg *args)
{
    args->owns->replace->aged = 1;
}

R2dSkeletonReplaceRead skeleton_work_replace_read_begun(const SkeletonWorkCfg *args)
{
    return (R2dSkeletonReplaceRead){.settings = &args->owns->replace->settings,
                                    .off = args->owns->replace->off,
                                    .missing = args->owns->replace->missing,
                                    .refused = args->owns->replace->refused,
                                    .puts = args->puts,
                                    .nodes = args->nodes,
                                    .count = args->count,
                                    .matches = &args->owns->replace->matches};
}

void skeleton_work_selects_slots_moved(const SkeletonWorkCfg *args)
{
    for (unsigned int at = 0u; at < args->owns->selects->count; at += 1u)
    {
        skeleton_read_selects_moved(&(SkeletonReadCfg){.state = args->state,
                                                       .select_out = &args->owns->selects->history[at],
                                                       .places = args->places,
                                                       .count = args->count});
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_SELECT_GROUPS; at += 1u)
    {
        skeleton_read_selects_moved(&(SkeletonReadCfg){.state = args->state,
                                                       .select_out = &args->owns->selects->groups[at],
                                                       .places = args->places,
                                                       .count = args->count});
    }
}

void skeleton_work_skins_foreign(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->skins->foreign, .val = 0,
               .bytes = sizeof(args->owns->skins->foreign));
    for (unsigned int at = 0u; at < args->skeleton->count.attachments; at += 1u)
    {
        const unsigned int skin = args->skeleton->attachments[at].skin;
        const unsigned long long foreign =
            ((skin != editor->skin) && (skin != args->state->tree->skin_plain)) ? 1ULL : 0ULL;
        args->owns->skins->foreign[at / 64u] |= foreign << (at % 64u);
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
