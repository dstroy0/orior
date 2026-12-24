// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// warning_test.c: the check of the warnings of a skeleton. One skeleton has a record for each rule, and beside it a
// record that the rule passes
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/warning.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dWarnings s_warnings;

// a path of two knots, each vertex with one weight for the bone `bone_`
#define CHECK_WEIGHTS(bone_)                                                                                           \
    "vertices 1 " bone_ " 0 0 1 1 " bone_ " 0 0 1 1 " bone_ " 0 1 1\n"                                                 \
    "vertices 1 " bone_ " 0 2 1 1 " bone_ " 0 3 1 1 " bone_ " 0 3 1\n"

static const char s_text[] =
    "skeleton w\n"
    "bone hero\n"
    "bone hero.arm length 4 skin true\n"
    "bone hero.arm.hand skin true\n"
    "bone hero.leg skin true\n"
    "bone hero.leg.foot skin true\n"
    "bone hero.nub\n"
    "bone hero.tail length 4\n"
    "bone hero.tail.end length 4\n"
    "bone hero.tail.end.tip length 4\n"
    "slot hero.rail attachment rail\n"
    "slot hero.body\n"
    "ik reach bones hero.arm target hero.leg\n"
    "ik grab bones hero.arm target hero.tail\n"
    "ik hold bones hero.arm target hero.tail\n"
    "path chain bones hero.tail hero.tail.end hero.tail.end.tip target hero.rail "
    "rotateMode chainScale\n"
    "path rope bones hero.tail hero.tail.end target hero.rail rotateMode chainScale\n"
    "physics idle bone hero.tail\n"
    "physics sway bone hero.nub rotate 1\n"
    "physics lift bone hero.nub x 1\n"
    "skin default\n"
    "attachment hero.rail.rail path\n"
    "vertices 0 0 0 0 0 1 0 2 0 3 0 3\n"
    "end\n"
    "attachment hero.body.glove path\n" CHECK_WEIGHTS(
        "hero.arm.hand") "end\n"
                         "attachment hero.body.sock path\n" CHECK_WEIGHTS(
                             "hero.leg") "end\n"
                                         "end\n"
                                         "skin red bones hero.arm ik reach hold\n"
                                         "attachment hero.body.cape path\n" CHECK_WEIGHTS(
                                             "hero.leg") "end\n"
                                                         "attachment hero.body.band path\n" CHECK_WEIGHTS(
                                                             "hero.arm") "end\n"
                                                                         "end\n"
                                                                         "skin blue bones hero.leg hero.leg.foot "
                                                                         "hero.arm.hand\n"
                                                                         "end\n";

// the text of the check read into the skeleton of the check: 1 where it reads whole
static int skeleton_read(void)
{
    Reddo2dSkeletonCounts counts;
    const unsigned int length = (unsigned int)(sizeof(s_text) - 1u);
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > sizeof(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// the place of the record `name` of the skeleton of the check in its table
static unsigned int place_of(const char *name)
{
    return REDDO2D_SKELETON_INDEX(
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name));
}

static int bone_warned(const char *name)
{
    const unsigned int bone = place_of(name);
    return ((s_warnings.bones[(bone / 64u) % REDDO2D_WARNING_WORDS] >> (bone % 64u)) & 1ULL) != 0ULL;
}

static int constraint_warned(const char *name)
{
    return ((s_warnings.constraints >> (place_of(name) % 64u)) & 1ULL) != 0ULL;
}

// 1 where the attachment `name` has a warning
static int attachment_warned(const char *name)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_skeleton.count.attachments; at += 1u)
    {
        const int own = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_skeleton.attachments[at].name, .other = name,
                                   .cap = REDDO2D_CHAIN_BYTES);
        found = (own && (s_skeleton.attachments[at].skin != REDDO2D_NONE)) ? at : found;
    }
    cli_check(found != REDDO2D_NONE, name);
    return (found != REDDO2D_NONE) &&
           EMBED_CALL(reddo2d_warning.attached, Reddo2dWarningCfg, .skeleton_read = &s_skeleton,
                      .warnings_read = &s_warnings, .attachment = found);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    const int read = skeleton_read();
    cli_check(read, "the skeleton of the check reads");
    if (read)
    {
        EMBED_CALL(reddo2d_warning.read, Reddo2dWarningCfg, .skeleton_read = &s_skeleton, .warnings_out = &s_warnings);
        cli_check(bone_warned("hero.arm.hand"), "a bone out of the skin of its parent has a warning");
        cli_check(!bone_warned("hero.arm") && !bone_warned("hero.leg") && !bone_warned("hero.leg.foot") &&
                      !bone_warned("hero"),
                  "a bone in each skin of its parent has none");
        cli_check(constraint_warned("reach"), "a constraint out of the skin of its target has a warning");
        cli_check(constraint_warned("grab") && !constraint_warned("hold"),
                  "a constraint on skin bones has a warning until one of their skins names it");
        cli_check(constraint_warned("chain") && !constraint_warned("rope"),
                  "Chain Scale takes bones of one parent, or bones under the first one");
        cli_check(constraint_warned("idle"), "a physics constraint that moves nothing has a warning");
        cli_check(constraint_warned("sway") && !constraint_warned("lift"),
                  "a physics constraint that turns a bone with no length has a warning");
        cli_check(attachment_warned("glove") && !attachment_warned("sock"),
                  "an attachment with weights for a bone with a warning has one");
        cli_check(attachment_warned("cape") && !attachment_warned("band"),
                  "an attachment of a skin has a warning for the weights of a bone of another skin");
    }
    return cli_on_check();
}
