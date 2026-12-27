// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_bone_order_test.c: the check of Bone Order Up and Bone Order Down. Each case gives the picked bones, the way,
// and the lines of the bones that the step must give. The `slot` between them stays on its line
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 1024u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

static const char s_text[] = "skeleton t\n"
                             "bone root\n"
                             "bone root.arm x 4\n"
                             "slot root.arm.cuff\n"
                             "bone root.arm.hand x 2\n"
                             "bone root.leg\n"
                             "bone root.tail\n"
                             "animation a\n"
                             "time 0\n"
                             "root.arm.rotate(deg 5)\n"
                             "end\n";

// 1 where the `length` bytes at `text` read as a skeleton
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

// The bones of `picks` stepped, down for `down` 1. 1 where the text from the line 2 is then `wanted` and reads, and the
// bits of the bones are `picks_wanted`. EMBED_NULL wants no change
static int steps(unsigned long long picks, unsigned int down, const char *wanted, unsigned long long picks_wanted)
{
    char out[CHECK_TEXT];
    char whole[CHECK_TEXT];
    VerbaLinea line = mmgr_line_over(out, EMBED_SIZEOF(out));
    unsigned int places[2] = {0u, 0u};
    unsigned int lead = 0u;
    const unsigned long long picked[REDDO2D_BONES / 64u] = {picks};
    unsigned long long moved[REDDO2D_BONES / 64u];
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u);
    if (!text_read(s_text, length))
    {
        return 0;
    }
    const int made = EMBED_CALL(reddo2d_edit_bones.stepped, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .bone = 0u,
                                .keep = down, .vertex_picks = picked, .picks_out = moved, .text = s_text,
                                .length = length, .out = &line, .places_out = places, .lines_out = &lead);
    if (wanted == EMBED_NULL)
    {
        return !made && (moved[0] == picks);
    }
    // the lines before the change, the change, and the lines after it
    VerbaLinea all = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    const char *const end = s_text + length;
    const char *const from = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = s_text,
                                        .end = end, .lines = places[0] - 1u);
    const char *const after = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = s_text,
                                         .end = end, .lines = places[1] - 1u);
    (void)mmgr_line_put_n(&all, s_text, (embed_word)(from - s_text));
    (void)mmgr_line_put_n(&all, out, line.at);
    (void)mmgr_line_put_n(&all, after, (embed_word)(end - after));
    (void)mmgr_line_finish(&all);
    const embed_word bytes = cellul.len(&(CatenaFinitaCfg){.src = wanted, .cap = CHECK_TEXT});
    const int held = cellul.has(&(CatenaFinitaCfg){
        .src = whole, .cap = EMBED_SIZEOF(whole), .other = wanted, .other_cap = bytes + 1u, .other_len = bytes});
    // a text of the check is far inside an unsigned int
    return made && held && (all.at == length) && (moved[0] == picks_wanted) && text_read(whole, (unsigned int)all.at);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    cli_check(steps(8ULL, 0u,
                    "bone root\n"
                    "bone root.arm x 4\n"
                    "slot root.arm.cuff\n"
                    "bone root.arm.hand x 2\n"
                    "bone root.tail\n"
                    "bone root.leg\n",
                    16ULL),
              "a bone goes up past the next one");
    cli_check(steps(8ULL, 1u,
                    "bone root\n"
                    "bone root.arm x 4\n"
                    "slot root.arm.cuff\n"
                    "bone root.leg\n"
                    "bone root.arm.hand x 2\n"
                    "bone root.tail\n",
                    4ULL),
              "a bone goes down past a bone that is not its parent");
    cli_check(steps(2ULL, 0u,
                    "bone root\n"
                    "bone root.leg\n"
                    "slot root.arm.cuff\n"
                    "bone root.arm x 4\n"
                    "bone root.arm.hand x 2\n"
                    "bone root.tail\n",
                    4ULL),
              "the bones under a bone go up with it");
    cli_check(steps(2ULL, 1u, EMBED_NULL, 0ULL), "a bone does not go before its parent");
    cli_check(steps(4ULL, 1u, EMBED_NULL, 0ULL), "a bone right after its parent stays");
    cli_check(steps(16ULL, 0u, EMBED_NULL, 0ULL), "the last bone does not go up");
    cli_check(steps(1ULL, 0u, EMBED_NULL, 0ULL), "a root with each bone under it does not go up");
    cli_check(steps(24ULL, 0u, EMBED_NULL, 0ULL), "two picked bones at the end keep their order");
    cli_check(steps(24ULL, 1u,
                    "bone root\n"
                    "bone root.arm x 4\n"
                    "slot root.arm.cuff\n"
                    "bone root.leg\n"
                    "bone root.tail\n"
                    "bone root.arm.hand x 2\n",
                    12ULL),
              "two picked bones go down together");
    return cli_on_check();
}
