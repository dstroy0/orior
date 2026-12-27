// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_skin_test.c: the check of the skin bones and the skin constraints of a pose. With no skin, a skin bone is not
// active, and a constraint whose target is not active moves nothing. A `slot` of a bone that is not active shows no
// attachment. A skin that names a bone makes it and its parents active, and a skin constraint that it names applies
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// The skeleton of the check. The bones are root, hat, feather, arm and goal, in that order. The skin crown names the
// feather and the goal, and the constraint reach. The skins crown and glove each have a sleeve of their own
static const char s_text[] = "skeleton dress\n"
                             "bone root\n"
                             "bone root.hat x 4 skin true\n"
                             "bone root.hat.feather x 2 skin true\n"
                             "bone root.arm x 2 length 4\n"
                             "bone root.goal x 2 y 6 skin true\n"
                             "slot root.hat.cap attachment cap\n"
                             "slot root.arm.sleeve attachment sleeve\n"
                             "ik root.reach bones root.arm target root.goal skin true\n"
                             "transform root.lift bones root.arm target root.hat mixRotate 0 mixX 0 mixY 0 mixScaleX 0 "
                             "mixScaleY 0 mixShearY 0\n"
                             "skin default\n"
                             "attachment root.hat.cap.cap point\n"
                             "attachment root.arm.sleeve.sleeve point\n"
                             "end\n"
                             "skin crown bones root.hat.feather root.goal ik root.reach\n"
                             "attachment root.arm.sleeve.sleeve point x 1\n"
                             "end\n"
                             "skin glove\n"
                             "attachment root.arm.sleeve.sleeve point x 2\n"
                             "end\n";

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// The text of the check read into the skeleton. The answer is the answer of the read
static unsigned int read_of(void)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    const unsigned int counted = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text,
                                            .length = length_of(s_text), .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length_of(s_text),
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
}

// the setup pose of the skeleton in the skin `skin`, put in the world
static void posed_in(unsigned int skin)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = skin);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
}

// 1 where the bit of `place` is on in `bits`
static int bit_of(const unsigned long long *bits, unsigned int place)
{
    return ((bits[place >> 6u] >> (place & 63u)) & 1ULL) != 0ULL;
}

// whether two numbers are within a thousandth of each other
static int near(float one, float other)
{
    return ((one - other) < 1e-3f) && ((other - one) < 1e-3f);
}

static void no_skin_checked(void)
{
    cli_check(read_of() == REDDO2D_READ, "the skeleton of the skins reads");
    posed_in(REDDO2D_NONE);
    const unsigned long long *const bones = s_pose.bones_active;
    cli_check(bit_of(bones, 0u) && !bit_of(bones, 1u) && !bit_of(bones, 2u) && bit_of(bones, 3u) && !bit_of(bones, 4u),
              "with no skin, a bone with `skin true` is not active, and each other bone is");
    cli_check(!bit_of(s_pose.constraints_active, 0u) && !bit_of(s_pose.constraints_active, 1u),
              "a constraint whose target is not active is not active");
    cli_check(near(s_pose.bones[3].c, 0.0f) && near(s_pose.bones[3].a, 1.0f),
              "a constraint that is not active moves nothing");
    cli_check((s_pose.slots[0].attachment == REDDO2D_NONE) && (s_pose.slots[1].attachment != REDDO2D_NONE),
              "a `slot` of a bone that is not active shows no attachment");
}

static void skin_checked(void)
{
    // the skins are default and then crown
    posed_in(1u);
    const unsigned long long *const bones = s_pose.bones_active;
    cli_check(bit_of(bones, 1u) && bit_of(bones, 2u) && bit_of(bones, 4u),
              "a skin makes each bone that it names active, and the parents of each");
    cli_check(bit_of(s_pose.constraints_active, 0u) && bit_of(s_pose.constraints_active, 1u),
              "a skin constraint that the skin names is active, and so is a constraint whose target is active");
    cli_check(near(s_pose.bones[3].a, 0.0f) && near(s_pose.bones[3].c, 1.0f),
              "the active constraint turns the arm to its target");
    cli_check(s_pose.slots[0].attachment != REDDO2D_NONE, "the `slot` of an active skin bone shows its attachment");
    posed_in(0u);
    cli_check(!bit_of(bones, 1u) && !bit_of(s_pose.constraints_active, 0u),
              "the skin default names no bone, and its skin bones are not active");
}

// Every bone active, as in Spine with Hide viewport skin bones off. The skin still chooses the skin constraints. The
// bits with no pose match the bits of the setup pose
static void every_bone_checked(void)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = REDDO2D_NONE,
               .every_bone = 1u);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    const unsigned long long *const bones = s_pose.bones_active;
    cli_check(bit_of(bones, 1u) && bit_of(bones, 2u) && bit_of(bones, 4u) && !bit_of(s_pose.constraints_active, 0u) &&
                  bit_of(s_pose.constraints_active, 1u),
              "with every bone active, each bone is active and a skin constraint of no skin is not");
    cli_check(s_pose.slots[0].attachment != REDDO2D_NONE, "a `slot` of a skin bone shows its attachment");
    unsigned long long bone_bits[REDDO2D_POSE_BONE_WORDS];
    unsigned long long constraint_bits[REDDO2D_POSE_CONSTRAINT_WORDS];
    int same = 1;
    for (unsigned int skin = 0u; skin < 3u; skin += 1u)
    {
        const unsigned int picked = (skin == 2u) ? REDDO2D_NONE : skin;
        posed_in(picked);
        EMBED_CALL(reddo2d_pose.active, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .skin = picked,
                   .bones_out = bone_bits, .constraints_out = constraint_bits);
        for (unsigned int at = 0u; at < REDDO2D_POSE_BONE_WORDS; at += 1u)
        {
            same = same && (bone_bits[at] == s_pose.bones_active[at]);
        }
        for (unsigned int at = 0u; at < REDDO2D_POSE_CONSTRAINT_WORDS; at += 1u)
        {
            same = same && (constraint_bits[at] == s_pose.constraints_active[at]);
        }
    }
    cli_check(same, "the active bits with no pose match those of the setup pose in each skin");
}

// the skin of the attachment that the arm shows, in the skin `skin` with the `pins` pinned skins at `pins_read`
static unsigned int sleeve_skin(unsigned int skin, const unsigned int *pins_read, unsigned int pins)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = skin,
               .pins_read = pins_read, .pins = pins);
    const unsigned int shown = s_pose.slots[1].attachment;
    return (shown < s_skeleton.count.attachments) ? s_skeleton.attachments[shown].skin : REDDO2D_NONE;
}

// The pinned skins of Spine. The active skin wins where it is not one of them, and then the top pin wins
static void pins_checked(void)
{
    const unsigned int crowned[2] = {1u, 2u};
    const unsigned int gloved[2] = {2u, 1u};
    const unsigned int past[2] = {9u, 2u};
    cli_check((sleeve_skin(REDDO2D_NONE, crowned, 2u) == 1u) && (sleeve_skin(REDDO2D_NONE, gloved, 2u) == 2u),
              "the attachment of the top pinned skin wins");
    cli_check((sleeve_skin(1u, gloved, 1u) == 1u) && (sleeve_skin(1u, gloved, 2u) == 2u),
              "the active skin wins over the pins, but where it is one of them");
    cli_check(bit_of(s_pose.bones_active, 2u) && bit_of(s_pose.constraints_active, 0u) &&
                  (s_pose.slots[0].attachment != REDDO2D_NONE),
              "the bones and the constraints of each pinned skin are active");
    cli_check(sleeve_skin(REDDO2D_NONE, past, 2u) == 2u, "a pin past the table of the skins changes nothing");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    no_skin_checked();
    skin_checked();
    every_bone_checked();
    pins_checked();
    return cli_on_check();
}
