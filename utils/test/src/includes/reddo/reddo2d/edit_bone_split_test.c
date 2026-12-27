// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_bone_split_test.c: the check of Split of a bone. Each case gives the bones, the count, the options, and the
// whole text that the split must give. The new text must read, and the last new bone must end at the old tip in the
// world
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 4096u
// the round of a place in a text is a hundredth, and a tip of the check differs by less than this
#define CHECK_NEAR 0.05f
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// The arm turns by 90 degrees with a scale of 2, and thus its tip is at 10, 22. Its new bones have no key `skin`
static const char s_text[] = "skeleton t\n"
                             "bone root length 10\n"
                             "bone root.arm x 10 rotation 90 scaleX 2 length 11 color ff0000ff skin true\n"
                             "slot root.arm.sleeve\n"
                             "bone root.arm.hand x 11\n";
static const char s_nested[] = "skeleton t\n"
                               "bone root length 10\n"
                               "bone root.arm x 10 rotation 90 scaleX 2 length 5 color ff0000ff skin true\n"
                               "bone root.arm.arm2 x 5 length 3 color ff0000ff\n"
                               "bone root.arm.arm2.arm3 x 3 length 2 color ff0000ff\n"
                               "bone root.arm.arm2.arm3.arm4 x 2 length 1 color ff0000ff\n"
                               "slot root.arm.sleeve\n"
                               "bone root.arm.hand x 11\n";
static const char s_equal[] = "skeleton t\n"
                              "bone root length 10\n"
                              "bone root.arm x 10 rotation 90 scaleX 2 length 5.5 color ff0000ff skin true\n"
                              "bone root.arm2 x 10 y 11 length 5.5 rotation 90 scaleX 2 color ff0000ff\n"
                              "slot root.arm.sleeve\n"
                              "bone root.arm.hand x 11\n";
static const char s_rooted[] = "skeleton t\n"
                               "bone root length 5\n"
                               "bone root.root2 x 5 length 5\n"
                               "bone root.arm x 10 rotation 90 scaleX 2 length 11 color ff0000ff skin true\n"
                               "slot root.arm.sleeve\n"
                               "bone root.arm.hand x 11\n";

// Two bones at once. The `slot` has the name of the next number, and the last line has no line end
static const char s_pair[] = "skeleton t\n"
                             "bone root length 4\n"
                             "bone root.arm x 4 length 6\n"
                             "slot root.arm2\n"
                             "  bone root.leg2 x 1 length 4 icon \"star\"";
static const char s_paired[] = "skeleton t\n"
                               "bone root length 4\n"
                               "bone root.arm x 4 length 3\n"
                               "bone root.arm3 x 7 y 0 length 3\n"
                               "slot root.arm2\n"
                               "  bone root.leg2 x 1 length 2 icon \"star\"\n"
                               "  bone root.leg3 x 3 y 0 length 2 icon \"star\"\n";

// a bone with a link of 30 bytes: six more links of it fit in a chain
static const char s_long[] = "skeleton t\n"
                             "bone root\n"
                             "bone root.aaaaaaaaaabbbbbbbbbbcccccccccc length 9\n";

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

// the byte of the start of the line `line` from 1 of the `length` bytes at `text`, the end of the text for 0
static embed_word line_byte(const char *text, embed_word length, unsigned int line)
{
    embed_word at = (line != 0u) ? 0u : length;
    for (unsigned int step = 1u; step < line; step += 1u)
    {
        const char *const end = EMBED_CALL(memor.chr, MemoriaCfg, .src = text + at, .val = '\n', .bytes = length - at);
        at = (end != EMBED_NULL) ? ((embed_word)(end - text) + 1u) : length;
    }
    return at;
}

// the world place of the tip of the bone `bone` of the skeleton of the check, x and y, into `tip`
static void tip_read(unsigned int bone, float *tip)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    const Reddo2dPoseBone *const posed = &s_pose.bones[bone];
    tip[0] = posed->world_x + (posed->a * posed->local.length);
    tip[1] = posed->world_y + (posed->c * posed->local.length);
}

// A case: its text, the bits of its bones and the bone on show, the count and the options. Then come the new text and
// the new bits. Last come the new line of the bone on show, and the place of its last new bone
typedef struct
{
    const char *text;
    unsigned long long picks;
    unsigned int bone;
    unsigned int count;
    unsigned int options;
    const char *whole;
    unsigned long long picks_new;
    unsigned int line;
    unsigned int last;
} SplitCase;

// 1 where the case `split` gives its new text. A text that differs goes to the log
static int splits(const SplitCase *split)
{
    static char s_put[CHECK_TEXT];
    static char s_new[CHECK_TEXT];
    VerbaLinea out = mmgr_line_over(s_put, EMBED_SIZEOF(s_put));
    unsigned int places[2] = {REDDO2D_NONE, REDDO2D_NONE};
    unsigned int line = 0u;
    const unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {split->picks};
    unsigned long long picks_new[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = split->text, .cap = CHECK_TEXT});
    // a text of the check is a few hundred bytes
    if (!text_read(split->text, (unsigned int)length))
    {
        cli_check(0, "the text of the case reads");
        return 0;
    }
    float before[2];
    float after[2];
    tip_read(split->bone, before);
    if (!EMBED_CALL(reddo2d_edit_bone.split, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .poses = &s_pose,
                    .text = split->text, .length = (unsigned int)length, .bone = split->bone, .count = split->count,
                    .options = split->options, .vertex_picks = picks, .out = &out, .places_out = places,
                    .lines_out = &line, .picks_out = picks_new, .owner = g_view_owner))
    {
        return 0;
    }
    VerbaLinea joined = mmgr_line_over(s_new, EMBED_SIZEOF(s_new));
    const embed_word rest = line_byte(split->text, length, places[1]);
    (void)mmgr_line_put_n(&joined, split->text, line_byte(split->text, length, places[0]));
    (void)mmgr_line_put_n(&joined, s_put, out.at);
    (void)mmgr_line_put_n(&joined, split->text + rest, length - rest);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_new, .other = split->whole, .cap = EMBED_SIZEOF(s_new)) ==
        EMBED_FALSE)
    {
        cli_check(0, s_new);
        return 0;
    }
    if (!text_read(s_new, (unsigned int)joined.at))
    {
        cli_check(0, "the new text of the case reads");
        return 0;
    }
    tip_read(split->last, after);
    return (arith_abs_f32(after[0] - before[0]) < CHECK_NEAR) && (arith_abs_f32(after[1] - before[1]) < CHECK_NEAR) &&
           (picks_new[0] == split->picks_new) && (line == split->line);
}

// the most bones that the bones `picks` of `text` can become with the options `options`
static unsigned int most(const char *text, unsigned long long picks, unsigned int options)
{
    const unsigned long long bits[REDDO2D_POSE_BONE_WORDS] = {picks};
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CHECK_TEXT});
    // a text of the check is a few hundred bytes
    return text_read(text, (unsigned int)length)
               ? EMBED_CALL(reddo2d_edit_bone.splits, Reddo2dEditCfg, .skeleton_read = &s_skeleton,
                            .vertex_picks = bits, .options = options, .owner = g_view_owner)
               : REDDO2D_NONE;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    const unsigned int each = REDDO2D_SPLIT_NESTED | REDDO2D_SPLIT_FIBONACCI;
    cli_check(splits(&(SplitCase){s_text, 2ULL, 1u, 4u, each, s_nested, 2ULL, 3u, 4u}),
              "with Nested and Fibonacci each new bone is a shorter child of the one before");
    cli_check(splits(&(SplitCase){s_text, 2ULL, 1u, 2u, 0u, s_equal, 2ULL, 3u, 2u}),
              "with no option the new bones are equal and have the parent and the turn of the bone");
    cli_check(splits(&(SplitCase){s_text, 1ULL, 0u, 2u, 0u, s_rooted, 1ULL, 2u, 1u}),
              "the new bones of a root nest with no option too");
    cli_check(splits(&(SplitCase){s_pair, 6ULL, 2u, 2u, 0u, s_paired, 10ULL, 6u, 4u}),
              "two bones split in one run, each with the next number that is free");
    cli_check(!splits(&(SplitCase){s_text, 4ULL, 2u, 2u, 0u, s_text, 4ULL, 5u, 2u}), "a bone with no length stays");
    cli_check(!splits(&(SplitCase){s_text, 2ULL, 1u, 1u, 0u, s_text, 2ULL, 3u, 1u}), "a split into one bone stays");
    cli_check((most(s_text, 2ULL, 0u) == REDDO2D_SPLITS) && (most(s_text, 4ULL, 0u) == 0u),
              "a bone with a length splits up to the bound, and one with no length does not");
    cli_check((most(s_text, 2ULL, REDDO2D_SPLIT_NESTED) == REDDO2D_SPLITS) &&
                  (most(s_long, 2ULL, REDDO2D_SPLIT_NESTED) == 7u) && (most(s_long, 2ULL, 0u) == REDDO2D_SPLITS) &&
                  !splits(&(SplitCase){s_long, 2ULL, 1u, 8u, REDDO2D_SPLIT_NESTED, s_long, 2ULL, 3u, 1u}),
              "nested bones stop where the next chain is too long");
    return cli_on_check();
}
