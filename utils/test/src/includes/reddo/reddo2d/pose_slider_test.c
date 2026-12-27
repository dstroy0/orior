// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_slider_test.c: the check of the slider constraints. A slider at a time poses the bones as its animation does at
// that time, and its mix goes a share of the way. An additive slider adds the change of the keys to the pose. A slider
// with a bone takes its time from a property of the bone. With Loop the time goes round, and else it ends at the last
// key. A second world of the same pose gives the same pose
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/constraint_order.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// The places of the bones of the check: the arm turns, the hand is 10 units along it, and the knob drives a slider
#define CHECK_ARM 1u
#define CHECK_HAND 2u
#define CHECK_KNOB 3u

// The text of a check: the bones, the statement of its sliders, and the animations. The animation swing turns the arm a
// quarter turn in a second. It takes the hand to twice its scale, and the red out of the `slot`. The animation raise
// turns the arm by 30 degrees. The animation drive keys the time and the mix of the slider
#define CHECK_TEXT(sliders_)                                                                                           \
    "skeleton slid\n"                                                                                                  \
    "bone root\n"                                                                                                      \
    "bone root.arm rotation 10\n"                                                                                      \
    "bone root.arm.hand x 10\n"                                                                                        \
    "bone root.knob x 5 y 2 rotation 90\n"                                                                             \
    "slot root.arm.sleeve\n" sliders_ "animation swing\n"                                                              \
    "time 0\n"                                                                                                         \
    "root.arm.rotate(deg 0)\n"                                                                                         \
    "root.arm.hand.scale(1 1)\n"                                                                                       \
    "root.arm.sleeve.rgba(ffffffff)\n"                                                                                 \
    "time 1\n"                                                                                                         \
    "root.arm.rotate(deg 90)\n"                                                                                        \
    "root.arm.hand.scale(2 1)\n"                                                                                       \
    "root.arm.sleeve.rgba(00ffffff)\n"                                                                                 \
    "end\n"                                                                                                            \
    "animation raise\n"                                                                                                \
    "time 0\n"                                                                                                         \
    "root.arm.rotate(deg 30)\n"                                                                                        \
    "end\n"

// a text whose animation drive keys the slider `turner`
#define CHECK_DRIVEN(sliders_)                                                                                         \
    CHECK_TEXT(sliders_)                                                                                               \
    "animation drive\n"                                                                                                \
    "time 0\n"                                                                                                         \
    "turner.time(0)\n"                                                                                                 \
    "turner.mix(1)\n"                                                                                                  \
    "time 1\n"                                                                                                         \
    "turner.time(1)\n"                                                                                                 \
    "turner.mix(0.5)\n"                                                                                                \
    "end\n"

// The text `text` read into the skeleton. The answer is the answer of the read
static unsigned int read_of(const char *text)
{
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    const unsigned int counted =
        EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length, .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
}

static int near(float value, float other)
{
    return arith_abs_f32(value - other) < 0.001f;
}

// the animation `name` at the time `time` on the setup pose, then the world. An empty name puts no animation
static void posed_at(const char *name, double time)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = REDDO2D_NONE);
    if (name[0] != '\0')
    {
        const unsigned int place =
            EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = REDDO2D_SKELETON_INDEX(place),
                   .time = time);
    }
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
}

// whether the arm stands at the turn `degrees`, with the hand 10 units along it in the world
static int turned(float degrees)
{
    const float turn = degrees * (float)(ARITH_PI / 180.0);
    return near(s_pose.bones[CHECK_ARM].applied.rotation, degrees) &&
           near(s_pose.bones[CHECK_HAND].world_x, 10.0f * arith_cos_f32(turn)) &&
           near(s_pose.bones[CHECK_HAND].world_y, 10.0f * arith_sin_f32(turn));
}

// the turn of the arm in the setup pose of the text `text`
static int turned_in(const char *text, float degrees)
{
    const int read = read_of(text) == REDDO2D_READ;
    if (read)
    {
        posed_at("", 0.0);
    }
    return read && turned(degrees);
}

// a slider with no bone: its time, its mix, its loop and its additive
static void slider_timed_checked(void)
{
    cli_check(turned_in(CHECK_TEXT("slider turner animation swing time 0.5\n"), 55.0f) &&
                  near(s_pose.bones[CHECK_HAND].applied.scale_x, 1.5f) && near(s_pose.slots[0].color[0], 0.5f),
              "a slider at a half second has the bones and the slot of its animation there");
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    cli_check(turned(55.0f) && near(s_pose.slots[0].color[0], 0.5f), "a second world gives the same pose");
    cli_check(turned_in(CHECK_TEXT("slider turner animation swing time 0.5 mix 0.5\n"), 32.5f) &&
                  near(s_pose.bones[CHECK_HAND].applied.scale_x, 1.25f) && near(s_pose.slots[0].color[0], 0.75f),
              "a mix of a half goes half of the way");
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    cli_check(turned(32.5f) && near(s_pose.slots[0].color[0], 0.75f),
              "a second world mixes from the pose of before the slider");
    cli_check(turned_in(CHECK_TEXT("slider turner animation swing time 0.5 mix 0\n"), 10.0f) && (s_pose.slid == 0u),
              "a mix of 0 changes nothing");
    cli_check(turned_in(CHECK_TEXT("slider turner animation swing time 1.25\n"), 100.0f),
              "with no Loop a time past the end has the last key");
    cli_check(turned_in(CHECK_TEXT("slider turner animation swing time 1.25 loop true\n"), 32.5f),
              "with Loop a time past the end goes round");
    const int read = read_of(CHECK_TEXT("slider turner animation swing time 0.5 mix 0.5\n")) == REDDO2D_READ;
    posed_at("raise", 0.0);
    // the pose has 40 degrees and the animation 55, and a half of the way is 47.5
    cli_check(read && turned(47.5f), "a slider mixes from the pose of the play");
    const int adds =
        read_of(CHECK_TEXT("slider turner animation swing time 0.5 mix 0.5 additive true\n")) == REDDO2D_READ;
    posed_at("raise", 0.0);
    // the change of the key is 45 degrees, and a half of it goes onto 40
    cli_check(adds && turned(62.5f) && near(s_pose.bones[CHECK_HAND].applied.scale_x, 1.25f),
              "an additive slider adds the change of its keys to the pose");
}

// a slider that reads the knob, in its parent and in the world
static void slider_boned_checked(void)
{
    cli_check(
        turned_in(CHECK_TEXT("slider turner animation swing bone root.knob property x local true scale 0.1\n"), 55.0f),
        "the x of 5 at a tenth of a second for each unit is a half second");
    cli_check(
        turned_in(CHECK_TEXT("slider turner animation swing bone root.knob property y from 1 to 0.25 scale 0.5\n"),
                  77.5f),
        "one unit past `from` gives a half second past `to`");
    cli_check(turned_in(CHECK_TEXT("slider turner animation swing bone root.knob from -360 scale 0.01\n"), 91.0f),
              "the turn of 90 degrees in the world gives nine tenths of a second");
    cli_check(
        turned_in(CHECK_TEXT("slider turner animation swing bone root.knob property x from 10 scale 0.1\n"), 10.0f),
        "a time before the start with no Loop is the first key");
    cli_check(turned_in(CHECK_TEXT("slider turner animation swing bone root.knob property x from 10 scale 0.1 loop "
                                   "true\n"),
                        55.0f),
              "a time before the start with Loop goes round from the end");
}

// the keys of a slider, and its place in the order of the constraints
static void slider_keyed_checked(void)
{
    const int read = read_of(CHECK_DRIVEN("slider turner animation swing\n")) == REDDO2D_READ;
    posed_at("drive", 0.5);
    // the time is a half second and the mix is three quarters: 10 degrees, and three quarters of the way to 55
    cli_check(read && turned(43.75f), "the keys of a slider give its time and its mix");
    static const char s_two[] = CHECK_TEXT("slider turner animation swing bone root.knob property x scale 0.1 order 0\n"
                                           "transform puller bones root.knob target root order 1\n");
    unsigned int order[REDDO2D_CONSTRAINTS] = {0u};
    const int two = read_of(s_two) == REDDO2D_READ;
    if (two)
    {
        constraint_order_settled(&s_skeleton, order);
    }
    cli_check(two && (order[0] == 1u) && (order[1] == 0u),
              "Reset puts a slider after the constraint that moves its bone");
}

// the statements that the read refuses
static void slider_refused_checked(void)
{
    cli_check(read_of(CHECK_TEXT("slider turner time 1\n")) == REDDO2D_WORD_COUNT,
              "a slider with no animation is a refusal");
    cli_check(read_of(CHECK_TEXT("slider turner animation root\n")) == REDDO2D_NAME_UNKNOWN,
              "the animation of a slider names an animation");
    cli_check(read_of(CHECK_TEXT("slider turner animation swing property size\n")) == REDDO2D_UNKNOWN,
              "a word that is no property is a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    slider_timed_checked();
    slider_boned_checked();
    slider_keyed_checked();
    slider_refused_checked();
    return cli_on_check();
}
