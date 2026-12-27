// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_weights_test.c: the check of the weights of an attachment. A strip of three columns lies on two bones, end to
// end. A shape with two legs has a bone in each leg, and the gap between the legs is smaller than a leg. Each tool
// works on the table of the weights, and the weights of each vertex add to 1 after it
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit_weights.h"
#include "../../../../../../includes/reddo/reddo2d/edit_weights_tool.h"
#include "../../../../../../includes/reddo/reddo2d/statement.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;
static Reddo2dEditMesh s_mesh;
static Reddo2dEditVertices s_made;
static Reddo2dEditWeights s_weights;
static Reddo2dEditWeights s_other;

// The strip is 20 by 4 on the root. The upper bone goes from its left end to its middle, and the lower bone goes on to
// its right end. The vertices go round the strip from the left top, and the middle column is 1 and 4
static const char s_strip[] = "skeleton strip\n"
                              "bone root\n"
                              "bone root.upper y 2 length 10\n"
                              "bone root.upper.lower x 10 length 10\n"
                              "slot root.skin attachment skin\n"
                              "skin default\n"
                              "attachment root.skin.skin mesh hull 6 width 20 height 4\n"
                              "uvs 0 0 0.5 0 1 0 1 1 0.5 1 0 1\n"
                              "triangles 0 1 5 1 4 5 1 2 4 2 3 4\n"
                              "vertices 0 0 10 0 20 0 20 4 10 4 0 4\n"
                              "end\n"
                              "end\n";

// Two legs go down from a bar at the top. Each leg is 4 wide, and the gap is 1. The bone of each leg is at its left
// side. Thus the right side of the left leg, 9 and 10, is nearer to the bone of the right leg
static const char s_legs[] =
    "skeleton legs\n"
    "bone root\n"
    "bone root.left x 0.5 y 4 rotation 90 length 16\n"
    "bone root.right x 5.5 y 4 rotation 90 length 16\n"
    "slot root.skin attachment skin\n"
    "skin default\n"
    "attachment root.skin.skin mesh hull 12 width 9 height 20\n"
    "uvs 0 0 1 0 1 0.5 1 1 0.5556 1 0.5556 0.5 0.5556 0.1 0.4444 0.1 0.4444 0.5 0.4444 1 0 1 0 0.5\n"
    "triangles 0 1 6 0 6 7 0 7 8 0 8 11 11 8 9 11 9 10 1 2 5 1 5 6 2 3 4 2 4 5\n"
    "vertices 0 0 9 0 9 10 9 20 5 20 5 10 5 2 4 2 4 10 4 20 0 20 0 10\n"
    "end\n"
    "end\n";

// a square clip on the root, with a bone at its left side and a bone at its right side
static const char s_square[] = "skeleton square\n"
                               "bone root\n"
                               "bone root.left rotation 90 length 10\n"
                               "bone root.right x 10 rotation 90 length 10\n"
                               "slot root.cut attachment cut\n"
                               "skin default\n"
                               "attachment root.cut.cut clipping\n"
                               "vertices 0 0 10 0 10 10 0 10\n"
                               "end\n"
                               "end\n";

// the place of the pose, x and y
static float s_place;
// the root as a bone to bind
static const unsigned int s_root_bone[1] = {0u};

// The text of `length` bytes read and posed. The vertices of its one attachment go into the mesh of the check, and its
// weights into the table. 1 where each goes
static int begun(const char *text, unsigned int length, int mesh)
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
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u,
               .x = s_place, .y = s_place);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    const int taken = mesh ? EMBED_CALL(reddo2d_edit_mesh.taken, Reddo2dEditCfg, .pose_read = &s_pose, .attachment = 0u,
                                        .image_width = 20.0f, .image_height = 4.0f, .mesh_out = &s_mesh)
                           : EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = 0u,
                                        .vertices_out = &s_mesh.set);
    return taken && EMBED_CALL(reddo2d_weights.taken, Reddo2dWeightsCfg, .pose_read = &s_pose,
                               .vertices_read = &s_mesh.set, .weights = &s_weights);
}

// the bones 1 and 2 of the skeleton bound to the attachment
static int bound(int mesh)
{
    static const unsigned int s_bones[2] = {1u, 2u};
    return EMBED_CALL(reddo2d_weights.bound, Reddo2dWeightsCfg, .pose_read = &s_pose, .vertices_read = &s_mesh.set,
                      .mesh_read = mesh ? &s_mesh : EMBED_NULL, .weights = &s_weights, .bones = s_bones, .count = 2u,
                      .owner = g_view_owner);
}

static int near(float one, float other)
{
    return arith_abs_f32(one - other) < 0.001f;
}

// 1 where the two weights of the vertex `vertex` are `one` and `other`
static int weighs(unsigned int vertex, float one, float other)
{
    return near(s_weights.weight[vertex][0], one) && near(s_weights.weight[vertex][1], other);
}

// 1 where each weight is from 0 to 1 and the weights of each vertex add to 1
static int whole(void)
{
    int holds = s_weights.bones != 0u;
    for (unsigned int vertex = 0u; vertex < s_weights.vertices; vertex += 1u)
    {
        float sum = 0.0f;
        for (unsigned int bone = 0u; bone < s_weights.bones; bone += 1u)
        {
            const float weight = s_weights.weight[vertex][bone];
            holds = holds && (weight >= 0.0f) && (weight <= 1.0f);
            sum += weight;
        }
        holds = holds && near(sum, 1.0f);
    }
    return holds;
}

static void automatic_checked(void)
{
    const int ready = begun(s_strip, (unsigned int)(EMBED_SIZEOF(s_strip) - 1u), 1);
    cli_check(ready && (s_weights.bones == 0u) && (s_weights.vertices == 6u), "a mesh with no weights has no bones");
    cli_check(bound(1) && (s_weights.bones == 2u) && (s_weights.bone[0] == 1u) && (s_weights.bone[1] == 2u) && whole(),
              "the first bones that a mesh is bound to take the weights of Auto, which add to 1");
    cli_check(weighs(1u, 0.5f, 0.5f) && weighs(4u, 0.5f, 0.5f), "the middle column has half of each bone");
    cli_check((s_weights.weight[0][0] > 0.8f) && (s_weights.weight[2][1] > 0.8f) &&
                  near(s_weights.weight[0][0], s_weights.weight[3][1]) &&
                  near(s_weights.weight[5][0], s_weights.weight[2][1]),
              "each end follows its bone, and the two ends match by a half turn of the strip");
    cli_check(begun(s_legs, (unsigned int)(EMBED_SIZEOF(s_legs) - 1u), 1) && bound(1) && whole() &&
                  (s_weights.weight[9][0] > 0.9f) && (s_weights.weight[8][0] > 0.8f) &&
                  (s_weights.weight[3][1] > 0.9f) && (s_weights.weight[4][1] > 0.9f),
              "a leg does not follow the bone of the other leg across the gap");
    cli_check(begun(s_square, (unsigned int)(EMBED_SIZEOF(s_square) - 1u), 0) && bound(0) && whole() &&
                  (s_weights.weight[0][0] > 0.9f) && (s_weights.weight[1][1] > 0.9f) &&
                  (s_weights.weight[2][1] > 0.9f) && (s_weights.weight[3][0] > 0.9f),
              "Auto finds the weights of a clip from its sides");
}

static void direct_checked(void)
{
    static const unsigned long long s_first[REDDO2D_EDIT_VERTEX_WORDS] = {1ULL};
    static const unsigned long long s_middle[REDDO2D_EDIT_VERTEX_WORDS] = {2ULL};
    (void)begun(s_strip, (unsigned int)(EMBED_SIZEOF(s_strip) - 1u), 1);
    (void)bound(1);
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL,
               .vertex_picks = s_middle, .value = 0.8f);
    cli_check(weighs(1u, 0.8f, 0.2f) && weighs(4u, 0.5f, 0.5f), "Direct sets a weight, and the other bone gives way");
    EMBED_CALL(reddo2d_weights.moved, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL,
               .vertex_picks = s_middle, .value = -0.3f);
    cli_check(weighs(1u, 0.5f, 0.5f), "a drag down takes weight, and the other bone gets it");
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL,
               .vertex_picks = s_first, .value = 1.0f);
    EMBED_CALL(reddo2d_weights.moved, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL,
               .vertex_picks = s_first, .value = -0.4f);
    cli_check(weighs(0u, 1.0f, 0.0f), "a bone with the whole weight keeps it, as no other bone can take it");
    s_weights.locked = 2ULL;
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL,
               .vertex_picks = s_middle, .value = 0.9f);
    cli_check(weighs(1u, 0.5f, 0.5f), "a locked bone keeps its weight");
    s_weights.locked = 0ULL;
}

// The soft selection on the weights. The vertex 0 is the selection, and the vertex 1 has the share 0.5
static void soft_weights_checked(void)
{
    static const unsigned long long s_picked[REDDO2D_EDIT_VERTEX_WORDS] = {1ULL};
    static const float s_shares[REDDO2D_EDIT_VERTICES] = {1.0f, 0.5f};
    static const Reddo2dWeightBrush s_replace = {REDDO2D_BRUSH_REPLACE, 0.2f, 1000.0f, 0.0f};
    for (unsigned int vertex = 0u; vertex < s_weights.vertices; vertex += 1u)
    {
        s_weights.weight[vertex][0] = 0.4f;
        s_weights.weight[vertex][1] = 0.6f;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_other, .src = &s_weights, .bytes = EMBED_SIZEOF(s_other));
    EMBED_CALL(reddo2d_weights.moved, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL,
               .vertex_picks = s_picked, .shares_read = s_shares, .value = 0.2f);
    cli_check(weighs(0u, 0.6f, 0.4f) && weighs(1u, 0.5f, 0.5f) && weighs(2u, 0.4f, 0.6f),
              "a drag of Direct changes a near vertex by its share");
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL,
               .vertex_picks = s_picked, .shares_read = s_shares, .value = 0.8f);
    cli_check(weighs(0u, 0.8f, 0.2f) && weighs(1u, 0.65f, 0.35f) && weighs(2u, 0.4f, 0.6f),
              "the slider Weight takes a near vertex to its value by its share");
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_weights, .src = &s_other, .bytes = EMBED_SIZEOF(s_other));
    EMBED_CALL(reddo2d_weights.brushed, Reddo2dWeightsCfg, .weights = &s_weights, .weights_read = &s_other,
               .brush_read = &s_replace, .bone_picks = 1ULL, .vertex_picks = s_picked, .shares_read = s_shares);
    cli_check(weighs(0u, 0.2f, 0.8f) && weighs(1u, 0.3f, 0.7f) && weighs(2u, 0.4f, 0.6f) && whole(),
              "a brush changes a near vertex by its share");
}

static void brush_checked(void)
{
    static const Reddo2dWeightBrush s_add = {REDDO2D_BRUSH_ADD, 0.2f, 4.0f, 0.5f};
    static const Reddo2dWeightBrush s_replace = {REDDO2D_BRUSH_REPLACE, 0.1f, 4.0f, 0.0f};
    (void)begun(s_strip, (unsigned int)(EMBED_SIZEOF(s_strip) - 1u), 1);
    (void)bound(1);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_other, .src = &s_weights, .bytes = EMBED_SIZEOF(s_other));
    for (unsigned int stroke = 0u; stroke < 3u; stroke += 1u)
    {
        EMBED_CALL(reddo2d_weights.brushed, Reddo2dWeightsCfg, .weights = &s_weights, .weights_read = &s_other,
                   .brush_read = &s_add, .bone_picks = 1ULL, .x = 10.0f, .y = 0.0f);
    }
    cli_check(weighs(1u, 0.7f, 0.3f) && weighs(4u, 0.5f, 0.5f) && whole(),
              "a stroke of Add gives its strength once, and nothing at the end of its size");
    EMBED_CALL(reddo2d_weights.brushed, Reddo2dWeightsCfg, .weights = &s_weights, .weights_read = &s_other,
               .brush_read = &s_add, .bone_picks = 2ULL, .x = 10.0f, .y = 7.0f);
    cli_check(weighs(4u, 0.4f, 0.6f), "the feather takes the strength down over its share of the size");
    EMBED_CALL(reddo2d_weights.brushed, Reddo2dWeightsCfg, .weights = &s_weights, .weights_read = &s_other,
               .brush_read = &s_replace, .bone_picks = 1ULL, .x = 10.0f, .y = 0.0f);
    cli_check(weighs(1u, 0.1f, 0.9f), "Replace sets the weight to its strength");
    soft_weights_checked();
}

static void tools_checked(void)
{
    static const unsigned long long s_first[REDDO2D_EDIT_VERTEX_WORDS] = {1ULL};
    static const unsigned long long s_corner[REDDO2D_EDIT_VERTEX_WORDS] = {0x21ULL};
    (void)begun(s_strip, (unsigned int)(EMBED_SIZEOF(s_strip) - 1u), 1);
    (void)bound(1);
    // the left column goes whole to the upper bone
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL,
               .vertex_picks = s_corner, .value = 1.0f);
    EMBED_CALL(reddo2d_weights.smoothed, Reddo2dWeightsCfg, .pose_read = &s_pose, .vertices_read = &s_mesh.set,
               .mesh_read = &s_mesh, .weights = &s_weights, .vertex_picks = s_first);
    cli_check(weighs(0u, 2.5f / 3.0f, 0.5f / 3.0f) && weighs(5u, 1.0f, 0.0f) && weighs(1u, 0.5f, 0.5f),
              "Smooth gives a vertex the mean of its weights and those of its neighbors on the hull");
    const unsigned int seen =
        EMBED_CALL(reddo2d_weights.pruned, Reddo2dWeightsCfg, .pose_read = &s_pose, .weights = &s_weights, .count = 2u,
                   .value = 0.2f, .vertex_picks = s_first, .counts_alone = 1u);
    cli_check((seen == 1u) && weighs(0u, 2.5f / 3.0f, 0.5f / 3.0f), "Prune can count its weights and change none");
    const unsigned int gone = EMBED_CALL(reddo2d_weights.pruned, Reddo2dWeightsCfg, .pose_read = &s_pose,
                                         .weights = &s_weights, .count = 2u, .value = 0.2f, .vertex_picks = s_first);
    cli_check((gone == 1u) && weighs(0u, 1.0f, 0.0f), "Prune takes out a weight below its threshold");
    cli_check((EMBED_CALL(reddo2d_weights.pruned, Reddo2dWeightsCfg, .pose_read = &s_pose, .weights = &s_weights,
                          .count = 1u, .value = 0.0f) != 0u) &&
                  whole() && (weighs(1u, 1.0f, 0.0f) || weighs(1u, 0.0f, 1.0f)),
              "Prune to one bone gives each vertex to its greatest weight");
    cli_check(EMBED_CALL(reddo2d_weights.swapped, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 3ULL) &&
                  weighs(0u, 0.0f, 1.0f) &&
                  !EMBED_CALL(reddo2d_weights.swapped, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL),
              "Swap changes the weights of two bones, and one bone is a refusal");
    EMBED_CALL(reddo2d_weights.ordered, Reddo2dWeightsCfg, .weights = &s_weights, .from = 1u, .to = 0u);
    cli_check((s_weights.bone[0] == 2u) && (s_weights.bone[1] == 1u) && weighs(0u, 1.0f, 0.0f),
              "a bone moves in the list with its weights");
    EMBED_CALL(reddo2d_weights.bound, Reddo2dWeightsCfg, .pose_read = &s_pose, .vertices_read = &s_mesh.set,
               .mesh_read = &s_mesh, .weights = &s_weights, .bones = s_root_bone, .count = 1u, .owner = g_view_owner);
    EMBED_CALL(reddo2d_weights.ordered, Reddo2dWeightsCfg, .weights = &s_weights, .from = 0u, .to = 2u,
               .bone_picks = 3ULL);
    const int moved = (s_weights.bone[0] == 0u) && (s_weights.bone[1] == 2u) && (s_weights.bone[2] == 1u);
    EMBED_CALL(reddo2d_weights.ordered, Reddo2dWeightsCfg, .weights = &s_weights, .from = 2u, .to = 0u,
               .bone_picks = 6ULL);
    cli_check(moved && (s_weights.bone[0] == 2u) && (s_weights.bone[1] == 1u) && (s_weights.bone[2] == 0u) &&
                  weighs(0u, 1.0f, 0.0f),
              "the selected bones move in the list together");
    EMBED_CALL(reddo2d_weights.removed, Reddo2dWeightsCfg, .pose_read = &s_pose, .weights = &s_weights,
               .bone_picks = 4ULL);
    EMBED_CALL(reddo2d_weights.removed, Reddo2dWeightsCfg, .pose_read = &s_pose, .weights = &s_weights,
               .bone_picks = 1ULL);
    cli_check((s_weights.bones == 1u) && (s_weights.bone[0] == 1u) && whole(),
              "the weights of a bone that goes are those of the bones that stay");
}

static void weld_checked(void)
{
    (void)begun(s_strip, (unsigned int)(EMBED_SIZEOF(s_strip) - 1u), 1);
    (void)bound(1);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_other, .src = &s_weights, .bytes = EMBED_SIZEOF(s_other));
    // the vertex 0 leaves the corner of the other strip, and goes between its first two columns
    s_weights.world[0] = 5.0f;
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL, .value = 0.25f);
    const unsigned int over =
        EMBED_CALL(reddo2d_weights.welded, Reddo2dWeightsCfg, .pose_read = &s_pose, .mesh_read = &s_mesh,
                   .weights = &s_weights, .weights_read = &s_other, .options = REDDO2D_WELD_OVERLAPPING);
    cli_check((over == 5u) && weighs(0u, 0.25f, 0.75f) && weighs(1u, 0.5f, 0.5f),
              "Weld with Overlapping takes the weights of the vertices that lie on one another");
    const unsigned int all =
        EMBED_CALL(reddo2d_weights.welded, Reddo2dWeightsCfg, .pose_read = &s_pose, .mesh_read = &s_mesh,
                   .weights = &s_weights, .weights_read = &s_other, .options = REDDO2D_WELD_ALL);
    const float middle = 0.5f * (s_other.weight[0][0] + 0.5f);
    cli_check((all == 6u) && weighs(0u, middle, 1.0f - middle),
              "Weld with All takes the weights at the place in the other mesh");
}

static void paste_checked(void)
{
    static const unsigned long long s_left[REDDO2D_EDIT_VERTEX_WORDS] = {0x21ULL};
    static const unsigned long long s_right[REDDO2D_EDIT_VERTEX_WORDS] = {0xCULL};
    static const unsigned long long s_one[REDDO2D_EDIT_VERTEX_WORDS] = {2ULL};
    (void)begun(s_strip, (unsigned int)(EMBED_SIZEOF(s_strip) - 1u), 1);
    (void)bound(1);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_other, .src = &s_weights, .bytes = EMBED_SIZEOF(s_other));
    cli_check(EMBED_CALL(reddo2d_weights.pasted, Reddo2dWeightsCfg, .pose_read = &s_pose, .weights = &s_weights,
                         .weights_read = &s_other, .picks_read = s_left, .vertex_picks = s_right) &&
                  near(s_weights.weight[2][0], s_other.weight[0][0]) &&
                  near(s_weights.weight[3][0], s_other.weight[5][0]) && whole(),
              "a paste gives the copied weights to as many vertices, in their order");
    cli_check(!EMBED_CALL(reddo2d_weights.pasted, Reddo2dWeightsCfg, .pose_read = &s_pose, .weights = &s_weights,
                          .weights_read = &s_other, .picks_read = s_left, .vertex_picks = s_one),
              "a paste onto another count of vertices is a refusal");
    // the strip has no bones, and the paste binds it to those of the copy
    (void)begun(s_strip, (unsigned int)(EMBED_SIZEOF(s_strip) - 1u), 1);
    cli_check(EMBED_CALL(reddo2d_weights.pasted, Reddo2dWeightsCfg, .pose_read = &s_pose, .weights = &s_weights,
                         .weights_read = &s_other, .picks_read = s_left, .vertex_picks = s_left) &&
                  (s_weights.bones == 2u) && near(s_weights.weight[0][0], s_other.weight[0][0]) &&
                  near(s_weights.place[2][1][0], s_other.place[2][1][0]) && weighs(2u, 0.0f, 1.0f) && whole(),
              "a paste binds the attachment to the bones of the copy");
}

// 1 where the vertex `vertex` of the made vertices stands at `x`, `y`
static int stands(unsigned int vertex, float x, float y)
{
    return near(s_made.world[2u * vertex], x) && near(s_made.world[(2u * vertex) + 1u], y);
}

static int put(void)
{
    return EMBED_CALL(reddo2d_weights.put, Reddo2dWeightsCfg, .pose_read = &s_pose, .vertices_read = &s_mesh.set,
                      .weights_read = &s_weights, .vertices_out = &s_made);
}

static void binding_checked(void)
{
    static const unsigned long long s_right[REDDO2D_EDIT_VERTEX_WORDS] = {4ULL};
    (void)begun(s_strip, (unsigned int)(EMBED_SIZEOF(s_strip) - 1u), 1);
    (void)bound(1);
    cli_check(put() && (s_made.weighted == 1u) && (s_made.vertices == 6u) && stands(0u, 0.0f, 0.0f) &&
                  stands(2u, 20.0f, 0.0f) && stands(4u, 10.0f, 4.0f),
              "the bind moves no vertex");
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_other, .src = &s_weights, .bytes = EMBED_SIZEOF(s_other));
    (void)EMBED_CALL(reddo2d_weights.taken, Reddo2dWeightsCfg, .pose_read = &s_pose, .vertices_read = &s_made,
                     .weights = &s_weights);
    cli_check((s_weights.bones == 2u) && near(s_weights.weight[0][0], s_other.weight[0][0]) &&
                  near(s_weights.place[2][1][0], s_other.place[2][1][0]),
              "the vertices give their weights and their places back");
    // the lower bone turns by 90 degrees about 10, 2 after the bind
    s_pose.bones[2].local.rotation = 90.0f;
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 2ULL,
               .vertex_picks = s_right, .value = 1.0f);
    cli_check(put() && stands(2u, 12.0f, 12.0f), "a vertex keeps its place on the axes of its bone");
    s_weights.world[4] = 12.0f;
    s_weights.world[5] = 12.0f;
    EMBED_CALL(reddo2d_weights.updated, Reddo2dWeightsCfg, .pose_read = &s_pose, .weights = &s_weights);
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL,
               .vertex_picks = s_right, .value = 1.0f);
    cli_check(put() && stands(2u, 12.0f, 12.0f), "after Update, a change of the weights moves no vertex");
    EMBED_CALL(reddo2d_weights.removed, Reddo2dWeightsCfg, .pose_read = &s_pose, .weights = &s_weights,
               .bone_picks = 3ULL);
    cli_check(put() && (s_made.weighted == 0u) && (s_made.numbers == 12u) && stands(2u, 12.0f, 12.0f) &&
                  near(s_made.number[4], 12.0f),
              "with no bone left, the vertices have no weights and stay in their places");
}

// the strip with a key that moves its vertex 2 up, and a bone that no vertex has a weight on
static const char s_keyed[] = "skeleton strip\n"
                              "bone root\n"
                              "bone root.upper y 2 length 10\n"
                              "bone root.upper.lower x 10 length 10 rotation 90\n"
                              "bone root.far x 30\n"
                              "slot root.skin attachment skin\n"
                              "skin default\n"
                              "attachment root.skin.skin mesh hull 6 width 20 height 4\n"
                              "uvs 0 0 0.5 0 1 0 1 1 0.5 1 0 1\n"
                              "triangles 0 1 5 1 4 5 1 2 4 2 3 4\n"
                              "vertices 0 0 10 0 20 0 20 4 10 4 0 4\n"
                              "end\n"
                              "end\n"
                              "animation wave\n"
                              "time 0\n"
                              "root.skin.deform(skin offset 4)\n"
                              "vertices 0 5\n"
                              "end\n";
#define CHECK_TEXT 8192u
static char s_text[CHECK_TEXT];
static unsigned int s_length;
static Reddo2dEditMesh s_mesh_made;

static unsigned int length_of(const char *text)
{
    // a text of the check is under CHECK_TEXT
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
}

// the byte of the line `line` of the text of the check from 1, or its length for 0
static unsigned int line_byte(unsigned int line)
{
    unsigned int at = 0u;
    for (unsigned int passed = 1u; (line != 0u) && (passed < line) && (at < s_length); passed += 1u)
    {
        at = statement_line(s_text, s_length, at).next;
    }
    return (line != 0u) ? at : s_length;
}

// the weights of the check in the text, and the text read again: 1 where each goes
static int written(void)
{
    static char s_change[CHECK_TEXT];
    static char s_whole[CHECK_TEXT];
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    VerbaLinea out = mmgr_line_over(s_change, EMBED_SIZEOF(s_change));
    if (!EMBED_CALL(reddo2d_weights.put, Reddo2dWeightsCfg, .pose_read = &s_pose, .vertices_read = &s_mesh.set,
                    .mesh_read = &s_mesh, .weights_read = &s_weights, .mesh_out = &s_mesh_made) ||
        !EMBED_CALL(reddo2d_edit_mesh.written, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .pose_read = &s_pose,
                    .text = s_text, .length = s_length, .attachment = 0u, .mesh_read = &s_mesh_made,
                    .mesh_from_read = &s_mesh, .image_width = 20.0f, .image_height = 4.0f, .out = &out,
                    .places_out = places, .lines_out = &line, .owner = g_view_owner))
    {
        return 0;
    }
    const unsigned int to = line_byte(places[1]);
    VerbaLinea all = mmgr_line_over(s_whole, EMBED_SIZEOF(s_whole));
    (void)mmgr_line_put_n(&all, s_text, line_byte(places[0]));
    (void)mmgr_line_put_n(&all, s_change, out.at);
    (void)mmgr_line_put_n(&all, s_text + to, (embed_word)s_length - to);
    (void)mmgr_line_finish(&all);
    pieces_carried(reddo2d_edit_mesh.written,
                   &(Reddo2dEditCfg){.skeleton_read = &s_skeleton,
                                     .pose_read = &s_pose,
                                     .text = s_text,
                                     .length = s_length,
                                     .attachment = 0u,
                                     .mesh_read = &s_mesh_made,
                                     .mesh_from_read = &s_mesh,
                                     .image_width = 20.0f,
                                     .image_height = 4.0f,
                                     .owner = g_view_owner},
                   s_whole);
    s_length = length_of(s_whole);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = s_whole, .bytes = (embed_word)s_length + 1u);
    return begun(s_text, s_length, 1);
}

// 1 where the text of the check holds the terminated `part`
static int said(const char *part)
{
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_text, .cap = s_length, .other = part,
                      .other_len = length_of(part)) != EMBED_NULL;
}

static void text_checked(void)
{
    static const unsigned int s_bones[3] = {2u, 1u, 3u};
    static const unsigned long long s_right[REDDO2D_EDIT_VERTEX_WORDS] = {4ULL};
    s_length = length_of(s_keyed);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = s_keyed, .bytes = EMBED_SIZEOF(s_keyed));
    int ready = begun(s_text, s_length, 1);
    ready = ready && EMBED_CALL(reddo2d_weights.bound, Reddo2dWeightsCfg, .pose_read = &s_pose,
                                .vertices_read = &s_mesh.set, .mesh_read = &s_mesh, .weights = &s_weights,
                                .bones = s_bones, .count = 2u, .owner = g_view_owner);
    // a later bone starts with no weight
    ready = ready && EMBED_CALL(reddo2d_weights.bound, Reddo2dWeightsCfg, .pose_read = &s_pose,
                                .vertices_read = &s_mesh.set, .mesh_read = &s_mesh, .weights = &s_weights,
                                .bones = s_bones, .count = 3u, .owner = g_view_owner);
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = &s_weights, .bone_picks = 1ULL,
               .vertex_picks = s_right, .value = 1.0f);
    cli_check(ready && (s_weights.bones == 3u) && near(s_weights.weight[2][2], 0.0f) && written(),
              "the weights go into the text, and it reads again");
    cli_check((s_weights.bones == 3u) && (s_weights.bone[0] == 2u) && (s_weights.bone[1] == 1u) &&
                  (s_weights.bone[2] == 3u) &&
                  said("bind root.upper.lower 0 -1 1 0 10 2\nbind root.upper 1 0 0 1 0 2\n") &&
                  said("bind root.far 1 0 0 1 30 0\n"),
              "the text keeps the order of the bones list, and a bone with no weight");
    cli_check(near(s_weights.place[2][2][0], -10.0f) && near(s_weights.place[2][2][1], 0.0f) &&
                  near(s_weights.place[2][1][0], 20.0f) && near(s_weights.place[2][1][1], -2.0f),
              "a weight of 0 takes its place back from the bind");
    // the lower bone has the axis x down, and the 5 down of the key is 5 along it
    cli_check(said("root.skin.deform(skin offset") && said("vertices 5"),
              "a deform key goes onto the bones of the bind");
    // the first bone of the list is on top, and its triangles come last
    cli_check((s_mesh.triangles == 4u) && (s_mesh.triangle[11] != 5u) && (s_mesh.triangle[0] == 0u),
              "the triangles go in the order of the bones list");
    s_pose.bones[3].local.x = 40.0f;
    EMBED_CALL(reddo2d_weights.removed, Reddo2dWeightsCfg, .pose_read = &s_pose, .weights = &s_weights,
               .bone_picks = 7ULL);
    cli_check(written() && (s_weights.bones == 0u) && !said("bind") && said("deform(skin offset 5)\nvertices 5\n") &&
                  said("vertices 0 0 10 0 20 0 20 4\nvertices 10 4 0 4\n"),
              "Remove of each bone gives the text its vertices and its key back");
}

// What the Weights tool finds in a table of four vertices and two bones, with no pose and no editor
static void tool_checked(void)
{
    static const float s_shares[4][2] = {{1.0f, 0.0f}, {0.75f, 0.25f}, {0.25f, 0.75f}, {0.0f, 1.0f}};
    s_weights.bones = 2u;
    s_weights.bone[0] = 4u;
    s_weights.bone[1] = 7u;
    s_weights.vertices = 4u;
    for (unsigned int vertex = 0u; vertex < 4u; vertex += 1u)
    {
        s_weights.weight[vertex][0] = s_shares[vertex][0];
        s_weights.weight[vertex][1] = s_shares[vertex][1];
    }
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    EMBED_CALL(reddo2d_weights_tool.boned, Reddo2dWeightsToolCfg, .weights_read = &s_weights, .bone_picks = 2ULL,
               .picks_out = picks);
    cli_check(picks[0] == 14ULL, "the vertices of a bone are those with a weight on it");
    picks[0] = 6ULL;
    const float first = EMBED_CALL(reddo2d_weights_tool.weighed, Reddo2dWeightsToolCfg, .weights_read = &s_weights,
                                   .bone_picks = 2ULL, .vertex_picks = picks);
    const float greatest = EMBED_CALL(reddo2d_weights_tool.weighed, Reddo2dWeightsToolCfg, .weights_read = &s_weights,
                                      .bone_picks = 2ULL, .vertex_picks = picks, .greatest = 1u);
    cli_check((first == 0.25f) && (greatest == 0.75f),
              "the weight of a selection is that of its first vertex, or the greatest one");
    const Reddo2dWeightsRow held = EMBED_CALL(reddo2d_weights_tool.row, Reddo2dWeightsToolCfg,
                                              .weights_read = &s_weights, .bone = 0u, .vertex_picks = picks);
    const Reddo2dWeightsRow all =
        EMBED_CALL(reddo2d_weights_tool.row, Reddo2dWeightsToolCfg, .weights_read = &s_weights, .bone = 0u);
    cli_check((held.weight == 0.75f) && (held.mixed == 1u) && (held.weighs == 1u) && (all.has == 1u) &&
                  (all.weighs == 0u),
              "a row has the first weight and says that the others differ, and gives none with no selection");
    s_other.bones = 3u;
    s_other.bone[0] = 7u;
    s_other.bone[1] = 9u;
    s_other.bone[2] = 4u;
    unsigned char places[REDDO2D_BOUND_BONES] = {0u};
    const unsigned long long both =
        EMBED_CALL(reddo2d_weights_tool.matched, Reddo2dWeightsToolCfg, .weights_read = &s_weights,
                   .other_read = &s_other, .places_out = places);
    cli_check((both == 3ULL) && (places[0] == 2u) && (places[1] == 0u) && (places[2] == 1u),
              "a bone of another table has its place in the list, and a bone out of the list has none");
    cli_check(EMBED_CALL(reddo2d_weights_tool.placed, Reddo2dWeightsToolCfg, .bone_picks = 1ULL, .places_read = places,
                         .count = 3u) == 4ULL,
              "a selected bone of the list gives the bit of the same bone in the other table");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    automatic_checked();
    direct_checked();
    brush_checked();
    tools_checked();
    weld_checked();
    paste_checked();
    binding_checked();
    text_checked();
    // the place of the pose changes nothing in the text
    s_place = 8.0f;
    text_checked();
    s_place = 0.0f;
    tool_checked();
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no change needs a read of the whole text");
    return cli_on_check();
}
