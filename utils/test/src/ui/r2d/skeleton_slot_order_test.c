// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slot_order_test.c: the check of the draw order and of the keys apart, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_separate.h"
#include "../../../../../ui/r2d/skeleton/skeleton_slot_order.h"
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

// `walk` moves the `slot` a to the front at the frame 5. It keys the arm apart, and the leg together
static const char s_text[] = "skeleton o\nfps 10\nbone root\nbone root.arm\nbone root.leg\nslot root.a\nslot root.b\n"
                             "slot root.c\nanimation walk\ntime 0\nroot.a.draworder(0)\nroot.arm.translatex(px 1)\n"
                             "root.leg.translate(px 1 1)\nroot.b.rgb(ff0000)\nroot.c.rgba(ff0000ff)\ntime 0.5\n"
                             "root.a.draworder(2)\nend\nanimation run\ntime 0\nroot.arm.rotate(deg 4)\nend\n";

// 1 where the `count` slots at `order` are those of `next`
static int ordered(const unsigned int *order, const unsigned int *next, unsigned int count)
{
    int same = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        same = same && (order[at] == next[at]);
    }
    return same;
}

static void orders_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    R2dSkeletonSlotMove moves[4];
    const unsigned int count = EMBED_CALL(r2d_skeleton_slot_order.keys, R2dSkeletonSlotOrderCfg,
                                          .skeleton_read = skeleton, .animation = 0u, .moves_out = moves, .room = 4u);
    cli_check((count == 2u) && (moves[1].frame == (5u * REDDO2D_DOPESHEET_PARTS)) && (moves[1].slot == 0u) &&
                  (moves[1].places == 2LL),
              "each key of the draw order gives its frame, its slot and its places");
    cli_check(EMBED_CALL(r2d_skeleton_slot_order.keys, R2dSkeletonSlotOrderCfg, .skeleton_read = skeleton,
                         .animation = 0u, .moves_out = moves, .room = 1u) == 1u,
              "a full table keeps the moves that fit");
    (void)EMBED_CALL(r2d_skeleton_slot_order.keys, R2dSkeletonSlotOrderCfg, .skeleton_read = skeleton, .animation = 0u,
                     .moves_out = moves, .room = 4u);
    cli_check((EMBED_CALL(r2d_skeleton_slot_order.last, R2dSkeletonSlotOrderCfg, .moves_read = moves, .count = 2u,
                          .place = 4u * REDDO2D_DOPESHEET_PARTS) == 0u) &&
                  (EMBED_CALL(r2d_skeleton_slot_order.last, R2dSkeletonSlotOrderCfg, .moves_read = moves, .count = 2u,
                              .place = 9u * REDDO2D_DOPESHEET_PARTS) == moves[1].frame) &&
                  (EMBED_CALL(r2d_skeleton_slot_order.last, R2dSkeletonSlotOrderCfg, .moves_read = moves,
                              .count = 0u) == REDDO2D_NONE),
              "the last key up to a frame gives the order there");
    unsigned int order[REDDO2D_SLOTS] = {0u};
    EMBED_CALL(r2d_skeleton_slot_order.shown, R2dSkeletonSlotOrderCfg, .moves_read = moves, .count = 2u,
               .place = moves[1].frame, .slots = 3u, .order_out = order);
    cli_check(ordered(order, (const unsigned int[3]){1u, 2u, 0u}, 3u), "a key moves its slot to the front");
    EMBED_CALL(r2d_skeleton_slot_order.shown, R2dSkeletonSlotOrderCfg, .moves_read = moves, .count = 2u,
               .place = REDDO2D_NONE, .slots = 3u, .order_out = order);
    cli_check(ordered(order, (const unsigned int[3]){0u, 1u, 2u}, 3u), "with no key, the slots have their setup order");
    cli_check(EMBED_CALL(r2d_skeleton_slot_order.moved, R2dSkeletonSlotOrderCfg, .order_out = order, .slots = 3u,
                         .slot = 2u, .count = 1u, .place = 0u) &&
                  ordered(order, (const unsigned int[3]){2u, 0u, 1u}, 3u),
              "a move keeps the order of the other slots");
    cli_check(!EMBED_CALL(r2d_skeleton_slot_order.moved, R2dSkeletonSlotOrderCfg, .order_out = order, .slots = 3u,
                          .slot = 2u, .count = 1u, .place = 0u) &&
                  !EMBED_CALL(r2d_skeleton_slot_order.moved, R2dSkeletonSlotOrderCfg, .order_out = order, .slots = 3u,
                              .slot = 2u, .count = 1u, .place = 3u),
              "a move to its own place or past the last one is none");
    unsigned int five[REDDO2D_SLOTS] = {0u, 1u, 2u, 3u, 4u};
    cli_check(EMBED_CALL(r2d_skeleton_slot_order.moved, R2dSkeletonSlotOrderCfg, .order_out = five, .slots = 5u,
                         .slot = 1u, .count = 2u, .place = 3u) &&
                  ordered(five, (const unsigned int[5]){0u, 3u, 4u, 1u, 2u}, 5u) &&
                  EMBED_CALL(r2d_skeleton_slot_order.moved, R2dSkeletonSlotOrderCfg, .order_out = five, .slots = 5u,
                             .slot = 4u, .count = 3u, .place = 0u) &&
                  ordered(five, (const unsigned int[5]){4u, 1u, 2u, 0u, 3u}, 5u),
              "a run of slots moves whole to the front and to the back");
    cli_check(!EMBED_CALL(r2d_skeleton_slot_order.moved, R2dSkeletonSlotOrderCfg, .order_out = five, .slots = 5u,
                          .slot = 0u, .count = 3u, .place = 0u),
              "a run past the end of the order is none");
    // two keys, and the names of the three slots with 32 bytes more for each
    cli_check(EMBED_CALL(r2d_skeleton_slot_order.room, R2dSkeletonSlotOrderCfg, .skeleton_read = skeleton) ==
                  (2u * 3u * (6u + 32u)),
              "the room holds each slot at each key");
    static const char s_names[3][REDDO2D_CHAIN_BYTES] = {"root.b", "root.x", "root.c"};
    cli_check(EMBED_CALL(r2d_skeleton_slot_order.renumbered, R2dSkeletonSlotOrderCfg, .skeleton_read = skeleton,
                         .names_read = s_names, .slots = 3u, .order_out = order) &&
                  ordered(order, (const unsigned int[3]){1u, 1u, 2u}, 3u),
              "a slot keeps its place by its name, and one with a new name keeps its number");
    cli_check(!EMBED_CALL(r2d_skeleton_slot_order.renumbered, R2dSkeletonSlotOrderCfg, .skeleton_read = skeleton,
                          .names_read = &s_names[2], .slots = 0u, .order_out = order),
              "no slot has no new number");
}

static R2dSkeletonSeparate s_before;
static R2dSkeletonSeparate s_after;

static void separates_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    const unsigned int translate = 1u << REDDO2D_TOOL_TRANSLATE;
    EMBED_CALL(r2d_skeleton_separate.followed, R2dSkeletonSeparateCfg, .skeleton_read = skeleton, .animation = 0u,
               .before_read = &s_before, .after_out = &s_after);
    cli_check((s_after.tools[1] == translate) && (s_after.tools[2] == 0u), "a key of X alone holds the bone apart");
    cli_check((s_after.faded[1] == 1u) && (s_after.faded[2] == 0u), "a key with no alpha holds the slot apart");
    const unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {6ULL};
    s_before = s_after;
    EMBED_CALL(r2d_skeleton_separate.turned, R2dSkeletonSeparateCfg, .before_read = &s_before, .picks_read = picks,
               .tool = REDDO2D_TOOL_SCALE, .separate = 1u, .after_out = &s_after);
    cli_check((s_after.tools[1] == (translate | (1u << REDDO2D_TOOL_SCALE))) &&
                  (s_after.tools[2] == (1u << REDDO2D_TOOL_SCALE)) && (s_after.tools[0] == 0u),
              "a press turns the tool of each picked bone");
    s_before = s_after;
    EMBED_CALL(r2d_skeleton_separate.followed, R2dSkeletonSeparateCfg, .skeleton_read = skeleton, .animation = 0u,
               .before_read = &s_before, .after_out = &s_after);
    cli_check(s_after.tools[2] == (1u << REDDO2D_TOOL_SCALE), "a tool with no key keeps its check");
    s_before = s_after;
    EMBED_CALL(r2d_skeleton_separate.followed, R2dSkeletonSeparateCfg, .skeleton_read = skeleton, .animation = 1u,
               .before_read = &s_before, .after_out = &s_after);
    cli_check((s_after.tools[1] == 0u) && (s_after.tools[2] == 0u) && (s_after.faded[1] == 0u),
              "a new animation has its own checks");
}

// the text read, and `use` called with its skeleton
static void text_used(void (*use)(const Reddo2dSkeleton *skeleton, void *context), const char *text, size_t length)
{
    int used = 0;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = text, .length = length, .use = use,
                     .context = &used, .owner = g_view_owner);
    cli_check(used, "the text reads");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    text_used(orders_used, s_text, sizeof(s_text) - 1u);
    text_used(separates_used, s_text, sizeof(s_text) - 1u);
    return cli_on_check();
}
