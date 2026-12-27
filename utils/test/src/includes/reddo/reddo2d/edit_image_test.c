// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_image_test.c: the check of the images that drop on a bone, on a `slot` and on an attachment. Each case gives the
// whole text that the change must give. The new text must read, with a region at the line of the call
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 2048u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// the `length` bytes of `text` read into the skeleton of the check: 1 where they read whole
static int text_read(const char *text, unsigned int length)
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
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// the byte of the line `line` of `text` from 1, or its `length` for 0
static unsigned int line_byte(const char *text, unsigned int length, unsigned int line)
{
    unsigned int at = 0u;
    for (unsigned int passed = 1u; (line != 0u) && (passed < line) && (at < length); passed += 1u)
    {
        const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = text + at, .val = '\n', .bytes = length - at);
        // the line end lies inside the text of the check
        at = (next != EMBED_NULL) ? (unsigned int)(next - text) + 1u : length;
    }
    return (line != 0u) ? at : length;
}

// Where the images of a case go: the `slot`, the bone, and the attachment that gives its transform. With `placed`, they
// go to the place 10, 4 of the world
typedef struct
{
    unsigned int slot;
    unsigned int bone;
    unsigned int attachment;
    int placed;
} CheckDrop;

// 1 where the `count` images `images` at `drop` turn `text` into `expected`
static int dropped(const char *text, const CheckDrop *drop, const char *const *images, unsigned int count,
                   const char *expected)
{
    // a text of the check is under CHECK_TEXT
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
    char change[CHECK_TEXT];
    char whole[CHECK_TEXT];
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    VerbaLinea out = mmgr_line_over(change, EMBED_SIZEOF(change));
    if (!text_read(text, length))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .skin = REDDO2D_NONE, .pose = &s_pose);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    if (!EMBED_CALL(reddo2d_edit_image.made, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .text = text,
                    .length = length, .slot = drop->slot, .bone = drop->bone, .attachment = drop->attachment,
                    .pose_read = drop->placed ? &s_pose : EMBED_NULL, .x = 10.0f, .y = 4.0f, .words_read = images,
                    .count = count, .out = &out, .places_out = places, .lines_out = &line, .owner = g_view_owner))
    {
        return 0;
    }
    const unsigned int from = line_byte(text, length, places[0]);
    const unsigned int to = line_byte(text, length, places[1]);
    VerbaLinea made = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&made, text, from);
    (void)mmgr_line_put_n(&made, change, out.at);
    (void)mmgr_line_put_n(&made, text + to, (embed_word)length - to);
    const embed_word bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = expected, .cap = CHECK_TEXT);
    const int same =
        (made.at == bytes) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = whole, .other = expected, .bytes = bytes) == 0);
    // the new text is under CHECK_TEXT
    if (!same || !text_read(whole, (unsigned int)made.at))
    {
        return 0;
    }
    int found = 0;
    for (unsigned int at = 0u; at < s_skeleton.count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &s_skeleton.attachments[at];
        found = found || ((one->line == line) && (one->type == REDDO2D_ATTACHMENT_REGION));
    }
    return found;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    static const char s_text[] = "skeleton t\nbone root\nbone root.arm x 2 rotation 90\nslot root.hit attachment old\n"
                                 "skin default\nattachment root.hit.old region x 3 rotation 20 scaleY 2\nend\n";
    static const char *const s_images[3] = {"head", "red/head", "left arm.v2"};
    const CheckDrop bone = {.slot = REDDO2D_NONE, .bone = 0u, .attachment = REDDO2D_NONE};
    cli_check(dropped(s_text, &bone, s_images, 3u,
                      "skeleton t\nbone root\nbone root.arm x 2 rotation 90\nslot root.hit attachment old\n"
                      "slot root.head attachment head\nslot root.head2 attachment red/head\n"
                      "slot \"root.left arm-v2\" attachment \"left arm-v2\"\n"
                      "skin default\nattachment root.head.head region\nattachment root.head2.red/head region\n"
                      "attachment \"root.left arm-v2.left arm-v2\" region path \"left arm.v2\"\n"
                      "attachment root.hit.old region x 3 rotation 20 scaleY 2\nend\n"),
              "a bone takes a new slot for each image, with a number for a taken name and `path` for another name");
    const CheckDrop placed = {.slot = REDDO2D_NONE, .bone = 1u, .attachment = REDDO2D_NONE, .placed = 1};
    cli_check(dropped("skeleton t\nbone root\nbone root.arm x 2 rotation 90", &placed, s_images, 1u,
                      "skeleton t\nbone root\nbone root.arm x 2 rotation 90\nslot root.arm.head attachment head\n"
                      "skin default\nattachment root.arm.head.head region x 4 y -8\nend\n"),
              "an image at a place of the world stands there in the axes of its bone");
    const CheckDrop slot = {.slot = 0u, .bone = REDDO2D_NONE, .attachment = REDDO2D_NONE};
    cli_check(dropped(s_text, &slot, s_images, 2u,
                      "skeleton t\nbone root\nbone root.arm x 2 rotation 90\nslot root.hit attachment head\n"
                      "skin default\nattachment root.hit.head region\nattachment root.hit.red/head region\n"
                      "attachment root.hit.old region x 3 rotation 20 scaleY 2\nend\n"),
              "a slot takes each image, and shows the first one");
    static const char *const s_old[1] = {"old"};
    const CheckDrop item = {.slot = 0u, .bone = REDDO2D_NONE, .attachment = 0u};
    cli_check(dropped(s_text, &item, s_old, 1u,
                      "skeleton t\nbone root\nbone root.arm x 2 rotation 90\nslot root.hit attachment old2\n"
                      "skin default\nattachment root.hit.old2 region path old x 3 rotation 20 scaleY 2\n"
                      "attachment root.hit.old region x 3 rotation 20 scaleY 2\nend\n"),
              "an image on an attachment takes its transform, and a taken name takes a number");
    const CheckDrop past = {.slot = 9u, .bone = REDDO2D_NONE, .attachment = REDDO2D_NONE};
    cli_check(!dropped(s_text, &past, s_old, 1u, s_text) && !dropped(s_text, &bone, s_old, 0u, s_text),
              "a slot past its table and no image are refusals");
    cli_check(mmgr_owner_in_use(g_view_owner) == 0u, "each change gives its cells back");
    return cli_on_check();
}
