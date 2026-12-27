// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_color_test.c: the check of the color keys of a `slot`. A put gives a key of the color with its alpha, of
// the color alone or of the alpha alone. Separate on gives each key of both a key of each part, and off joins them
// again. Tint Black gives the `slot` and each of its color keys a dark color, or takes it out
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet.h"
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

static const char s_plain[] = "skeleton p\n"
                              "fps 10\n"
                              "bone root\n"
                              "slot root.hand color 80ff00ff\n"
                              "slot root.hat\n"
                              "animation go\n";
static const char s_dark[] = "skeleton p\n"
                             "fps 10\n"
                             "bone root\n"
                             "slot root.hand color 80ff00ff dark 000000\n"
                             "slot root.hat\n"
                             "animation go\n";

// keys of the color with its alpha: the curve of a time, a bezier of its own, and the last key
static const char s_both[] = "time 0 curve stepped\n"
                             "root.rotate(deg 0)\n"
                             "root.hand.rgba(ff8040ff)\n"
                             "time 0.4\n"
                             "root.hand.rgba(ffffff00) curve bezier 0.5 1 0.6 1 0.5 1 0.6 0.5 0.5 1 0.6 0 0.7 0 0.8 1\n"
                             "root.hat.rgba(ffffffff)\n"
                             "time 1\n"
                             "root.hand.rgba(ff8000ff)\n";

static const char s_apart[] = "time 0 curve stepped\n"
                              "root.rotate(deg 0)\n"
                              "root.hand.rgb(ff8040)\n"
                              "root.hand.alpha(1)\n"
                              "time 0.4\n"
                              "root.hand.rgb(ffffff) curve bezier 0.5 1 0.6 1 0.5 1 0.6 0.5 0.5 1 0.6 0\n"
                              "root.hand.alpha(0) curve bezier 0.7 0 0.8 1\n"
                              "root.hat.rgba(ffffffff)\n"
                              "time 1\n"
                              "root.hand.rgb(ff8000)\n"
                              "root.hand.alpha(1)\n";

// the keys of both with a dark color
static const char s_tinted[] = "time 0 curve stepped\n"
                               "root.rotate(deg 0)\n"
                               "root.hand.rgba2(ff8040ff 000000)\n"
                               "time 0.4\n"
                               "root.hand.rgba2(ffffff00 000000) curve bezier 0.5 1 0.6 1 0.5 1 0.6 0.5 0.5 1 0.6 0 "
                               "0.7 0 0.8 1 0.5 0 0.6 0 0.5 0 0.6 0 0.5 0 0.6 0\n"
                               "root.hat.rgba(ffffffff)\n"
                               "time 1\n"
                               "root.hand.rgba2(ff8000ff 000000)\n";
static const char s_tinted_apart[] = "time 0\n"
                                     "root.hand.rgb2(ff8040 102030)\n"
                                     "root.hand.alpha(0.5)\n";
static const char s_tinted_both[] = "time 0\n"
                                    "root.hand.rgba2(ff804080 102030)\n";

// keys of the color and of the alpha at different times, and the count of the times
static const char s_mixed[] = "time 0\n"
                              "root.hand.rgb(ff0000)\n"
                              "time 0.3\n"
                              "root.hand.alpha(1)\n"
                              "time 0.6\n"
                              "root.hand.rgb(00ff00)\n"
                              "time 1\n"
                              "root.hand.alpha(0)\n";
static const unsigned int s_mixed_keys = 4u;

// a key at a frame with no key, and the places of the keys that a put replaces
static const char s_one[] = "time 0\n"
                            "root.rotate(deg 0)\n";
static const char s_one_keyed[] = "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 0.4\n"
                                  "root.hand.rgba(ff804033)\n";
static const char s_one_alpha[] = "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 0.4\n"
                                  "root.hand.alpha(0.2)\n";
static const char s_one_dark[] = "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "time 0.4\n"
                                 "root.hand.rgb2(ff8040 0000ff)\n";
static const char s_apart_alpha[] = "time 0.4\n"
                                    "root.hand.rgb(ffffff)\n"
                                    "root.hand.alpha(0.2)\n";
static const char s_apart_first[] = "time 0.4\n"
                                    "root.hand.rgb(ffffff)\n"
                                    "root.hand.alpha(1)\n";

// The text of an animation with the head `head` and the body `body` read into the skeleton of the check. The whole text
// goes into `whole`, CHECK_TEXT bytes, and its length into `length`. 1 where it reads whole
static int body_read(const char *head, const char *body, unsigned int body_length, char *whole, unsigned int *length)
{
    VerbaLinea joined = mmgr_line_over(whole, CHECK_TEXT);
    (void)mmgr_line_put(&joined, head);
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

// the count of the bytes of the text `text` of the check
static unsigned int text_length(const char *text)
{
    // a text of the check is far inside an unsigned int
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
}

// An act on the color keys of the hand: the head and the body, and Separate at 1 or 0. Where `timeline` is not 0, the
// act is a key of that timeline at the frame 4
typedef struct
{
    const char *head;
    const char *body;
    unsigned int separate;
    unsigned int timeline;
} ColorCase;

// The body of `each` after its act, into `put`. The answer is its length, 0 where a call refuses
static unsigned int case_put(const ColorCase *each, VerbaLinea *put)
{
    static const float s_numbers[7] = {1.0f, 0.5f, 0.25f, 0.2f, 0.0f, 0.0f, 1.0f};
    char whole[CHECK_TEXT];
    unsigned int length = 0u;
    Reddo2dDopesheetEntry entries[CHECK_KEYS];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    if (!body_read(each->head, each->body, text_length(each->body), whole, &length) ||
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = whole, .length = length, .body_out = &body, .entries_out = entries,
                    .entries_room = CHECK_KEYS, .entries_count_out = &count, .owner = g_view_owner) != REDDO2D_READ))
    {
        return 0u;
    }
    static char s_text[2u * CHECK_TEXT];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = whole + body.from, .bytes = body.bytes);
    unsigned int bytes = body.bytes;
    const Reddo2dDopesheetCfg act = {.skeleton_read = &s_skeleton,
                                     .slot = 0u,
                                     .separate = each->separate,
                                     .timeline = each->timeline,
                                     .numbers_read = s_numbers,
                                     .frame = 4u,
                                     .entries = entries,
                                     .entries_count = count,
                                     .entries_room = CHECK_KEYS,
                                     .entries_count_out = &count,
                                     .text_out = s_text,
                                     .length = bytes,
                                     .text_room = EMBED_SIZEOF(s_text),
                                     .length_out = &bytes,
                                     .owner = g_view_owner};
    const int acted = (each->timeline != 0u) ? reddo2d_dopesheet.colored(&act) : reddo2d_dopesheet.faded(&act);
    unsigned int lines = 0u;
    const int written =
        acted && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_text,
                            .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.0,
                            .out = put, .lines_out = &lines, .owner = g_view_owner);
    return written ? (unsigned int)put->at : 0u;
}

// 1 where the act of `each` gives the body `wanted`
static int case_matches(const ColorCase *each, const char *wanted)
{
    char text[CHECK_TEXT];
    VerbaLinea put = mmgr_line_over(text, EMBED_SIZEOF(text));
    const unsigned int length = case_put(each, &put);
    return (length != 0u) && (text_length(wanted) == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text, .other = wanted, .bytes = length) == 0);
}

// the color of the hand of the skeleton of the check at each time of CHECK_TIMES, into `colors`
static void colors_posed(float (*colors)[4])
{
    for (unsigned int at = 0u; at < CHECK_TIMES; at += 1u)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u,
                   .time = (double)at / (double)CHECK_TIMES);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = colors[at], .src = s_pose.slots[0].color,
                   .bytes = EMBED_SIZEOF(colors[at]));
    }
}

// the join of keys at different times. A key of both stands at each time, and the hand keeps its color at each time
static void mixed_checked(void)
{
    char whole[CHECK_TEXT];
    unsigned int length = 0u;
    float before[CHECK_TIMES][4];
    float after[CHECK_TIMES][4];
    int read = body_read(s_plain, s_mixed, text_length(s_mixed), whole, &length);
    colors_posed(before);
    char text[CHECK_TEXT];
    VerbaLinea put = mmgr_line_over(text, EMBED_SIZEOF(text));
    const unsigned int joined = case_put(&(ColorCase){s_plain, s_mixed, 0u, 0u}, &put);
    read = read && (joined != 0u) && body_read(s_plain, text, joined, whole, &length);
    int both = read && (s_skeleton.animations[0].keys == s_mixed_keys);
    for (unsigned int at = 0u; both && (at < s_mixed_keys); at += 1u)
    {
        both = s_skeleton.keys[s_skeleton.animations[0].first_key + at].timeline == REDDO2D_TIMELINE_RGBA;
    }
    cli_check(both, "Separate off puts a key of both at each time of a key of the color or of the alpha");
    colors_posed(after);
    float most = 0.0f;
    for (unsigned int at = 0u; at < CHECK_TIMES; at += 1u)
    {
        for (unsigned int channel = 0u; channel < 4u; channel += 1u)
        {
            most = arith_max_f32(most, arith_abs_f32(after[at][channel] - before[at][channel]));
        }
    }
    // the digits of a color round a channel by half a byte
    cli_check(most < 0.03f, "the hand keeps its color at each time across the join");
}

// The join where the alpha has its first key after a key of the color. The setup pose holds the alpha up to that key
static void held_checked(void)
{
    static const char s_held[] = "time 0\n"
                                 "root.hand.rgb(ff0000)\n"
                                 "time 0.4\n"
                                 "root.hand.alpha(0)\n"
                                 "time 0.8\n"
                                 "root.hand.rgb(00ff00)\n";
    char whole[CHECK_TEXT];
    unsigned int length = 0u;
    char text[CHECK_TEXT];
    VerbaLinea put = mmgr_line_over(text, EMBED_SIZEOF(text));
    const unsigned int joined = case_put(&(ColorCase){s_plain, s_held, 0u, 0u}, &put);
    float colors[CHECK_TIMES][4] = {{0.0f}};
    const int read = (joined != 0u) && body_read(s_plain, text, joined, whole, &length);
    if (read)
    {
        colors_posed(colors);
    }
    // the middle of the step to the key of the alpha, and that key
    const unsigned int middle = CHECK_TIMES / 5u;
    const unsigned int key = (2u * CHECK_TIMES) / 5u;
    cli_check(read && (colors[middle][3] > 0.9f) && (colors[key][3] < 0.01f),
              "the setup pose holds the alpha up to its first key across the join");
}

// Tint Black turned to `tint` on the text of `head` and `body`. 1 where the text then has the head `wanted_head` and
// the body `wanted`
static int tint_matches(const char *head, const char *body, unsigned int tint, const char *wanted_head,
                        const char *wanted)
{
    char whole[CHECK_TEXT];
    unsigned int length = 0u;
    char text[CHECK_TEXT];
    VerbaLinea out = mmgr_line_over(text, EMBED_SIZEOF(text));
    unsigned int lines[2] = {0u, 0u};
    if (!body_read(head, body, text_length(body), whole, &length) ||
        !EMBED_CALL(reddo2d_dopesheet.tinted, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .slot = 0u,
                    .tint = tint, .text = whole, .length = length, .out = &out, .lines_out = lines))
    {
        return 0;
    }
    char joined[CHECK_TEXT];
    VerbaLinea all = mmgr_line_over(joined, EMBED_SIZEOF(joined));
    unsigned int at = 0u;
    for (unsigned int line = 1u; at < length; line += 1u)
    {
        const char *const end =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = whole + at, .val = '\n', .bytes = (embed_word)(length - at));
        // each line of the check has its end
        const unsigned int next = (unsigned int)(end - whole) + 1u;
        if (line == lines[0])
        {
            (void)mmgr_line_put_n(&all, text, out.at);
        }
        if ((line < lines[0]) || (line >= lines[1]))
        {
            (void)mmgr_line_put_n(&all, whole + at, next - at);
        }
        at = next;
    }
    char asked[CHECK_TEXT];
    unsigned int asked_length = 0u;
    return body_read(wanted_head, wanted, text_length(wanted), asked, &asked_length) &&
           ((unsigned int)all.at == asked_length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = joined, .other = asked, .bytes = asked_length) == 0);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(case_matches(&(ColorCase){s_plain, s_one, 0u, REDDO2D_TIMELINE_RGBA}, s_one_keyed),
              "a key of the color holds its alpha too");
    cli_check(case_matches(&(ColorCase){s_plain, s_one, 0u, REDDO2D_TIMELINE_ALPHA}, s_one_alpha),
              "a key of the alpha is a number");
    cli_check(case_matches(&(ColorCase){s_dark, s_one, 0u, REDDO2D_TIMELINE_RGB2}, s_one_dark),
              "a key of the color alone holds the dark color");
    cli_check(case_matches(&(ColorCase){s_plain, s_apart_first, 0u, REDDO2D_TIMELINE_ALPHA}, s_apart_alpha),
              "a key of the alpha takes the place of the key of the alpha, and the color stays");
    cli_check(case_matches(&(ColorCase){s_plain, s_apart_first, 0u, REDDO2D_TIMELINE_RGBA},
                           "time 0.4\nroot.hand.rgba(ff804033)\n"),
              "a key of both takes the place of each of them");
    cli_check(case_matches(&(ColorCase){s_plain, s_both, 1u, 0u}, s_apart),
              "Separate on gives a key of the color and a key of the alpha for each key of both, with its curve");
    cli_check(case_matches(&(ColorCase){s_plain, s_apart, 0u, 0u}, s_both),
              "Separate off gives the keys of both again");
    cli_check(case_matches(&(ColorCase){s_dark, s_tinted_apart, 0u, 0u}, s_tinted_both) &&
                  case_matches(&(ColorCase){s_dark, s_tinted, 0u, 0u}, s_tinted),
              "the dark color goes with the color");
    mixed_checked();
    held_checked();
    cli_check(tint_matches(s_plain, s_both, 1u, s_dark, s_tinted),
              "Tint Black on gives the slot and each of its keys a black dark color");
    cli_check(tint_matches(s_dark, s_tinted, 0u, s_plain, s_both), "Tint Black off takes each dark color out");
    cli_check(tint_matches(s_plain,
                           "time 0\nroot.hand.rgb(ff0000)\ntime 0.4\nroot.hand.rgba(00ff00ff)\ntime 1\n"
                           "root.hand.rgb(0000ff)\n",
                           1u, s_dark,
                           "time 0\nroot.hand.rgb2(ff0000 000000)\ntime 0.4\nroot.hand.rgba2(00ff00ff 000000)\n"
                           "time 1\nroot.hand.rgb2(0000ff 000000)\n"),
              "keys with an alpha between keys with none take the dark color too");
    return cli_on_check();
}
