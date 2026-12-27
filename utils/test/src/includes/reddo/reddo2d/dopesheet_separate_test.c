// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_separate_test.c: the check of Separate for the keys of a bone. Separate on gives each key of both a key of
// X and a key of Y, with its curve. Separate off gives the first text again. Keys of X and of Y at different times
// join into keys of both, and the pose of the bone stays. A key of one axis leaves the other axis as it is
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
// the room of the keys of a take, and the bytes of its text
#define CHECK_KEYS 16u
#define CHECK_TEXT 2048u
// the times of the pose that the check compares, over one second
#define CHECK_TIMES 40u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

static const char s_head[] = "skeleton p\n"
                             "fps 10\n"
                             "bone root\n"
                             "bone root.child x 4\n"
                             "animation go\n";

// Keys of both. The first has the curve of its time, the second a bezier of its own, and the third no next key
static const char s_both[] = "time 0 curve stepped\n"
                             "root.rotate(deg 0)\n"
                             "root.child.translate(px 1 2)\n"
                             "time 0.4\n"
                             "root.child.translate(px 5 6) curve bezier 0.5 5 0.6 7 0.7 6 0.8 9\n"
                             "time 1\n"
                             "root.child.translate(px 9 10)\n";

static const char s_apart[] = "time 0 curve stepped\n"
                              "root.rotate(deg 0)\n"
                              "root.child.translatex(px 1)\n"
                              "root.child.translatey(px 2)\n"
                              "time 0.4\n"
                              "root.child.translatex(px 5) curve bezier 0.5 5 0.6 7\n"
                              "root.child.translatey(px 6) curve bezier 0.7 6 0.8 9\n"
                              "time 1\n"
                              "root.child.translatex(px 9)\n"
                              "root.child.translatey(px 10)\n";

// Keys of X and of Y at different times: a line and a bezier of X, and two lines of Y that begin late
static const char s_mixed[] = "time 0\n"
                              "root.child.scalex(1)\n"
                              "time 0.2\n"
                              "root.child.scaley(1)\n"
                              "time 0.5\n"
                              "root.child.scalex(2) curve bezier 0.6 2 0.7 4\n"
                              "time 0.7\n"
                              "root.child.scaley(3)\n"
                              "time 1\n"
                              "root.child.scalex(4)\n";

// a line at each time of the first half, and the bezier in two parts after it
static const unsigned int s_mixed_keys = 5u;

// the key of X alone at the frame 4, which has the value 7 and keeps its curve
static const char s_keyed[] = "time 0 curve stepped\n"
                              "root.rotate(deg 0)\n"
                              "root.child.translatex(px 1)\n"
                              "root.child.translatey(px 2)\n"
                              "time 0.4\n"
                              "root.child.translatex(px 7) curve bezier 0.5 7 0.6 7\n"
                              "root.child.translatey(px 6) curve bezier 0.7 6 0.8 9\n"
                              "time 1\n"
                              "root.child.translatex(px 9)\n"
                              "root.child.translatey(px 10)\n";

// The text of an animation with the body `body` read into the skeleton of the check. The whole text goes into `whole`,
// CHECK_TEXT bytes, and its length into `length`. 1 where it reads whole
static int body_read(const char *body, unsigned int body_length, char *whole, unsigned int *length)
{
    VerbaLinea joined = mmgr_line_over(whole, CHECK_TEXT);
    (void)mmgr_line_put(&joined, s_head);
    (void)mmgr_line_put_n(&joined, body, body_length);
    (void)mmgr_line_put(&joined, "end\n");
    // the text of the check is far inside an unsigned int
    *length = (unsigned int)joined.at;
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = whole, .length = *length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = whole, .length = *length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// An act on the keys of the child: the tool, and Separate at 1 or 0. Where `keys` is 1, the act is a key of X alone at
// the frame 4 with the value 7
typedef struct
{
    const char *body;
    unsigned int tool;
    unsigned int separate;
    int keys;
} SeparateCase;

// The body of `each` after its act, into `put`. The answer is its length, 0 where a call refuses
static unsigned int case_put(const SeparateCase *each, VerbaLinea *put)
{
    char whole[CHECK_TEXT];
    unsigned int length = 0u;
    // a body of the check is far inside an unsigned int
    const unsigned int body_length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = each->body, .cap = CHECK_TEXT);
    Reddo2dDopesheetEntry entries[CHECK_KEYS];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    if (!body_read(each->body, body_length, whole, &length) ||
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = whole, .length = length, .body_out = &body, .entries_out = entries,
                    .entries_room = CHECK_KEYS, .entries_count_out = &count, .owner = g_view_owner) != REDDO2D_READ))
    {
        return 0u;
    }
    static char s_text[2u * CHECK_TEXT];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = whole + body.from, .bytes = body.bytes);
    unsigned int bytes = body.bytes;
    const Reddo2dPoseValues values = {.x = 11.0f, .y = 50.0f, .scale_x = 1.0f, .scale_y = 1.0f};
    const int acted = each->keys
                          ? EMBED_CALL(reddo2d_dopesheet.keyed, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                                       .animation = 0u, .bone = 1u, .tool = each->tool, .axis = 1u, .frame = 4u,
                                       .values_read = &values, .entries = entries, .entries_count = count,
                                       .entries_room = CHECK_KEYS, .entries_count_out = &count, .text_out = s_text,
                                       .length = bytes, .text_room = EMBED_SIZEOF(s_text), .length_out = &bytes)
                          : EMBED_CALL(reddo2d_dopesheet.separated, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                                       .animation = 0u, .bone = 1u, .tool = each->tool, .separate = each->separate,
                                       .entries = entries, .entries_count = count, .entries_room = CHECK_KEYS,
                                       .entries_count_out = &count, .text_out = s_text, .length = bytes,
                                       .text_room = EMBED_SIZEOF(s_text), .length_out = &bytes, .owner = g_view_owner);
    unsigned int lines = 0u;
    const int written =
        acted && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_text,
                            .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.0,
                            .out = put, .lines_out = &lines, .owner = g_view_owner);
    return written ? (unsigned int)put->at : 0u;
}

// 1 where the act of `each` gives the body `wanted`
static int case_matches(const SeparateCase *each, const char *wanted)
{
    char text[CHECK_TEXT];
    VerbaLinea put = mmgr_line_over(text, EMBED_SIZEOF(text));
    const unsigned int length = case_put(each, &put);
    return (length != 0u) && (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = wanted, .cap = CHECK_TEXT) == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text, .other = wanted, .bytes = length) == 0);
}

// The scale of the child of the skeleton of the check at each time of CHECK_TIMES, across and up, into `scales`
static void scales_posed(float (*scales)[2])
{
    for (unsigned int at = 0u; at < CHECK_TIMES; at += 1u)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u,
                   .time = (double)at / (double)CHECK_TIMES);
        scales[at][0] = s_pose.bones[1].local.scale_x;
        scales[at][1] = s_pose.bones[1].local.scale_y;
    }
}

// the join of keys at different times. A key of both stands at each time, and the bone keeps its pose at each time
static void mixed_checked(void)
{
    char whole[CHECK_TEXT];
    unsigned int length = 0u;
    float before[CHECK_TIMES][2];
    float after[CHECK_TIMES][2];
    int read = body_read(s_mixed, (unsigned int)(EMBED_SIZEOF(s_mixed) - 1u), whole, &length);
    scales_posed(before);
    char text[CHECK_TEXT];
    VerbaLinea put = mmgr_line_over(text, EMBED_SIZEOF(text));
    const unsigned int joined = case_put(&(SeparateCase){s_mixed, REDDO2D_TOOL_SCALE, 0u, 0}, &put);
    read = read && (joined != 0u) && body_read(text, joined, whole, &length);
    int both = read && (s_skeleton.animations[0].keys == s_mixed_keys);
    for (unsigned int at = 0u; both && (at < s_mixed_keys); at += 1u)
    {
        both = s_skeleton.keys[s_skeleton.animations[0].first_key + at].timeline == REDDO2D_TIMELINE_SCALE;
    }
    cli_check(both, "Separate off puts a key of both at each time of a key of X or of Y");
    scales_posed(after);
    float most = 0.0f;
    for (unsigned int at = 0u; at < CHECK_TIMES; at += 1u)
    {
        most = arith_max_f32(most, arith_abs_f32(after[at][0] - before[at][0]));
        most = arith_max_f32(most, arith_abs_f32(after[at][1] - before[at][1]));
    }
    // the pose follows a bezier by ten lines, and a bezier in two parts has twice as many
    cli_check(most < 0.03f, "the bone keeps its scale at each time across the join");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(case_matches(&(SeparateCase){s_both, REDDO2D_TOOL_TRANSLATE, 1u, 0}, s_apart),
              "Separate on gives a key of X and a key of Y for each key of both, with its curve");
    cli_check(case_matches(&(SeparateCase){s_apart, REDDO2D_TOOL_TRANSLATE, 0u, 0}, s_both),
              "Separate off gives the keys of both again");
    cli_check(case_matches(&(SeparateCase){s_both, REDDO2D_TOOL_SCALE, 1u, 0}, s_both) &&
                  case_matches(&(SeparateCase){s_both, REDDO2D_TOOL_TRANSLATE, 0u, 0}, s_both),
              "keys of another tool stay, and keys of both stay with Separate off");
    cli_check(case_matches(&(SeparateCase){s_apart, REDDO2D_TOOL_TRANSLATE, 0u, 1}, s_keyed),
              "a key of X alone leaves the key of Y as it is");
    mixed_checked();
    return cli_on_check();
}
