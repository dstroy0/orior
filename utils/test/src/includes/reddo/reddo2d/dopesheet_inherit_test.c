// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_inherit_test.c: the check of the `inherit` keys of a bone. A key goes in at a frame with no key. A key
// takes the place of the key at its frame. The text of the keys reads whole, and a pose of the animation has the
// inherit of the last key. A code past the last one changes nothing
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
// the room of the keys of a take, and the bytes of its text
#define CHECK_KEYS 8u
#define CHECK_TEXT 1024u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// The skeleton of the check. The animation keys the inherit of the child at the frame 1, and its turn at the frame 0
static const char s_text[] = "skeleton p\n"
                             "fps 10\n"
                             "bone root\n"
                             "bone root.child x 4\n"
                             "animation turn\n"
                             "time 0\n"
                             "root.child.rotate(deg 0)\n"
                             "time 0.1\n"
                             "root.child.inherit(noScale)\n"
                             "end\n";

// the body that the keys must give, with the key of the frame 1 changed and a new key at the frame 3
static const char s_inherited[] = "time 0\n"
                                  "root.child.rotate(deg 0)\n"
                                  "time 0.1\n"
                                  "root.child.inherit(onlyTranslation)\n"
                                  "time 0.3\n"
                                  "root.child.inherit(normal)\n";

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

// the inherit of the child in the pose of the animation at the time `time`
static unsigned int child_inherit(double time)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = time);
    return s_pose.bones[1].local.inherit;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    Reddo2dDopesheetEntry entries[CHECK_KEYS];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int keyed = text_read(s_text, (unsigned int)(EMBED_SIZEOF(s_text) - 1u)) &&
                (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                            .text = s_text, .length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u), .body_out = &body,
                            .entries_out = entries, .entries_room = CHECK_KEYS, .entries_count_out = &count,
                            .owner = g_view_owner) == REDDO2D_READ);
    char text[CHECK_TEXT];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = s_text + body.from, .bytes = body.bytes);
    unsigned int length = body.bytes;
    const unsigned int frames[2] = {1u, 3u};
    const unsigned int codes[2] = {REDDO2D_INHERIT_ONLY_TRANSLATION, REDDO2D_INHERIT_NORMAL};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        keyed = keyed &&
                EMBED_CALL(reddo2d_dopesheet.inherited, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                           .animation = 0u, .bone = 1u, .inherit = codes[at], .frame = frames[at], .entries = entries,
                           .entries_count = count, .entries_room = CHECK_KEYS, .entries_count_out = &count,
                           .text_out = text, .length = length, .text_room = EMBED_SIZEOF(text), .length_out = &length);
    }
    const unsigned int held[2] = {count, length};
    const int passed =
        EMBED_CALL(reddo2d_dopesheet.inherited, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                   .bone = 1u, .inherit = 5u, .frame = 2u, .entries = entries, .entries_count = count,
                   .entries_room = CHECK_KEYS, .entries_count_out = &count, .text_out = text, .length = length,
                   .text_room = EMBED_SIZEOF(text), .length_out = &length);
    cli_check(!passed && (count == held[0]) && (length == held[1]), "a code past the last inherit keys nothing");
    char put[CHECK_TEXT];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    keyed = keyed && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                .shift = 0.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    const embed_word wanted = EMBED_SIZEOF(s_inherited) - 1u;
    cli_check(keyed && (count == 3u) && (lines == 6u) && (out.at == wanted) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = s_inherited, .bytes = wanted) == 0),
              "each inherit key goes at its frame, and takes the place of the key there");
    char whole[CHECK_TEXT];
    VerbaLinea joined = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&joined, s_text, body.from);
    (void)mmgr_line_put(&joined, s_inherited);
    (void)mmgr_line_put(&joined, "end\n");
    // the text of the check is far inside an unsigned int
    cli_check(text_read(whole, (unsigned int)joined.at) && (s_skeleton.animations[0].keys == 3u),
              "the text of the inherit keys reads whole");
    cli_check((child_inherit(0.0) == REDDO2D_INHERIT_NORMAL) &&
                  (child_inherit(0.2) == REDDO2D_INHERIT_ONLY_TRANSLATION) &&
                  (child_inherit(0.3) == REDDO2D_INHERIT_NORMAL),
              "the bone inherits by the last key up to the time");
    return cli_on_check();
}
