// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_deform.c: the deform of the selected path in animate mode, as Spine keys a move of its vertices. A
// drag of vertices in animate mode gives the path a change that no key holds. The editor holds the new vertices, and
// the viewport shows them in place of those of the bake.
//
// Auto Key keys the change at each move of the drag, and K keys it with the changes of the bones. A key writes the
// deform of the path at the frame on show (dopesheet.h). A change of the frame on show or of the mode loses the change,
// as it loses a change of a bone. A new drag of the path begins from the change.
//
// The new vertices stay on show after a key, until the next bake of the text shows the key.
//
// The row of each path in the tree has a key button in animate mode, as in Spine. The button shows red where a
// deform key of the path stands at the frame on show. It shows orange where the editor keeps a change of the path,
// and green else
#include "skeleton_editor_internal.h"

#include "memoria_operor/memoria_operor.h"

// The deform of the selection: whether a change holds that no key holds yet, and whether the viewport shows the new
// vertices. The new vertices end the record
typedef struct
{
    int held;
    int shown;
    Reddo2dEditVertices made;
} SkeletonDeform;

static SkeletonDeform s_deform;
// the vertices of a path that its key button keys, kept here until the take gives all of them
static Reddo2dEditVertices s_deform_taken;

void skeleton_editor_deform_moved(const Reddo2dEditVertices *made)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_deform.made, .src = made, .bytes = sizeof(s_deform.made));
    s_deform.held = 1;
    s_deform.shown = 1;
    g_skeleton_editor.change_serial += 1ULL;
}

void skeleton_editor_deform_pressed(Reddo2dEditVertexDrag *drag)
{
    const int same = (s_deform.shown != 0) && (s_deform.made.slot == drag->press.slot) &&
                     (s_deform.made.attachment == drag->press.attachment);
    if (same)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &drag->press, .src = &s_deform.made, .bytes = sizeof(drag->press));
    }
}

int skeleton_editor_deform_held(void)
{
    return s_deform.held;
}

void skeleton_editor_deform_keyed(void)
{
    s_deform.held = 0;
}

void skeleton_editor_deform_cleared(void)
{
    s_deform.held = 0;
    s_deform.shown = 0;
}

void skeleton_editor_deform_followed(void)
{
    s_deform.shown = s_deform.held;
}

int skeleton_editor_deform_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take)
{
    const Reddo2dEditVertices *const made = &s_deform.made;
    return EMBED_CALL(reddo2d_dopesheet.deformed, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                      .animation = animation, .slot = made->slot, .attachment = made->attachment,
                      .numbers_read = made->number, .frame = g_skeleton_editor.at, .entries = take->entries,
                      .entries_count = take->count, .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS,
                      .entries_count_out = &take->count, .text_out = take->text, .length = take->length,
                      .text_room = SKELETON_KEYS_BODY, .length_out = &take->length);
}

const float *skeleton_editor_deform_places(unsigned int slot)
{
    const int shows = (s_deform.shown != 0) && (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE) &&
                      (s_deform.made.slot == slot);
    return shows ? s_deform.made.world : NULL;
}

void skeleton_editor_deform_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int animate = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const unsigned int shape = editor->tree_shapes[row];
        const int keyed = skeleton_editor_mark_held(SKELETON_EDITOR_DEFORM_MARK(shape, editor->at));
        const int changed = (s_deform.held != 0) && (s_deform.made.attachment == shape);
        const unsigned int held = keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
        const unsigned int state = changed ? R2D_SKELETON_EDITOR_KEY_CHANGED : held;
        editor->tree[row].key_state = (animate && (shape != REDDO2D_NONE)) ? state : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

// The vertices of the path `at` of the read at the frame on show become the deform, where its `slot` shows the path
// there. The answer of the read is 1 where the editor keeps them
static void deform_taken(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonVertexRead *const read = (SkeletonVertexRead *)context;
    if (read->at >= skeleton->count.attachments)
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int slot = skeleton->attachments[read->at].slot;
    const int taken = (slot < skeleton->count.slots) && (pose->slots[slot].attachment == read->at) &&
                      EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose, .slot = slot,
                                 .vertices_out = &s_deform_taken);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (taken)
    {
        skeleton_editor_deform_moved(&s_deform_taken);
        read->answer = 1u;
    }
}

int r2d_skeleton_key_deformed(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int shape = (args->at < editor->rows) ? editor->tree_shapes[args->at] : REDDO2D_NONE;
    if ((shape == REDDO2D_NONE) || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE))
    {
        return 0;
    }
    const int held = (s_deform.held != 0) && (s_deform.made.attachment == shape);
    if (!held)
    {
        SkeletonVertexRead read = {.use = deform_taken, .at = shape};
        skeleton_editor_vertices_each(args->key, &read);
        if (read.answer == 0u)
        {
            return 0;
        }
    }
    return skeleton_editor_deform_key();
}

void skeleton_editor_deform_shown(R2dSkeletonEditorShown *shown)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const float *const places = (editor->shape != 0u) ? skeleton_editor_deform_places(editor->shape - 1u) : NULL;
    if (places != NULL)
    {
        shown->shape_places = places;
        shown->shape_count = s_deform.made.vertices;
        shown->shape_places_closed = s_deform.made.closed;
    }
}
