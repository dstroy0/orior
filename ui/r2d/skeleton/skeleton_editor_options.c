// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_options.c: the viewport options of Spine. Bones, images and the other attachments each have three
// options: selection, visibility and name tags. An image is a region or a mesh.
//
// With selection off, a press or a box in the viewport passes over the kind, and the tree still selects it. With
// visibility off, the viewport shows none of the kind but the selection. A hidden bone still takes a press, and it
// shows while the pointer is on it. The options change the viewport alone, and the text keeps no trace of them.
//
// A name tag stands at the middle of its bone or attachment. Its number is the row of the tree with the name
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "memoria_operor/memoria_operor.h"

// the options that are on at the start: selection and visibility of each kind
#define OPTIONS_FIRST 0xdbu
_Static_assert((R2D_SKELETON_OPTION_COLUMNS == 3u) && (R2D_SKELETON_OPTION_SELECT == 0u) &&
                   (R2D_SKELETON_OPTION_SHOW == 1u) && (R2D_SKELETON_OPTION_KINDS == 3u),
               "skeleton_editor_options.c: OPTIONS_FIRST has the bits of selection and visibility of each kind");

#define OPTIONS_TAGS (REDDO2D_BONES + REDDO2D_SLOTS)

// a bit for each option that is not as at the start, and the name tags on show
static unsigned int s_options_turned;
static R2dSkeletonTag s_options_tags[OPTIONS_TAGS];

unsigned int skeleton_editor_options(void)
{
    return OPTIONS_FIRST ^ s_options_turned;
}

int skeleton_editor_option_on(unsigned int kind, unsigned int column)
{
    return ((skeleton_editor_options() >> ((kind * R2D_SKELETON_OPTION_COLUMNS) + column)) & 1u) != 0u;
}

unsigned int skeleton_editor_option_kind(unsigned int type)
{
    const int image = (type == REDDO2D_ATTACHMENT_REGION) || (type == REDDO2D_ATTACHMENT_MESH) ||
                      (type == REDDO2D_ATTACHMENT_LINKEDMESH);
    return image ? R2D_SKELETON_OPTION_IMAGES : R2D_SKELETON_OPTION_OTHERS;
}

void r2d_skeleton_options_turned(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= (R2D_SKELETON_OPTION_KINDS * R2D_SKELETON_OPTION_COLUMNS))
    {
        return;
    }
    s_options_turned ^= 1u << args->at;
    // the frame on show draws again with the images or with none
    skeleton_editor_frame_read();
}

unsigned long long skeleton_editor_bone_hovered(void)
{
    const int hidden = !skeleton_editor_option_on(R2D_SKELETON_OPTION_BONES, R2D_SKELETON_OPTION_SHOW);
    const R2dSkeletonEditorCfg *const pointer = hidden ? skeleton_editor_bone_pointer() : NULL;
    return (pointer != NULL) ? r2d_skeleton_editor_press(pointer) : 0ULL;
}

// the middle of the places of the outline `outline`, x and y into `tag`
static void options_outline_middle(const Reddo2dBakeOutline *outline, R2dSkeletonTag *tag)
{
    const float *const held = skeleton_editor_deform_places(outline->slot);
    const float *const places = (held != NULL) ? held : &g_skeleton_editor.outline_places[2u * outline->first];
    float low[2] = {places[0], places[1]};
    float high[2] = {places[0], places[1]};
    for (unsigned int at = 1u; at < outline->count; at += 1u)
    {
        low[0] = arith_min_f32(low[0], places[2u * at]);
        low[1] = arith_min_f32(low[1], places[(2u * at) + 1u]);
        high[0] = arith_max_f32(high[0], places[2u * at]);
        high[1] = arith_max_f32(high[1], places[(2u * at) + 1u]);
    }
    tag->x = (low[0] + high[0]) * 0.5f;
    tag->y = (low[1] + high[1]) * 0.5f;
}

unsigned int skeleton_editor_tags_read(const R2dSkeletonTag **tags_out)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    *tags_out = s_options_tags;
    const int boned = skeleton_editor_option_on(R2D_SKELETON_OPTION_BONES, R2D_SKELETON_OPTION_NAME);
    const int named = skeleton_editor_option_on(R2D_SKELETON_OPTION_IMAGES, R2D_SKELETON_OPTION_NAME) ||
                      skeleton_editor_option_on(R2D_SKELETON_OPTION_OTHERS, R2D_SKELETON_OPTION_NAME);
    if (!editor->framed)
    {
        return 0u;
    }
    // the outline of each `slot` on show, from 1, and 0 for none
    unsigned int outline_of[REDDO2D_SLOTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = outline_of, .val = 0, .bytes = sizeof(outline_of));
    for (unsigned int at = 0u; named && (at < editor->outline_count); at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &editor->outlines[at];
        const int tagged =
            (outline->slot < REDDO2D_SLOTS) && (outline->attachment != REDDO2D_NONE) && (outline->count != 0u) &&
            skeleton_editor_option_on(skeleton_editor_option_kind(outline->type), R2D_SKELETON_OPTION_NAME);
        if (tagged)
        {
            outline_of[outline->slot] = at + 1u;
        }
    }
    unsigned int count = 0u;
    for (unsigned int row = 0u; (row < editor->rows) && (count < OPTIONS_TAGS); row += 1u)
    {
        const unsigned int kind = editor->tree[row].kind;
        const unsigned int place = editor->tree_places[row];
        // a bone with its own Name on has its tag also while the option is off
        if ((kind == REDDO2D_TREE_BONE) && (boned || skeleton_editor_bone_named(place)) &&
            (place < editor->head.bones) && skeleton_editor_bone_viewed(place))
        {
            const Reddo2dBakeBone *const bone = &editor->bones[place];
            s_options_tags[count] =
                (R2dSkeletonTag){.row = row, .x = (bone->x0 + bone->x1) * 0.5f, .y = (bone->y0 + bone->y1) * 0.5f};
            count += 1u;
        }
        const unsigned int slot =
            (named && (kind == REDDO2D_TREE_ATTACHMENT)) ? skeleton_editor_attachment_slot(place) : REDDO2D_NONE;
        if ((slot < REDDO2D_SLOTS) && (outline_of[slot] != 0u))
        {
            s_options_tags[count].row = row;
            options_outline_middle(&editor->outlines[outline_of[slot] - 1u], &s_options_tags[count]);
            // one tag for each `slot`
            outline_of[slot] = 0u;
            count += 1u;
        }
    }
    return count;
}
