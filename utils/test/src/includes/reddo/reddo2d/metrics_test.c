// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// metrics_test.c: the check of the numbers of the Metrics view. A skeleton has an ik, a clip in the form of an L, a
// square and a mesh with weights. The matrix of a bone that the ik moves counts again, and so does each bone under it.
//
// The clip goes into two convex polygons, and it cuts the two triangles of the square. The animation has a timeline for
// each property of a record. The keys of the draw order at one time are one key
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/metrics.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double, and the vertices of its outlines
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_VERTICES 64u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

static const char s_text[] = "skeleton metrics\n"
                             "event step\n"
                             "bone root\n"
                             "bone root.arm length 4\n"
                             "bone root.arm.hand x 4\n"
                             "bone root.goal x 10\n"
                             "slot root.mask attachment cut\n"
                             "slot root.body attachment square\n"
                             "slot root.net attachment net\n"
                             "slot root.empty\n"
                             "ik root.point bones root.arm target root.goal\n"
                             "skin default\n"
                             "attachment root.mask.cut clipping\n"
                             "vertices -8 -8 8 -8 8 0 0 0 0 8 -8 8\n"
                             "end\n"
                             "attachment root.body.square region path face width 8 height 8\n"
                             "attachment root.net.net mesh width 2 height 2 hull 3\n"
                             "uvs 0 0 1 0 0 1\n"
                             "triangles 0 1 2\n"
                             "vertices 2 root 2 -4 0.5 root.goal -8 -4 0.5\n"
                             "vertices 1 root 4 -4 1\n"
                             "vertices 1 root 2 -2 1\n"
                             "end\n"
                             "end\n"
                             "skin other\n"
                             "attachment root.body.square region path face width 4 height 4\n"
                             "end\n"
                             "animation wave\n"
                             "time 0\n"
                             "root.arm.rotate(deg 0) curve bezier 0.2 0 0.3 90\n"
                             "root.arm.translate(px 0 0) curve bezier 0.2 0 0.3 1 0.2 0 0.3 1\n"
                             "event step\n"
                             "time 1\n"
                             "root.arm.rotate(deg 90)\n"
                             "root.arm.translate(px 1 1)\n"
                             "root.body.draworder(1)\n"
                             "root.net.draworder(-1)\n"
                             "root.net.deform(net offset 0)\n"
                             "vertices 1 0\n"
                             "event step\n"
                             "end\n";

// The text of the check read into its skeleton, then its setup pose put in the world. The answer is the answer of the
// read
static unsigned int posed(void)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    // the text of the check is a few thousand bytes
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u);
    const unsigned int counted = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text,
                                            .length = length, .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    const unsigned int answer = EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                                           .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose,
                   .skin = REDDO2D_NONE);
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    }
    return answer;
}

static void numbers_checked(void)
{
    cli_check(posed() == REDDO2D_READ, "the skeleton of the metrics reads");
    static Reddo2dBakeOutline outlines[REDDO2D_SLOTS];
    float places[2u * CHECK_VERTICES];
    unsigned int count = 0u;
    const unsigned int room =
        EMBED_CALL(reddo2d_bake.outline_room, Reddo2dBakeCfg, .skeleton_read = &s_skeleton, .count_out = &count);
    if (room > CHECK_VERTICES)
    {
        cli_check(0, "the outlines of the check fit their room");
        return;
    }
    EMBED_CALL(reddo2d_bake.outlined, Reddo2dBakeCfg, .skeleton_read = &s_skeleton, .pose_read = &s_pose, .scale = 1u,
               .outlines_out = outlines, .places_out = places);
    unsigned int counts[REDDO2D_METRICS_COUNT];
    unsigned int picked[REDDO2D_METRICS_COUNT];
    // the mesh stands in the third `slot`
    const unsigned long long slots[REDDO2D_SLOTS / 64u] = {1ULL << 2u};
    const Reddo2dMetricsCfg asked = {.skeleton_read = &s_skeleton,
                                     .pose_read = &s_pose,
                                     .outlines_read = outlines,
                                     .outlines = count,
                                     .places_read = places,
                                     .animation = 0u,
                                     .slots_read = slots,
                                     .owner = g_view_owner,
                                     .counts_out = counts,
                                     .picked_out = picked};
    cli_check(reddo2d_metrics.counted(&asked) == 1, "the metrics of a pose count");
    cli_check((counts[REDDO2D_METRICS_BONES] == 4u) && (counts[REDDO2D_METRICS_CONSTRAINTS] == 1u) &&
                  (counts[REDDO2D_METRICS_SLOTS] == 4u),
              "the bones, the constraints and the slots of the skeleton count");
    cli_check(counts[REDDO2D_METRICS_BONE_TRANSFORMS] == 6u,
              "the bone of an ik and the bone under it take a transform again");
    cli_check((counts[REDDO2D_METRICS_TOTAL] == 4u) && (counts[REDDO2D_METRICS_VISIBLE] == 3u),
              "the attachments of each skin count, and those on show");
    cli_check((counts[REDDO2D_METRICS_VERTICES] == 13u) && (counts[REDDO2D_METRICS_VERTEX_TRANSFORMS] == 14u) &&
                  (counts[REDDO2D_METRICS_TRIANGLES] == 3u),
              "a vertex takes a transform for each of its bones, and a region is two triangles");
    cli_check(counts[REDDO2D_METRICS_AREA] == 66u, "the area is that of the square and of the mesh");
    cli_check((counts[REDDO2D_METRICS_CLIPPING_POLYGONS] == 2u) && (counts[REDDO2D_METRICS_CLIPPED_TRIANGLES] == 2u),
              "an L is two convex polygons, and it cuts the square and not the mesh inside it");
    cli_check((picked[REDDO2D_METRICS_VISIBLE] == 1u) && (picked[REDDO2D_METRICS_VERTICES] == 3u) &&
                  (picked[REDDO2D_METRICS_VERTEX_TRANSFORMS] == 4u) && (picked[REDDO2D_METRICS_TRIANGLES] == 1u) &&
                  (picked[REDDO2D_METRICS_AREA] == 2u),
              "the picked slots have numbers of their own");
    cli_check((counts[REDDO2D_METRICS_TIMELINES] == 5u) && (counts[REDDO2D_METRICS_KEYS] == 8u),
              "each property has a timeline, and the draw order has one key at a time");
    cli_check((counts[REDDO2D_METRICS_BEZIERS] == 3u) && (counts[REDDO2D_METRICS_DEFORM_VERTICES] == 3u),
              "a bezier counts for each value of its key, and a deform has the vertices of its mesh");
}

// the parts of the polygon of `vertices` vertices at `places`
static unsigned int parts_of(const float *places, unsigned int vertices)
{
    static Reddo2dMetricsClip clip;
    metrics_clip_parted(&clip, places, vertices);
    return clip.parts;
}

static void clips_checked(void)
{
    static const float square[8] = {0.0f, 0.0f, 4.0f, 0.0f, 4.0f, 4.0f, 0.0f, 4.0f};
    static const float turned[8] = {0.0f, 4.0f, 4.0f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f};
    static const float arrow[8] = {0.0f, 0.0f, 4.0f, 2.0f, 0.0f, 4.0f, 1.0f, 2.0f};
    // a plus has four corners that turn the other way
    static const float plus[24] = {1.0f, 0.0f, 2.0f, 0.0f, 2.0f, 1.0f, 3.0f, 1.0f, 3.0f, 2.0f, 2.0f, 2.0f,
                                   2.0f, 3.0f, 1.0f, 3.0f, 1.0f, 2.0f, 0.0f, 2.0f, 0.0f, 1.0f, 1.0f, 1.0f};
    cli_check((parts_of(square, 4u) == 1u) && (parts_of(turned, 4u) == 1u),
              "a convex clip is one polygon, whichever way its vertices go");
    cli_check(parts_of(arrow, 4u) == 2u, "a clip in the form of an arrow is two polygons");
    const unsigned int parts = parts_of(plus, 12u);
    cli_check((parts >= 3u) && (parts <= 5u), "a clip in the form of a plus is from three to five polygons");
    cli_check(parts_of(square, 2u) == 0u, "two vertices are no polygon");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    numbers_checked();
    clips_checked();
    return cli_on_check();
}
