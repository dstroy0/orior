// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_vertex_test.c: the check of the vertex tools. The take finds the world place of each vertex of a path on a
// bone that turns 90 degrees. A press finds the nearest vertex inside the grip.
//
// A drag of a knot carries its handles, and each move goes back through the turn of the bone. A drag of a handle
// turns the handle on the other side of its knot. With Alt that handle stays, and with Shift the handle moves along
// its own line. A vertex with weights moves by the move on each of its bones.
//
// Create splits a curve at the press, and the new knot lies on the old curve. Delete takes a knot with its handles,
// and a path keeps two knots. A polygon keeps three vertices.
//
// The block of the path takes its new lines of `vertices` and `lengths`, and keeps its other lines. The statement of
// an attachment takes a new value for a key, or the key at its end
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;
static Reddo2dEditVertices s_taken;
static Reddo2dEditVertices s_made;
static Reddo2dEditVertices s_again;
static Reddo2dEditVertexDrag s_drag;

// The skeleton of the check. The arm turns 90 degrees at the root, ten units across and twenty down. Its path goes
// ten units along it, with a handle one unit to each side of each knot, and is not of constant speed. The
// `boundingbox` is a square of four units on the root. Each vertex of the soft path has half its weight on the root
// and half on the hand. The hand lies four units along the root, and both bones put the vertex at the same place
static const char s_text[] = "skeleton vertex\n"
                             "bone root x 10 y 20\n"
                             "bone root.arm rotation 90\n"
                             "bone root.hand x 4\n"
                             "slot root.arm.line attachment line\n"
                             "slot root.hit attachment hit\n"
                             "slot root.soft attachment soft\n"
                             "skin default\n"
                             "attachment root.arm.line.line path constantSpeed false\n"
                             "vertices -1 0 0 0 1 0\n"
                             "vertices 9 0 10 0 11 0\n"
                             "lengths 10 20\n"
                             "end\n"
                             "attachment root.hit.hit boundingbox\n"
                             "vertices 0 0 4 0 4 4 0 4\n"
                             "end\n"
                             "attachment root.soft.soft path\n"
                             "vertices 2 root 0 -1 0.5 root.hand -4 -1 0.5\n"
                             "vertices 2 root 0 0 0.5 root.hand -4 0 0.5\n"
                             "vertices 2 root 0 1 0.5 root.hand -4 1 0.5\n"
                             "vertices 2 root 5 -1 0.5 root.hand 1 -1 0.5\n"
                             "vertices 2 root 5 0 0.5 root.hand 1 0 0.5\n"
                             "vertices 2 root 5 1 0.5 root.hand 1 1 0.5\n"
                             "end\n"
                             "end\n";

// the slots of the check and the lines of the statements of their attachments
#define CHECK_LINE 0u
#define CHECK_HIT 1u
#define CHECK_SOFT 2u
#define CHECK_LINE_AT 9u
#define CHECK_SOFT_AT 17u

// The `length` bytes at `text` read into the skeleton, then its setup pose put in the world. 1 where the text reads
static int posed(const char *text, unsigned int length)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    if (EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length, .skeleton = &s_skeleton,
                   .owner = g_view_owner, .line_out = &line) != REDDO2D_READ)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    return 1;
}

// whether two numbers are within a hundredth of each other
static int near(float one, float other)
{
    return arith_abs_f32(one - other) < 0.01f;
}

// whether the vertex `vertex` of `set` is at the world place `x`, `y`
static int placed(const Reddo2dEditVertices *set, unsigned int vertex, float x, float y)
{
    return near(set->world[2u * vertex], x) && near(set->world[(2u * vertex) + 1u], y);
}

// whether the `count` numbers of `set` from `first` are those of `expected`
static int numbers_are(const Reddo2dEditVertices *set, unsigned int first, const float *expected, unsigned int count)
{
    int same = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        same = same && near(set->number[first + at], expected[at]);
    }
    return same;
}

// The drag of the vertex `vertex` of the `slot` `slot` from `x`, `y` by `move_x`, `move_y` with the keys `keep`,
// into s_made
static void dragged(unsigned int slot, unsigned int vertex, const float *from, float move_x, float move_y,
                    unsigned int keep)
{
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    picks[vertex / 64u] = 1ULL << (vertex % 64u);
    (void)EMBED_CALL(reddo2d_edit.vertices_begun, Reddo2dEditCfg, .pose_read = &s_pose, .slot = slot,
                     .vertex_picks = picks, .x = from[0], .y = from[1], .vertex_drag = &s_drag);
    EMBED_CALL(reddo2d_edit.vertices_moved, Reddo2dEditCfg, .vertex_drag_read = &s_drag, .pose_read = &s_pose,
               .x = from[0] + move_x, .y = from[1] + move_y, .keep = keep, .vertices_out = &s_made);
}

// the take of the path on the arm, and the find of a vertex
static void taken_checked(void)
{
    const int taken = EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = CHECK_LINE,
                                 .vertices_out = &s_taken);
    cli_check(taken && (s_taken.vertices == 6u) && (s_taken.closed == 0u) && (s_taken.constant == 0u) &&
                  (s_taken.lengths == 1u) && placed(&s_taken, 0u, 10.0f, 19.0f) && placed(&s_taken, 4u, 10.0f, 30.0f),
              "the take puts each vertex of the path through the turn of the arm");
    cli_check((EMBED_CALL(reddo2d_edit.vertex_found, Reddo2dEditCfg, .vertices_read = &s_taken, .x = 10.2f, .y = 29.9f,
                          .grip = 1.0f) == 4u) &&
                  (EMBED_CALL(reddo2d_edit.vertex_found, Reddo2dEditCfg, .vertices_read = &s_taken, .x = 50.0f,
                              .y = 50.0f, .grip = 1.0f) == REDDO2D_NONE),
              "a press finds the nearest vertex inside the grip, and none outside it");
    const int refused = EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = CHECK_HIT,
                                   .vertices_out = &s_again);
    cli_check(refused && (s_again.vertices == 4u), "the take takes the polygon of a boundingbox");
}

// the drags of a knot and of a handle
static void moved_checked(void)
{
    const float knot[2] = {10.0f, 30.0f};
    dragged(CHECK_LINE, 4u, knot, 3.0f, 0.0f, 0u);
    const float carried[6] = {9.0f, -3.0f, 10.0f, -3.0f, 11.0f, -3.0f};
    cli_check(numbers_are(&s_made, 6u, carried, 6u) && placed(&s_made, 3u, 13.0f, 29.0f) &&
                  placed(&s_made, 1u, 10.0f, 20.0f),
              "a knot carries its handles, and the move goes back through the turn of the arm");
    const float handle[2] = {10.0f, 21.0f};
    dragged(CHECK_LINE, 2u, handle, 1.0f, -1.0f, 0u);
    cli_check(placed(&s_made, 2u, 11.0f, 20.0f) && placed(&s_made, 0u, 9.0f, 20.0f) &&
                  placed(&s_made, 1u, 10.0f, 20.0f),
              "a handle turns the handle on the other side of its knot");
    dragged(CHECK_LINE, 2u, handle, 1.0f, -1.0f, REDDO2D_EDIT_ALONE);
    cli_check(placed(&s_made, 2u, 11.0f, 20.0f) && placed(&s_made, 0u, 10.0f, 19.0f),
              "with Alt the handle on the other side stays");
    dragged(CHECK_LINE, 2u, handle, 1.0f, 2.0f, REDDO2D_EDIT_ANGLE);
    cli_check(placed(&s_made, 2u, 10.0f, 23.0f) && placed(&s_made, 0u, 10.0f, 19.0f),
              "with Shift the handle moves along its own line");
    const float soft[2] = {10.0f, 20.0f};
    dragged(CHECK_SOFT, 1u, soft, 2.0f, 0.0f, 0u);
    const float weighted[7] = {2.0f, 2.0f, 0.0f, 0.5f, -2.0f, 0.0f, 0.5f};
    cli_check(numbers_are(&s_made, 7u, weighted, 7u) && placed(&s_made, 1u, 12.0f, 20.0f),
              "a vertex with weights moves by the move on each of its bones");
}

// the degrees and the two shares of the last tool
static float s_transform[3];

// the tool `tool` from the place `from` to the place `to` on the `slot` `slot`, with the picks `picks`
static void tooled(unsigned int slot, unsigned int tool, unsigned long long picks, const float *from, const float *to,
                   unsigned int keep)
{
    const unsigned long long picked[REDDO2D_EDIT_VERTEX_WORDS] = {picks};
    (void)EMBED_CALL(reddo2d_edit.vertices_begun, Reddo2dEditCfg, .pose_read = &s_pose, .slot = slot,
                     .vertex_picks = picked, .x = from[0], .y = from[1], .vertex_drag = &s_drag);
    EMBED_CALL(reddo2d_edit_vertices.transformed, Reddo2dEditCfg, .vertex_drag_read = &s_drag, .pose_read = &s_pose,
               .tool = tool, .axes = REDDO2D_AXES_LOCAL, .x = to[0], .y = to[1], .grip = 0.5f, .keep = keep,
               .vertices_out = &s_made, .transform_out = s_transform);
}

// The tools on the square, whose centroid is at 12, 22, and on the path of the arm
static void tools_checked(void)
{
    const float right[2] = {22.0f, 22.0f};
    const float under[2] = {12.0f, 32.0f};
    tooled(CHECK_HIT, REDDO2D_TOOL_ROTATE, 0ULL, right, under, 0u);
    cli_check(placed(&s_made, 0u, 14.0f, 20.0f) && placed(&s_made, 2u, 10.0f, 24.0f),
              "Rotate turns each vertex round the centroid");
    cli_check((arith_abs_f32(s_transform[0] - 90.0f) < 0.01f) && (s_transform[1] == 1.0f) && (s_transform[2] == 1.0f),
              "Rotate gives its degrees and no stretch");
    const float near_under[2] = {13.0f, 32.0f};
    tooled(CHECK_HIT, REDDO2D_TOOL_ROTATE, 0ULL, right, near_under, REDDO2D_EDIT_ANGLE);
    cli_check(placed(&s_made, 0u, 14.0f, 20.0f), "with Shift, Rotate turns by steps of 15 degrees");
    const float far_right[2] = {32.0f, 22.0f};
    tooled(CHECK_HIT, REDDO2D_TOOL_SCALE, 0ULL, right, far_right, 0u);
    cli_check(placed(&s_made, 0u, 8.0f, 20.0f) && placed(&s_made, 2u, 16.0f, 24.0f),
              "Scale stretches along the axis of the press alone");
    tooled(CHECK_HIT, REDDO2D_TOOL_TRANSLATE, 3ULL, right, far_right, 0u);
    cli_check(placed(&s_made, 0u, 20.0f, 20.0f) && placed(&s_made, 1u, 24.0f, 20.0f) &&
                  placed(&s_made, 2u, 14.0f, 24.0f),
              "Translate moves the selected vertices alone");
    // the first knot lies at 10, 20 with its handles one unit to each side along the arm, which points down
    const float beside[2] = {20.0f, 20.0f};
    const float below[2] = {10.0f, 30.0f};
    tooled(CHECK_LINE, REDDO2D_TOOL_ROTATE, 2ULL, beside, below, 0u);
    cli_check(placed(&s_made, 0u, 11.0f, 20.0f) && placed(&s_made, 1u, 10.0f, 20.0f) &&
                  placed(&s_made, 2u, 9.0f, 20.0f) && placed(&s_made, 4u, 10.0f, 30.0f),
              "a selected knot takes its handles with it");
}

// 1 where the shares of the drag are the `count` shares at `shares`
static int shares_are(const float *shares, unsigned int count)
{
    int same = 1;
    for (unsigned int vertex = 0u; vertex < count; vertex += 1u)
    {
        same = same && (arith_abs_f32(s_drag.share[vertex] - shares[vertex]) < 0.001f);
    }
    return same;
}

// a drag of the vertices `picks` of the `slot` `slot` begun at 0, 0 with the soft selection `soft`
static void soft_begun(unsigned int slot, unsigned long long picks, const Reddo2dEditSoft *soft)
{
    const unsigned long long picked[REDDO2D_EDIT_VERTEX_WORDS] = {picks};
    (void)EMBED_CALL(reddo2d_edit.vertices_begun, Reddo2dEditCfg, .pose_read = &s_pose, .slot = slot,
                     .vertex_picks = picked, .soft_read = soft, .vertex_drag = &s_drag);
}

// The soft selection on the square with the side 4, and on the path of the arm. The first vertex of the square is the
// selection. The next two on its sides are 4 units away, and the last is 5.66 units away
static void soft_checked(void)
{
    static const unsigned long long s_out[REDDO2D_EDIT_VERTEX_WORDS] = {2ULL};
    const Reddo2dEditSoft whole = {.size = 4.5f};
    const Reddo2dEditSoft feathered = {.size = 8.0f, .feather = 1.0f};
    const Reddo2dEditSoft half = {.size = 5.0f, .feather = 0.5f};
    const Reddo2dEditSoft hull = {.size = 8.0f, .feather = 1.0f, .hull = 3u};
    const Reddo2dEditSoft less = {.size = 4.5f, .out = s_out};
    const float whole_shares[4] = {1.0f, 1.0f, 0.0f, 1.0f};
    const float feathered_shares[4] = {1.0f, 0.5f, 0.29289f, 0.5f};
    const float half_shares[4] = {1.0f, 0.4f, 0.0f, 0.4f};
    const float hull_shares[4] = {1.0f, 0.0f, 0.0f, 0.5f};
    const float less_shares[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    soft_begun(CHECK_HIT, 1ULL, &whole);
    cli_check(shares_are(whole_shares, 4u), "with no feather each vertex inside the size has the share 1");
    soft_begun(CHECK_HIT, 1ULL, &half);
    cli_check(shares_are(half_shares, 4u), "the feather takes the share down over its part of the size");
    soft_begun(CHECK_HIT, 1ULL, &hull);
    cli_check(shares_are(hull_shares, 4u), "the vertices of the hull stay out");
    soft_begun(CHECK_HIT, 1ULL, &less);
    cli_check(shares_are(less_shares, 4u), "a vertex that stays out has the share 0");
    soft_begun(CHECK_HIT, 0ULL, &whole);
    cli_check(s_drag.share[0] == 0.0f, "no selection gives no share");
    soft_begun(CHECK_HIT, 1ULL, &feathered);
    const int shared = shares_are(feathered_shares, 4u);
    EMBED_CALL(reddo2d_edit.vertices_moved, Reddo2dEditCfg, .vertex_drag_read = &s_drag, .pose_read = &s_pose,
               .x = 2.0f, .vertices_out = &s_made);
    cli_check(shared && placed(&s_made, 0u, 12.0f, 20.0f) && placed(&s_made, 1u, 15.0f, 20.0f) &&
                  placed(&s_made, 3u, 11.0f, 24.0f),
              "a move takes the near vertices along by their shares");
    EMBED_CALL(reddo2d_edit_vertices.transformed, Reddo2dEditCfg, .vertex_drag_read = &s_drag, .pose_read = &s_pose,
               .tool = REDDO2D_TOOL_TRANSLATE, .y = 4.0f, .grip = 0.5f, .vertices_out = &s_made);
    cli_check(placed(&s_made, 0u, 10.0f, 24.0f) && placed(&s_made, 1u, 14.0f, 22.0f),
              "a tool takes the near vertices along by their shares");
    // the second knot of the path is 10 units from the first
    const Reddo2dEditSoft far = {.size = 20.0f, .feather = 1.0f};
    soft_begun(CHECK_LINE, 2ULL, &far);
    cli_check((s_drag.share[1] == 1.0f) && (s_drag.share[0] == 0.0f) && (s_drag.share[2] == 0.0f) &&
                  (arith_abs_f32(s_drag.share[4] - 0.5f) < 0.001f) && (s_drag.share[3] >= s_drag.share[4]) &&
                  (s_drag.share[5] >= s_drag.share[4]),
              "a near knot of a path gives its share to its handles, and the handles of a selected knot take none");
    EMBED_CALL(reddo2d_edit.vertices_moved, Reddo2dEditCfg, .vertex_drag_read = &s_drag, .pose_read = &s_pose,
               .x = 4.0f, .vertices_out = &s_made);
    cli_check(placed(&s_made, 1u, 14.0f, 20.0f) && placed(&s_made, 0u, 14.0f, 19.0f) &&
                  placed(&s_made, 4u, 12.0f, 30.0f),
              "a selected knot carries its handles, and a near knot follows by its share");
}

// The origin of Rotate and Scale on the square, in place of its centroid
static void origin_checked(void)
{
    const unsigned long long none[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    const float corner[2] = {10.0f, 20.0f};
    (void)EMBED_CALL(reddo2d_edit.vertices_begun, Reddo2dEditCfg, .pose_read = &s_pose, .slot = CHECK_HIT,
                     .vertex_picks = none, .places_read = corner, .x = 20.0f, .y = 20.0f, .vertex_drag = &s_drag);
    EMBED_CALL(reddo2d_edit_vertices.transformed, Reddo2dEditCfg, .vertex_drag_read = &s_drag, .pose_read = &s_pose,
               .tool = REDDO2D_TOOL_ROTATE, .x = 10.0f, .y = 30.0f, .grip = 0.5f, .vertices_out = &s_made);
    cli_check(placed(&s_made, 0u, 10.0f, 20.0f) && placed(&s_made, 2u, 6.0f, 24.0f),
              "Rotate turns each vertex round the origin that the drag gives");
    EMBED_CALL(reddo2d_edit_vertices.transformed, Reddo2dEditCfg, .vertex_drag_read = &s_drag, .pose_read = &s_pose,
               .tool = REDDO2D_TOOL_SCALE, .axes = REDDO2D_AXES_WORLD, .x = 30.0f, .y = 20.0f, .grip = 0.5f,
               .vertices_out = &s_made);
    cli_check(placed(&s_made, 0u, 10.0f, 20.0f) && placed(&s_made, 2u, 18.0f, 24.0f),
              "Scale stretches from the origin that the drag gives");
    float center[2] = {0.0f, 0.0f};
    const unsigned long long knot[REDDO2D_EDIT_VERTEX_WORDS] = {2ULL};
    cli_check((EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = s_drag.press.world,
                          .count = s_drag.press.vertices, .options = REDDO2D_ATTACHMENT_BOUNDINGBOX,
                          .vertex_picks = none, .transform_out = center) == 4u) &&
                  (arith_abs_f32(center[0] - 12.0f) < 0.01f) && (arith_abs_f32(center[1] - 22.0f) < 0.01f),
              "with no selection the centroid is that of each vertex");
    cli_check(
        (EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = s_drag.press.world, .count = 3u,
                    .options = REDDO2D_ATTACHMENT_PATH, .vertex_picks = knot, .transform_out = center) == 3u),
        "a selected knot of a path counts with its handles");
}

// Create and Delete on the path, and Delete on the polygon
static void knots_checked(void)
{
    const int inserted =
        EMBED_CALL(reddo2d_edit.knot_inserted, Reddo2dEditCfg, .vertices_read = &s_taken, .pose_read = &s_pose,
                   .x = 10.3f, .y = 25.0f, .grip = 1.0f, .vertices_out = &s_made);
    const float split[2] = {5.0f, 0.0f};
    cli_check(inserted && (s_made.vertices == 9u) && placed(&s_made, 2u, 10.0f, 20.5f) &&
                  placed(&s_made, 3u, 10.0f, 22.75f) && placed(&s_made, 4u, 10.0f, 25.0f) &&
                  placed(&s_made, 5u, 10.0f, 27.25f) && placed(&s_made, 6u, 10.0f, 29.5f) &&
                  numbers_are(&s_made, 8u, split, 2u),
              "Create splits the curve at the press, and the new knot lies on it");
    cli_check(!EMBED_CALL(reddo2d_edit.knot_inserted, Reddo2dEditCfg, .vertices_read = &s_taken, .pose_read = &s_pose,
                          .x = 40.0f, .y = 25.0f, .grip = 1.0f, .vertices_out = &s_again),
              "Create far from each curve puts no knot");
    const int deleted = EMBED_CALL(reddo2d_edit.vertex_deleted, Reddo2dEditCfg, .vertices_read = &s_made, .vertex = 3u,
                                   .vertices_out = &s_again);
    cli_check(deleted && (s_again.vertices == 6u) && placed(&s_again, 3u, 10.0f, 29.5f),
              "Delete of a handle takes its knot and both handles");
    cli_check(!EMBED_CALL(reddo2d_edit.vertex_deleted, Reddo2dEditCfg, .vertices_read = &s_taken, .vertex = 1u,
                          .vertices_out = &s_again),
              "a path keeps two knots");
    (void)EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = CHECK_HIT,
                     .vertices_out = &s_made);
    const float kept[6] = {0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 4.0f};
    const int cut = EMBED_CALL(reddo2d_edit.vertex_deleted, Reddo2dEditCfg, .vertices_read = &s_made, .vertex = 1u,
                               .vertices_out = &s_again);
    cli_check(cut && (s_again.vertices == 3u) && numbers_are(&s_again, 0u, kept, 6u) &&
                  !EMBED_CALL(reddo2d_edit.vertex_deleted, Reddo2dEditCfg, .vertices_read = &s_again, .vertex = 0u,
                              .vertices_out = &s_made),
              "Delete takes one vertex of a polygon, and a polygon keeps three");
    const float added[10] = {0.0f, 0.0f, 4.0f, 0.0f, 4.0f, 4.0f, 0.0f, 4.0f, 0.0f, 1.0f};
    cli_check(EMBED_CALL(reddo2d_edit.knot_inserted, Reddo2dEditCfg, .vertices_read = &s_made, .pose_read = &s_pose,
                         .x = 10.4f, .y = 21.0f, .grip = 1.0f, .vertices_out = &s_again) &&
                  (s_again.vertices == 5u) && numbers_are(&s_again, 0u, added, 10u),
              "Create on the last edge of a polygon puts the vertex on the edge, after the last");
    cli_check(!EMBED_CALL(reddo2d_edit.knot_inserted, Reddo2dEditCfg, .vertices_read = &s_made, .pose_read = &s_pose,
                          .x = 12.0f, .y = 22.0f, .grip = 1.0f, .vertices_out = &s_again),
              "Create far from each edge puts no vertex");
}

// The block of the attachment at `line` written with `set` into `put`. The answer is the count of its lines, 0 where
// the write refuses
static unsigned int block_written(const Reddo2dEditVertices *set, unsigned int line, char *put, unsigned int room,
                                  unsigned int *length)
{
    VerbaLinea out = mmgr_line_over(put, room);
    unsigned int lines = 0u;
    // the text of the check is a few hundred bytes
    const int written =
        EMBED_CALL(reddo2d_edit.vertices_written, Reddo2dEditCfg, .text = s_text,
                   .length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u), .line = line, .skeleton_read = &s_skeleton,
                   .vertices_read = set, .out = &out, .lines_out = &lines);
    // a block of the check is under a thousand bytes
    *length = (unsigned int)out.at;
    return written ? lines : 0u;
}

// whether the `length` bytes at `put` begin with the terminated text `expected`
static int begins(const char *put, unsigned long long length, const char *expected)
{
    const unsigned long long bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = expected, .cap = 4096u);
    return (bytes <= length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = expected, .bytes = (embed_word)bytes) == 0);
}

// the blocks of the path and of the soft path, and the key of an attachment
static void written_checked(void)
{
    char put[1024];
    unsigned int length = 0u;
    const char *const straight = "attachment root.arm.line.line path constantSpeed false\n"
                                 "vertices -1 0 0 0 1 0\n"
                                 "vertices 9 0 10 0 11 0\n"
                                 "lengths 10 10\n"
                                 "end";
    cli_check((block_written(&s_taken, CHECK_LINE_AT, put, EMBED_SIZEOF(put), &length) == 5u) &&
                  begins(put, length, straight) &&
                  (length == (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = straight, .cap = 4096u)),
              "the block of the path takes its vertices and the lengths of its curves");
    const float knot[2] = {10.0f, 30.0f};
    dragged(CHECK_LINE, 4u, knot, 3.0f, 0.0f, 0u);
    cli_check((block_written(&s_made, CHECK_LINE_AT, put, EMBED_SIZEOF(put), &length) == 5u) &&
                  begins(put, length,
                         "attachment root.arm.line.line path constantSpeed false\n"
                         "vertices -1 0 0 0 1 0\n"
                         "vertices 9 -3 10 -3 11 -3\n"
                         "lengths "),
              "the block of the path takes the numbers of a drag");
    (void)EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = CHECK_SOFT,
                     .vertices_out = &s_made);
    cli_check((block_written(&s_made, CHECK_SOFT_AT, put, EMBED_SIZEOF(put), &length) == 8u) &&
                  begins(put, length,
                         "attachment root.soft.soft path\n"
                         "vertices 2 root 0 -1 0.5 root.hand -4 -1 0.5\n"
                         "vertices 2 root 0 0 0.5 root.hand -4 0 0.5\n"),
              "a vertex with weights takes a line of its own, with the chain of each bone");
    const char *const statement = "attachment root.arm.line.line path constantSpeed false";
    // the statement of the check is under a hundred bytes
    const unsigned int bytes = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = statement, .cap = 4096u);
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    const int added = EMBED_CALL(reddo2d_edit.attachment_keyed, Reddo2dEditCfg, .text = statement, .length = bytes,
                                 .key_word = "closed", .value_word = "true", .out = &out);
    cli_check(added && begins(put, out.at, "attachment root.arm.line.line path constantSpeed false closed true"),
              "a key that the attachment leaves out goes at its end");
    out = mmgr_line_over(put, EMBED_SIZEOF(put));
    const int changed = EMBED_CALL(reddo2d_edit.attachment_keyed, Reddo2dEditCfg, .text = statement, .length = bytes,
                                   .key_word = "constantSpeed", .value_word = "true", .out = &out);
    cli_check(changed && (out.at == bytes - 1u) &&
                  begins(put, out.at, "attachment root.arm.line.line path constantSpeed true"),
              "a key that the attachment gives takes its new value in place");
    out = mmgr_line_over(put, EMBED_SIZEOF(put));
    cli_check(!EMBED_CALL(reddo2d_edit.attachment_keyed, Reddo2dEditCfg, .text = "bone root", .length = 9u,
                          .key_word = "closed", .value_word = "true", .out = &out),
              "a statement of another kind takes no key");
}

// The text of the check with the block of the path written after Create, in place of its old block. The new text
// reads, and its path has three knots at their places
static void read_back_checked(void)
{
    static char s_back[2048];
    char block[1024];
    unsigned int length = 0u;
    (void)EMBED_CALL(reddo2d_edit.knot_inserted, Reddo2dEditCfg, .vertices_read = &s_taken, .pose_read = &s_pose,
                     .x = 10.0f, .y = 25.0f, .grip = 1.0f, .vertices_out = &s_made);
    const unsigned int lines = block_written(&s_made, CHECK_LINE_AT, block, EMBED_SIZEOF(block), &length);
    // the text of the check is a few hundred bytes
    const unsigned int whole = (unsigned int)(EMBED_SIZEOF(s_text) - 1u);
    const char *const start = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_text, .cap = whole,
                                         .other = "attachment root.arm", .other_len = 19u);
    const char *const stop = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_text, .cap = whole,
                                        .other = "\nattachment root.hit", .other_len = 20u);
    // each place lies inside the text of the check
    const unsigned int before = (unsigned int)(start - s_text);
    const unsigned int after = whole - (unsigned int)(stop - s_text);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_back, .src = s_text, .bytes = before);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_back + before, .src = block, .bytes = length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_back + before + length, .src = stop, .bytes = after);
    const int read = posed(s_back, before + length + after);
    const int taken = read && EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose,
                                         .slot = CHECK_LINE, .vertices_out = &s_again);
    cli_check((lines == 5u) && taken && (s_again.vertices == 9u) && placed(&s_again, 4u, 10.0f, 25.0f) &&
                  placed(&s_again, 6u, 10.0f, 29.5f),
              "the block that Create writes reads again, with its new knot on the path");
}

// New on the path of the arm: two knots put on an empty set, and the handles of the last knot pulled. The arm turns a
// place x, y in the world into the place y - 20, 10 - x in its axes
static void new_checked(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_again, .src = &s_taken, .bytes = EMBED_SIZEOF(s_again));
    s_again.vertices = 0u;
    s_again.numbers = 0u;
    const int appended = EMBED_CALL(reddo2d_edit.knot_appended, Reddo2dEditCfg, .vertices_read = &s_again,
                                    .pose_read = &s_pose, .x = 10.0f, .y = 25.0f, .vertices_out = &s_again) &&
                         EMBED_CALL(reddo2d_edit.knot_appended, Reddo2dEditCfg, .vertices_read = &s_again,
                                    .pose_read = &s_pose, .x = 12.0f, .y = 30.0f, .vertices_out = &s_again);
    const float first[6] = {5.0f, 0.0f, 5.0f, 0.0f, 5.0f, 0.0f};
    const float last[2] = {10.0f, -2.0f};
    cli_check(appended && (s_again.vertices == 6u) && (s_again.numbers == 12u) &&
                  numbers_are(&s_again, 0u, first, 6u) && numbers_are(&s_again, 8u, last, 2u) &&
                  placed(&s_again, 5u, 12.0f, 30.0f),
              "New puts each knot after the last, with its handles on it, in the axes of the arm");
    const int pulled = EMBED_CALL(reddo2d_edit.knot_pulled, Reddo2dEditCfg, .vertices_read = &s_again,
                                  .pose_read = &s_pose, .vertex = 4u, .x = 13.0f, .y = 31.0f, .vertices_out = &s_again);
    const float handles[6] = {9.0f, -1.0f, 10.0f, -2.0f, 11.0f, -3.0f};
    cli_check(pulled && placed(&s_again, 5u, 13.0f, 31.0f) && placed(&s_again, 3u, 11.0f, 29.0f) &&
                  numbers_are(&s_again, 6u, handles, 6u),
              "a drag from the new knot pulls its handle after to the pointer, and its handle before across the knot");
    cli_check(!EMBED_CALL(reddo2d_edit.knot_pulled, Reddo2dEditCfg, .vertices_read = &s_again, .pose_read = &s_pose,
                          .vertex = 3u, .x = 0.0f, .y = 0.0f, .vertices_out = &s_made),
              "a handle pulls no handles");
    (void)EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = CHECK_SOFT,
                     .vertices_out = &s_made);
    cli_check(!EMBED_CALL(reddo2d_edit.knot_appended, Reddo2dEditCfg, .vertices_read = &s_made, .pose_read = &s_pose,
                          .x = 0.0f, .y = 0.0f, .vertices_out = &s_made),
              "New puts no knot on a path with weights");
    (void)EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = CHECK_HIT,
                     .vertices_out = &s_made);
    const float corner[4] = {0.0f, 4.0f, 6.0f, 7.0f};
    cli_check(EMBED_CALL(reddo2d_edit.knot_appended, Reddo2dEditCfg, .vertices_read = &s_made, .pose_read = &s_pose,
                         .x = 15.0f, .y = 25.0f, .vertices_out = &s_made) &&
                  EMBED_CALL(reddo2d_edit.knot_pulled, Reddo2dEditCfg, .vertices_read = &s_made, .pose_read = &s_pose,
                             .vertex = 4u, .x = 16.0f, .y = 27.0f, .vertices_out = &s_made) &&
                  (s_made.vertices == 5u) && numbers_are(&s_made, 6u, corner, 4u),
              "New puts one vertex after the last of a polygon, and a drag moves it");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    // the text of the check is a few hundred bytes
    cli_check(posed(s_text, (unsigned int)(EMBED_SIZEOF(s_text) - 1u)), "the skeleton of the check reads");
    taken_checked();
    moved_checked();
    tools_checked();
    origin_checked();
    soft_checked();
    (void)EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = CHECK_LINE,
                     .vertices_out = &s_taken);
    knots_checked();
    written_checked();
    read_back_checked();
    new_checked();
    return cli_on_check();
}
