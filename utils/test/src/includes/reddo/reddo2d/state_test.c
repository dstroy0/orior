// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// state_test.c: the check of the animation state. A set with a mix goes from the old turn to the new turn over the
// mix. The mix lets the old entry go at its end. A track over track 0 goes by its alpha, and a value that it does
// not key stays as track 0 gives it. An additive track adds its turn.
//
// An empty animation mixes a track out. With Hold Previous the old entry stays whole under the new one. A mix turns
// the short way round. The speed of a track moves its entries faster, and a track past the table is a refusal
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/state.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_setup;
static Reddo2dPose s_pose;
static Reddo2dState s_state;

// The text of the check: a root and an arm. The animations hold one key each: turn at 90, spin at 30, lift up by 10,
// and left and right at 170 and -170
static const char s_text[] = "skeleton mix\nbone root\nbone root.arm length 20\n"
                             "animation turn\ntime 0\nroot.arm.rotate(deg 90)\nend\n"
                             "animation spin\ntime 0\nroot.arm.rotate(deg 30)\nend\n"
                             "animation lift\ntime 0\nroot.arm.translate(px 0 10)\nend\n"
                             "animation left\ntime 0\nroot.arm.rotate(deg 170)\nend\n"
                             "animation right\ntime 0\nroot.arm.rotate(deg -170)\nend\n";

// the animations of the text, in their order
#define CHECK_TURN 0u
#define CHECK_SPIN 1u
#define CHECK_LIFT 2u
#define CHECK_LEFT 3u
#define CHECK_RIGHT 4u

// The text read into the skeleton of the check, and its setup pose made. The answer is the answer of the read
static unsigned int read_of(void)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    // the text is a few hundred bytes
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
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_setup, .skin = 0u);
    }
    return answer;
}

// the animation `animation` set on the track `track` with the mix `mix`, `additive` and `hold`
static int set(unsigned int track, unsigned int animation, double mix, unsigned int additive, unsigned int hold)
{
    return EMBED_CALL(reddo2d_state.set, Reddo2dStateCfg, .state = &s_state, .skeleton_read = &s_skeleton,
                      .track = track, .animation = animation, .loop = 1u, .mix_duration = mix, .additive = additive,
                      .hold_previous = hold);
}

// the state stepped by `delta` seconds, then applied over the setup pose. The answer is the local values of the arm
static const Reddo2dPoseValues *stepped(double delta)
{
    EMBED_CALL(reddo2d_state.stepped, Reddo2dStateCfg, .state = &s_state, .delta = delta);
    EMBED_CALL(reddo2d_state.applied, Reddo2dStateCfg, .state = &s_state, .pose_read = &s_setup, .pose = &s_pose);
    return &s_pose.bones[1].local;
}

// whether `value` lies within `within` of `wanted`
static int near(float value, float wanted, float within)
{
    const float apart = value - wanted;
    return (apart <= within) && (apart >= -within);
}

static void cleared(void)
{
    EMBED_CALL(reddo2d_state.cleared, Reddo2dStateCfg, .state = &s_state);
}

static void mixes_checked(void)
{
    cleared();
    cli_check(set(0u, CHECK_TURN, 1.0, 0u, 0u) && near(stepped(0.0)->rotation, 90.0f, 1e-3f),
              "a set on an empty track applies at once");
    (void)set(0u, CHECK_SPIN, 1.0, 0u, 0u);
    cli_check(near(stepped(0.0)->rotation, 90.0f, 1e-3f) && near(stepped(0.5)->rotation, 60.0f, 1e-3f),
              "a set with a mix goes from the old turn to the new turn over the mix");
    cli_check(near(stepped(0.5)->rotation, 30.0f, 1e-3f) && (s_state.tracks[0].count == 1u),
              "the end of the mix lets the old entry go");
    (void)set(1u, CHECK_LIFT, 0.0, 0u, 0u);
    s_state.tracks[1].alpha = 0.5f;
    const Reddo2dPoseValues *const lifted = stepped(0.0);
    cli_check(near(lifted->y, 5.0f, 1e-3f) && near(lifted->rotation, 30.0f, 1e-3f),
              "a track goes over track 0 by its alpha, and a value that it does not key stays");
}

static void additive_checked(void)
{
    cleared();
    (void)set(0u, CHECK_SPIN, 0.0, 0u, 0u);
    (void)set(1u, CHECK_SPIN, 0.0, 1u, 0u);
    cli_check(near(stepped(0.0)->rotation, 60.0f, 1e-3f), "an additive track adds its turn to the turn under it");
    cli_check(EMBED_CALL(reddo2d_state.emptied, Reddo2dStateCfg, .state = &s_state, .track = 1u, .mix_duration = 1.0) &&
                  near(stepped(0.5)->rotation, 45.0f, 1e-3f),
              "an empty animation mixes the track out over its mix");
    cli_check(near(stepped(0.5)->rotation, 30.0f, 1e-3f) && (s_state.tracks[1].count == 0u),
              "the end of the mix of an empty animation empties the track");
}

static void holds_checked(void)
{
    cleared();
    (void)set(0u, CHECK_LIFT, 0.0, 0u, 0u);
    (void)set(0u, CHECK_TURN, 1.0, 0u, 0u);
    const float loose = stepped(0.5)->y;
    cleared();
    (void)set(0u, CHECK_LIFT, 0.0, 0u, 0u);
    (void)set(0u, CHECK_TURN, 1.0, 0u, 1u);
    const Reddo2dPoseValues *const held = stepped(0.5);
    cli_check(near(loose, 5.0f, 1e-3f) && near(held->y, 10.0f, 1e-3f) && near(held->rotation, 45.0f, 1e-3f),
              "without Hold Previous the old entry mixes out, and with it the old entry stays whole");
    cleared();
    (void)set(0u, CHECK_LEFT, 0.0, 0u, 0u);
    (void)set(0u, CHECK_RIGHT, 1.0, 0u, 0u);
    // a turn of -180 is the turn of 180
    const float half = stepped(0.5)->rotation;
    cli_check(near(half, 180.0f, 1e-3f) || near(half, -180.0f, 1e-3f), "a mix turns the short way round");
}

static void speeds_checked(void)
{
    cleared();
    (void)set(0u, CHECK_TURN, 0.0, 0u, 0u);
    (void)set(0u, CHECK_SPIN, 1.0, 0u, 0u);
    s_state.tracks[0].speed = 2.0f;
    cli_check(near(stepped(0.25)->rotation, 60.0f, 1e-3f), "the speed of a track moves its mix faster");
    cli_check(!set(REDDO2D_TRACKS, CHECK_TURN, 0.0, 0u, 0u) && !set(0u, 9u, 0.0, 0u, 0u),
              "a track or an animation past its table is a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(read_of() == REDDO2D_READ, "the text of the check reads");
    mixes_checked();
    additive_checked();
    holds_checked();
    speeds_checked();
    return cli_on_check();
}
