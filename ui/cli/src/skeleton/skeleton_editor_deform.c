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
// The new vertices stay on show after a key, until the next bake of the text shows the key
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

void skeleton_editor_deform_moved(const Reddo2dEditVertices *made)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_deform.made, .src = made, .bytes = sizeof(s_deform.made));
    s_deform.held = 1;
    s_deform.shown = 1;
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
                      .entries_count = take->count, .entries_room = CLI_SKELETON_EDITOR_SHEET_KEYS,
                      .entries_count_out = &take->count, .text_out = take->text, .length = take->length,
                      .text_room = SKELETON_KEYS_BODY, .length_out = &take->length);
}

const float *skeleton_editor_deform_places(unsigned int slot)
{
    const int shows = (s_deform.shown != 0) && (g_skeleton_editor.mode == CLI_SKELETON_EDITOR_ANIMATE) &&
                      (s_deform.made.slot == slot);
    return shows ? s_deform.made.world : NULL;
}

void skeleton_editor_deform_shown(CliSkeletonEditorShown *shown)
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
