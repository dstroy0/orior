// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_picks.c: the selection of the bones in the viewport, as Spine selects more than one bone. The
// selection holds one bit for each bone, in the order of the skeleton. It holds while the bones of the text keep their
// count. It holds while the cursor of the text stays at the line of the last change of the selection too. A move of
// the cursor to another statement ends the selection, and the bone of the cursor alone stays lit.
//
// A press on a bone outside the selection makes the bone the whole selection, and a press on a selected bone keeps the
// selection. Ctrl puts the bone into the selection or out of it. A box selects each bone whose origin lies in it at the
// release. With Ctrl, the bones of the box join the selection
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the word of the bits that holds the bit of the bone `bone`
static unsigned long long *picks_word(unsigned int bone)
{
    return &g_skeleton_editor.bone_picks[(bone / 64u) % R2D_SKELETON_PICK_WORDS];
}

// the line of the cursor of the text from 0, or REDDO2D_NONE where the view has no cursor
static unsigned long long picks_cursor(void)
{
    Position cursor = {0ULL, 0ULL};
    const int placed =
        EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = g_skeleton_editor.key, .cursor = &cursor);
    return placed ? cursor.line : (unsigned long long)REDDO2D_NONE;
}

int skeleton_editor_picks_held(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    return (editor->pick_bones == editor->head.bones) && (picks_cursor() == editor->pick_cursor);
}

// the selection emptied, and kept for the bones of the text now
static void picks_emptied(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->bone_picks, .val = 0u, .bytes = sizeof(editor->bone_picks));
    editor->pick_bones = editor->head.bones;
}

int skeleton_editor_bone_picked(unsigned int bone)
{
    return skeleton_editor_picks_held() && (bone < REDDO2D_BONES) &&
           (((*picks_word(bone) >> (bone % 64u)) & 1ULL) != 0ULL);
}

void skeleton_editor_picks_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int held = skeleton_editor_picks_held();
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const unsigned int bone = editor->tree_places[row];
        const int own = held && (editor->tree[row].kind == REDDO2D_TREE_BONE) && (bone < REDDO2D_BONES);
        editor->tree[row].selected = (own && (((*picks_word(bone) >> (bone % 64u)) & 1ULL) != 0ULL)) ? 1u : 0u;
    }
}

// the bone whose statement is at the line `line` from 1, or REDDO2D_NONE
static unsigned int picks_bone(unsigned long long line)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int bone = REDDO2D_NONE;
    for (unsigned int at = 0u; at < editor->head.bones; at += 1u)
    {
        bone = ((unsigned long long)editor->head.bone_lines[at] == line) ? at : bone;
    }
    return bone;
}

unsigned long long r2d_skeleton_bones_picked(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int bone = picks_bone(args->line);
    if (bone == REDDO2D_NONE)
    {
        return 0ULL;
    }
    if (!skeleton_editor_picks_held())
    {
        // the bone of the cursor is a selection too, and Ctrl adds to it
        const unsigned int lit = args->adds ? picks_bone(picks_cursor() + 1ULL) : REDDO2D_NONE;
        picks_emptied();
        if (lit != REDDO2D_NONE)
        {
            *picks_word(lit) |= 1ULL << (lit % 64u);
        }
    }
    else if (!args->adds && !skeleton_editor_bone_picked(bone))
    {
        picks_emptied();
    }
    const unsigned long long bit = 1ULL << (bone % 64u);
    unsigned long long *const word = picks_word(bone);
    *word = args->adds ? (*word ^ bit) : (*word | bit);
    unsigned long long line = ((*word & bit) != 0ULL) ? args->line : 0ULL;
    for (unsigned int at = 0u; (line == 0ULL) && (at < editor->head.bones); at += 1u)
    {
        const int picked = ((*picks_word(at) >> (at % 64u)) & 1ULL) != 0ULL;
        line = picked ? editor->head.bone_lines[at] : line;
    }
    // the view puts the cursor on the statement of the bone, at its line from 0
    g_skeleton_editor.pick_cursor = (line != 0ULL) ? (line - 1ULL) : (unsigned long long)REDDO2D_NONE;
    return line;
}

void r2d_skeleton_bones_cleared(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    picks_emptied();
    skeleton_editor_shape_cleared();
}

void r2d_skeleton_bones_boxed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->bone_boxing = 1;
    editor->box_adds = args->adds;
    editor->bone_box[0] = args->x;
    editor->bone_box[1] = args->y;
    editor->bone_box[2] = args->x;
    editor->bone_box[3] = args->y;
}

int r2d_skeleton_bones_swept(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!editor->bone_boxing)
    {
        return 0;
    }
    editor->bone_box[2] = args->x;
    editor->bone_box[3] = args->y;
    return 1;
}

void skeleton_editor_cursor_placed(const char *key, unsigned long long line)
{
    // the lines of a skeleton count from 1, and the lines of the view from 0
    const ViewInput placed = {.type = VIEW_POSITION, .row = line - 1ULL, .column = 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &placed, .err_msg = &err_msg);
}

void skeleton_editor_picks_released(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!editor->bone_boxing)
    {
        return;
    }
    editor->bone_boxing = 0;
    if (skeleton_editor_paths_boxed(editor->bone_box, editor->box_adds) ||
        skeleton_editor_mesh_boxed(editor->bone_box, editor->box_adds))
    {
        return;
    }
    if (!editor->box_adds || !skeleton_editor_picks_held())
    {
        picks_emptied();
    }
    editor->pick_cursor = picks_cursor();
    const float *const box = editor->bone_box;
    const float left = arith_min_f32(box[0], box[2]);
    const float right = arith_max_f32(box[0], box[2]);
    const float top = arith_min_f32(box[1], box[3]);
    const float bottom = arith_max_f32(box[1], box[3]);
    // the bones on show are those of a frame, and a view with no frame shows none
    const unsigned int bones = (editor->frame.width != 0u) ? editor->head.bones : 0u;
    // the first bone in the box, and whether the cursor is on a selected bone
    unsigned int first = REDDO2D_NONE;
    int stays = 0;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &editor->bones[at];
        const int inside = skeleton_editor_bone_viewed(at) && (bone->x0 >= left) && (bone->x0 <= right) &&
                           (bone->y0 >= top) && (bone->y0 <= bottom);
        *picks_word(at) |= (unsigned long long)inside << (at % 64u);
        first = (inside && (first == REDDO2D_NONE)) ? at : first;
        const int lit = (unsigned long long)editor->head.bone_lines[at] == (editor->pick_cursor + 1ULL);
        const int picked = ((*picks_word(at) >> (at % 64u)) & 1ULL) != 0ULL;
        stays = stays || (lit && picked);
    }
    if ((first == REDDO2D_NONE) || stays)
    {
        return;
    }
    // the lines of a skeleton count from 1, and the lines of the view from 0
    const unsigned long long line = (unsigned long long)editor->head.bone_lines[first] - 1ULL;
    skeleton_editor_cursor_placed(editor->key, line + 1ULL);
    editor->pick_cursor = line;
}
