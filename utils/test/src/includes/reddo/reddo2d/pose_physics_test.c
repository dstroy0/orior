// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_physics_test.c: the check of the physics constraint and the track entry. Gravity pulls a bone down, and it
// comes to rest at the force over the strength. A world with no physics leaves the bone. A move of the root leaves the
// bone behind, then it follows, and the limit holds the first move. Gravity turns a bone that the turn spring holds.
//
// A play comes to rest at its start. The file gives the start of an animation, and a play can give its own start. A
// loop goes back to 0 after its end. A reset key brings its constraint to rest where a step passes it. A mix of 0
// moves nothing, and a start past the end of the animation is a refusal
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"
#include "verba_scribo/verba_linea.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_setup;
static Reddo2dPose s_pose;
static Reddo2dPhysics s_physics;
static Reddo2dTrackEntry s_track;
static char s_text[2048];

// The text of the check: a root and an arm of length 20 that points along x. Then the physics of the arm with the keys
// `keys`, and the animation block `animation`
static const char *text_of(const char *keys, const char *animation)
{
    VerbaLinea line = mmgr_line_over(s_text, EMBED_SIZEOF(s_text));
    mmgr_line_put(&line, "skeleton swing\nbone root\nbone root.arm length 20\nphysics root.sway bone root.arm");
    mmgr_line_put(&line, keys);
    mmgr_line_put(&line, "\n");
    mmgr_line_put(&line, animation);
    (void)mmgr_line_finish(&line);
    return s_text;
}

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = EMBED_SIZEOF(s_text));
}

// The text read into the skeleton of the check, and its setup pose made. The answer is the answer of the read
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
    const unsigned int answer =
        EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length_of(text),
                   .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_setup, .skin = 0u);
    }
    return answer;
}

// The play of the first animation begun, at its start in the file, with a loop
static void begun(void)
{
    EMBED_CALL(reddo2d_track.begun, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .track = &s_track, .animation = 0u,
               .loop = 1u, .physics = &s_physics);
}

// The play stepped at each sixtieth of a second from `from` to `to`. The answer is the time of the animation at `to`
static double played(double from, double to)
{
    double time = 0.0;
    for (double at = from; at <= (to + 1e-9); at += 1.0 / 60.0)
    {
        time = EMBED_CALL(reddo2d_track.stepped, Reddo2dPoseCfg, .track = &s_track, .pose = &s_pose,
                          .pose_read = &s_setup, .physics = &s_physics, .time = at);
    }
    return time;
}

// whether two numbers are within `within` of each other
static int near(double one, double other, double within)
{
    return ((one - other) < within) && ((other - one) < within);
}

// whether the place `place` of a bone is within `within` of `other`
static int place_near(float place, double other, double within)
{
    // a float widens to a double with no loss
    return near((double)place, other, within);
}

// the arm of the pose of the check
static const Reddo2dPoseBone *arm(void)
{
    return &s_pose.bones[1];
}

#define CHECK_IDLE "animation idle\nend\n"

// the length of the x axis and of the y axis of the arm, one second into a play with the keys `keys`
static int arm_scaled(const char *keys, double *axes_out)
{
    const int read = read_of(text_of(keys, CHECK_IDLE)) == REDDO2D_READ;
    begun();
    (void)played(0.0, 1.0);
    axes_out[0] = (double)arith_hypot_f32(arm()->a, arm()->c);
    axes_out[1] = (double)arith_hypot_f32(arm()->b, arm()->d);
    return read;
}

static void scaled_checked(void)
{
    double axes[2] = {0.0, 0.0};
    cli_check(arm_scaled(" scaleX 1 wind 20 damping 0.9", axes) && !near(axes[0], 1.0, 0.05) &&
                  near(axes[1], 1.0, 1e-4),
              "the scale of the physics is along the bone alone");
    cli_check(arm_scaled(" scaleX 1 wind 20 damping 0.9 scaleY uniform", axes) && !near(axes[0], 1.0, 0.05) &&
                  near(axes[1], axes[0], 1e-4),
              "with a uniform scale the bone keeps its shape");
    cli_check(arm_scaled(" scaleX 1 wind 20 damping 0.9 scaleY volume", axes) && !near(axes[0], 1.0, 0.05) &&
                  near(axes[0] * axes[1], 1.0, 1e-3),
              "with the volume the bone keeps its area");
}

static void gravity_checked(void)
{
    cli_check(read_of(text_of(" y 1 gravity 10 damping 0.9", CHECK_IDLE)) == REDDO2D_READ,
              "a skeleton with a physics constraint reads");
    begun();
    (void)played(0.0, 0.0);
    cli_check(place_near(arm()->world_y, 0.0, 1e-4), "a play comes to rest at its start");
    (void)played(1.0 / 60.0, 5.0);
    cli_check(place_near(arm()->world_y, 10.0, 0.05),
              "gravity pulls the bone down, to rest at the force over the strength");
    const float axes[4] = {arm()->a, arm()->b, arm()->c, arm()->d};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_pose, .src = &s_setup, .bytes = EMBED_SIZEOF(s_pose));
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    cli_check(place_near(arm()->world_y, 0.0, 1e-6), "a world with no physics leaves the bone");
    cli_check((axes[0] == arm()->a) && (axes[1] == arm()->b) && (axes[2] == arm()->c) && (axes[3] == arm()->d),
              "a spring of x and y alone leaves the axes of the bone exactly as the world gives them");
    cli_check((read_of(text_of(" y 1 gravity 10 damping 0.9 mix 0", CHECK_IDLE)) == REDDO2D_READ),
              "a physics constraint with a mix of 0 reads");
    begun();
    (void)played(0.0, 2.0);
    cli_check(place_near(arm()->world_y, 0.0, 1e-6), "a mix of 0 moves nothing");
}

static void moves_checked(void)
{
    (void)read_of(text_of(" x 1 damping 0.9", CHECK_IDLE));
    begun();
    (void)played(0.0, 1.0);
    s_setup.x = 10.0f;
    (void)played(1.0 + (1.0 / 60.0), 1.0 + (1.0 / 60.0));
    cli_check(arm()->world_x < 5.0f, "a move of the root leaves the bone behind");
    (void)played(1.0 + (2.0 / 60.0), 6.0);
    cli_check(place_near(arm()->world_x, 10.0, 0.05), "then the bone follows the root to rest");
    (void)read_of(text_of(" x 1 damping 0.9 limit 60", CHECK_IDLE));
    begun();
    (void)played(0.0, 1.0);
    s_setup.x = 10.0f;
    (void)played(1.0 + (1.0 / 60.0), 1.0 + (1.0 / 60.0));
    cli_check((arm()->world_x > 8.0f) && (s_physics.constraints[0].limited == 1u), "the limit holds the first move");
    (void)read_of(text_of(" rotate 1 gravity 100 damping 0.9", CHECK_IDLE));
    begun();
    (void)played(0.0, 5.0);
    cli_check((arm()->c > 0.1f) && place_near(arm()->world_y, 0.0, 1e-4),
              "gravity turns the bone down about its place");
}

static void failures_checked(void)
{
    cli_check(read_of(text_of(" y 1 gravity 10 damping 1 strength 5000 fps 5", CHECK_IDLE)) == REDDO2D_READ,
              "a spring too strong for its steps reads");
    begun();
    (void)played(0.0, 20.0);
    const float place = arm()->world_y;
    cli_check((s_physics.constraints[0].failed == 1u) && (place < 2.0e9f) && (place > -2.0e9f),
              "a spring that leaves the range of its numbers comes to rest");
}

static void starts_checked(void)
{
    cli_check(read_of(text_of(" y 1", "animation walk start 0.5\ntime 1\nroot.arm.rotate(deg 10)\nend\n")) ==
                  REDDO2D_READ,
              "an animation with a start reads");
    cli_check(near(s_skeleton.animations[0].start, 0.5, 1e-9), "the animation keeps its start");
    begun();
    cli_check(near(played(0.0, 0.0), 0.5, 1e-9), "a play starts at the start of the file");
    cli_check(near(played(0.75, 0.75), 0.25, 1e-9), "a loop goes back to 0 after its end");
    EMBED_CALL(reddo2d_track.begun, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .track = &s_track, .animation = 0u,
               .loop = 1u, .physics = &s_physics, .start = 0.25, .start_given = 1u);
    cli_check(near(played(0.0, 0.0), 0.25, 1e-9), "a play can give its own start");
    cli_check(read_of(text_of(" y 1", "animation walk start 2\ntime 1\nroot.arm.rotate(deg 10)\nend\n")) ==
                  REDDO2D_RANGE,
              "a start past the end of the animation is a refusal");
    cli_check(read_of(text_of(" y 1", "animation walk begin 2\nend\n")) == REDDO2D_UNKNOWN,
              "an animation with a word other than start and layered is a refusal");
    cli_check(read_of(text_of(" y 1", "animation walk start 0 start 0\nend\n")) == REDDO2D_TWICE,
              "an animation with start twice is a refusal");
}

// The place of the arm at the time 1 of a play that `forwarded` moves in `calls` equal parts
static double forwarded_to(unsigned int calls)
{
    begun();
    for (unsigned int at = 1u; at <= calls; at += 1u)
    {
        (void)EMBED_CALL(reddo2d_track.forwarded, Reddo2dPoseCfg, .track = &s_track, .pose = &s_pose,
                         .pose_read = &s_setup, .physics = &s_physics, .time = (double)at / (double)calls);
    }
    // a place of the check is a few units
    return (double)arm()->world_y;
}

static void forwards_checked(void)
{
    cli_check(
        read_of(text_of(" y 1 gravity 10 damping 0.9 fps 60",
                        "animation walk\ntime 0\nroot.translate(px 0 0)\ntime 1.5\nroot.translate(px 0 40)\nend\n")) ==
            REDDO2D_READ,
        "a play with physics and a move reads");
    const double once = forwarded_to(1u);
    const double coarse = forwarded_to(7u);
    const double fine = forwarded_to(240u);
    cli_check(!near(once, 0.0, 0.5) && near(coarse, once, 1e-5) && near(fine, once, 1e-5),
              "a fast forward gives one pose for each count of its calls");
    begun();
    (void)played(0.0, 1.0);
    cli_check(near((double)arm()->world_y, once, 1e-3), "it is the pose of a play at the FPS of the physics");
}

static void resets_checked(void)
{
    (void)read_of(text_of(" y 1 gravity 10 damping 0.9", "animation fall\ntime 2\nroot.sway.reset()\nend\n"));
    begun();
    (void)played(0.0, 1.95);
    cli_check(place_near(arm()->world_y, 10.0, 0.1), "the bone falls before the reset key");
    (void)played(2.0, 2.0);
    cli_check(place_near(arm()->world_y, 0.0, 1e-4), "a step that passes a reset key brings its constraint to rest");
}

// the keys of each constraint with a global value, and those of one constraint
static void globals_checked(void)
{
    (void)read_of(text_of(" windGlobal true\nphysics b bone root windGlobal true wind 4\nphysics c bone root wind 1",
                          "animation blow\ntime 0\nphysics wind(2)\nb.gravity(6)\ntime 1\nphysics wind(6)\nend\n"));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_pose, .src = &s_setup, .bytes = EMBED_SIZEOF(s_pose));
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = 0.5);
    cli_check(place_near(s_pose.constraint[0][REDDO2D_PHYSICS_WIND], 4.0, 1e-5) &&
                  place_near(s_pose.constraint[1][REDDO2D_PHYSICS_WIND], 4.0, 1e-5) &&
                  place_near(s_pose.constraint[2][REDDO2D_PHYSICS_WIND], 1.0, 1e-5),
              "a key with no name goes to each constraint whose value is global, and to no other");
    cli_check(place_near(s_pose.constraint[1][REDDO2D_PHYSICS_GRAVITY], 6.0, 1e-5) &&
                  place_near(s_pose.constraint[0][REDDO2D_PHYSICS_GRAVITY], 0.0, 1e-5),
              "a value that is not global has a key of its own constraint");
    (void)read_of(text_of(" y 1 gravity 10 damping 0.9", "animation fall\ntime 2\nphysics reset\nend\n"));
    begun();
    (void)played(0.0, 1.95);
    const double low = (double)arm()->world_y;
    (void)played(2.0, 2.0);
    cli_check((low > 9.0) && place_near(arm()->world_y, 0.0, 1e-4),
              "a reset with no name brings each constraint to rest");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    gravity_checked();
    scaled_checked();
    moves_checked();
    starts_checked();
    resets_checked();
    globals_checked();
    forwards_checked();
    failures_checked();
    return cli_on_check();
}
