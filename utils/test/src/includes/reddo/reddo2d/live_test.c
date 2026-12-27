// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// live_test.c: the check of the live limbs. A skeleton of strokes alone plays live, and a skeleton with a fill does
// not. The count gives a capsule for each line and each dot, and REDDO2D_LIVE_STEPS for each curve.
//
// The live bake paints no frame. Each capsule holds its ends in the units of its bone, through the place of its
// attachment. Each frame holds the matrix of each bone from the root, its pen, its light and the draw order. Each
// region holds the place of its frame
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/bake.h"
#include "../../../ui/cli/cli_check.h"
#include "memoria_operor/memoria_operor.h"

// the cell of the tables of the skeleton, and of the live limbs, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_LIVE_DOUBLES 1024u
// the regions of the atlas of the check
#define CHECK_REGIONS 8u
// the pages of the atlas of the check at most
#define CHECK_ATLAS_PAGES 4u

static double s_cell[CHECK_CELL_DOUBLES];
static double s_live_cell[CHECK_LIVE_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static Reddo2dAtlasPage s_atlas_pages[CHECK_ATLAS_PAGES];
static Reddo2dAtlas s_atlas;
static Reddo2dLive s_live;
static unsigned int s_page_width;

// An arm of a red line turns a quarter in a second. A head is a green dot at half alpha with a blue curve
static const char s_stick[] = "skeleton stick\n"
                              "x -16\n"
                              "y -16\n"
                              "size 32 32\n"
                              "fps 2\n"
                              "bone root\n"
                              "bone root.arm\n"
                              "bone root.target x 20\n"
                              "slot root.arm.art attachment limb\n"
                              "slot root.head attachment ball\n"
                              "ik root.arm.ik bones root.arm target root.target mix 0 softness 2 bendPositive false\n"
                              "skin default\n"
                              "attachment root.arm.art.limb region x 1\n"
                              "line 0 0 10 0 color ff0000ff stroke 2\n"
                              "end\n"
                              "attachment root.head.ball region\n"
                              "dot 0 -6 color 00ff0080 stroke 4\n"
                              "quad 0 0 4 4 8 0 color 0000ffff stroke 1\n"
                              "end\n"
                              "end\n"
                              "animation swing\n"
                              "time 0\n"
                              "root.arm.rotate(deg 0)\n"
                              "time 1\n"
                              "root.arm.rotate(deg 90)\n"
                              "end\n";

// the arm of `s_stick` with a filled square as its head
static const char s_filled[] = "skeleton filled\n"
                               "x -16\n"
                               "y -16\n"
                               "size 32 32\n"
                               "fps 2\n"
                               "bone root\n"
                               "slot root.head attachment box\n"
                               "skin default\n"
                               "attachment root.head.box region\n"
                               "rect -4 -4 8 8 color ff0000ff\n"
                               "end\n"
                               "end\n"
                               "animation still\n"
                               "time 0\n"
                               "end\n";

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the text read into the skeleton of the check. The answer is the answer of the read
static unsigned int read_of(const char *text)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    const unsigned int counted = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text,
                                            .length = length_of(text), .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length_of(text),
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
}

// the width of the page that the bake gives
static void page_kept(void *context, unsigned int page, const Raster *raster)
{
    (void)context;
    (void)page;
    s_page_width = raster->width;
}

// whether `value` is `expected` give or take 2 in 16.16
static int near(embed_i32 value, embed_i32 expected)
{
    return (value >= (expected - 2)) && (value <= (expected + 2));
}

static void counted_checked(void)
{
    unsigned int capsules = 0u;
    cli_check(read_of(s_filled) == REDDO2D_READ, "the skeleton with a fill reads");
    cli_check(
        EMBED_CALL(reddo2d_live.counted, Reddo2dLiveCfg, .skeleton_read = &s_skeleton, .capsules_out = &capsules) == 0u,
        "a skeleton with a fill does not play live");
    cli_check(read_of(s_stick) == REDDO2D_READ, "the skeleton of strokes reads");
    cli_check((EMBED_CALL(reddo2d_live.counted, Reddo2dLiveCfg, .skeleton_read = &s_skeleton,
                          .capsules_out = &capsules) == 1u) &&
                  (capsules == (2u + REDDO2D_LIVE_STEPS)),
              "a skeleton of strokes plays live, with a capsule for a line and a dot, and a run for a curve");
}

static void baked_checked(void)
{
    const unsigned int frames = EMBED_CALL(reddo2d_bake.frames, Reddo2dBakeCfg, .skeleton_read = &s_skeleton);
    const unsigned long long bytes = EMBED_CALL(reddo2d_live.bytes, Reddo2dLiveCfg, .capsules = 2u + REDDO2D_LIVE_STEPS,
                                                .frames = frames, .slots = s_skeleton.count.slots);
    cli_check(bytes <= EMBED_SIZEOF(s_live_cell), "the tables of the live limbs fit the cell of the check");
    EMBED_CALL(reddo2d_live.laid, Reddo2dLiveCfg, .capsules = 2u + REDDO2D_LIVE_STEPS, .frames = frames,
               .slots = s_skeleton.count.slots, .live = &s_live, .cell = s_live_cell);
    s_atlas = (Reddo2dAtlas){
        .pages = s_atlas_pages, .pages_room = CHECK_ATLAS_PAGES, .regions = s_regions, .regions_room = CHECK_REGIONS};
    unsigned int refused = 0u;
    cli_check(EMBED_CALL(reddo2d_bake.baked, Reddo2dBakeCfg, .skeleton_read = &s_skeleton, .skin = REDDO2D_NONE,
                         .page_side = 64u, .atlas = &s_atlas, .page_put = page_kept, .owner = g_view_owner,
                         .refused_out = &refused, .live = &s_live) == REDDO2D_READ,
              "the skeleton bakes live");
    cli_check((s_atlas.regions_count == 2u) && (s_regions[0].width == 1u) && (s_page_width <= 4u),
              "the live bake paints no frame, and its page is a clear pixel");
    cli_check((s_regions[0].frame == 0u) && (s_regions[1].frame == 1u) && (s_regions[0].pivot_x == 16),
              "each region holds the place of its frame and the root of the frame");
    const Reddo2dLiveCapsule *const limb = &s_live.capsules[0];
    cli_check((limb->x0 == (1 << 16)) && (limb->y0 == 0) && (limb->x1 == (11 << 16)) && (limb->radius == (1 << 16)) &&
                  (limb->color == 0xffff0000u),
              "a line goes through the place of its attachment, with half its stroke as its radius");
    const Reddo2dLiveCapsule *const dot = &s_live.capsules[1];
    cli_check((dot->x0 == dot->x1) && (dot->y0 == -(6 << 16)) && (dot->radius == (2 << 16)) &&
                  (dot->color == 0x80008000u),
              "a dot is a capsule of no length, its color multiplied by its alpha");
    const Reddo2dLiveCapsule *const curve = &s_live.capsules[2];
    cli_check((curve->x0 == 0) && (curve->y0 == 0) && (curve[REDDO2D_LIVE_STEPS - 1u].x1 == (8 << 16)) &&
                  (curve[REDDO2D_LIVE_STEPS - 1u].y1 == 0) && (curve[3].x1 == (4 << 16)) && (curve[3].y1 == (2 << 16)),
              "a curve goes in even steps of its time from its first point to its last");
}

static void joints_checked(void)
{
    const Reddo2dLiveJoint *const first = &s_live.joints[0];
    const Reddo2dLiveJoint *const second = &s_live.joints[s_live.slots];
    cli_check((first[0].first == 0u) && (first[0].count == 1u) && (first[1].first == 1u) &&
                  (first[1].count == (1u + REDDO2D_LIVE_STEPS)),
              "each joint names the capsules of its attachment");
    cli_check((first[0].matrix[0] == 65536) && (first[0].matrix[1] == 0) && (first[0].matrix[4] == 0) &&
                  (first[0].matrix[5] == 0) && (first[0].pen == 65536) && (first[0].light == 0xffffffffu),
              "the joint of the first frame is the bone at the root, with a whole pen and a white light");
    cli_check(near(second[0].matrix[0], 46341) && (second[0].matrix[0] == second[0].matrix[3]) &&
                  (second[0].matrix[1] == -second[0].matrix[2]) && near(second[0].pen, 65536),
              "the joint of the second frame turns an eighth, and its pen stays whole");
    cli_check((s_live.order[0] == 0u) && (s_live.order[1] == 1u),
              "the order of a frame is the draw order of its slots");
}

// The rig of `s_stick`. The root is the first point, and the arm at the origin of the root shares it. The head and the
// arm each end in a point at the far end of their capsules. The curve ends at 8 across, and the line at 11
static void rig_checked(void)
{
    const Reddo2dLiveRig *const rig = s_live.rig;
    cli_check((rig->points == 3u) && (rig->parent[0] == REDDO2D_LIVE_NO_POINT) && (rig->parent[1] == 0u) &&
                  (rig->parent[2] == 0u) && (rig->local[1][0] == (8 << 16)) && (rig->local[2][0] == (11 << 16)),
              "the rig has the root and an end for the head and for the arm");
    cli_check((s_live.bodies[0].origin == 0u) && (s_live.bodies[0].tip == 2u) && (s_live.bodies[1].origin == 0u) &&
                  (s_live.bodies[1].tip == 1u),
              "the body of each slot goes from the root to the end of its bone");
    const embed_i32 *const second = &s_live.targets[REDDO2D_LIVE_POINTS * 2u];
    cli_check((s_live.targets[4] == (11 << 16)) && (s_live.targets[5] == 0) && near(s_live.rests[2], 11 << 16) &&
                  near(second[4], 509750) && near(second[4], (second[5] < 0) ? -second[5] : second[5]) &&
                  near(s_live.rests[REDDO2D_LIVE_POINTS + 2u], 11 << 16),
              "the end of the arm turns an eighth in the second frame, and its link keeps 11 units");
    const Reddo2dLiveReach *const reach = &rig->reach[0];
    const int named = EMBED_CALL(memor.cmp, MemoriaCfg, .src = reach->bone, .other = "root.target", .bytes = 12u) == 0;
    cli_check((rig->reaches == 1u) && named && (reach->root == 0u) && (reach->joint == REDDO2D_LIVE_NO_POINT) &&
                  (reach->end == 2u) && (reach->softness == (2 << 16)) && (reach->bend == -1),
              "the ik of the arm is a reach of one bone from the root to the end of the arm, toward root.target");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    counted_checked();
    baked_checked();
    joints_checked();
    rig_checked();
    return cli_on_check();
}
