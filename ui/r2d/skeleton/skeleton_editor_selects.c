// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_selects.c: the selection history and the selection groups of Spine. Each step of the editor compares
// the selection with the last one, and a new selection goes on the history. Page Up goes back through the history, and
// Page Down goes forward. A new selection after a step back takes the place of the later ones. Ctrl and a digit keep
// the selection as a group, and the digit alone selects the group again.
//
// A selection names the row of the tree that the cursor of the text is on, by its identity. Thus it holds while an edit
// moves the statements. The bits of the selected bones, of the
// selected attachments and of the selected vertices go with it. A step goes past a
// selection whose row is not in the tree any more
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the most selections of the history
#define SELECTS_KEPT 64u

// A selection: the identity of its row, 0 for none, and the count of the bones that its bits name. Then come the `slot`
// of its first attachment, and the bits
typedef struct
{
    unsigned long long id;
    unsigned long long bones;
    unsigned long long first;
    unsigned long long bone_picks[R2D_SKELETON_PICK_WORDS];
    unsigned long long slot_picks[R2D_SKELETON_SLOT_WORDS];
    unsigned long long vertex_picks[REDDO2D_EDIT_VERTEX_WORDS];
} SkeletonSelect;

// The history with its count, and the place after the selection on now. Then come the groups of the digits, and the
// selection that the view selects again now, NULL for none
typedef struct
{
    SkeletonSelect history[SELECTS_KEPT];
    unsigned int count;
    unsigned int at;
    SkeletonSelect groups[R2D_SKELETON_SELECT_GROUPS];
    const SkeletonSelect *again;
} SkeletonSelects;

static SkeletonSelects s_selects;

// the slots of the selection `select` put at their new numbers `places`
static void selects_moved(SkeletonSelect *select, const unsigned int *places, unsigned int count)
{
    skeleton_editor_drawn_bits_moved(select->slot_picks, places, count);
    select->first = (select->first < count) ? places[select->first] : select->first;
}

void skeleton_editor_selects_slots_moved(const unsigned int *places, unsigned int count)
{
    for (unsigned int at = 0u; at < s_selects.count; at += 1u)
    {
        selects_moved(&s_selects.history[at], places, count);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_SELECT_GROUPS; at += 1u)
    {
        selects_moved(&s_selects.groups[at], places, count);
    }
}

// 1 where a row of the kind `kind` can be a selection of the history. A group and an animation select no record
static int selects_kind(unsigned int kind)
{
    return (kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_SLOT) || (kind == REDDO2D_TREE_ATTACHMENT);
}

// the selection on now into `select`, with the identity 0 where no such row holds the cursor
static void selects_read(SkeletonSelect *select)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    *select = (SkeletonSelect){.id = 0ULL};
    // the lines of the rows count from 1, and the line of the cursor from 0
    const unsigned long long line = skeleton_editor_cursor_line();
    unsigned int found = editor->rows;
    for (unsigned int at = 0u; (found == editor->rows) && (at < editor->rows); at += 1u)
    {
        const int own = ((unsigned long long)editor->tree[at].line == line) && selects_kind(editor->tree[at].kind);
        found = own ? at : found;
    }
    if (found == editor->rows)
    {
        return;
    }
    select->id = editor->tree[found].id;
    if (skeleton_editor_picks_held())
    {
        select->bones = editor->pick_bones;
        select->first = skeleton_editor_slot_first();
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = select->bone_picks, .src = editor->bone_picks,
                   .bytes = sizeof(select->bone_picks));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = select->slot_picks, .src = editor->slot_picks,
                   .bytes = sizeof(select->slot_picks));
    }
    if (editor->shape != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = select->vertex_picks, .src = editor->vertex_picks,
                   .bytes = sizeof(select->vertex_picks));
    }
}

// 1 where the two selections are the same. A record has no padding, and each byte of it counts
static int selects_same(const SkeletonSelect *left, const SkeletonSelect *right)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = sizeof(*left)) == 0;
}

_Static_assert(sizeof(SkeletonSelect) ==
                   ((3u + R2D_SKELETON_PICK_WORDS + R2D_SKELETON_SLOT_WORDS + REDDO2D_EDIT_VERTEX_WORDS) *
                    sizeof(unsigned long long)),
               "skeleton_editor_selects.c: a selection has no padding, and a compare of its bytes is whole");

void skeleton_editor_selects_followed(void)
{
    SkeletonSelects *const selects = &s_selects;
    // a box on now selects at its release
    if (g_skeleton_editor.bone_boxing)
    {
        return;
    }
    SkeletonSelect now;
    selects_read(&now);
    if ((now.id == 0ULL) || ((selects->at != 0u) && selects_same(&now, &selects->history[selects->at - 1u])))
    {
        return;
    }
    if (selects->at == SELECTS_KEPT)
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &selects->history[0], .src = &selects->history[1],
                   .bytes = (SELECTS_KEPT - 1u) * sizeof(selects->history[0]));
        selects->at -= 1u;
    }
    selects->history[selects->at] = now;
    selects->at += 1u;
    selects->count = selects->at;
}

// the row of the tree with the identity of `select`, or REDDO2D_NONE
static unsigned int selects_row(const SkeletonSelect *select)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (select->id != 0ULL) && (found == REDDO2D_NONE) && (at < editor->rows); at += 1u)
    {
        found = (editor->tree[at].id == select->id) ? at : found;
    }
    return found;
}

unsigned int r2d_skeleton_select_found(const R2dSkeletonEditorCfg *args)
{
    SkeletonSelects *const selects = &s_selects;
    selects->again = NULL;
    if (args->at < R2D_SKELETON_SELECT_GROUPS)
    {
        selects->again = &selects->groups[args->at];
        return selects_row(selects->again);
    }
    SkeletonSelect now;
    selects_read(&now);
    const int back = args->at == R2D_SKELETON_SELECT_BACK;
    // with no selection on, a step back gives the last one
    unsigned int at = selects->at + ((back && (now.id == 0ULL)) ? 1u : 0u);
    unsigned int row = REDDO2D_NONE;
    while ((row == REDDO2D_NONE) && (back ? (at > 1u) : (at < selects->count)))
    {
        at = back ? (at - 1u) : (at + 1u);
        row = selects_row(&selects->history[at - 1u]);
    }
    if (row != REDDO2D_NONE)
    {
        selects->at = at;
        selects->again = &selects->history[at - 1u];
    }
    return row;
}

void r2d_skeleton_select_put(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    const SkeletonSelect *const again = s_selects.again;
    s_selects.again = NULL;
    if (again == NULL)
    {
        return;
    }
    // the bits of the bones hold while the skeleton keeps the count of its bones
    if ((again->bones != 0ULL) && (again->bones == (unsigned long long)editor->head.bones))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->bone_picks, .src = again->bone_picks,
                   .bytes = sizeof(editor->bone_picks));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->slot_picks, .src = again->slot_picks,
                   .bytes = sizeof(editor->slot_picks));
        // the first is the place of a `slot`, or REDDO2D_NONE
        editor->slot_first = (unsigned int)again->first;
        editor->pick_bones = editor->head.bones;
        // the cursor is on the row that the view selected, and its line counts from 1
        editor->pick_cursor = skeleton_editor_cursor_line() - 1ULL;
    }
    if (editor->shape != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->vertex_picks, .src = again->vertex_picks,
                   .bytes = sizeof(editor->vertex_picks));
    }
}

void r2d_skeleton_select_stored(const R2dSkeletonEditorCfg *args)
{
    if (args->at < R2D_SKELETON_SELECT_GROUPS)
    {
        selects_read(&s_selects.groups[args->at]);
    }
}

void skeleton_editor_selects_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_selects, .val = 0, .bytes = sizeof(s_selects));
}
