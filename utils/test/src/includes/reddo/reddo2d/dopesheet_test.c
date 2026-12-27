// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_test.c: the check of the Dopesheet of an animation. The animation keys two bones and an event at the fps of
// 10. The overview holds each key, and a row of each record follows it in the order of the tables. An expanded bone
// has a row of each of its timelines under it. Each key stands at its frame with its curve and its line. A table with
// too little room holds what fits, and says so. A curve of its own keeps its shape across a move and a new value
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet_row.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// The skeleton of the check. The keys of hero stand at the frames 0 and 2, and the second key of its rotate has the
// stepped curve. The key of arm stands at the frame 0, and the key of the event at the frame 5
static const char s_text[] = "skeleton d\n"
                             "fps 10\n"
                             "bone hero\n"
                             "bone hero.arm\n"
                             "slot hero.body\n"
                             "event step\n"
                             "animation walk\n"
                             "time 0\n"
                             "hero.rotate(deg 0)\n"
                             "hero.arm.rotate(deg 0)\n"
                             "time 0.2 curve stepped\n"
                             "hero.rotate(deg 10)\n"
                             "hero.translate(px 1 2)\n"
                             "time 0.5\n"
                             "event step\n"
                             "end\n";

// A row that the Dopesheet must give: its kind, its name, its count of keys, and its line
typedef struct
{
    unsigned int kind;
    const char *name;
    unsigned int keys;
    unsigned int line;
} DopesheetRequired;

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

// the text of the check read into the skeleton of the check: 1 where it reads whole
static int skeleton_read(void)
{
    return text_read(s_text, (unsigned int)(EMBED_SIZEOF(s_text) - 1u));
}

// each of the `count` rows of `rows` against the rows that the Dopesheet must give
static int rows_match(const Reddo2dDopesheetRow *rows, const DopesheetRequired *required, unsigned int count)
{
    int matched = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
        EMBED_CALL(reddo2d_dopesheet_row.named, Reddo2dDopesheetRowCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                   .row = &rows[at], .out = &line);
        (void)mmgr_line_finish(&line);
        matched &=
            (rows[at].kind == required[at].kind) && (rows[at].keys == required[at].keys) &&
            (rows[at].line == required[at].line) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = required[at].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    return matched;
}

// the Dopesheet of the walk with the places at `expanded`, at the room of `rows_room` rows. The answer is that of the
// call
static unsigned int made(Reddo2dDopesheetRow *rows, unsigned int rows_room, Reddo2dDopesheetKey *keys,
                         const unsigned int *expanded, unsigned int expansions, unsigned int *rows_count,
                         unsigned int *keys_count)
{
    return EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                      .expanded = expanded, .expansions = expansions, .rows_out = rows, .rows_room = rows_room,
                      .keys_out = keys, .keys_room = 16u, .rows_count_out = rows_count, .keys_count_out = keys_count,
                      .owner = g_view_owner);
}

// 1 for a key of the rotate of hero, and 0 for each other key
static int rotate_kept(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    (void)context;
    (void)skeleton;
    return (key->target == ((REDDO2D_SKELETON_BONE << 24u) | 0u)) && (key->timeline == REDDO2D_TIMELINE_ROTATE);
}

static void dopesheet_checked(void)
{
    Reddo2dDopesheetRow rows[8];
    Reddo2dDopesheetKey keys[16];
    unsigned int rows_count = 0u;
    unsigned int keys_count = 0u;
    cli_check(skeleton_read(), "the skeleton of the check reads whole");
    static const DopesheetRequired s_collapsed[4] = {{REDDO2D_DOPESHEET_OVERVIEW, "walk", 5u, 7u},
                                                     {REDDO2D_DOPESHEET_RECORD, "hero", 3u, 3u},
                                                     {REDDO2D_DOPESHEET_RECORD, "arm", 1u, 4u},
                                                     {REDDO2D_DOPESHEET_RECORD, "step", 1u, 6u}};
    cli_check((made(rows, 8u, keys, EMBED_NULL, 0u, &rows_count, &keys_count) == REDDO2D_READ) && (rows_count == 4u) &&
                  (keys_count == 10u) && rows_match(rows, s_collapsed, 4u),
              "the overview holds each key, and the row of each record follows it in the order of the tables");
    const Reddo2dDopesheetKey *const hero = &keys[rows[1].first];
    cli_check((hero[0].frame == 0u) && (hero[0].line == 9u) && (hero[0].curve == REDDO2D_CURVE_LINEAR) &&
                  (hero[1].frame == 2u) && (hero[1].line == 12u) && (hero[1].curve == REDDO2D_CURVE_STEPPED) &&
                  (hero[2].frame == 2u) && (hero[2].line == 13u) && (keys[rows[3].first].frame == 5u),
              "each key stands at its frame, with its curve and its line");
    const unsigned int expanded[1] = {(REDDO2D_SKELETON_BONE << 24u) | 0u};
    static const DopesheetRequired s_expanded[6] = {
        {REDDO2D_DOPESHEET_OVERVIEW, "walk", 5u, 7u},   {REDDO2D_DOPESHEET_RECORD, "hero", 2u, 3u},
        {REDDO2D_DOPESHEET_TIMELINE, "Rotate", 2u, 9u}, {REDDO2D_DOPESHEET_TIMELINE, "Translate", 1u, 13u},
        {REDDO2D_DOPESHEET_RECORD, "arm", 1u, 4u},      {REDDO2D_DOPESHEET_RECORD, "step", 1u, 6u}};
    cli_check((made(rows, 8u, keys, expanded, 1u, &rows_count, &keys_count) == REDDO2D_READ) && (rows_count == 6u) &&
                  (keys_count == 12u) && rows_match(rows, s_expanded, 6u) && (rows[1].expanded == 1u) &&
                  (rows[4].expanded == 0u),
              "an expanded bone has a row of each of its timelines, and it keeps the keys that two of them have at one "
              "frame");
    cli_check((made(rows, 2u, keys, EMBED_NULL, 0u, &rows_count, &keys_count) == REDDO2D_TABLE_FULL) &&
                  (rows_count == 2u) && rows_match(rows, s_collapsed, 2u),
              "a table with too little room holds the rows that fit, and says so");
    static const DopesheetRequired s_kept[2] = {{REDDO2D_DOPESHEET_OVERVIEW, "walk", 2u, 7u},
                                                {REDDO2D_DOPESHEET_RECORD, "hero", 2u, 3u}};
    cli_check((EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                          .rows_out = rows, .rows_room = 8u, .keys_out = keys, .keys_room = 16u,
                          .rows_count_out = &rows_count, .keys_count_out = &keys_count, .owner = g_view_owner,
                          .key_kept = rotate_kept) == REDDO2D_READ) &&
                  (rows_count == 2u) && (keys_count == 4u) && rows_match(rows, s_kept, 2u),
              "the test of the keys leaves out each key that it does not keep, and each record with none");
}

// The bodies that the writes must give. The first is the second key of hero moved 0.1 seconds on. The second is the
// first key of hero copied 0.5 seconds on. The third has the key of arm and the translate of hero deleted
static const char s_moved[] = "time 0\n"
                              "hero.rotate(deg 0)\n"
                              "hero.arm.rotate(deg 0)\n"
                              "time 0.2 curve stepped\n"
                              "hero.translate(px 1 2)\n"
                              "time 0.3 curve stepped\n"
                              "hero.rotate(deg 10)\n"
                              "time 0.5\n"
                              "event step\n";
static const char s_copied[] = "time 0\n"
                               "hero.rotate(deg 0)\n"
                               "hero.arm.rotate(deg 0)\n"
                               "time 0.2 curve stepped\n"
                               "hero.rotate(deg 10)\n"
                               "hero.translate(px 1 2)\n"
                               "time 0.5\n"
                               "hero.rotate(deg 0)\n"
                               "event step\n";
static const char s_deleted[] = "time 0\n"
                                "hero.rotate(deg 0)\n"
                                "time 0.2 curve stepped\n"
                                "hero.rotate(deg 10)\n"
                                "time 0.5\n"
                                "event step\n";

// The keys of the walk written by `write` with the key at `one` and the key at `other` selected, `shift` seconds on.
// 1 where the body is `wanted` of `wanted_lines` lines, and the line of the key at `one` after the write is `line`
static int write_matches(Reddo2dDopesheetEntry *entries, unsigned int count, const Reddo2dDopesheetBody *body,
                         unsigned int write, unsigned int one, unsigned int other, double shift, const char *wanted,
                         unsigned int line, unsigned int wanted_lines)
{
    char put[512];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        entries[at].selected = (at == one) || (at == other);
    }
    const int written =
        EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = body, .text = s_text + body->from,
                   .entries = entries, .entries_count = count, .write = write, .shift = shift, .out = &out,
                   .lines_out = &lines, .owner = g_view_owner);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = wanted, .cap = EMBED_SIZEOF(put)});
    return written && (out.at == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = wanted, .bytes = (embed_word)length) == 0) &&
           (entries[one].line == line) && (lines == wanted_lines);
}

// The take splits the body of the walk into its five keys. A move, a copy and a delete each give their body, and the
// text of the move reads whole
static void write_checked(void)
{
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    cli_check((EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                          .text = s_text, .length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u), .body_out = &body,
                          .entries_out = entries, .entries_room = 8u, .entries_count_out = &count,
                          .owner = g_view_owner) == REDDO2D_READ) &&
                  (count == 5u) && (body.line == 8u) && (body.lines == 8u) && (body.head == 0u) &&
                  (entries[2].statement == 12u) && (entries[2].curve == REDDO2D_CURVE_STEPPED) &&
                  (entries[4].lines == 1u),
              "the take splits the body into its five keys");
    cli_check(write_matches(entries, count, &body, REDDO2D_DOPESHEET_MOVED, 2u, 2u, 0.1, s_moved, 6u, 9u),
              "a move writes the key under a time of its own, with its curve");
    cli_check(write_matches(entries, count, &body, REDDO2D_DOPESHEET_COPIED, 0u, 0u, 0.5, s_copied, 7u, 9u),
              "a copy keeps the key, and its copy joins the keys of its new time");
    cli_check(write_matches(entries, count, &body, REDDO2D_DOPESHEET_DELETED, 1u, 3u, 0.0, s_deleted, REDDO2D_NONE, 6u),
              "a delete leaves the keys out");
    char whole[1024];
    VerbaLinea out = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&out, s_text, body.from);
    (void)mmgr_line_put(&out, s_moved);
    (void)mmgr_line_put(&out, "end\n");
    // the text of the check is far inside an unsigned int
    cli_check(text_read(whole, (unsigned int)out.at) && (s_skeleton.animations[0].keys == 5u),
              "the text of the move reads whole");
}

// The body that the paste must give. The stepped rotate of hero goes to the time 0 in place of the rotate there, and
// keeps its curve as a curve of its own. The rotate of arm goes to the time 0.5, after the event
static const char s_pasted[] = "time 0\n"
                               "hero.arm.rotate(deg 0)\n"
                               "hero.rotate(deg 10) curve stepped\n"
                               "time 0.2 curve stepped\n"
                               "hero.rotate(deg 10)\n"
                               "hero.translate(px 1 2)\n"
                               "time 0.5\n"
                               "event step\n"
                               "hero.arm.rotate(deg 0)\n";

// Two keys of the take pasted back into it: the stepped rotate of hero at the time 0, and the rotate of arm at 0.5.
// The write gives the body with the rotate of hero at 0 replaced, and its text reads whole
static void paste_checked(void)
{
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int pasted = skeleton_read() &&
                 (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                             .animation = 0u, .text = s_text, .length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u),
                             .body_out = &body, .entries_out = entries, .entries_room = 8u, .entries_count_out = &count,
                             .owner = g_view_owner) == REDDO2D_READ);
    const Reddo2dDopesheetEntry clipboard[2] = {entries[2], entries[1]};
    const double times[2] = {0.0, 0.5};
    char text[1024];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = s_text + body.from, .bytes = body.bytes);
    unsigned int length = body.bytes;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        entries[at].selected = 0u;
    }
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        pasted = pasted &&
                 EMBED_CALL(reddo2d_dopesheet.pasted, Reddo2dDopesheetCfg, .entries = entries, .entries_count = count,
                            .entries_room = 8u, .entries_count_out = &count, .text = s_text + body.from,
                            .text_out = text, .length = length, .text_room = EMBED_SIZEOF(text), .length_out = &length,
                            .pasted = &clipboard[at], .entry = at, .seconds = times[at]);
    }
    char put[512];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    pasted = pasted && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                  .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                  .shift = 0.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    const unsigned long long wanted = EMBED_SIZEOF(s_pasted) - 1u;
    cli_check(
        pasted && (count == 6u) && (lines == 9u) && (out.at == wanted) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = s_pasted, .bytes = (embed_word)wanted) == 0) &&
            (entries[4].selected == 1u) && (entries[5].selected == 1u),
        "a paste replaces the key of its timeline at its time, and keeps its curve");
    char whole[1024];
    VerbaLinea joined = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&joined, s_text, body.from);
    (void)mmgr_line_put(&joined, s_pasted);
    (void)mmgr_line_put(&joined, "end\n");
    // the text of the check is far inside an unsigned int
    cli_check(text_read(whole, (unsigned int)joined.at) && (s_skeleton.animations[0].keys == 6u),
              "the text of the paste reads whole");
}

// The stepped rotate of hero at 0.2 pasted onto the bone hero.arm at the same time. The write gives a rotate of arm
// with the value of hero, and its text reads whole
static void paste_onto_checked(void)
{
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int pasted = skeleton_read() &&
                 (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                             .animation = 0u, .text = s_text, .length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u),
                             .body_out = &body, .entries_out = entries, .entries_room = 8u, .entries_count_out = &count,
                             .owner = g_view_owner) == REDDO2D_READ);
    const Reddo2dDopesheetEntry clipboard = entries[2];
    char text[1024];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = s_text + body.from, .bytes = body.bytes);
    unsigned int length = body.bytes;
    pasted =
        pasted && EMBED_CALL(reddo2d_dopesheet.pasted, Reddo2dDopesheetCfg, .entries = entries, .entries_count = count,
                             .entries_room = 8u, .entries_count_out = &count, .text = s_text + body.from,
                             .text_out = text, .length = length, .text_room = EMBED_SIZEOF(text), .length_out = &length,
                             .pasted = &clipboard, .entry = 0u, .seconds = 0.2, .record = "hero.arm");
    char put[512];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    pasted = pasted && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                  .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                  .shift = 0.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    static const char s_onto[] = "hero.arm.rotate(deg 10)\n";
    cli_check(pasted && (count == 6u) &&
                  (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = put, .cap = out.at, .other = s_onto,
                              .other_len = EMBED_SIZEOF(s_onto) - 1u) != EMBED_NULL),
              "a paste onto another bone puts the name of that bone in place of the record of the key");
    char whole[1024];
    VerbaLinea joined = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&joined, s_text, body.from);
    (void)mmgr_line_put_n(&joined, put, out.at);
    (void)mmgr_line_put(&joined, "end\n");
    // the text of the check is far inside an unsigned int
    cli_check(text_read(whole, (unsigned int)joined.at) && (s_skeleton.animations[0].keys == 6u),
              "the text of the paste onto another bone reads whole");
}

// A loop of a turn, and the bodies that Offset must give. The first moves the key at 0 by 0.1 seconds. A new key
// goes at 0, and it and the last key take 30, the value of the loop at its end. The second moves the key at 0.2 by
// 0.3 seconds, past the end. It comes back in at 0.1
static const char s_loop[] = "skeleton o\n"
                             "fps 10\n"
                             "bone hero\n"
                             "animation spin\n"
                             "time 0\n"
                             "hero.rotate(deg 0)\n"
                             "time 0.2\n"
                             "hero.rotate(deg 90)\n"
                             "time 0.4\n"
                             "hero.rotate(deg 0)\n"
                             "end\n";
static const char s_started[] = "time 0\n"
                                "hero.rotate(deg 30)\n"
                                "time 0.1\n"
                                "hero.rotate(deg 0)\n"
                                "time 0.2\n"
                                "hero.rotate(deg 90)\n"
                                "time 0.4\n"
                                "hero.rotate(deg 30)\n";
static const char s_wrapped[] = "time 0\n"
                                "hero.rotate(deg 0)\n"
                                "time 0.1\n"
                                "hero.rotate(deg 90)\n"
                                "time 0.4\n"
                                "hero.rotate(deg 0)\n";

// A loop range inside an animation, from 0.1 to 0.3 seconds, with a key outside it at each side. The bodies that
// Offset must give: the key at 0.2 moved 0.15 seconds comes back in at 0.15, and the key at 0 outside the range stays
static const char s_ranged[] = "skeleton r\n"
                               "fps 10\n"
                               "bone hero\n"
                               "animation spin\n"
                               "time 0\n"
                               "hero.rotate(deg 5)\n"
                               "time 0.1\n"
                               "hero.rotate(deg 0)\n"
                               "time 0.2\n"
                               "hero.rotate(deg 90)\n"
                               "time 0.3\n"
                               "hero.rotate(deg 0)\n"
                               "time 0.4\n"
                               "hero.rotate(deg 7)\n"
                               "end\n";
static const char s_ranged_wrapped[] = "time 0\n"
                                       "hero.rotate(deg 5)\n"
                                       "time 0.1\n"
                                       "hero.rotate(deg 0)\n"
                                       "time 0.15\n"
                                       "hero.rotate(deg 90)\n"
                                       "time 0.3\n"
                                       "hero.rotate(deg 0)\n"
                                       "time 0.4\n"
                                       "hero.rotate(deg 7)\n";
static const char s_ranged_kept[] = "time 0\n"
                                    "hero.rotate(deg 5)\n"
                                    "time 0.1\n"
                                    "hero.rotate(deg 0)\n"
                                    "time 0.2\n"
                                    "hero.rotate(deg 90)\n"
                                    "time 0.3\n"
                                    "hero.rotate(deg 0)\n"
                                    "time 0.4\n"
                                    "hero.rotate(deg 7)\n";

// The Offset of a check. It holds the text of the skeleton, the key that the selection holds and the move in seconds.
// Last comes the loop range, with 0 and 0 for none
typedef struct
{
    const char *source;
    unsigned int selected;
    double shift;
    double loop_from;
    double loop_to;
} OffsetCase;

// The key of `offset` moved by Offset. 1 where the body is `wanted`, with `wanted_count` keys, and its text reads whole
static int offset_matches(const OffsetCase *offset_case, const char *wanted, unsigned int wanted_count)
{
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    const char *const source = offset_case->source;
    // the text of the check is far inside an unsigned int
    const unsigned int loop_length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = source, .cap = 1024u});
    int offset =
        text_read(source, loop_length) &&
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = source, .length = loop_length, .body_out = &body, .entries_out = entries,
                    .entries_room = 8u, .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ);
    char text[1024];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = source + body.from, .bytes = body.bytes);
    unsigned int length = body.bytes;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        entries[at].selected = at == offset_case->selected;
    }
    offset = offset &&
             EMBED_CALL(reddo2d_dopesheet.offset, Reddo2dDopesheetCfg, .entries = entries, .entries_count = count,
                        .entries_room = 8u, .entries_count_out = &count, .text_out = text, .length = length,
                        .text_room = EMBED_SIZEOF(text), .length_out = &length, .shift = offset_case->shift,
                        .owner = g_view_owner, .loop_from = offset_case->loop_from, .loop_to = offset_case->loop_to);
    char put[512];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    offset = offset && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                  .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                  .shift = 0.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    const unsigned long long wanted_length = cellul.len(&(CatenaFinitaCfg){.src = wanted, .cap = EMBED_SIZEOF(put)});
    char whole[1024];
    VerbaLinea joined = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&joined, source, body.from);
    (void)mmgr_line_put_n(&joined, put, out.at);
    (void)mmgr_line_put(&joined, "end\n");
    return offset && (count == wanted_count) && (out.at == wanted_length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = wanted, .bytes = (embed_word)wanted_length) == 0) &&
           // the text of the check is far inside an unsigned int
           text_read(whole, (unsigned int)joined.at);
}

// Spine's example of Adjust: keys of 0, 50 and 85 of a turn, and the bodies that Adjust must give with a turn of 15
static const char s_adjust[] = "skeleton a\n"
                               "fps 10\n"
                               "bone hero\n"
                               "animation spin\n"
                               "time 0\n"
                               "hero.rotate(deg 0)\n"
                               "time 0.2\n"
                               "hero.rotate(deg 50)\n"
                               "time 0.4\n"
                               "hero.rotate(deg 85)\n"
                               "end\n";
static const char s_adjusted[] = "time 0\n"
                                 "hero.rotate(deg 15)\n"
                                 "time 0.2\n"
                                 "hero.rotate(deg 65)\n"
                                 "time 0.4\n"
                                 "hero.rotate(deg 100)\n";
static const char s_adjusted_two[] = "time 0\n"
                                     "hero.rotate(deg 0)\n"
                                     "time 0.2\n"
                                     "hero.rotate(deg 65)\n"
                                     "time 0.4\n"
                                     "hero.rotate(deg 100)\n";

// The keys of Spine's example adjusted with the tool `tool`, a turn from 10 to 25 degrees. Each key from
// `selected_from` on stands selected. 1 where the answer is `answer`, and with a key changed, the body is `wanted`
static int adjust_matches(unsigned int tool, unsigned int selected_from, int answer, const char *wanted)
{
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    // the text of the check is far inside an unsigned int
    const unsigned int adjust_length = (unsigned int)(EMBED_SIZEOF(s_adjust) - 1u);
    int adjust =
        text_read(s_adjust, adjust_length) &&
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = s_adjust, .length = adjust_length, .body_out = &body, .entries_out = entries,
                    .entries_room = 8u, .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ);
    char text[1024];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = s_adjust + body.from, .bytes = body.bytes);
    unsigned int length = body.bytes;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        entries[at].selected = at >= selected_from;
    }
    const Reddo2dPoseValues before = {.rotation = 10.0f, .scale_x = 1.0f, .scale_y = 1.0f};
    const Reddo2dPoseValues after = {.rotation = 25.0f, .scale_x = 1.0f, .scale_y = 1.0f};
    const int adjusted = EMBED_CALL(
        reddo2d_dopesheet.adjusted, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u, .bone = 0u,
        .tool = tool, .values_read = &after, .values_before = &before, .entries = entries, .entries_count = count,
        .text_out = text, .length = length, .text_room = EMBED_SIZEOF(text), .length_out = &length);
    if (!adjust || (adjusted != answer))
    {
        return 0;
    }
    if (!adjusted)
    {
        return 1;
    }
    char put[512];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    adjust = EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text, .entries = entries,
                        .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.0, .out = &out,
                        .lines_out = &lines, .owner = g_view_owner);
    const unsigned long long wanted_length = cellul.len(&(CatenaFinitaCfg){.src = wanted, .cap = EMBED_SIZEOF(put)});
    return adjust && (out.at == wanted_length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = wanted, .bytes = (embed_word)wanted_length) == 0);
}

// Adjust adds the turn of a drag to each selected key of rotate, and a key not selected stays. With Translate, no key
// of rotate takes the change
static void adjust_checked(void)
{
    cli_check(adjust_matches(REDDO2D_TOOL_ROTATE, 0u, 1, s_adjusted),
              "Adjust adds a turn of 15 to keys of 0, 50 and 85, which become 15, 65 and 100");
    cli_check(adjust_matches(REDDO2D_TOOL_ROTATE, 1u, 1, s_adjusted_two), "Adjust leaves a key not selected as it is");
    cli_check(adjust_matches(REDDO2D_TOOL_TRANSLATE, 0u, 0, EMBED_NULL),
              "Adjust with Translate changes no key of rotate, and answers 0");
}

// Offset moves the key at 0 of a loop, and a new key keeps the loop whole. A key past the end comes back in at 0. In a
// loop range, a key past its end comes back in at its start, and a key outside it stays
static void offset_checked(void)
{
    cli_check(offset_matches(&(OffsetCase){s_loop, 0u, 0.1, 0.0, 0.0}, s_started, 4u),
              "Offset moves the key at 0 of a loop, and a key at 0 and the last key take the value of the loop");
    cli_check(offset_matches(&(OffsetCase){s_loop, 1u, 0.3, 0.0, 0.0}, s_wrapped, 3u),
              "Offset brings a key past the end of a loop back in at 0");
    cli_check(offset_matches(&(OffsetCase){s_ranged, 2u, 0.15, 0.1, 0.3}, s_ranged_wrapped, 5u),
              "Offset in a loop range brings a key past its end back in at its start");
    cli_check(offset_matches(&(OffsetCase){s_ranged, 0u, 0.05, 0.1, 0.3}, s_ranged_kept, 5u),
              "Offset in a loop range leaves a key outside the range where it is");
}

// The body that the keys must give. The rotate of hero at the frame 2 takes 25 in its place, and keeps its curve. The
// translate of arm at the frame 3 gets a time of its own. The shear of hero at the frame 0 joins the keys of that time
static const char s_keyed[] = "time 0\n"
                              "hero.rotate(deg 0)\n"
                              "hero.arm.rotate(deg 0)\n"
                              "hero.shear(deg 0 5)\n"
                              "time 0.2 curve stepped\n"
                              "hero.rotate(deg 25)\n"
                              "hero.translate(px 1 2)\n"
                              "time 0.3\n"
                              "hero.arm.translate(px 4 -2)\n"
                              "time 0.5\n"
                              "event step\n";

// A key that the check puts: its bone, its tool, its frame, and the local values of its bone
typedef struct
{
    unsigned int bone;
    unsigned int tool;
    unsigned int frame;
    Reddo2dPoseValues values;
} DopesheetKeying;

// Each timeline of a bone gives its tool, and another timeline gives none. Three keys go into a take of the walk, and
// the write gives the body with each key at its time. The text of that body reads whole
static void key_checked(void)
{
    cli_check((EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = REDDO2D_TIMELINE_ROTATE) ==
               REDDO2D_TOOL_ROTATE) &&
                  (EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = REDDO2D_TIMELINE_TRANSLATE_Y) ==
                   REDDO2D_TOOL_TRANSLATE) &&
                  (EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = REDDO2D_TIMELINE_SCALE) ==
                   REDDO2D_TOOL_SCALE) &&
                  (EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = REDDO2D_TIMELINE_SHEAR_X) ==
                   REDDO2D_TOOL_SHEAR) &&
                  (EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = REDDO2D_TIMELINE_INHERIT) ==
                   REDDO2D_NONE),
              "each timeline of a bone gives its tool");
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int keyed = skeleton_read() &&
                (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                            .text = s_text, .length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u), .body_out = &body,
                            .entries_out = entries, .entries_room = 8u, .entries_count_out = &count,
                            .owner = g_view_owner) == REDDO2D_READ);
    char text[1024];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = s_text + body.from, .bytes = body.bytes);
    unsigned int length = body.bytes;
    const DopesheetKeying keys[3] = {
        {0u, REDDO2D_TOOL_ROTATE, 2u, {.rotation = 25.0f, .scale_x = 1.0f, .scale_y = 1.0f}},
        {1u, REDDO2D_TOOL_TRANSLATE, 3u, {.x = 4.0f, .y = -2.0f, .scale_x = 1.0f, .scale_y = 1.0f}},
        {0u, REDDO2D_TOOL_SHEAR, 0u, {.shear_y = 5.0f, .scale_x = 1.0f, .scale_y = 1.0f}}};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        keyed =
            keyed && EMBED_CALL(reddo2d_dopesheet.keyed, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                                .animation = 0u, .bone = keys[at].bone, .tool = keys[at].tool, .frame = keys[at].frame,
                                .values_read = &keys[at].values, .entries = entries, .entries_count = count,
                                .entries_room = 8u, .entries_count_out = &count, .text_out = text, .length = length,
                                .text_room = EMBED_SIZEOF(text), .length_out = &length);
    }
    char put[512];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    keyed = keyed && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                .shift = 0.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    const unsigned long long wanted = EMBED_SIZEOF(s_keyed) - 1u;
    cli_check(keyed && (count == 7u) && (lines == 11u) && (out.at == wanted) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = s_keyed, .bytes = (embed_word)wanted) == 0),
              "each key goes at its time, and a key of the frame takes the place of the key before it");
    char whole[1024];
    VerbaLinea joined = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&joined, s_text, body.from);
    (void)mmgr_line_put(&joined, s_keyed);
    (void)mmgr_line_put(&joined, "end\n");
    // the text of the check is far inside an unsigned int
    cli_check(text_read(whole, (unsigned int)joined.at) && (s_skeleton.animations[0].keys == 7u),
              "the text of the keys reads whole");
}

// The skeleton of the curve of its own. The first key of hero has a bezier from 0 to 10 across 0.3 seconds
static const char s_curved[] = "skeleton c\n"
                               "fps 10\n"
                               "bone hero\n"
                               "animation walk\n"
                               "time 0\n"
                               "hero.rotate(deg 0) curve bezier 0.1 5 0.2 10\n"
                               "time 0.3\n"
                               "hero.rotate(deg 10)\n"
                               "end\n";

// The bodies that the writes of the curve must give. The move of the second key to 0.6 stretches the handles of the
// first across the new step. A new value of 4 at the first key moves its handle by 4 with it
static const char s_stretched[] = "time 0\n"
                                  "hero.rotate(deg 0) curve bezier 0.2 5 0.4 10\n"
                                  "time 0.6\n"
                                  "hero.rotate(deg 10)\n";
static const char s_raised[] = "time 0\n"
                               "hero.rotate(deg 4) curve bezier 0.1 9 0.2 10\n"
                               "time 0.3\n"
                               "hero.rotate(deg 10)\n";

// the take of the walk of the skeleton of the curve into `entries`, with its body. 1 where it reads and takes
static int curved_taken(Reddo2dDopesheetEntry *entries, Reddo2dDopesheetBody *body, unsigned int *count)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_curved) - 1u);
    return text_read(s_curved, length) &&
           (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                       .text = s_curved, .length = length, .body_out = body, .entries_out = entries, .entries_room = 4u,
                       .entries_count_out = count, .owner = g_view_owner) == REDDO2D_READ);
}

// whether the `length` bytes at `put` are the terminated text `wanted`
static int body_is(const char *put, unsigned long long length, const char *wanted)
{
    const unsigned long long wanted_length = cellul.len(&(CatenaFinitaCfg){.src = wanted, .cap = 512u});
    return (length == wanted_length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = wanted, .bytes = (embed_word)length) == 0);
}

// A curve of its own across the writes. The take keeps its handles against the key. A move of the next key stretches
// them across the new step, and a new value of the key moves its handle with it
static void own_curve_checked(void)
{
    Reddo2dDopesheetEntry entries[4];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    cli_check(curved_taken(entries, &body, &count) && (count == 2u) && (entries[0].owned == 1u) &&
                  (entries[0].own == REDDO2D_CURVE_BEZIER) && (entries[0].curves == 1u) &&
                  (entries[0].group == entries[1].group),
              "the take keeps the curve of its own of a key, and the keys of one timeline share a group");
    char put[512];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    entries[1].selected = 1u;
    const int moved =
        EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_curved + body.from,
                   .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.3,
                   .out = &out, .lines_out = &lines, .owner = g_view_owner);
    cli_check(moved && body_is(put, out.at, s_stretched), "a move of the next key stretches the handles of a curve");
    char text[512];
    count = 0u;
    int keyed = curved_taken(entries, &body, &count);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = s_curved + body.from, .bytes = body.bytes);
    unsigned int length = body.bytes;
    const Reddo2dPoseValues values = {.rotation = 4.0f, .scale_x = 1.0f, .scale_y = 1.0f};
    keyed =
        keyed && EMBED_CALL(reddo2d_dopesheet.keyed, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                            .bone = 0u, .tool = REDDO2D_TOOL_ROTATE, .frame = 0u, .values_read = &values,
                            .entries = entries, .entries_count = count, .entries_room = 4u, .entries_count_out = &count,
                            .text_out = text, .length = length, .text_room = EMBED_SIZEOF(text), .length_out = &length);
    out = mmgr_line_over(put, EMBED_SIZEOF(put));
    keyed = keyed && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                .shift = 0.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    cli_check(keyed && body_is(put, out.at, s_raised), "a new value of a key moves the handle of its curve with it");
}

// The skeleton of the new values. The turn is in radians, the color has four channels, and the mix of the ik leaves
// its softness out. The softness of the ik is 2
static const char s_values[] = "skeleton v\n"
                               "fps 10\n"
                               "bone hero\n"
                               "bone hero.target\n"
                               "slot hero.body\n"
                               "ik hero.reach bones hero target hero.target softness 2\n"
                               "animation walk\n"
                               "time 0\n"
                               "hero.rotate(rad 0)\n"
                               "hero.translate(px 1 2)\n"
                               "hero.body.rgba(ff000080)\n"
                               "hero.body.alpha(0.5)\n"
                               "hero.reach.mix(0.5)\n"
                               "end\n";

// The body that the new values must give. The turn of 90 degrees goes as radians, and the y of the place takes 7. The
// green of the color takes its whole channel, and the alpha stops at 1. The softness of the mix takes 3
static const char s_valued[] = "time 0\n"
                               "hero.rotate(rad 1.5708)\n"
                               "hero.translate(px 1 7)\n"
                               "hero.body.rgba(ffff0080)\n"
                               "hero.body.alpha(1)\n"
                               "hero.reach.mix(0.5 3)\n";

// A new value of one curve of a key in the unit of its statement, for each kind of word in its brackets. A key with no
// such curve keeps its text
static void value_checked(void)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_values) - 1u);
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int valued =
        text_read(s_values, length) &&
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = s_values, .length = length, .body_out = &body, .entries_out = entries, .entries_room = 8u,
                    .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ) &&
        (count == 5u);
    char text[1024];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = s_values + body.from, .bytes = body.bytes);
    unsigned int put_length = body.bytes;
    // each key of the take, the curve that takes a new value, and the value
    static const struct
    {
        unsigned int entry;
        unsigned int value;
        double number;
    } s_news[5] = {{0u, 0u, 90.0}, {1u, 1u, 7.0}, {2u, 1u, 1.0}, {3u, 0u, 2.0}, {4u, 1u, 3.0}};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        valued = valued && EMBED_CALL(reddo2d_dopesheet.valued, Reddo2dDopesheetCfg, .entries = entries,
                                      .entries_count = count, .entry = s_news[at].entry, .value = s_news[at].value,
                                      .number = s_news[at].number, .text_out = text, .length = put_length,
                                      .text_room = EMBED_SIZEOF(text), .length_out = &put_length);
    }
    const int refused = !EMBED_CALL(reddo2d_dopesheet.valued, Reddo2dDopesheetCfg, .entries = entries,
                                    .entries_count = count, .entry = 3u, .value = 1u, .number = 0.0, .text_out = text,
                                    .length = put_length, .text_room = EMBED_SIZEOF(text), .length_out = &put_length);
    char put[1024];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    valued = valued && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                  .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                  .shift = 0.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    cli_check(valued && body_is(put, out.at, s_valued) && (entries[1].values[1] == 7.0f),
              "a new value of a curve goes into the words of its key, in the unit of its statement");
    cli_check(refused, "an alpha has one curve, and a second curve of it refuses");
}

// A turn and a place on a bezier of their time, from 0 to 90 and from 0 0 to 10 20 in a second
static const char s_handles[] = "skeleton h\n"
                                "fps 10\n"
                                "bone hero\n"
                                "animation walk\n"
                                "time 0 curve bezier 0.25 0 0.75 1\n"
                                "hero.rotate(deg 0)\n"
                                "hero.translate(px 0 0)\n"
                                "time 1\n"
                                "hero.rotate(deg 90)\n"
                                "hero.translate(px 10 20)\n"
                                "end\n";

// The body that the new handles must give. The handle out of the turn goes to 0.5 and 30, and its handle in stops at
// the end of the step. The handle in of the y of the place goes to 0.6 and 25. The x of the place keeps the shape of
// its time, and so does the time
static const char s_handled[] = "time 0 curve bezier 0.25 0 0.75 1\n"
                                "hero.rotate(deg 0) curve bezier 0.5 30 1 90\n"
                                "hero.translate(px 0 0) curve bezier 0.25 0 0.75 10 0.25 0 0.6 25\n"
                                "time 1\n"
                                "hero.rotate(deg 90)\n"
                                "hero.translate(px 10 20)\n";

// The handles of a bezier set one at a time. Each key takes a bezier of its own, and a curve that the key lacks refuses
static void handle_checked(void)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_handles) - 1u);
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int handled =
        text_read(s_handles, length) &&
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = s_handles, .length = length, .body_out = &body, .entries_out = entries, .entries_room = 8u,
                    .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ) &&
        (count == 4u);
    // each key of the take, its curve, its handle, and the time and the value of the handle
    static const struct
    {
        unsigned int entry;
        unsigned int value;
        unsigned int handle;
        double seconds;
        double number;
    } s_news[3] = {{0u, 0u, 0u, 0.5, 30.0}, {0u, 0u, 1u, 5.0, 90.0}, {1u, 1u, 1u, 0.6, 25.0}};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        handled = handled &&
                  EMBED_CALL(reddo2d_dopesheet.handled, Reddo2dDopesheetCfg, .entries = entries, .entries_count = count,
                             .entry = s_news[at].entry, .value = s_news[at].value, .handle = s_news[at].handle,
                             .seconds = s_news[at].seconds, .number = s_news[at].number);
    }
    const int refused =
        !EMBED_CALL(reddo2d_dopesheet.handled, Reddo2dDopesheetCfg, .entries = entries, .entries_count = count,
                    .entry = 0u, .value = 1u, .handle = 0u, .seconds = 0.5, .number = 0.0);
    char put[1024];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    handled = handled &&
              EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_handles + body.from,
                         .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.0,
                         .out = &out, .lines_out = &lines, .owner = g_view_owner);
    cli_check(handled && body_is(put, out.at, s_handled),
              "a new handle gives its key a bezier of its own, and each other curve keeps the shape of its time");
    cli_check(refused, "a turn has one curve, and a handle of a second curve refuses");
}

// The body that the curve buttons must give. The turn at 0 takes linear in place of the bezier of its time. The
// place at 0 takes a bezier with the handles of a line. The turn at 1 takes stepped. The place at 1 takes the linear
// curve of its time, and so keeps no curve of its own
static const char s_buttoned[] = "time 0 curve bezier 0.25 0 0.75 1\n"
                                 "hero.rotate(deg 0) curve linear\n"
                                 "hero.translate(px 0 0) curve bezier 0.3333 3.3333 0.6667 6.6667 0.3333 6.6667 0.6667 "
                                 "13.3333\n"
                                 "time 1\n"
                                 "hero.rotate(deg 90) curve stepped\n"
                                 "hero.translate(px 10 20)\n";

// The curve buttons on each key of a take, and a curve past bezier refuses
static void curve_checked(void)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_handles) - 1u);
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int curved =
        text_read(s_handles, length) &&
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = s_handles, .length = length, .body_out = &body, .entries_out = entries, .entries_room = 8u,
                    .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ) &&
        (count == 4u);
    static const unsigned int s_curves[4] = {REDDO2D_CURVE_LINEAR, REDDO2D_CURVE_BEZIER, REDDO2D_CURVE_STEPPED,
                                             REDDO2D_CURVE_LINEAR};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        curved = curved && EMBED_CALL(reddo2d_dopesheet.curved, Reddo2dDopesheetCfg, .entries = entries,
                                      .entries_count = count, .entry = at, .curve = s_curves[at]);
    }
    const int refused = !EMBED_CALL(reddo2d_dopesheet.curved, Reddo2dDopesheetCfg, .entries = entries,
                                    .entries_count = count, .entry = 0u, .curve = REDDO2D_CURVE_BEZIER + 1u);
    char put[1024];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    curved = curved &&
             EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_handles + body.from,
                        .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.0,
                        .out = &out, .lines_out = &lines, .owner = g_view_owner);
    cli_check(curved && body_is(put, out.at, s_buttoned),
              "a curve button gives each key its curve, and a bezier takes the handles of a line");
    cli_check(refused, "a curve past bezier refuses");
}

// A turn and a place with the states of their handles, from 0 to 90 and from 0 0 to 10 20 in a second
static const char s_states[] = "skeleton s\n"
                               "fps 10\n"
                               "bone hero\n"
                               "animation walk\n"
                               "time 0\n"
                               "hero.rotate(deg 0) automatic\n"
                               "hero.translate(px 0 0) curve stepped separate\n"
                               "time 1\n"
                               "hero.rotate(deg 90) curve linear automatic separate\n"
                               "hero.translate(px 10 20)\n"
                               "end\n";

// The body that the new states must give. The turn at 0 loses automatic, and its statement leaves the word. The place
// at 1 takes separate with no curve of its own. The other keys keep their curves and their states
static const char s_stated[] = "time 0\n"
                               "hero.rotate(deg 0)\n"
                               "hero.translate(px 0 0) curve stepped separate\n"
                               "time 1\n"
                               "hero.rotate(deg 90) curve linear automatic separate\n"
                               "hero.translate(px 10 20) separate\n";

// The states of the handles across a take and a write. A state that a key loses leaves its statement, and a new one
// goes after its brackets
static void state_checked(void)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_states) - 1u);
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int stated =
        text_read(s_states, length) &&
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = s_states, .length = length, .body_out = &body, .entries_out = entries, .entries_room = 8u,
                    .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ) &&
        (count == 4u) && (entries[0].automatic == 1u) && (entries[1].separate == 1u) && (entries[3].said == 0u);
    entries[0].automatic = 0u;
    entries[3].separate = 1u;
    char put[1024];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    stated = stated &&
             EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_states + body.from,
                        .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.0,
                        .out = &out, .lines_out = &lines, .owner = g_view_owner);
    cli_check(stated && body_is(put, out.at, s_stated),
              "a write keeps the states of the handles of each key, and a lost state leaves the text");
}

// A turn of three keys, 0 then 60 then 120 a second apart, each step a bezier of its own
static const char s_shapes[] = "skeleton s\n"
                               "fps 10\n"
                               "bone hero\n"
                               "animation walk\n"
                               "time 0\n"
                               "hero.rotate(deg 0) curve bezier 0.25 0 0.75 30\n"
                               "time 1\n"
                               "hero.rotate(deg 60) curve bezier 1.25 70 1.75 120\n"
                               "time 2\n"
                               "hero.rotate(deg 120)\n"
                               "end\n";

// The same turn with its middle key automatic
static const char s_automatic[] = "skeleton s\n"
                                  "fps 10\n"
                                  "bone hero\n"
                                  "animation walk\n"
                                  "time 0\n"
                                  "hero.rotate(deg 0) curve bezier 0.25 0 0.75 45\n"
                                  "time 1\n"
                                  "hero.rotate(deg 60) curve bezier 1.25 75 1.75 120 automatic\n"
                                  "time 2\n"
                                  "hero.rotate(deg 120)\n"
                                  "end\n";

// Flat on the middle key sets its two handles level with it, at 60
static const char s_flat[] = "time 0\n"
                             "hero.rotate(deg 0) curve bezier 0.25 0 0.75 60\n"
                             "time 1\n"
                             "hero.rotate(deg 60) curve bezier 1.25 60 1.75 120\n"
                             "time 2\n"
                             "hero.rotate(deg 120)\n";

// Automatic on the middle key gives it the slope 120 over 2 seconds, and its two handles go along it
static const char s_sloped[] = "time 0\n"
                               "hero.rotate(deg 0) curve bezier 0.25 0 0.75 45\n"
                               "time 1\n"
                               "hero.rotate(deg 60) curve bezier 1.25 75 1.75 120 automatic\n"
                               "time 2\n"
                               "hero.rotate(deg 120)\n";

// The last key a second later gives the automatic key the slope 120 over 3 seconds, and its handles follow it
static const char s_placed[] = "time 0\n"
                               "hero.rotate(deg 0) curve bezier 0.25 0 0.75 50\n"
                               "time 1\n"
                               "hero.rotate(deg 60) curve bezier 1.5 80 2.5 120 automatic\n"
                               "time 3\n"
                               "hero.rotate(deg 120)\n";

// The `length` bytes of `text` taken, the key `chosen` selected, the preset `preset` on it where it is a preset, and
// the write with the selected keys `shift` seconds on. 1 where the body of the write is `expected`
static int preset_written(const char *text, unsigned int length, unsigned int chosen, unsigned int preset, double shift,
                          const char *expected)
{
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int written =
        text_read(text, length) &&
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = text, .length = length, .body_out = &body, .entries_out = entries, .entries_room = 8u,
                    .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ) &&
        (chosen < count);
    entries[(chosen < 8u) ? chosen : 0u].selected = 1u;
    written = written &&
              ((preset == REDDO2D_NONE) || EMBED_CALL(reddo2d_dopesheet.shaped, Reddo2dDopesheetCfg, .entries = entries,
                                                      .entries_count = count, .preset = preset, .owner = g_view_owner));
    char put[1024];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    written =
        written && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text + body.from,
                              .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                              .shift = shift, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    return written && body_is(put, out.at, expected);
}

// The presets of the Graph on the middle key of a turn. Each moves the handle out of the key in its own curve, and the
// handle into the key in the curve before it
static void preset_checked(void)
{
    const unsigned int shapes = (unsigned int)(EMBED_SIZEOF(s_shapes) - 1u);
    const unsigned int automatic = (unsigned int)(EMBED_SIZEOF(s_automatic) - 1u);
    cli_check(preset_written(s_shapes, shapes, 1u, REDDO2D_DOPESHEET_FLAT, 0.0, s_flat),
              "Flat sets the handle out of a key and the handle into it level with the key");
    cli_check(preset_written(s_shapes, shapes, 1u, REDDO2D_DOPESHEET_AUTOMATIC, 0.0, s_sloped),
              "Automatic points the two handles of a key along the slope from the key before to the key after");
    cli_check(preset_written(s_automatic, automatic, 2u, REDDO2D_NONE, 1.0, s_placed),
              "a move of a key places the handles of an automatic key next to it again");
    cli_check(EMBED_CALL(reddo2d_dopesheet.shaped, Reddo2dDopesheetCfg, .preset = REDDO2D_DOPESHEET_PRESETS) == 0,
              "a preset past Ease in refuses");
}

// The handle out of the middle key at 100. The slope 40 over a quarter second turns the handle into the key to 20
static const char s_linked_out[] = "time 0\n"
                                   "hero.rotate(deg 0) curve bezier 0.25 0 0.75 20\n"
                                   "time 1\n"
                                   "hero.rotate(deg 60) curve bezier 1.25 100 1.75 120\n"
                                   "time 2\n"
                                   "hero.rotate(deg 120)\n";

// The handle into the middle key at 40. The slope 20 over a quarter second turns the handle out of the key to 80
static const char s_linked_in[] = "time 0\n"
                                  "hero.rotate(deg 0) curve bezier 0.25 0 0.75 40\n"
                                  "time 1\n"
                                  "hero.rotate(deg 60) curve bezier 1.25 80 1.75 120\n"
                                  "time 2\n"
                                  "hero.rotate(deg 120)\n";

// The handle out of a separate middle key at 100. The handle into the key stays at 30
static const char s_unlinked[] = "time 0\n"
                                 "hero.rotate(deg 0) curve bezier 0.25 0 0.75 30\n"
                                 "time 1\n"
                                 "hero.rotate(deg 60) curve bezier 1.25 100 1.75 120 separate\n"
                                 "time 2\n"
                                 "hero.rotate(deg 120)\n";

// The handle `handle` of the key `chosen` of the turn of three keys at `seconds` and `number`, with the key `partner`
// as the key of the other handle. With `separate` the middle key is separate first. 1 where the body of the write is
// `expected`
static int handle_linked(unsigned int handle, unsigned int chosen, unsigned int partner, double seconds, double number,
                         unsigned int separate, const char *expected)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_shapes) - 1u);
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int written =
        text_read(s_shapes, length) &&
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = s_shapes, .length = length, .body_out = &body, .entries_out = entries, .entries_room = 8u,
                    .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ) &&
        (count == 3u);
    entries[1].separate = separate;
    written = written && EMBED_CALL(reddo2d_dopesheet.handled, Reddo2dDopesheetCfg, .entries = entries,
                                    .entries_count = count, .entry = chosen, .value = 0u, .handle = handle,
                                    .seconds = seconds, .number = number, .partner = &entries[partner]);
    char put[1024];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    written = written &&
              EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_shapes + body.from,
                         .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.0,
                         .out = &out, .lines_out = &lines, .owner = g_view_owner);
    return written && body_is(put, out.at, expected);
}

// The two handles of a key stay in one line as Spine links them, unless the key is separate
static void linked_checked(void)
{
    cli_check(handle_linked(0u, 1u, 0u, 1.25, 100.0, 0u, s_linked_out),
              "a drag of the handle out of a key turns the handle into it into one line");
    cli_check(handle_linked(1u, 0u, 1u, 0.75, 40.0, 0u, s_linked_in),
              "a drag of the handle into a key turns the handle out of it into one line");
    cli_check(handle_linked(0u, 1u, 0u, 1.25, 100.0, 1u, s_unlinked),
              "a drag of a handle of a separate key leaves its other handle where it is");
}

// The two last keys of the turn scaled by 2 from the middle key. The last key goes to 3, and the handles of the middle
// key stretch across the new step
static const char s_scaled[] = "time 0\n"
                               "hero.rotate(deg 0) curve bezier 0.25 0 0.75 30\n"
                               "time 1\n"
                               "hero.rotate(deg 60) curve bezier 1.5 70 2.5 120\n"
                               "time 3\n"
                               "hero.rotate(deg 120)\n";

// The same scale in the handle mode Shape. The handles of the middle key keep their quarter of a second from their
// keys, inside the new step of two seconds
static const char s_shape_kept[] = "time 0\n"
                                   "hero.rotate(deg 0) curve bezier 0.25 0 0.75 30\n"
                                   "time 1\n"
                                   "hero.rotate(deg 60) curve bezier 1.25 70 2.75 120\n"
                                   "time 3\n"
                                   "hero.rotate(deg 120)\n";

// The three keys of the turn scaled by -1 from the last key. The keys go in the other order, and the last key at 2
// stays first
static const char s_reversed_head[] = "time 2\n"
                                      "hero.rotate(deg 120)\n"
                                      "time 3\n"
                                      "hero.rotate(deg 60)";

// The keys of the turn at `selected`, one bit for each key, scaled by `factor` from `pivot` in the handle mode
// `shape`, written onto `put`, which holds 1024 bytes. The answer is the length of the body, 0 where the write refuses
static unsigned long long scale_written(unsigned int selected, double pivot, double factor, unsigned int shape,
                                        char *put)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_shapes) - 1u);
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int written =
        text_read(s_shapes, length) &&
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                    .text = s_shapes, .length = length, .body_out = &body, .entries_out = entries, .entries_room = 8u,
                    .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ) &&
        (count == 3u);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        entries[at].selected = (selected >> at) & 1u;
    }
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, 1024u);
    written = written &&
              EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_shapes + body.from,
                         .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_SCALED, .pivot = pivot,
                         .factor = factor, .shape = shape, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    return written ? out.at : 0ULL;
}

// The edge of the box of the Graph scales the selected keys in time from the other edge, as in Spine. The handle
// modes Value and Shape keep the handles of a key in their parts of the step or in their seconds
static void scale_checked(void)
{
    char put[1024];
    const unsigned long long scaled = scale_written(6u, 1.0, 2.0, 0u, put);
    cli_check(body_is(put, scaled, s_scaled), "a scale by 2 from a key doubles the time of each selected key from it");
    const unsigned long long kept = scale_written(6u, 1.0, 2.0, 1u, put);
    cli_check(body_is(put, kept, s_shape_kept), "in the mode Shape, each handle keeps its seconds from its key");
    const unsigned long long reversed = scale_written(7u, 2.0, -1.0, 0u, put);
    const unsigned long long head = EMBED_SIZEOF(s_reversed_head) - 1u;
    cli_check((reversed > head) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = s_reversed_head,
                                               .bytes = (embed_word)head) == 0),
              "a scale below 0 puts the selected keys in the other order");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    dopesheet_checked();
    write_checked();
    key_checked();
    paste_checked();
    paste_onto_checked();
    offset_checked();
    adjust_checked();
    own_curve_checked();
    value_checked();
    handle_checked();
    curve_checked();
    state_checked();
    preset_checked();
    linked_checked();
    scale_checked();
    return cli_on_check();
}
