// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_event_test.c: the check of the event keys and of New Event. A key of an event holds each of its values, and
// takes the place of the key that the event has at the frame. An event with an audio path has a volume and a balance
// in its key too. New Event puts a statement after the last event, or before the first animation
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
// the room of the keys of a take, and the bytes of its text
#define CHECK_KEYS 16u
#define CHECK_TEXT 2048u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

static const char s_head[] = "skeleton o\n"
                             "fps 10\n"
                             "bone root\n"
                             "event step int 3\n"
                             "event \"foot fall\" audio steps/stone volume 0.5\n"
                             "animation go\n";

// The skeleton of the check read from the text `head`, `body` and an `end`, which goes into `whole`, CHECK_TEXT bytes.
// The answer is the length of the text, 0 where it does not read whole
static unsigned int body_read(const char *head, const char *body, char *whole)
{
    VerbaLinea joined = mmgr_line_over(whole, CHECK_TEXT);
    (void)mmgr_line_put(&joined, head);
    (void)mmgr_line_put(&joined, body);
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

// A key of the event `event` with the string `string` at the frame 4 of the body `body_text`. 1 where the body is then
// `wanted`, and reads whole
static int key_matches(const char *body_text, unsigned int event, const char *string, const char *wanted)
{
    static const double s_amounts[REDDO2D_EVENT_VALUES] = {16777217.0, -1.5, 0.25, 1.0};
    char whole[CHECK_TEXT];
    char ended[CHECK_TEXT];
    VerbaLinea line = mmgr_line_over(ended, EMBED_SIZEOF(ended));
    (void)mmgr_line_put(&line, body_text);
    (void)mmgr_line_put(&line, "end\n");
    (void)mmgr_line_finish(&line);
    Reddo2dDopesheetEntry entries[CHECK_KEYS];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    const unsigned int length = body_read(s_head, ended, whole);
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
    const int keyed = EMBED_CALL(
        reddo2d_dopesheet.evented, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u, .event = event,
        .amounts_read = s_amounts, .string_read = string,
        // a string of the check is far inside an unsigned int
        .string_length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = string, .cap = CHECK_TEXT),
        .frame = 4u, .entries = entries, .entries_count = count, .entries_room = CHECK_KEYS,
        .entries_count_out = &count, .text_out = s_text, .length = bytes, .text_room = EMBED_SIZEOF(s_text),
        .length_out = &bytes);
    char text[CHECK_TEXT];
    VerbaLinea put = mmgr_line_over(text, EMBED_SIZEOF(text));
    unsigned int lines = 0u;
    const int written =
        keyed && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_text,
                            .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.0,
                            .out = &put, .lines_out = &lines, .owner = g_view_owner);
    (void)mmgr_line_put(&put, "end\n");
    (void)mmgr_line_finish(&put);
    char again[CHECK_TEXT];
    return written && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = wanted, .cap = CHECK_TEXT) &&
           (body_read(s_head, text, again) != 0u);
}

static void keys_checked(void)
{
    cli_check(key_matches("time 0\nroot.rotate(deg 0)\n", 0u, "left foot",
                          "time 0\nroot.rotate(deg 0)\ntime 0.4\nevent step int 16777217 float -1.5 string \"left "
                          "foot\"\nend\n"),
              "a key of an event holds its integer, its float and its string");
    cli_check(key_matches("time 0.4\nevent step\nroot.rotate(deg 0)\n", 1u, "",
                          "time 0.4\nevent step\nroot.rotate(deg 0)\nevent \"foot fall\" int 16777217 float -1.5 "
                          "string \"\" volume 0.25 balance 1\nend\n"),
              "a key of an event with an audio path has a volume and a balance, and another event keeps its key");
    cli_check(key_matches("time 0.4\nevent step int 9\nroot.rotate(deg 0)\nevent step int 8\n", 0u, "a",
                          "time 0.4\nevent step int 16777217 float -1.5 string \"a\"\nroot.rotate(deg 0)\nend\n"),
              "a new key takes the place of each key of the event at its frame");
    cli_check(!key_matches("time 0\nroot.rotate(deg 0)\n", 0u, "a \" b", "") &&
                  !key_matches("time 0\nroot.rotate(deg 0)\n", 0u, "a\nb", "") &&
                  !key_matches("time 0\nroot.rotate(deg 0)\n", 2u, "a", ""),
              "a string with a quote or a line break takes no key, and neither does an event that is not there");
}

// New Event on the skeleton of `head` and `body`. 1 where it gives the statement `wanted` at the line `line`
static int new_matches(const char *head, const char *body, const char *wanted, unsigned int line)
{
    char whole[CHECK_TEXT];
    char text[CHECK_TEXT];
    VerbaLinea out = mmgr_line_over(text, EMBED_SIZEOF(text));
    unsigned int at = 0xffffffffu;
    const int made =
        (body_read(head, body, whole) != 0u) && EMBED_CALL(reddo2d_edit_event.made, Reddo2dEditCfg,
                                                           .skeleton_read = &s_skeleton, .out = &out, .lines_out = &at);
    (void)mmgr_line_finish(&out);
    return made && (at == line) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = wanted, .cap = CHECK_TEXT);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    keys_checked();
    cli_check((s_skeleton.count.events == 2u) && (s_skeleton.events[0].value[REDDO2D_EVENT_VOLUME] == 1.0) &&
                  (s_skeleton.events[1].value[REDDO2D_EVENT_VOLUME] == 0.5),
              "an event that gives no volume has the whole volume");
    cli_check(new_matches(s_head, "end\n", "event event\n", 6u), "New Event goes after the last event");
    cli_check(new_matches("skeleton o\nbone event\n", "animation go\nend\n", "event event2\n", 3u),
              "with no event it goes before the first animation, with a name that no other thing has");
    cli_check(new_matches("skeleton o\n", "bone root\n", "event event\n", 0u),
              "with no event and no animation it goes at the end");
    char text[CHECK_TEXT];
    VerbaLinea out = mmgr_line_over(text, EMBED_SIZEOF(text));
    unsigned int at = 0xffffffffu;
    char whole[CHECK_TEXT];
    const int made = (body_read("skeleton o\nbone animation\n", "animation go\nend\n", whole) != 0u) &&
                     EMBED_CALL(reddo2d_edit_animation.made, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .out = &out,
                                .lines_out = &at);
    (void)mmgr_line_finish(&out);
    cli_check(made && (at == 0u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = "animation animation2\nend\n",
                             .cap = CHECK_TEXT),
              "New Animation goes at the end, with a name that no other thing has");
    return cli_on_check();
}
