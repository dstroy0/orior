// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_sequence_test.c: the check of the sequence keys of an attachment. A key takes the place of the key at its
// frame, and a key at another frame goes in. A key names a skin that is not `default`, and it leaves seconds of 0 out.
// A mode that plays with no seconds, and an attachment with no sequence, key nothing
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
// the room of the keys of a take, and the bytes of its text
#define CHECK_KEYS 8u
#define CHECK_TEXT 1024u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// the skeleton of the check, whose animation keys the sequence of `walk` at the frame 0
static const char s_text[] = "skeleton p\n"
                             "fps 10\n"
                             "bone root\n"
                             "slot root.body attachment walk\n"
                             "skin default\n"
                             "attachment root.body.walk region count 4\n"
                             "attachment root.body.rest region\n"
                             "end\n"
                             "skin red\n"
                             "attachment root.body.walk region count 2\n"
                             "end\n"
                             "animation go\n"
                             "time 0\n"
                             "root.body.sequence(walk hold 1)\n"
                             "end\n";

// the body that the keys must give
static const char s_keyed[] = "time 0\n"
                              "root.body.sequence(walk pingpong 0 0.1)\n"
                              "time 0.3\n"
                              "root.body.sequence(walk hold 3)\n"
                              "root.body.sequence(walk skin red loopReverse 1 0.0833333333)\n";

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

// the place of the attachment whose statement is at the line `line`
static unsigned int attachment_at(unsigned int line)
{
    unsigned int at = 0u;
    while ((at < s_skeleton.count.attachments) && (s_skeleton.attachments[at].line != line))
    {
        at += 1u;
    }
    return at;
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
    // the lines of the two attachments with a sequence, then that of one with none
    const unsigned int lines[5] = {6u, 6u, 10u, 6u, 7u};
    const unsigned int frames[5] = {0u, 3u, 3u, 5u, 5u};
    const double amounts[5][3] = {{(double)REDDO2D_SEQUENCE_PINGPONG, 0.0, 0.1},
                                  {(double)REDDO2D_SEQUENCE_HOLD, 3.0, 0.0},
                                  {(double)REDDO2D_SEQUENCE_LOOP_REVERSE, 1.0, 1.0 / 12.0},
                                  {(double)REDDO2D_SEQUENCE_LOOP, 1.0, 0.0},
                                  {(double)REDDO2D_SEQUENCE_HOLD, 0.0, 0.0}};
    unsigned int refused = 0u;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        const int put = EMBED_CALL(reddo2d_dopesheet_sequence.keyed, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                                   .animation = 0u, .attachment = attachment_at(lines[at]), .amounts_read = amounts[at],
                                   .frame = frames[at], .entries = entries, .entries_count = count,
                                   .entries_room = CHECK_KEYS, .entries_count_out = &count, .text_out = text,
                                   .length = length, .text_room = EMBED_SIZEOF(text), .length_out = &length);
        keyed = keyed && (put || (at >= 3u));
        refused += put ? 0u : 1u;
    }
    cli_check(refused == 2u, "a mode with no seconds and an attachment with no sequence key nothing");
    char put[CHECK_TEXT];
    unsigned int put_lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    keyed = keyed && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                .shift = 0.0, .out = &out, .lines_out = &put_lines, .owner = g_view_owner);
    const embed_word wanted = EMBED_SIZEOF(s_keyed) - 1u;
    cli_check(keyed && (count == 3u) && (out.at == wanted) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = s_keyed, .bytes = wanted) == 0),
              "each sequence key goes at its frame, and takes the place of the key there");
    char whole[CHECK_TEXT];
    VerbaLinea joined = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&joined, s_text, body.from);
    (void)mmgr_line_put(&joined, s_keyed);
    (void)mmgr_line_put(&joined, "end\n");
    // the text of the check is far inside an unsigned int
    cli_check(text_read(whole, (unsigned int)joined.at) && (s_skeleton.animations[0].keys == 3u),
              "the text of the sequence keys reads whole");
    return cli_on_check();
}
