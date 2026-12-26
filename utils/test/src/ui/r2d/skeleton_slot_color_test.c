// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slot_color_test.c: the check of the color of a `slot` and of its changes, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_slot_color.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

#define BOTH (R2D_SKELETON_SLOT_COLOR_BIT | R2D_SKELETON_SLOT_ALPHA_BIT)

static unsigned int s_changed[REDDO2D_SLOTS];
static unsigned int s_keying[REDDO2D_SLOTS];
static float s_changes[REDDO2D_SLOTS][R2D_SKELETON_SLOT_CHANNELS];
static Reddo2dPose s_pose;

static void colors_checked(void)
{
    cli_check((EMBED_CALL(r2d_skeleton_slot_color.parts, R2dSkeletonSlotColorCfg, .color = 0x11223344u,
                          .other = 0x11223355u) == R2D_SKELETON_SLOT_ALPHA_BIT) &&
                  (EMBED_CALL(r2d_skeleton_slot_color.parts, R2dSkeletonSlotColorCfg, .color = 0x11223344u,
                              .other = 0x10223344u) == R2D_SKELETON_SLOT_COLOR_BIT) &&
                  (EMBED_CALL(r2d_skeleton_slot_color.parts, R2dSkeletonSlotColorCfg, .color = 5u, .other = 5u) == 0u),
              "two colors differ in the color, in the alpha, or in none");
    cli_check((EMBED_CALL(r2d_skeleton_slot_color.mixed, R2dSkeletonSlotColorCfg, .color = 0x11223344u,
                          .other = 0xaabbccddu, .parts = R2D_SKELETON_SLOT_COLOR_BIT) == 0x112233ddu) &&
                  (EMBED_CALL(r2d_skeleton_slot_color.mixed, R2dSkeletonSlotColorCfg, .color = 0x11223344u,
                              .other = 0xaabbccddu, .parts = R2D_SKELETON_SLOT_ALPHA_BIT) == 0xaabbcc44u),
              "a part of a color leaves the other part");
}

static void changes_checked(void)
{
    static const Reddo2dSkeleton s_skeleton = {.count = {.slots = 2u}};
    s_pose.skeleton = &s_skeleton;
    s_pose.slots[1].color[3] = 0.5f;
    EMBED_CALL(r2d_skeleton_slot_color.put, R2dSkeletonSlotColorCfg, .change = s_changes[1],
               .parts = R2D_SKELETON_SLOT_COLOR_BIT, .color = 0xff000033u, .dark = 0x0000ffu);
    s_changed[1] = R2D_SKELETON_SLOT_COLOR_BIT;
    cli_check((s_changes[1][0] == 1.0f) && (s_changes[1][3] == 0.0f) &&
                  (s_changes[1][R2D_SKELETON_SLOT_LIGHTS + 2u] == 1.0f),
              "a change of the color takes the dark color, and leaves the alpha");
    const R2dSkeletonSlotColorCfg pose = {.pose = &s_pose, .changes_read = s_changes, .changed_read = s_changed};
    r2d_skeleton_slot_color.posed(&pose);
    cli_check((s_pose.slots[1].color[0] == 1.0f) && (s_pose.slots[1].color[3] == 0.5f) &&
                  (s_pose.slots[1].dark[2] == 1.0f) && (s_pose.slots[0].color[0] == 0.0f),
              "the pose takes the changed part alone");
    cli_check(r2d_skeleton_slot_color.held(&pose), "a change holds");
    s_keying[1] = BOTH;
    R2dSkeletonSlotColorCfg keys = {.changed = s_changed, .keying = s_keying};
    r2d_skeleton_slot_color.keyed(&keys);
    cli_check((s_changed[1] != 0u) && (s_keying[1] == 0u), "a change stays where no key goes into the text");
    s_keying[1] = BOTH;
    keys.written = 1;
    r2d_skeleton_slot_color.keyed(&keys);
    cli_check(!r2d_skeleton_slot_color.held(&pose), "a change with a key goes");
}

static void states_checked(void)
{
    R2dSkeletonSlotColorCfg read = {.part = R2D_SKELETON_SLOT_COLOR, .parts = R2D_SKELETON_SLOT_ALPHA_BIT};
    cli_check(r2d_skeleton_slot_color.state(&read) == R2D_SKELETON_EDITOR_KEY_CHANGED,
              "one button shows the change of each part");
    read.separate = 1;
    cli_check(r2d_skeleton_slot_color.state(&read) == R2D_SKELETON_EDITOR_KEY_NONE,
              "two buttons show the changes of their own parts");
    read.own = 1;
    cli_check(r2d_skeleton_slot_color.state(&read) == R2D_SKELETON_EDITOR_KEY_KEYED, "a key of the part shows");
    read.separate = 0;
    read.parts = 0u;
    cli_check(r2d_skeleton_slot_color.state(&read) == R2D_SKELETON_EDITOR_KEY_NONE,
              "one button shows no key of a part alone");
    read.whole = 1;
    cli_check(r2d_skeleton_slot_color.state(&read) == R2D_SKELETON_EDITOR_KEY_KEYED, "a key of both parts shows");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    colors_checked();
    changes_checked();
    states_checked();
    return cli_on_check();
}
