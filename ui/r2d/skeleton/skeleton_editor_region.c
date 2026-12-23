// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_region.c: the image that a press in the viewport finds, and the drag of a region attachment, as in
// Spine. A press inside the image of a region or of a mesh selects it, the last in the draw order first. The selection
// of the attachment is that of a path (skeleton_editor_vertices.c).
//
// The drag changes the place, the rotation or the scale in the statement of the region (edit_region.c). Spine keys no
// transform of a region, and thus animate mode moves none. The writes of one drag undo as one step
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"

// The drag that a press began: whether one holds, whether it wrote, and the line of the statement of the region from 0.
// Then come the place of the press and the drag of the edit
typedef struct
{
    int held;
    int written;
    unsigned long long line;
    float x;
    float y;
    Reddo2dEditDrag drag;
} SkeletonRegionDrag;

static SkeletonRegionDrag s_region_drag;

int skeleton_editor_region_grabbed(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int attachment,
                                   float x, float y)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    s_region_drag.held = 0;
    s_region_drag.written = 0;
    if ((editor->mode != R2D_SKELETON_EDITOR_SETUP) || (editor->tool >= REDDO2D_TOOL_SHEAR))
    {
        return 0;
    }
    s_region_drag.held =
        EMBED_CALL(reddo2d_edit_region.begun, Reddo2dEditCfg, .pose_read = pose, .attachment = attachment,
                   .tool = editor->tool, .axes = editor->axes, .x = x, .y = y, .drag = &s_region_drag.drag);
    // the lines of a skeleton count from 1
    s_region_drag.line = (unsigned long long)skeleton->attachments[attachment].line - 1ULL;
    s_region_drag.x = x;
    s_region_drag.y = y;
    return s_region_drag.held;
}

int skeleton_editor_region_held(void)
{
    return s_region_drag.held;
}

int skeleton_editor_region_dragged(const R2dSkeletonEditorCfg *args)
{
    // a move that stays at the press writes nothing until the drag writes once
    if (!s_region_drag.written && (args->x == s_region_drag.x) && (args->y == s_region_drag.y))
    {
        return 0;
    }
    Reddo2dPoseValues values;
    const unsigned int changed =
        EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = &s_region_drag.drag, .x = args->x, .y = args->y,
                   .grip = args->grip, .keep = args->keep, .values_out = &values);
    skeleton_editor_region_snapped(&values, changed);
    const int taken = skeleton_editor_line_written(args->key, s_region_drag.line, &values, changed,
                                                   s_region_drag.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_region_drag.written = s_region_drag.written || taken;
    return taken;
}

void r2d_skeleton_pixels_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.pixels = !g_skeleton_editor.pixels;
}

void skeleton_editor_region_snapped(Reddo2dPoseValues *values, unsigned int changed)
{
    const unsigned int place = REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y);
    if (!g_skeleton_editor.pixels || ((changed & place) == 0u))
    {
        return;
    }
    // a rounded 0 below 0 adds 0 and loses its sign
    values->x = (arith_round_f32(values->x * 2.0f) * 0.5f) + 0.0f;
    values->y = (arith_round_f32(values->y * 2.0f) * 0.5f) + 0.0f;
}

void skeleton_editor_region_released(void)
{
    s_region_drag.held = 0;
    s_region_drag.written = 0;
}

// 1 where the place `x`, `y` is inside the polygon of the `count` places at `places`, x and y of each. A line from the
// place to the right crosses the sides of a polygon around it an odd count of times
static int region_inside(const float *places, unsigned int count, float x, float y)
{
    unsigned int crossed = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int next = ((at + 1u) < count) ? (at + 1u) : 0u;
        const float x0 = places[2u * at];
        const float y0 = places[(2u * at) + 1u];
        const float x1 = places[2u * next];
        const float y1 = places[(2u * next) + 1u];
        const int spans = (y0 > y) != (y1 > y);
        // a side that spans the height of the place has two heights, and the divide is safe
        const float side = spans ? (x0 + ((y - y0) * (x1 - x0) / (y1 - y0))) : x;
        // each truth is 0 or 1
        crossed ^= (unsigned int)(spans && (side > x));
    }
    return crossed != 0u;
}

unsigned int skeleton_editor_image_found(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, float x, float y)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int place_of[REDDO2D_SLOTS];
    // the last of the draw order stands in front
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        place_of[pose->order[at]] = at;
    }
    unsigned int found = REDDO2D_NONE;
    // with the selection of images off, a press finds none
    const unsigned int outlines =
        skeleton_editor_option_on(R2D_SKELETON_OPTION_IMAGES, R2D_SKELETON_OPTION_SELECT) ? editor->outline_count : 0u;
    for (unsigned int at = 0u; at < outlines; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &editor->outlines[at];
        const int region = outline->type == REDDO2D_ATTACHMENT_REGION;
        const int mesh = outline->type == REDDO2D_ATTACHMENT_MESH;
        if ((!region && !mesh) || (outline->attachment >= skeleton->count.attachments) ||
            (outline->slot >= skeleton->count.slots))
        {
            continue;
        }
        const Reddo2dAttachment *const shown = &skeleton->attachments[outline->attachment];
        const Reddo2dAttachment *const source =
            ((shown->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (shown->parent < skeleton->count.attachments))
                ? &skeleton->attachments[shown->parent]
                : shown;
        // the count of a hull is a small whole number, not negative
        const unsigned int hull = mesh ? (unsigned int)source->value[REDDO2D_ATTACHMENT_HULL] : outline->count;
        const unsigned int count = ((hull != 0u) && (hull < outline->count)) ? hull : outline->count;
        const float *const held = skeleton_editor_deform_places(outline->slot);
        const float *const places = (held != NULL) ? held : &editor->outline_places[2u * outline->first];
        const int nearer = (found == REDDO2D_NONE) || (place_of[outline->slot] > place_of[found]);
        found = (nearer && region_inside(places, count, x, y)) ? outline->slot : found;
    }
    return found;
}
