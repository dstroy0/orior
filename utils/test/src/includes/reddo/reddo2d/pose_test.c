// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_test.c: the check of the pose of a skeleton. The setup puts each bone in the world through its parent. The keys
// of an animation put a turn, a color, an attachment and a draw order at a time. An ik of one bone points it at its
// target, and an ik of two bones puts the end of the child on its target. A transform constraint gives a bone the
// turn of its target, and the child of that bone takes its matrix again. A curve gives its value at a percent.
//
// A key with a curve of its own takes each value through its own bezier. The box of the pose goes round its regions and
// its meshes
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// the skeleton of the setup and of the animation
static const char s_wave[] = "skeleton wave\n"
                             "bone root x 10 y 20 rotation 90\n"
                             "bone root.arm x 5 length 10\n"
                             "bone root.arm.hand x 10 length 4\n"
                             "slot root.arm.skin attachment open\n"
                             "slot root.body\n"
                             "skin default\n"
                             "attachment root.arm.skin.open point\n"
                             "attachment root.arm.skin.shut point\n"
                             "end\n"
                             "animation wave\n"
                             "time 0\n"
                             "root.arm.rotate(deg 0)\n"
                             "root.arm.skin.attachment(shut)\n"
                             "root.body.rgba(ff000000)\n"
                             "time 1\n"
                             "root.arm.rotate(deg 90)\n"
                             "root.body.rgba(ff0000ff)\n"
                             "root.body.draworder(-1)\n"
                             "end\n";

// the skeleton of the ik of one bone
static const char s_reach[] = "skeleton reach\n"
                              "bone root\n"
                              "bone root.arm length 10\n"
                              "bone root.goal y 10\n"
                              "ik root.point bones root.arm target root.goal\n";

// the skeleton of the ik of two bones
static const char s_leg[] = "skeleton leg\n"
                            "bone root\n"
                            "bone root.upper length 10\n"
                            "bone root.upper.lower x 10 length 10\n"
                            "bone root.goal x 10 y 10\n"
                            "ik root.bend bones root.upper root.upper.lower target root.goal\n";

// the skeleton of the transform constraint
static const char s_copy[] = "skeleton copy\n"
                             "bone root\n"
                             "bone root.lead rotation 30\n"
                             "bone root.follow x 5\n"
                             "bone root.follow.tip x 2\n"
                             "transform root.turn bones root.follow target root.lead mixX 0\n";

// The skeleton of the curves of its own. The curve of x is straight, the curve of y eases in, and the turn goes in
// steps
static const char s_eased[] = "skeleton eased\n"
                              "bone root\n"
                              "slot root.skin attachment open\n"
                              "skin default\n"
                              "attachment root.skin.open point\n"
                              "end\n"
                              "animation move\n"
                              "time 0\n"
                              "root.translate(px 0 0) curve bezier 0.3333 3.3333 0.6667 6.6667 0.42 0 1 10\n"
                              "root.rotate(deg 0) curve stepped\n"
                              "time 1\n"
                              "root.translate(px 10 10)\n"
                              "root.rotate(deg 90)\n"
                              "end\n";

// a key whose bezier has too few handles
static const char s_short[] = "skeleton short\n"
                              "bone root\n"
                              "animation move\n"
                              "time 0\n"
                              "root.rotate(deg 0) curve bezier 0.25 0 0.75\n"
                              "end\n";

// a key of an attachment, which has no curve
static const char s_flat[] = "skeleton flat\n"
                             "bone root\n"
                             "slot root.skin\n"
                             "skin default\n"
                             "attachment root.skin.open point\n"
                             "end\n"
                             "animation move\n"
                             "time 0\n"
                             "root.skin.attachment(open) curve stepped\n"
                             "end\n";

// a key with a word after its brackets that is no curve
static const char s_twist[] = "skeleton twist\n"
                              "bone root\n"
                              "animation move\n"
                              "time 0\n"
                              "root.rotate(deg 0) twist stepped\n"
                              "end\n";

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the text read into the skeleton of the check, then its setup pose put in the world. The answer is the answer of
// the read
static unsigned int posed(const char *text)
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
        const unsigned int skin =
            EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = "default");
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose,
                   .skin = (skin == REDDO2D_NONE) ? REDDO2D_NONE : REDDO2D_SKELETON_INDEX(skin));
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    }
    return answer;
}

// the bone of the pose that `name` names
static const Reddo2dPoseBone *bone_of(const char *name)
{
    const unsigned int place =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
    return &s_pose.bones[REDDO2D_SKELETON_INDEX(place)];
}

// whether two numbers are within a thousandth of each other
static int near(float one, float other)
{
    return ((one - other) < 1e-3f) && ((other - one) < 1e-3f);
}

// whether the bone `name` is at `x`, `y` in the world
static int at(const char *name, float x, float y)
{
    const Reddo2dPoseBone *const bone = bone_of(name);
    return near(bone->world_x, x) && near(bone->world_y, y);
}

static void setup_checked(void)
{
    cli_check(posed(s_wave) == REDDO2D_READ, "the skeleton of the animation reads");
    cli_check(at("root", 10.0f, 20.0f), "the root is at its place");
    cli_check(at("root.arm", 10.0f, 25.0f), "a child turns with its parent");
    cli_check(at("root.arm.hand", 10.0f, 35.0f), "a child of a child turns with both");
    cli_check(s_pose.slots[0].attachment != REDDO2D_NONE, "a `slot` finds its attachment in the skin");
    cli_check(near(s_pose.slots[1].color[3], 1.0f), "a `slot` with no color is white");
}

static void animation_checked(void)
{
    const unsigned int place =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = "wave");
    const unsigned int animation = REDDO2D_SKELETON_INDEX(place);
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = animation, .time = 0.5);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    cli_check(near(bone_of("root.arm")->local.rotation, 45.0f), "a turn goes half way at half the time");
    cli_check(at("root.arm.hand", 10.0f - 7.0711f, 25.0f + 7.0711f), "the child of a turned bone turns with it");
    cli_check(near(s_pose.slots[1].color[3], 0.5f), "an alpha goes half way at half the time");
    const unsigned int shut = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
                                         .skin = s_pose.skin, .slot = 0u, .name = "shut");
    cli_check((shut != REDDO2D_NONE) && (s_pose.slots[0].attachment == shut), "an attachment key puts its attachment");
    cli_check((s_pose.order[0] == 0u) && (s_pose.order[1] == 1u), "a draw order before its key is the setup order");
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = animation, .time = 2.0);
    cli_check(near(bone_of("root.arm")->local.rotation, 90.0f), "a time past the last key holds the last key");
    cli_check((s_pose.order[0] == 1u) && (s_pose.order[1] == 0u), "a draw order key moves its `slot`");
}

static void ik_checked(void)
{
    cli_check(posed(s_reach) == REDDO2D_READ, "the skeleton of the ik of one bone reads");
    const Reddo2dPoseBone *const arm = bone_of("root.arm");
    cli_check(near(arm->a, 0.0f) && near(arm->c, 1.0f), "an ik of one bone points it at its target");
    cli_check(near(arm->applied.rotation, 90.0f), "an ik of one bone gives it the turn to its target");
    cli_check(near(arm->local.rotation, 0.0f), "an ik leaves the local values of its bone");
    cli_check(posed(s_leg) == REDDO2D_READ, "the skeleton of the ik of two bones reads");
    const Reddo2dPoseBone *const lower = bone_of("root.upper.lower");
    const float end_x = lower->world_x + (lower->a * 10.0f);
    const float end_y = lower->world_y + (lower->c * 10.0f);
    cli_check(near(end_x, 10.0f) && near(end_y, 10.0f), "an ik of two bones puts the end of the child on its target");
    cli_check(near(arith_hypot_f32(lower->world_x, lower->world_y), 10.0f), "the child stays at the end of its parent");
}

// the skeleton of an ik of one bone that stretches or compresses to a target `down_` units away, with the keys `keys_`
#define CHECK_STRETCH(down_, keys_)                                                                                    \
    "skeleton reach\nbone root\nbone root.arm length 10\nbone root.goal y " down_                                      \
    "\nik root.point bones root.arm target root.goal " keys_ "\n"

// whether the arm of the text `text` has the scales `across` and `down`
static int stretched(const char *text, float across, float down)
{
    const int read = posed(text) == REDDO2D_READ;
    const Reddo2dPoseBone *const arm = read ? bone_of("root.arm") : &s_pose.bones[0];
    return read && near(arm->applied.scale_x, across) && near(arm->applied.scale_y, down);
}

static void ik_scaled_checked(void)
{
    cli_check(stretched(CHECK_STRETCH("20", "stretch true"), 2.0f, 1.0f), "an ik stretches its bone along it alone");
    cli_check(stretched(CHECK_STRETCH("20", "stretch true scaleY uniform"), 2.0f, 2.0f) &&
                  stretched(CHECK_STRETCH("20", "stretch true uniform true"), 2.0f, 2.0f),
              "with a uniform scale the bone keeps its shape");
    cli_check(stretched(CHECK_STRETCH("20", "stretch true scaleY volume"), 2.0f, 0.5f),
              "with the volume the bone keeps its area");
    cli_check(stretched(CHECK_STRETCH("5", "compress true scaleY volume"), 0.5f, 1.75f),
              "a small scale with the volume has a bound");
    cli_check(stretched(CHECK_STRETCH("20", "stretch true uniform true scaleY none"), 2.0f, 1.0f),
              "`scaleY` wins over `uniform`");
}

static void transform_checked(void)
{
    cli_check(posed(s_copy) == REDDO2D_READ, "the skeleton of the transform constraint reads");
    const Reddo2dPoseBone *const follow = bone_of("root.follow");
    cli_check(near(follow->applied.rotation, 30.0f), "a transform constraint gives its bone the turn of its target");
    cli_check(at("root.follow", 5.0f, 0.0f), "a mix of 0 leaves the place of the bone");
    cli_check(at("root.follow.tip", 5.0f + 1.7321f, 1.0f), "the child of the bone takes its matrix again");
}

static void curve_checked(void)
{
    const Reddo2dKey even = {.curve = REDDO2D_CURVE_BEZIER, .bezier = {0.25f, 0.25f, 0.75f, 0.75f}};
    const Reddo2dKey eased = {.curve = REDDO2D_CURVE_BEZIER, .bezier = {0.42f, 0.0f, 1.0f, 1.0f}};
    const Reddo2dKey stepped = {.curve = REDDO2D_CURVE_STEPPED};
    cli_check(near(EMBED_CALL(reddo2d_pose.curved, Reddo2dPoseCfg, .key_read = &even, .percent = 0.3f), 0.3f),
              "a straight bezier gives its percent");
    cli_check(EMBED_CALL(reddo2d_pose.curved, Reddo2dPoseCfg, .key_read = &eased, .percent = 0.5f) < 0.4f,
              "an ease in gives less than its percent");
    cli_check(EMBED_CALL(reddo2d_pose.curved, Reddo2dPoseCfg, .key_read = &stepped, .percent = 0.9f) == 0.0f,
              "a stepped curve holds its key");
}

// The curves of its own of a key. Each value takes its own bezier, through handles in seconds and in its unit. A curve
// with the wrong count of handles, a curve on a key with no curve, and a word that is no curve each refuse
static void own_curve_checked(void)
{
    cli_check(posed(s_eased) == REDDO2D_READ, "a key with a curve of its own reads");
    const Reddo2dKey *moved = &s_skeleton.keys[0];
    for (unsigned int at = s_skeleton.count.keys; at > 0u; at -= 1u)
    {
        const Reddo2dKey *const key = &s_skeleton.keys[at - 1u];
        moved = ((key->timeline == REDDO2D_TIMELINE_TRANSLATE) && (key->time == 0.0)) ? key : moved;
    }
    cli_check((moved->owned == 1u) && (moved->own == REDDO2D_CURVE_BEZIER) && near(moved->handles[1][2], 1.0f) &&
                  near(moved->handles[1][3], 10.0f),
              "a bezier of its own keeps four handles for each value");
    cli_check(
        EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .key_read = moved) == 2u,
        "a place has a curve for each of its two values");
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = 0.5);
    const Reddo2dPoseBone *const root = bone_of("root");
    const float x = root->local.x;
    cli_check((x > 4.99f) && (x < 5.01f), "a straight curve of its own goes half way at half the time");
    cli_check(root->local.y < 4.0f, "an ease in of its own gives less than half way at half the time");
    cli_check(near(root->local.rotation, 0.0f), "a stepped curve of its own holds its key");
    cli_check(posed(s_short) == REDDO2D_WORD_COUNT, "a bezier with too few handles refuses");
    cli_check(posed(s_flat) == REDDO2D_WORD_COUNT, "a curve on a key of an attachment refuses");
    cli_check(posed(s_twist) == REDDO2D_UNKNOWN, "a word after the brackets that is no curve refuses");
}

// a bone with a turn and a scale of its own, and a `slot` with a color, each with keys
static const char s_rest[] = "skeleton rest\n"
                             "bone root rotation 30 scaleX 2\n"
                             "slot root.body color 336699cc\n"
                             "animation still\n"
                             "time 0\n"
                             "root.rotate(deg 10)\n"
                             "root.scale(1 1)\n"
                             "root.body.rgba(ffffffff)\n"
                             "end\n";

// the first key of the timeline `timeline` of the skeleton that the check read
static const Reddo2dKey *key_of(unsigned int timeline)
{
    const Reddo2dKey *found = &s_skeleton.keys[0];
    for (unsigned int at = s_skeleton.count.keys; at > 0u; at -= 1u)
    {
        found = (s_skeleton.keys[at - 1u].timeline == timeline) ? &s_skeleton.keys[at - 1u] : found;
    }
    return found;
}

// The values at rest of the curves of a key. A key of a bone is an offset from its setup pose, and a key of a scale a
// share of it. Thus the setup pose of a turn is 0 and its default the negative of its turn. The setup pose of a scale
// is 1, and its default the reciprocal of its scale. A color takes its channels, and white is its default
static void rest_checked(void)
{
    cli_check(posed(s_rest) == REDDO2D_READ, "a skeleton with a turn, a scale and a color reads");
    float setup[REDDO2D_CURVES] = {0.0f};
    float spine[REDDO2D_CURVES] = {0.0f};
    EMBED_CALL(reddo2d_skeleton.rested, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
               .key_read = key_of(REDDO2D_TIMELINE_ROTATE), .values_out = setup, .setup = 1);
    EMBED_CALL(reddo2d_skeleton.rested, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
               .key_read = key_of(REDDO2D_TIMELINE_ROTATE), .values_out = spine, .setup = 0);
    cli_check(near(setup[0], 0.0f) && near(spine[0], -30.0f),
              "a turn is 0 at the setup pose, and its default takes back the turn of the bone");
    EMBED_CALL(reddo2d_skeleton.rested, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
               .key_read = key_of(REDDO2D_TIMELINE_SCALE), .values_out = setup, .setup = 1);
    EMBED_CALL(reddo2d_skeleton.rested, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
               .key_read = key_of(REDDO2D_TIMELINE_SCALE), .values_out = spine, .setup = 0);
    cli_check(near(setup[0], 1.0f) && near(setup[1], 1.0f) && near(spine[0], 0.5f) && near(spine[1], 1.0f),
              "a scale is 1 at the setup pose, and its default is the reciprocal of the scale of the bone");
    EMBED_CALL(reddo2d_skeleton.rested, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
               .key_read = key_of(REDDO2D_TIMELINE_RGBA), .values_out = setup, .setup = 1);
    EMBED_CALL(reddo2d_skeleton.rested, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
               .key_read = key_of(REDDO2D_TIMELINE_RGBA), .values_out = spine, .setup = 0);
    cli_check(near(setup[0], 0.2f) && near(setup[1], 0.4f) && near(setup[2], 0.6f) && near(setup[3], 0.8f) &&
                  near(spine[0], 1.0f) && near(spine[3], 1.0f),
              "a color takes the channels of its slot at the setup pose, and white by default");
}

// A turn has a bezier of its own, and its handles are automatic and separate. The handles of a place are separate,
// with no curve of its own
static const char s_states[] = "skeleton states\n"
                               "bone root\n"
                               "animation move\n"
                               "time 0\n"
                               "root.rotate(deg 0) curve bezier 0.25 0 0.75 90 automatic separate\n"
                               "root.translate(px 0 0) separate\n"
                               "time 1\n"
                               "root.rotate(deg 90)\n"
                               "root.translate(px 1 1)\n"
                               "end\n";

// the states of the handles in the wrong order
static const char s_swapped[] = "skeleton swapped\n"
                                "bone root\n"
                                "animation move\n"
                                "time 0\n"
                                "root.rotate(deg 0) separate automatic\n"
                                "end\n";

// a state of the handles on a key of an attachment, which has no curve
static const char s_flat_state[] = "skeleton flat\n"
                                   "bone root\n"
                                   "slot root.skin\n"
                                   "skin default\n"
                                   "attachment root.skin.open point\n"
                                   "end\n"
                                   "animation move\n"
                                   "time 0\n"
                                   "root.skin.attachment(open) automatic\n"
                                   "end\n";

// The states of the handles after the curve of a key, or alone. They come in their order, and a key with no curve
// refuses them
static void state_checked(void)
{
    cli_check(posed(s_states) == REDDO2D_READ, "a key with the states of its handles reads");
    const Reddo2dKey *turned = &s_skeleton.keys[0];
    const Reddo2dKey *moved = &s_skeleton.keys[0];
    for (unsigned int at = s_skeleton.count.keys; at > 0u; at -= 1u)
    {
        const Reddo2dKey *const key = &s_skeleton.keys[at - 1u];
        turned = ((key->timeline == REDDO2D_TIMELINE_ROTATE) && (key->time == 0.0)) ? key : turned;
        moved = ((key->timeline == REDDO2D_TIMELINE_TRANSLATE) && (key->time == 0.0)) ? key : moved;
    }
    cli_check((turned->owned == 1u) && (turned->own == REDDO2D_CURVE_BEZIER) && (turned->automatic == 1u) &&
                  (turned->separate == 1u) && near(turned->handles[0][3], 90.0f),
              "a bezier of its own takes automatic and separate after its handles");
    cli_check((moved->owned == 0u) && (moved->automatic == 0u) && (moved->separate == 1u),
              "separate stands alone after the brackets");
    cli_check(posed(s_swapped) == REDDO2D_WORD_COUNT, "the states in the wrong order refuse");
    cli_check(posed(s_flat_state) == REDDO2D_WORD_COUNT, "a state on a key of an attachment refuses");
}

// a region that turns by 90 degrees, with its center at 10, -50
static const char s_boxed[] = "skeleton boxed\n"
                              "bone root x 10\n"
                              "slot root.body attachment art\n"
                              "skin default\n"
                              "attachment root.body.art region y -50 rotation 90 width 100 height 40\n"
                              "end\n";

// A region with a scale on a bone that turns, and a mesh that goes past it to the right and down. The `boundingbox`,
// the attachment that no `slot` shows and the point give no side
static const char s_boxes[] = "skeleton boxes\n"
                              "bone root\n"
                              "bone root.arm x 20 rotation 90\n"
                              "slot root.arm.hand attachment art\n"
                              "slot root.cloth attachment net\n"
                              "slot root.hit attachment area\n"
                              "slot root.tip attachment dot\n"
                              "skin default\n"
                              "attachment root.arm.hand.art region scaleX 2 width 10 height 4\n"
                              "attachment root.arm.hand.far region x 500 width 10 height 4\n"
                              "attachment root.cloth.net mesh width 4 height 4 hull 3\n"
                              "uvs 0 0 1 0 0 1\n"
                              "triangles 0 1 2\n"
                              "vertices 0 0 40 0 0 60\n"
                              "end\n"
                              "attachment root.hit.area boundingbox\n"
                              "vertices -900 0 900 0 0 900\n"
                              "end\n"
                              "attachment root.tip.dot point x -900\n"
                              "end\n";

// The box of the regions and the meshes of a pose, and a pose with nothing that has a size
static void box_checked(void)
{
    float positions[8];
    float box[4] = {7.0f, 7.0f, 7.0f, 7.0f};
    cli_check((posed(s_boxed) == REDDO2D_READ) &&
                  EMBED_CALL(reddo2d_pose.boxed, Reddo2dPoseCfg, .pose_read = &s_pose, .positions_out = positions,
                             .room = 8u, .box_out = box) &&
                  near(box[0], -10.0f) && near(box[1], -100.0f) && near(box[2], 30.0f) && near(box[3], 0.0f),
              "the box of a region that turns by 90 is 40 across and 100 down");
    cli_check((posed(s_boxes) == REDDO2D_READ) &&
                  EMBED_CALL(reddo2d_pose.boxed, Reddo2dPoseCfg, .pose_read = &s_pose, .positions_out = positions,
                             .room = 8u, .box_out = box) &&
                  near(box[0], 0.0f) && near(box[1], -10.0f) && near(box[2], 40.0f) && near(box[3], 60.0f),
              "the box goes round a region with a scale and a mesh, and round nothing else");
    cli_check((posed(s_wave) == REDDO2D_READ) && !EMBED_CALL(reddo2d_pose.boxed, Reddo2dPoseCfg, .pose_read = &s_pose,
                                                             .positions_out = positions, .room = 8u, .box_out = box),
              "a pose of points has no box");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    setup_checked();
    animation_checked();
    ik_checked();
    ik_scaled_checked();
    transform_checked();
    curve_checked();
    own_curve_checked();
    rest_checked();
    state_checked();
    box_checked();
    return cli_on_check();
}
