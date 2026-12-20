// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_skin_test.c: the check of New Skin. A new skin takes the name `skin`, or `skin2` where a bone has the name
// `skin`. Its block goes after the last skin, before the next statement. A skeleton with no skin takes the block
// before its first event, and at the end where no constraint, event or animation follows
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// two skins, then a bone after them on line 9, then an animation
static const char s_skins[] = "skeleton t\n"
                              "bone root\n"
                              "slot root.body\n"
                              "skin default\n"
                              "attachment root.body.mark point\n"
                              "end\n"
                              "skin red\n"
                              "end\n"
                              "bone root.arm\n"
                              "animation walk\n"
                              "time 0\n"
                              "root.rotate(deg 1)\n"
                              "end\n";

// a bone with the name `skin`, no skin, and an event on line 3
static const char s_taken[] = "skeleton t\n"
                              "bone skin\n"
                              "event step\n";

// a bone and no other statement
static const char s_bare[] = "skeleton t\n"
                             "bone root\n";

// the text `text` of `length` bytes read into the skeleton of the check: 1 where it reads whole
static int skeleton_read(const char *text, unsigned int length)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > sizeof(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// New Skin on the text `text` of `length` bytes gives the block `block` before the line `line`
static int skin_made(const char *text, unsigned int length, const char *block, unsigned int line)
{
    char put[64];
    VerbaLinea out = mmgr_line_over(put, sizeof(put));
    unsigned int before = 0xffffffffu;
    const int made =
        skeleton_read(text, length) && EMBED_CALL(reddo2d_edit.skin_made, Reddo2dEditCfg, .skeleton_read = &s_skeleton,
                                                  .out = &out, .lines_out = &before);
    return made && (before == line) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put, .other = block, .cap = sizeof(put));
}

static void skin_checked(void)
{
    // each text of the check is a few hundred bytes at most
    cli_check(skin_made(s_skins, (unsigned int)(sizeof(s_skins) - 1u), "skin skin\nend\n", 9u),
              "a new skin is `skin`, after the last skin and before the next statement");
    cli_check(skin_made(s_taken, (unsigned int)(sizeof(s_taken) - 1u), "skin skin2\nend\n", 3u),
              "a name that a bone has gives `skin2`, and with no skin the block goes before the first event");
    cli_check(skin_made(s_bare, (unsigned int)(sizeof(s_bare) - 1u), "skin skin\nend\n", 0u),
              "with no constraint, event or animation the block goes at the end");
    char put[8];
    VerbaLinea out = mmgr_line_over(put, sizeof(put));
    unsigned int before = 0u;
    cli_check(!EMBED_CALL(reddo2d_edit.skin_made, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .out = &out,
                          .lines_out = &before),
              "a full line refuses the block");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    skin_checked();
    return cli_on_check();
}
