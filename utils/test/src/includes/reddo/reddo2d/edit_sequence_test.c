// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_sequence_test.c: the check of the sequence of an attachment as an edit puts it. Each case gives the whole text
// that the change must give, and the new text must read. An attachment that loses its sequence loses its keys too
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 2048u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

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

// 1 where the sequence `sequence` and the path `path` of the attachment `name` turn `text` into `expected`
static int put(const char *text, const char *name, Reddo2dSequence sequence, const char *path, const char *expected)
{
    // a text of the check is under CHECK_TEXT
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
    char change[CHECK_TEXT];
    char whole[CHECK_TEXT];
    unsigned int places[2] = {0u, 0u};
    VerbaLinea out = mmgr_line_over(change, EMBED_SIZEOF(change));
    if (!text_read(text, length))
    {
        return 0;
    }
    unsigned int at = 0u;
    while ((at < s_skeleton.count.attachments) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_skeleton.attachments[at].name, .other = name,
                       .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    if (!EMBED_CALL(reddo2d_edit_sequence.put, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .attachment = at,
                    .sequence_read = &sequence, .value_word = path, .text = text, .length = length, .out = &out,
                    .places_out = places, .owner = g_view_owner))
    {
        return 0;
    }
    const unsigned int from = line_byte(text, length, places[0]);
    const unsigned int to = line_byte(text, length, places[1]);
    VerbaLinea made = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&made, text, from);
    (void)mmgr_line_put_n(&made, change, out.at);
    (void)mmgr_line_put_n(&made, text + to, (embed_word)length - to);
    (void)mmgr_line_finish(&made);
    pieces_carried(reddo2d_edit_sequence.put,
                   &(Reddo2dEditCfg){.skeleton_read = &s_skeleton,
                                     .attachment = at,
                                     .sequence_read = &sequence,
                                     .value_word = path,
                                     .text = text,
                                     .length = length,
                                     .owner = g_view_owner},
                   whole);
    const embed_word bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = expected, .cap = CHECK_TEXT);
    // the new text is under CHECK_TEXT
    return (made.at == bytes) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = whole, .other = expected, .bytes = bytes) == 0) &&
           text_read(whole, (unsigned int)made.at);
}

#define CHECK_HEAD                                                                                                     \
    "skeleton t\nfps 10\nbone root\nslot root.body attachment walk\nslot root.arm attachment box\nskin default\n"
#define CHECK_BOX "attachment root.arm.box region\nrect 0 0 2 2 color ff0000ff\nend\nend\n"

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    static const char s_plain[] =
        CHECK_HEAD "attachment root.body.walk region path walk_1 width 8 height 8\n" CHECK_BOX;
    static const char s_played[] =
        CHECK_HEAD "attachment root.body.walk region path walk_ width 8 height 8 count 4 digits 2 setup 2\n" CHECK_BOX
                   "animation go\ntime 0\nroot.body.sequence(walk loop 0 0.1)\nroot.body.attachment(walk)\n"
                   "time 1\nroot.body.sequence(walk hold 3)\nend\n";
    const Reddo2dSequence images = {.count = 3u, .start = 1u, .digits = 0u, .setup = 0u};
    cli_check(put(s_plain, "walk", images, "walk_",
                  CHECK_HEAD "attachment root.body.walk region path walk_ width 8 height 8 count 3\n" CHECK_BOX),
              "a sequence leaves out each value that a statement has with no key");
    const Reddo2dSequence later = {.count = 2u, .start = 5u, .digits = 3u, .setup = 1u};
    cli_check(put(s_played, "walk", later, EMBED_NULL,
                  CHECK_HEAD "attachment root.body.walk region path walk_ width 8 height 8 count 2 digits 3 setup 1 "
                             "start 5\n" CHECK_BOX
                             "animation go\ntime 0\nroot.body.sequence(walk loop 0 0.1)\nroot.body.attachment(walk)\n"
                             "time 1\nroot.body.sequence(walk hold 3)\nend\n"),
              "a new range keeps the path and the keys");
    const Reddo2dSequence none = {0};
    cli_check(put(s_played, "walk", none, "walk_03",
                  CHECK_HEAD "attachment root.body.walk region path walk_03 width 8 height 8\n" CHECK_BOX
                             "animation go\ntime 0\nroot.body.attachment(walk)\n"
                             "time 1\nend\n"),
              "a sequence that goes takes its keys with it");
    cli_check(put(CHECK_HEAD "attachment root.body.walk region path start count 3\n" CHECK_BOX, "walk",
                  (Reddo2dSequence){.count = 3u, .start = 2u}, EMBED_NULL,
                  CHECK_HEAD "attachment root.body.walk region path start count 3 start 2\n" CHECK_BOX),
              "a path with the word of a key stays a path");
    cli_check(!put(s_plain, "box", images, EMBED_NULL, s_plain), "a region with shapes takes no sequence");
    cli_check(
        !put(s_plain, "walk", (Reddo2dSequence){.count = 3u, .start = 1u, .setup = 3u}, EMBED_NULL, s_plain) &&
            !put(s_plain, "walk", (Reddo2dSequence){.count = REDDO2D_SEQUENCE_IMAGES + 1u}, EMBED_NULL, s_plain) &&
            !put(s_plain, "none", images, EMBED_NULL, s_plain),
        "a setup frame past the images, too many images and no such attachment are refusals");
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no change needs a read of the whole text");
    return cli_on_check();
}
