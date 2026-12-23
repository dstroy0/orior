// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_picks.c: the selection of the bones and the attachments, as Spine selects more than one thing. The
// selection holds one bit for each bone, in the order of the skeleton, and one for each `slot` whose attachment is in
// it. It holds while the bones of the text keep their count. It holds while the cursor of the text stays at the line of
// the last change of the selection too. A move of the cursor to another statement ends the selection, and the bone of
// the cursor alone stays lit.
//
// A press on a bone outside the selection makes the bone the whole selection, and a press on a selected bone keeps the
// selection. Ctrl puts the bone into the selection or out of it. A box selects each bone whose origin lies in it at the
// release. With Ctrl, the bones of the box join the selection
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "clz/clz.h"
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->slot_picks, .val = 0u, .bytes = sizeof(editor->slot_picks));
    editor->pick_bones = editor->head.bones;
}

int skeleton_editor_bone_picked(unsigned int bone)
{
    return skeleton_editor_picks_held() && (bone < REDDO2D_BONES) &&
           (((*picks_word(bone) >> (bone % 64u)) & 1ULL) != 0ULL);
}

void skeleton_editor_picks_put(const unsigned long long *picks, unsigned long long line)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    picks_emptied();
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->bone_picks, .src = picks, .bytes = sizeof(editor->bone_picks));
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    editor->pick_cursor = line - 1ULL;
}

unsigned long long skeleton_editor_slot_line(unsigned int slot)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned long long line = 0ULL;
    for (unsigned int row = 0u; (line == 0ULL) && (row < editor->rows); row += 1u)
    {
        const int own = (editor->tree[row].kind == REDDO2D_TREE_ATTACHMENT) &&
                        (skeleton_editor_attachment_slot(editor->tree_places[row]) == slot);
        line = own ? editor->tree[row].line : 0ULL;
    }
    return line;
}

int skeleton_editor_slot_picked(unsigned int slot)
{
    return skeleton_editor_picks_held() && (slot < REDDO2D_SLOTS) &&
           (((g_skeleton_editor.slot_picks[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL);
}

int skeleton_editor_picks_several(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned long long slots = 0ULL;
    unsigned int filled = 0u;
    int pairs = 0;
    for (unsigned int word = 0u; word < R2D_SKELETON_PICK_WORDS; word += 1u)
    {
        const unsigned long long own = editor->bone_picks[word];
        filled += (own != 0ULL) ? 1u : 0u;
    }
    for (unsigned int word = 0u; word < R2D_SKELETON_SLOT_WORDS; word += 1u)
    {
        const unsigned long long own = editor->slot_picks[word];
        slots |= own;
        filled += (own != 0ULL) ? 1u : 0u;
        // a word with its lowest bit gone has a bit left where it had two
        pairs = pairs || ((own & (own - 1ULL)) != 0ULL);
    }
    return (slots != 0ULL) && (pairs || (filled > 1u)) && skeleton_editor_picks_held();
}

// The first bit of the `words` words at `picks`, or REDDO2D_NONE where each is 0
static unsigned int picks_lowest(const unsigned long long *picks, unsigned int words)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int word = words; word > 0u; word -= 1u)
    {
        const unsigned long long own = picks[word - 1u];
        // the count of the zeros under a bit of a word is below 64
        found = (own != 0ULL) ? (((word - 1u) * 64u) + (unsigned int)EMBED_CALL(clz.trail, ClzCfg, .val = own)) : found;
    }
    return found;
}

// a `slot` that is alone in the selection kept as the first of it
static void picks_first_kept(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int slots = 0u;
    for (unsigned int word = 0u; word < R2D_SKELETON_SLOT_WORDS; word += 1u)
    {
        const unsigned long long own = editor->slot_picks[word];
        slots += (own != 0ULL) ? 1u : 0u;
        // a word with its lowest bit gone has a bit left where it had two
        slots += ((own & (own - 1ULL)) != 0ULL) ? 1u : 0u;
    }
    editor->slot_first = (slots == 1u) ? picks_lowest(editor->slot_picks, R2D_SKELETON_SLOT_WORDS) : editor->slot_first;
}

unsigned int skeleton_editor_slot_first(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (!skeleton_editor_picks_held())
    {
        return REDDO2D_NONE;
    }
    return skeleton_editor_slot_picked(editor->slot_first) ? editor->slot_first
                                                           : picks_lowest(editor->slot_picks, R2D_SKELETON_SLOT_WORDS);
}

unsigned int skeleton_editor_bone_first(void)
{
    return skeleton_editor_picks_held() ? picks_lowest(g_skeleton_editor.bone_picks, R2D_SKELETON_PICK_WORDS)
                                        : REDDO2D_NONE;
}

// The word of the selection for the row `row` of the tree, with its bit into `bit`. A row of a bone has one, and so has
// a row of an attachment that its `slot` shows. NULL for each other row
static unsigned long long *picks_row(unsigned int row, unsigned long long *bit)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int kind = editor->tree[row].kind;
    const unsigned int place = editor->tree_places[row];
    if ((kind == REDDO2D_TREE_BONE) && (place < REDDO2D_BONES))
    {
        *bit = 1ULL << (place % 64u);
        return picks_word(place);
    }
    const unsigned int slot = (kind == REDDO2D_TREE_ATTACHMENT) ? skeleton_editor_attachment_slot(place) : REDDO2D_NONE;
    if (slot >= REDDO2D_SLOTS)
    {
        return NULL;
    }
    *bit = 1ULL << (slot % 64u);
    return &editor->slot_picks[slot / 64u];
}

void skeleton_editor_picks_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int held = skeleton_editor_picks_held();
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        unsigned long long bit = 0ULL;
        const unsigned long long *const word = held ? picks_row(row, &bit) : NULL;
        editor->tree[row].selected = ((word != NULL) && ((*word & bit) != 0ULL)) ? 1u : 0u;
    }
}

// The word of the selection for the bone or the attachment whose statement is at the line `line` from 1, with its bit
// into `bit`. NULL where the line has neither
static unsigned long long *picks_line(unsigned long long line, unsigned long long *bit)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    for (unsigned int at = 0u; at < editor->head.bones; at += 1u)
    {
        if ((unsigned long long)editor->head.bone_lines[at] == line)
        {
            *bit = 1ULL << (at % 64u);
            return picks_word(at);
        }
    }
    unsigned long long *word = NULL;
    for (unsigned int row = 0u; (word == NULL) && (row < editor->rows); row += 1u)
    {
        word = ((unsigned long long)editor->tree[row].line == line) ? picks_row(row, bit) : NULL;
    }
    return word;
}

unsigned long long r2d_skeleton_bones_picked(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned long long bit = 0ULL;
    unsigned long long *const word = picks_line(args->line, &bit);
    if (word == NULL)
    {
        return 0ULL;
    }
    if (!skeleton_editor_picks_held())
    {
        // the bone or the attachment of the cursor is a selection too, and Ctrl adds to it
        unsigned long long lit = 0ULL;
        unsigned long long *const cursor = args->adds ? picks_line(picks_cursor() + 1ULL, &lit) : NULL;
        picks_emptied();
        if (cursor != NULL)
        {
            *cursor |= lit;
            picks_first_kept();
        }
    }
    else if (!args->adds && ((*word & bit) == 0ULL))
    {
        picks_emptied();
    }
    *word = args->adds ? (*word ^ bit) : (*word | bit);
    picks_first_kept();
    unsigned long long line = ((*word & bit) != 0ULL) ? args->line : 0ULL;
    for (unsigned int at = 0u; (line == 0ULL) && (at < editor->head.bones); at += 1u)
    {
        const int picked = ((*picks_word(at) >> (at % 64u)) & 1ULL) != 0ULL;
        line = picked ? editor->head.bone_lines[at] : line;
    }
    for (unsigned int row = 0u; (line == 0ULL) && (row < editor->rows); row += 1u)
    {
        unsigned long long own = 0ULL;
        const unsigned long long *const held = picks_row(row, &own);
        line = ((held != NULL) && ((*held & own) != 0ULL)) ? editor->tree[row].line : line;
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
    const unsigned int bones = editor->framed ? editor->head.bones : 0u;
    // with the selection of bones off, a box takes none
    const int takes = skeleton_editor_option_on(R2D_SKELETON_OPTION_BONES, R2D_SKELETON_OPTION_SELECT);
    // the first bone in the box, and whether the cursor is on a selected bone
    unsigned int first = REDDO2D_NONE;
    int stays = 0;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &editor->bones[at];
        const int inside = takes && skeleton_editor_bone_viewed(at) && skeleton_editor_bone_selects(at) &&
                           (bone->x0 >= left) && (bone->x0 <= right) && (bone->y0 >= top) && (bone->y0 <= bottom);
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
