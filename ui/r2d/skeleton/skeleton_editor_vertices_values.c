// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_vertices_values.c: the numbers of the tools on a path, a `boundingbox`, a clip or a mesh, for the
// number fields of the toolbar (skeleton_editor_values.c). Spine gives such an attachment the numbers of a bone, and
// its parent is the bone of its `slot`.
//
// The place is the centroid of the vertices of the hull of a mesh, or of all the vertices of another attachment. With
// selected vertices it is their centroid. A whole mesh has the rotation and the scale of its statement. Else the
// rotation is 0 and the scale is 1, and a new number turns or stretches the vertices by it.
//
// A new number is a move of the drag of the vertices, from a computed press to a computed place
// (skeleton_editor_vertices.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"

// the reach of the computed press from the origin of the tool, in the units of the pose
#define VERTICES_REACH 64.0f
// the degrees of half a turn
#define VERTICES_HALF 180.0f
// the least determinant or scale that a number divides by
#define VERTICES_SMALL 0.0001f

// the vertices of the selection in the last read, kept here until the read gives all of them
static Reddo2dEditVertices s_vertices_taken;
// the numbers of the attachment at the press of a drag of a field
static Reddo2dPoseValues s_vertices_pressed;

int skeleton_editor_vertices_numbered(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int slot,
                                      const unsigned long long *picks, Reddo2dEditDrag *drag)
{
    static const unsigned long long s_none[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned long long *const held = (picks != NULL) ? picks : s_none;
    const unsigned int at = (slot < skeleton->count.slots) ? pose->slots[slot].attachment : REDDO2D_NONE;
    if ((at == REDDO2D_NONE) || (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_REGION) ||
        !EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose, .slot = slot,
                    .vertices_out = &s_vertices_taken) ||
        (s_vertices_taken.vertices == 0u))
    {
        return 0;
    }
    const int path = s_vertices_taken.type == REDDO2D_ATTACHMENT_PATH;
    // animate mode deforms a path alone
    if ((editor->mode != R2D_SKELETON_EDITOR_SETUP) && !path)
    {
        return 0;
    }
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= held[word];
    }
    // a linked mesh has the vertices and the transform of its parent
    const double *const value = skeleton->attachments[s_vertices_taken.attachment].value;
    const int whole = (s_vertices_taken.type == REDDO2D_ATTACHMENT_MESH) && (picked == 0ULL);
    // the count of a hull is a small whole number, not negative
    const unsigned int hull = whole ? (unsigned int)value[REDDO2D_ATTACHMENT_HULL] : 0u;
    const unsigned int count = ((hull != 0u) && (hull < s_vertices_taken.vertices)) ? hull : s_vertices_taken.vertices;
    const float *const deformed = skeleton_editor_deform_places(s_vertices_taken.slot);
    float center[2] = {0.0f, 0.0f};
    (void)EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg,
                     .places_read = (deformed != NULL) ? deformed : s_vertices_taken.world, .count = count,
                     .options = s_vertices_taken.type, .vertex_picks = held, .transform_out = center);
    const Reddo2dPoseBone *const bone = &pose->bones[skeleton->slots[s_vertices_taken.slot].bone];
    const float size = (bone->a * bone->d) - (bone->b * bone->c);
    if (arith_abs_f32(size) < VERTICES_SMALL)
    {
        return 0;
    }
    const float across = center[0] - bone->world_x;
    const float down = center[1] - bone->world_y;
    // the keys of an attachment are far inside the range of a float
    const Reddo2dPoseValues local = {.x = ((bone->d * across) - (bone->b * down)) / size,
                                     .y = ((bone->a * down) - (bone->c * across)) / size,
                                     .rotation = whole ? (float)value[REDDO2D_ATTACHMENT_ROTATION] : 0.0f,
                                     .scale_x = whole ? (float)value[REDDO2D_ATTACHMENT_SCALE_X] : 1.0f,
                                     .scale_y = whole ? (float)value[REDDO2D_ATTACHMENT_SCALE_Y] : 1.0f,
                                     .inherit = REDDO2D_INHERIT_NORMAL};
    EMBED_CALL(reddo2d_edit_region.placed, Reddo2dEditCfg, .pose_read = pose,
               .bone = skeleton->slots[s_vertices_taken.slot].bone, .values_read = &local, .drag = drag);
    return 1;
}

int skeleton_editor_vertices_number_put(const char *key, unsigned int tool, const Reddo2dEditDrag *from,
                                        const Reddo2dPoseValues *to, int continues)
{
    const Reddo2dEditMatrix *const bone = &from->parent;
    if (!continues)
    {
        s_vertices_pressed = from->local;
    }
    const Reddo2dPoseValues *const pressed = &s_vertices_pressed;
    float press[2] = {VERTICES_REACH, 0.0f};
    float place[2] = {VERTICES_REACH, 0.0f};
    if (tool == REDDO2D_TOOL_ROTATE)
    {
        // a bone that mirrors turns its attachment the other way in the world
        const int mirrors = ((bone->a * bone->d) - (bone->b * bone->c)) < 0.0f;
        const float turn = (to->rotation - pressed->rotation) * (mirrors ? -1.0f : 1.0f);
        // an angle of a few turns is far inside the range of a float
        const float angle = turn * ((float)ARITH_PI / VERTICES_HALF);
        place[0] = VERTICES_REACH * (float)arith_cos((double)angle);
        place[1] = VERTICES_REACH * (float)arith_sin((double)angle);
    }
    else if (tool == REDDO2D_TOOL_TRANSLATE)
    {
        const float across = to->x - pressed->x;
        const float down = to->y - pressed->y;
        place[0] = press[0] + (bone->a * across) + (bone->b * down);
        place[1] = press[1] + (bone->c * across) + (bone->d * down);
    }
    else
    {
        if ((arith_abs_f32(pressed->scale_x) < VERTICES_SMALL) || (arith_abs_f32(pressed->scale_y) < VERTICES_SMALL))
        {
            return 0;
        }
        const float share[2] = {to->scale_x / pressed->scale_x, to->scale_y / pressed->scale_y};
        press[0] = VERTICES_REACH * (bone->a + bone->b);
        press[1] = VERTICES_REACH * (bone->c + bone->d);
        place[0] = VERTICES_REACH * ((bone->a * share[0]) + (bone->b * share[1]));
        place[1] = VERTICES_REACH * ((bone->c * share[0]) + (bone->d * share[1]));
    }
    return skeleton_editor_vertices_tool_moved(key, tool, press, place, continues);
}
