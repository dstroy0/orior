// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_skin.c: the active skin of the skeleton editor, as Spine sets it. Each skin in the tree has a
// visibility dot, and the skin `default` has none. A press on the dot of a skin makes it the active skin. A press on
// the dot of the active skin leaves no skin active. The tree shows the attachments of the active skin under their
// placeholders.
//
// The pose of the editor takes the active skin (pose.h). While a skin is active, the pose bake draws each frame on
// show in that skin, and its bones and outlines show (skeleton_editor_pose.c)
#include "skeleton_editor_internal.h"

unsigned int skeleton_editor_skin_of(const Reddo2dSkeleton *skeleton)
{
    const unsigned int skin = g_skeleton_editor.skin;
    return (skin < skeleton->count.skins) ? skin : REDDO2D_NONE;
}

int skeleton_editor_skinned(void)
{
    return g_skeleton_editor.skin != REDDO2D_NONE;
}

// 1 where the row `row` of the tree is a skin with a visibility dot, which each skin but `default` has
static int skin_dotted(unsigned int row)
{
    const CliSkeletonTreeRow *const held = &g_skeleton_editor.tree[row];
    return (held->kind == REDDO2D_TREE_SKIN) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = held->name, .other = "default", .cap = REDDO2D_CHAIN_BYTES);
}

void skeleton_editor_skin_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const unsigned int shown =
            (editor->tree_places[row] == editor->skin) ? CLI_SKELETON_TREE_DOT_ON : CLI_SKELETON_TREE_DOT_OFF;
        editor->tree[row].dot = skin_dotted(row) ? shown : CLI_SKELETON_TREE_DOT_NONE;
    }
}

int cli_skeleton_editor_skinned(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->rows) || !skin_dotted(args->at))
    {
        return 0;
    }
    const unsigned int place = editor->tree_places[args->at];
    editor->skin = (editor->skin == place) ? REDDO2D_NONE : place;
    skeleton_editor_tree_read();
    skeleton_editor_frame_read();
    return 1;
}
