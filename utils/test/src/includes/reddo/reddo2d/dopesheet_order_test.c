// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_order_test.c: the check of the draw order. The moves of an order make the same order again. A key takes a
// statement for each `slot` that moves, in the place of the key that the frame has. A new order of the setup pose puts
// the `slot` statements in that order, and each key keeps its order. The Dopesheet has one row for the draw order.
//
// A key of a folder moves the slots of the folder alone, and each folder has a row of its own
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet_row.h"
#include "../../../../../../includes/reddo/reddo2d/draw_order.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
// the room of the keys of a take, and the bytes of its text
#define CHECK_KEYS 16u
#define CHECK_TEXT 2048u
// the slots of the skeleton of the check, and the slots of the round of each order
#define CHECK_SLOTS 4u
#define CHECK_ROUND 5u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

static const char s_head[] = "skeleton o\n"
                             "fps 10\n"
                             "bone root\n"
                             "slot root.a color ff0000ff\n"
                             "slot root.b\n"
                             "bone root.arm\n"
                             "slot root.arm.c\n"
                             "slot root.d\n"
                             "animation go\n";
static const char s_turned_head[] = "skeleton o\n"
                                    "fps 10\n"
                                    "bone root\n"
                                    "slot root.b\n"
                                    "slot root.a color ff0000ff\n"
                                    "bone root.arm\n"
                                    "slot root.arm.c\n"
                                    "slot root.d\n"
                                    "animation go\n";

// a skeleton with the folder `hair` of four slots, and the folder `long` of the last two of them in it
static const char s_hair_head[] = "skeleton o\n"
                                  "fps 10\n"
                                  "bone root\n"
                                  "slot root.a\n"
                                  "slot root.hair/b\n"
                                  "bone root.arm\n"
                                  "slot root.arm.hair/c\n"
                                  "slot root.hair/long/d\n"
                                  "slot root.hair/long/e\n"
                                  "slot root.f\n"
                                  "animation go\n";

// The text of an animation with the head `head` and the body `body` read into the skeleton of the check. The whole text
// goes into `whole`, CHECK_TEXT bytes. The answer is its length, 0 where it does not read whole
static unsigned int body_read(const char *head, const char *body, char *whole)
{
    VerbaLinea joined = mmgr_line_over(whole, CHECK_TEXT);
    (void)mmgr_line_put(&joined, head);
    (void)mmgr_line_put(&joined, body);
    (void)mmgr_line_put(&joined, "end\n");
    // the text of the check is far inside an unsigned int
    const unsigned int length = (unsigned int)joined.at;
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = whole, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0u;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    const int read = EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = whole, .length = length,
                                .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
    return read ? length : 0u;
}

// 1 where the `length` bytes at `text` are the text `wanted`
static int text_same(const char *text, embed_word length, const char *wanted)
{
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = wanted, .cap = CHECK_TEXT) == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text, .other = wanted, .bytes = length) == 0);
}

// each order of CHECK_ROUND slots taken to its moves and back. 1 where each comes back
static int orders_kept(void)
{
    unsigned int numbers = 1u;
    for (unsigned int at = 0u; at < CHECK_ROUND; at += 1u)
    {
        numbers *= CHECK_ROUND;
    }
    int kept = 1;
    unsigned int wholes = 0u;
    for (unsigned int number = 0u; number < numbers; number += 1u)
    {
        // the digits of the number are the slots of the order
        unsigned int order[CHECK_ROUND];
        unsigned int rest = number;
        for (unsigned int at = 0u; at < CHECK_ROUND; at += 1u)
        {
            order[at] = rest % CHECK_ROUND;
            rest /= CHECK_ROUND;
        }
        if (draw_order_whole(order, CHECK_ROUND))
        {
            long long places[CHECK_ROUND];
            unsigned int made[CHECK_ROUND];
            const unsigned int moves = draw_order_moves(order, CHECK_ROUND, places);
            draw_order_made(places, CHECK_ROUND, made);
            wholes += 1u;
            kept = kept && (moves < CHECK_ROUND) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = made, .other = order, .bytes = EMBED_SIZEOF(order)) == 0);
        }
    }
    // the orders of 5 slots are 120
    return kept && (wholes == 120u);
}

// The order `order` keyed at the frame 4 of the body `body` under the head `head`. It is the order of a folder of
// `slots` slots, or of each `slot` where `slots` is 0. 1 where the body is then `wanted`
static int key_matches(const char *head, const char *body_text, const unsigned int *order, unsigned int slots,
                       const char *wanted)
{
    char whole[CHECK_TEXT];
    Reddo2dDopesheetEntry entries[CHECK_KEYS];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    const unsigned int length = body_read(head, body_text, whole);
    if ((length == 0u) ||
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = whole, .length = length, .body_out = &body, .entries_out = entries,
                    .entries_room = CHECK_KEYS, .entries_count_out = &count, .owner = g_view_owner) != REDDO2D_READ))
    {
        return 0;
    }
    static char s_text[2u * CHECK_TEXT];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = whole + body.from, .bytes = body.bytes);
    unsigned int bytes = body.bytes;
    const Reddo2dDopesheetCfg keyed = {.skeleton_read = &s_skeleton,
                                       .order_read = order,
                                       .slots = slots,
                                       .frame = 4u,
                                       .entries = entries,
                                       .entries_count = count,
                                       .entries_room = CHECK_KEYS,
                                       .entries_count_out = &count,
                                       .text_out = s_text,
                                       .length = bytes,
                                       .text_room = EMBED_SIZEOF(s_text),
                                       .length_out = &bytes};
    const int ordered = (slots != 0u) ? reddo2d_dopesheet.foldered(&keyed) : reddo2d_dopesheet.ordered(&keyed);
    char text[CHECK_TEXT];
    VerbaLinea put = mmgr_line_over(text, EMBED_SIZEOF(text));
    unsigned int lines = 0u;
    return ordered &&
           EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_text, .entries = entries,
                      .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.0, .out = &put,
                      .lines_out = &lines, .owner = g_view_owner) &&
           text_same(text, put.at, wanted);
}

static void keys_checked(void)
{
    static const unsigned int s_swapped[CHECK_SLOTS] = {0u, 2u, 1u, 3u};
    static const unsigned int s_setup[CHECK_SLOTS] = {0u, 1u, 2u, 3u};
    static const unsigned int s_turned[CHECK_SLOTS] = {3u, 2u, 1u, 0u};
    static const unsigned int s_twice[CHECK_SLOTS] = {0u, 0u, 2u, 3u};
    cli_check(key_matches(s_head, "time 0\nroot.rotate(deg 0)\n", s_swapped, 0u,
                          "time 0\nroot.rotate(deg 0)\ntime 0.4\nroot.arm.c.draworder(-1)\n"),
              "a key of the draw order has a statement for the slot that moves");
    cli_check(key_matches(s_head, "time 0.4\nroot.a.draworder(2)\nroot.rotate(deg 0)\nroot.b.draworder(2)\n", s_turned,
                          0u,
                          "time 0.4\nroot.b.draworder(1)\nroot.arm.c.draworder(-1)\nroot.d.draworder(-3)\n"
                          "root.rotate(deg 0)\n"),
              "a new key takes the place of each statement of the key at its frame");
    cli_check(key_matches(s_head, "time 0\nroot.a.draworder(2)\n", s_setup, 0u,
                          "time 0\nroot.a.draworder(2)\ntime 0.4\nroot.a.draworder(0)\n"),
              "a key with the order of the setup pose has one move of 0");
    cli_check(!key_matches(s_head, "time 0\nroot.a.draworder(2)\n", s_twice, 0u, ""),
              "an order that holds a slot twice takes no key");
}

// the draw order of the skeleton of the check at the time `time`, the slots by their names, into `names`
static void order_named(double time, const char **names)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = time);
    for (unsigned int at = 0u; at < CHECK_SLOTS; at += 1u)
    {
        names[at] = s_skeleton.slots[s_pose.order[at]].name;
    }
}

static void setup_checked(void)
{
    static const unsigned int s_order[CHECK_SLOTS] = {1u, 0u, 2u, 3u};
    static const unsigned int s_same[CHECK_SLOTS] = {0u, 1u, 2u, 3u};
    static const char s_body[] = "time 0\nroot.rotate(deg 0)\nroot.d.draworder(-3)\nroot.a.draworder(1)\ntime 1\n"
                                 "root.a.draworder(0)\n";
    static const char s_wanted[] = "time 0\nroot.rotate(deg 0)\nroot.a.draworder(0)\nroot.d.draworder(-3)\ntime 1\n"
                                   "root.a.draworder(-1)\n";
    char whole[CHECK_TEXT];
    char change[CHECK_TEXT];
    char text[CHECK_TEXT];
    const unsigned int length = body_read(s_head, s_body, whole);
    unsigned int given = 0u;
    const PiecesLines asked = {.text = whole, .length = length, .given = &given};
    VerbaLinea out;
    pieces_out_begun(&out, change, EMBED_SIZEOF(change));
    VerbaLinea all = mmgr_line_over(text, EMBED_SIZEOF(text));
    unsigned int line = 0u;
    unsigned int places[2] = {0u, 0u};
    PlatformArray *const pieces = pieces_begun();
    const int made =
        (length != 0u) &&
        EMBED_CALL(reddo2d_edit_slots.ordered, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .order_read = s_order,
                   .lines = pieces_line_read, .context = &asked, .out = &out, .places_out = places, .lines_out = &line,
                   .pieces_out = pieces, .owner = g_view_owner) &&
        pieces_applied(pieces, whole, length, change, &all);
    cli_check(made && (given == 2u) && pieces_follow(pieces, whole, length, change, text, REDDO2D_PIECES_ORDER) &&
                  (s_pieces_left == 0u),
              "the pieces of a new order put into the skeleton give that of the new text, from two lines of it");
    char wanted[CHECK_TEXT];
    char first[2][REDDO2D_CHAIN_BYTES * CHECK_SLOTS];
    const char *names[CHECK_SLOTS];
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        VerbaLinea named = mmgr_line_over(first[turn], EMBED_SIZEOF(first[turn]));
        const int read =
            body_read((turn == 0u) ? s_head : s_turned_head, (turn == 0u) ? s_body : s_wanted, wanted) != 0u;
        for (unsigned int key = 0u; read && (key < 2u); key += 1u)
        {
            order_named((double)key, names);
            for (unsigned int at = 0u; at < CHECK_SLOTS; at += 1u)
            {
                mmgr_line_put(&named, names[at]);
                mmgr_line_ch(&named, ' ');
            }
        }
        (void)mmgr_line_finish(&named);
    }
    cli_check(made && (line == 4u) && text_same(text, all.at, wanted),
              "a new order of the setup pose puts the slot statements in it, and gives each key new moves");
    cli_check(
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = first[0],
                   .other = "root.d root.a root.b root.arm.c root.a root.b root.arm.c root.d ",
                   .cap = EMBED_SIZEOF(first[0])) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = first[0], .other = first[1], .cap = EMBED_SIZEOF(first[0])),
        "each key keeps its order across a new order of the setup pose");
    VerbaLinea none = mmgr_line_over(change, EMBED_SIZEOF(change));
    cli_check((body_read(s_head, s_body, whole) != 0u) &&
                  !EMBED_CALL(reddo2d_edit_slots.ordered, Reddo2dEditCfg, .skeleton_read = &s_skeleton,
                              .order_read = s_same, .lines = pieces_line_read, .context = &asked, .out = &none,
                              .places_out = places, .lines_out = &line, .pieces_out = pieces_begun(),
                              .owner = g_view_owner),
              "the order that the setup pose has changes nothing");
}

// 1 where the draw order of the skeleton of the check at the time `time` is `wanted`, the last letter of each `slot`
static int order_is(double time, const char *wanted)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = time);
    int same = 1;
    for (unsigned int at = 0u; at < s_skeleton.count.slots; at += 1u)
    {
        const char *const name = s_skeleton.slots[s_pose.order[at]].name;
        same = same && (name[EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES) - 1u] ==
                        wanted[at]);
    }
    return same;
}

#define HAIR_TURNED "draworder root.hair/long/d root.arm.hair/c root.hair/b root.hair/long/e\n"
#define LONG_TURNED "draworder root.hair/long/e root.hair/long/d\n"

static void folders_checked(void)
{
    char whole[CHECK_TEXT];
    cli_check((body_read(s_hair_head, "time 0.5\n" LONG_TURNED "time 1\n" HAIR_TURNED "time 2\nroot.a.draworder(5)\n",
                         whole) != 0u) &&
                  order_is(0.0, "abcdef") && order_is(0.5, "abcedf") && order_is(1.5, "aecbdf") &&
                  order_is(2.0, "ecbdfa"),
              "a key of a folder moves its own slots, the folder in it goes after it, and the draw order goes first");
    cli_check((body_read(s_hair_head, "time 0\n" LONG_TURNED "time 1\ndraworder root.hair/long/d root.hair/long/e\n",
                         whole) != 0u) &&
                  order_is(0.5, "abcedf") && order_is(1.0, "abcdef"),
              "a key of a folder can have the order of the setup pose");
    cli_check((body_read(s_hair_head, "time 0\ndraworder root.a root.a\n", whole) == 0u) &&
                  (body_read(s_hair_head, "time 0\ndraworder root.a root.arm\n", whole) == 0u) &&
                  (body_read(s_hair_head, "time 0\ndraworder\n", whole) == 0u) &&
                  (body_read(s_hair_head, "time 0\n" LONG_TURNED LONG_TURNED, whole) == 0u),
              "a slot twice, a bone, no slot and two keys of one folder at one time are refusals");
    static const unsigned int s_long[2] = {4u, 3u};
    static const unsigned int s_twice[2] = {4u, 4u};
    cli_check(key_matches(s_hair_head, "time 0\nroot.a.draworder(1)\n", s_long, 2u,
                          "time 0\nroot.a.draworder(1)\ntime 0.4\n" LONG_TURNED),
              "a key of a folder names the slots of the folder in their order");
    cli_check(key_matches(s_hair_head,
                          "time 0.4\nroot.a.draworder(1)\n" HAIR_TURNED
                          "draworder root.hair/long/d root.hair/long/e\nroot.rotate(deg 0)\n",
                          s_long, 2u, "time 0.4\nroot.a.draworder(1)\n" HAIR_TURNED LONG_TURNED "root.rotate(deg 0)\n"),
              "a new key takes the place of the key of its folder alone");
    cli_check(!key_matches(s_hair_head, "time 0\nroot.a.draworder(1)\n", s_twice, 2u, ""),
              "a folder that holds a slot twice takes no key");
}

static void folder_rows_checked(void)
{
    char whole[CHECK_TEXT];
    Reddo2dDopesheetRow rows[8];
    Reddo2dDopesheetKey keys[CHECK_KEYS];
    unsigned int rows_count = 0u;
    unsigned int keys_count = 0u;
    const int made = (body_read(s_hair_head,
                                "time 0\n" LONG_TURNED HAIR_TURNED "root.a.draworder(1)\ntime 1\n" LONG_TURNED
                                "draworder root.f root.a\n",
                                whole) != 0u) &&
                     (EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                                 .animation = 0u, .rows_out = rows, .rows_room = 8u, .keys_out = keys,
                                 .keys_room = CHECK_KEYS, .rows_count_out = &rows_count, .keys_count_out = &keys_count,
                                 .owner = g_view_owner) == REDDO2D_READ);
    char names[CHECK_TEXT];
    VerbaLinea line = mmgr_line_over(names, EMBED_SIZEOF(names));
    for (unsigned int row = 1u; made && (row < rows_count); row += 1u)
    {
        EMBED_CALL(reddo2d_dopesheet_row.named, Reddo2dDopesheetRowCfg, .skeleton_read = &s_skeleton, .row = &rows[row],
                   .out = &line);
        mmgr_line_ch(&line, ',');
        mmgr_line_ch(&line, (char)('0' + (int)rows[row].keys));
        mmgr_line_ch(&line, '\n');
    }
    cli_check(
        made && text_same(names, line.at, "Draw Order,1\nDraw Order: hair,1\nDraw Order: hair/long,2\nDraw Order,1\n"),
        "each folder with keys has a row of its own after that of the draw order, with its path");
}

static void row_checked(void)
{
    char whole[CHECK_TEXT];
    Reddo2dDopesheetRow rows[8];
    Reddo2dDopesheetKey keys[CHECK_KEYS];
    unsigned int rows_count = 0u;
    unsigned int keys_count = 0u;
    static const unsigned int s_expanded[1] = {REDDO2D_DOPESHEET_DRAW_ORDER};
    const int made =
        (body_read(s_head, "time 0\nroot.d.draworder(-3)\nroot.a.draworder(1)\ntime 1\nroot.a.draworder(0)\n", whole) !=
         0u) &&
        (EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .expanded = s_expanded, .expansions = 1u, .rows_out = rows, .rows_room = 8u, .keys_out = keys,
                    .keys_room = CHECK_KEYS, .rows_count_out = &rows_count, .keys_count_out = &keys_count,
                    .owner = g_view_owner) == REDDO2D_READ);
    char name[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
    EMBED_CALL(reddo2d_dopesheet_row.named, Reddo2dDopesheetRowCfg, .skeleton_read = &s_skeleton, .row = &rows[1],
               .out = &line);
    (void)mmgr_line_finish(&line);
    cli_check(made && (rows_count == 2u) && (rows[1].keys == 3u) && (rows[1].line == 12u) && (rows[1].expanded == 0u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = "Draw Order", .cap = 16u),
              "the draw order has one row in the Dopesheet, with the keys of each slot");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(orders_kept(), "the moves of each order of five slots make the order again");
    keys_checked();
    setup_checked();
    row_checked();
    folders_checked();
    folder_rows_checked();
    return cli_on_check();
}
