// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_hide.c: the visibility dots of the bones and the slots in the tree, as in Spine. A press on a dot
// hides the bone or the attachments of the `slot` in the viewport. A press of the right button takes each row under it
// too. Ctrl+H shows them all again.
//
// The dots change the viewport alone. The text keeps no trace of them, no key holds them, and the bake shows each
// attachment. A hidden bone still moves the bones under it, and its keys stay in the Dopesheet. The rows of the tree
// hold the state of each dot over a read of the text (skeleton_editor_fold.c)
#include "skeleton_editor_internal.h"

#include "memoria_operor/memoria_operor.h"

#define HIDE_SLOT_WORDS (REDDO2D_SLOTS / 64u)
_Static_assert((REDDO2D_SLOTS % 64u) == 0u, "skeleton_editor_hide.c: the bits of the slots fill whole words");

// a bit for each bone whose dot is off, and a bit for each `slot` whose dot is off
typedef struct
{
    unsigned long long bones[REDDO2D_POSE_BONE_WORDS];
    unsigned long long slots[HIDE_SLOT_WORDS];
} SkeletonHidden;

static SkeletonHidden s_hidden;

void skeleton_editor_hidden_read(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    s_hidden = (SkeletonHidden){{0ULL}, {0ULL}};
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &editor->tree[at];
        const unsigned int place = editor->tree_places[at];
        const int off = row->viewport == R2D_SKELETON_TREE_DOT_OFF;
        if (off && (row->kind == REDDO2D_TREE_BONE) && (place < REDDO2D_BONES))
        {
            s_hidden.bones[place / 64u] |= 1ULL << (place % 64u);
        }
        if (off && (row->kind == REDDO2D_TREE_SLOT) && (place < REDDO2D_SLOTS))
        {
            s_hidden.slots[place / 64u] |= 1ULL << (place % 64u);
        }
    }
    // the rows of the draw order stand after the hierarchy, and take the dots of its slots
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        const unsigned int place = editor->tree_places[at];
        if ((editor->tree[at].kind == REDDO2D_TREE_DRAWN) && (place < REDDO2D_SLOTS))
        {
            const int off = ((s_hidden.slots[place / 64u] >> (place % 64u)) & 1ULL) != 0ULL;
            editor->tree[at].viewport = off ? R2D_SKELETON_TREE_DOT_OFF : R2D_SKELETON_TREE_DOT_ON;
        }
    }
    for (unsigned int word = 0u; word < REDDO2D_POSE_BONE_WORDS; word += 1u)
    {
        editor->bones_viewed[word] = editor->bones_shown[word] & ~s_hidden.bones[word];
    }
}

int skeleton_editor_bone_viewed(unsigned int bone)
{
    const unsigned long long *const bits = g_skeleton_editor.bones_viewed;
    return (bone < REDDO2D_BONES) && (((bits[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL);
}

int skeleton_editor_slots_hidden(void)
{
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < HIDE_SLOT_WORDS; word += 1u)
    {
        any |= s_hidden.slots[word];
    }
    return (any != 0ULL) || !skeleton_editor_option_on(R2D_SKELETON_OPTION_IMAGES, R2D_SKELETON_OPTION_SHOW);
}

void skeleton_editor_hidden_posed(Reddo2dPose *pose)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const int imaged = skeleton_editor_option_on(R2D_SKELETON_OPTION_IMAGES, R2D_SKELETON_OPTION_SHOW);
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const unsigned int shown = pose->slots[slot].attachment;
        // the visibility of images takes each region and each mesh out
        const int image =
            !imaged && (shown < skeleton->count.attachments) &&
            (skeleton_editor_option_kind(skeleton->attachments[shown].type) == R2D_SKELETON_OPTION_IMAGES);
        const int off = image || (((s_hidden.slots[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL);
        pose->slots[slot].attachment = off ? REDDO2D_NONE : pose->slots[slot].attachment;
    }
}

// The row whose dot the row `row` shows. A `slot` under Draw Order shows that of its row in the hierarchy
static unsigned int hide_row(unsigned int row)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int found = row;
    for (unsigned int at = 0u; (row < editor->rows) && (editor->tree[row].kind == REDDO2D_TREE_DRAWN) && (at < row);
         at += 1u)
    {
        const int own =
            (editor->tree[at].kind == REDDO2D_TREE_SLOT) && (editor->tree_places[at] == editor->tree_places[row]);
        found = own ? at : found;
    }
    return found;
}

void r2d_skeleton_hide_turned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int row = hide_row(args->at);
    if ((row >= editor->rows) || (editor->tree[row].viewport == R2D_SKELETON_TREE_DOT_NONE))
    {
        return;
    }
    const unsigned int state =
        (editor->tree[row].viewport == R2D_SKELETON_TREE_DOT_ON) ? R2D_SKELETON_TREE_DOT_OFF : R2D_SKELETON_TREE_DOT_ON;
    const unsigned int depth = editor->tree[row].depth;
    editor->tree[row].viewport = state;
    for (unsigned int at = row + 1u; args->every && (at < editor->rows) && (editor->tree[at].depth > depth); at += 1u)
    {
        const int dotted = editor->tree[at].viewport != R2D_SKELETON_TREE_DOT_NONE;
        editor->tree[at].viewport = dotted ? state : R2D_SKELETON_TREE_DOT_NONE;
    }
    skeleton_editor_hidden_read();
    skeleton_editor_frame_read();
}

void r2d_skeleton_hide_none(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        const int dotted = editor->tree[at].viewport != R2D_SKELETON_TREE_DOT_NONE;
        editor->tree[at].viewport = dotted ? R2D_SKELETON_TREE_DOT_ON : R2D_SKELETON_TREE_DOT_NONE;
    }
    skeleton_editor_hidden_read();
    skeleton_editor_frame_read();
}
