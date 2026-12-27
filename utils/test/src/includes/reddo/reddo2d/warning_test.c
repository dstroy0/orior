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
static Reddo2dProblem s_problems[REDDO2D_PROBLEMS];
static unsigned int s_problem_count;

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
    "bone hero.tail.end.tip length 4 scaleX 2\n"
    "bone hero.fin length 4 inherit noScale\n"
    "bone hero.fin.end length 4\n"
    "slot hero.rail attachment rail\n"
    "slot hero.body\n"
    "ik reach bones hero.arm target hero.leg\n"
    "ik grab bones hero.arm target hero.tail\n"
    "ik hold bones hero.arm target hero.tail\n"
    "path chain bones hero.tail hero.tail.end hero.tail.end.tip target hero.rail "
    "rotateMode chainScale\n"
    "path cord bones hero.leg hero.tail hero.tail.end target hero.rail rotateMode chainScale\n"
    "ik bend bones hero.fin hero.fin.end target hero.tail\n"
    "ik point bones hero.fin target hero.tail\n"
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
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u);
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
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

// the problem of the kind `kind` at the row `row` and the place `place`, EMBED_NULL for none
static const Reddo2dProblem *problem_of(unsigned int kind, unsigned int row, unsigned int place)
{
    const Reddo2dProblem *found = EMBED_NULL;
    for (unsigned int at = 0u; at < s_problem_count; at += 1u)
    {
        const Reddo2dProblem *const one = &s_problems[at];
        found = ((one->kind == kind) && (one->row == row) && (one->place == place)) ? one : found;
    }
    return found;
}

// the same for the constraint `name`
static const Reddo2dProblem *constraint_problem(unsigned int kind, const char *name)
{
    return problem_of(kind, REDDO2D_TREE_CONSTRAINT, place_of(name));
}

static int constraint_warned(const char *name)
{
    return ((s_warnings.constraints >> (place_of(name) % 64u)) & 1ULL) != 0ULL;
}

// the place of the attachment `name` of a skin
static unsigned int attachment_place(const char *name)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_skeleton.count.attachments; at += 1u)
    {
        const int own = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_skeleton.attachments[at].name, .other = name,
                                   .cap = REDDO2D_CHAIN_BYTES);
        found = (own && (s_skeleton.attachments[at].skin != REDDO2D_NONE)) ? at : found;
    }
    cli_check(found != REDDO2D_NONE, name);
    return found;
}

// 1 where the attachment `name` has a warning
static int attachment_warned(const char *name)
{
    const unsigned int found = attachment_place(name);
    return (found != REDDO2D_NONE) && (((s_warnings.attachments[found / 64u] >> (found % 64u)) & 1ULL) != 0ULL);
}

// the list of the problems, with the limit `limit` and with no image for the attachment `name`
static void problems_listed(unsigned int limit, const char *name)
{
    unsigned long long images[REDDO2D_WARNING_ATTACHMENT_WORDS] = {0ULL};
    const unsigned int place = (name != EMBED_NULL) ? attachment_place(name) : 0u;
    images[place / 64u] = (name != EMBED_NULL) ? (1ULL << (place % 64u)) : 0ULL;
    s_problem_count = EMBED_CALL(
        reddo2d_warning.listed, Reddo2dWarningCfg, .skeleton_read = &s_skeleton, .warnings_read = &s_warnings,
        .limit = limit, .images_read = images, .audio_limited = (name != EMBED_NULL) ? 1u : 0u,
        .psds_missing = (name != EMBED_NULL) ? 4ULL : 0ULL, .problems_out = s_problems, .room = REDDO2D_PROBLEMS);
}

// the list: the skin that takes the fix of a constraint, the bone of a weight, and the problems with no fix
static void problems_checked(void)
{
    const unsigned int red = place_of("red");
    problems_listed(0u, EMBED_NULL);
    const Reddo2dProblem *const grab = constraint_problem(REDDO2D_PROBLEM_BONES_SKIN, "grab");
    cli_check((grab != EMBED_NULL) && (grab->fixes == 1u) && (grab->skin == red),
              "a constraint that one skin can take has a fix, which names that skin");
    const Reddo2dProblem *const bend = constraint_problem(REDDO2D_PROBLEM_IK_INHERIT, "bend");
    const Reddo2dProblem *const chain = constraint_problem(REDDO2D_PROBLEM_CHAIN_SCALE, "chain");
    cli_check((bend != EMBED_NULL) && (bend->fixes == 1u) && (chain != EMBED_NULL) && (chain->fixes == 1u),
              "the inherit of an ik and Chain Scale have a fix");
    const Reddo2dProblem *const idle = constraint_problem(REDDO2D_PROBLEM_PHYSICS_IDLE, "idle");
    const Reddo2dProblem *const sway = constraint_problem(REDDO2D_PROBLEM_PHYSICS_LENGTH, "sway");
    cli_check((idle != EMBED_NULL) && (idle->fixes == 0u) && (sway != EMBED_NULL) && (sway->fixes == 0u),
              "a problem of a physics constraint has no fix");
    const Reddo2dProblem *const cape =
        problem_of(REDDO2D_PROBLEM_WEIGHT_SKIN, REDDO2D_TREE_ATTACHMENT, attachment_place("cape"));
    cli_check((cape != EMBED_NULL) && (cape->fixes == 1u) && (cape->bone == place_of("hero.leg")) &&
                  (cape->skin == red),
              "the fix of an attachment of a skin adds the bone of its weights to that skin");
    const Reddo2dProblem *const sock =
        problem_of(REDDO2D_PROBLEM_WEIGHT_BONE, REDDO2D_TREE_ATTACHMENT, attachment_place("sock"));
    cli_check((sock != EMBED_NULL) && (sock->fixes == 0u), "an attachment in no skin has no fix for a skin bone");
    const unsigned int before = s_problem_count;
    problems_listed(1u, "cape");
    cli_check(
        (s_problem_count == (before + 3u)) &&
            (problem_of(REDDO2D_PROBLEM_IMAGE, REDDO2D_TREE_ATTACHMENT, attachment_place("cape")) != EMBED_NULL) &&
            (problem_of(REDDO2D_PROBLEM_AUDIO_LIMITED, REDDO2D_TREE_GROUP, REDDO2D_TREE_AUDIO) != EMBED_NULL),
        "an image that is not there and a folder with more files are problems, and one bone is in the limit");
    const Reddo2dProblem *const file = problem_of(REDDO2D_PROBLEM_PSD, REDDO2D_TREE_GROUP, REDDO2D_TREE_IMAGES);
    cli_check((file != EMBED_NULL) && (file->psd == 2u) && (file->fixes == 0u),
              "a PSD file that is not there is a problem");
    s_skeleton.numbers[s_skeleton.attachments[attachment_place("band")].first_number] = 2.0f;
    problems_listed(1u, EMBED_NULL);
    const Reddo2dProblem *const band =
        problem_of(REDDO2D_PROBLEM_INFLUENCES, REDDO2D_TREE_ATTACHMENT, attachment_place("band"));
    cli_check((band != EMBED_NULL) && (band->fixes == 1u) && (band->influences == 2u),
              "a vertex with more bones than the limit is a problem with a fix");
    const unsigned int every = s_problem_count;
    cli_check(EMBED_CALL(reddo2d_warning.listed, Reddo2dWarningCfg, .skeleton_read = &s_skeleton,
                         .warnings_read = &s_warnings, .limit = 1u, .problems_out = s_problems, .room = 1u) == every,
              "the count has each problem, also past the room of the list");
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
        cli_check(constraint_warned("reach"), "a constraint out of the skin of its target has a warning");
        cli_check(constraint_warned("grab") && !constraint_warned("hold"),
                  "a constraint on skin bones has a warning until one of their skins names it");
        cli_check(constraint_warned("chain") && !constraint_warned("rope") && !constraint_warned("cord"),
                  "Chain Scale takes bones of one parent, bones under the first one, and bones with no scale");
        cli_check(constraint_warned("bend") && !constraint_warned("point"),
                  "an ik of two bones has a warning for an inherit other than normal, and one of one bone has none");
        cli_check(constraint_warned("idle"), "a physics constraint that moves nothing has a warning");
        cli_check(constraint_warned("sway") && !constraint_warned("lift"),
                  "a physics constraint that turns a bone with no length has a warning");
        cli_check(attachment_warned("glove") && attachment_warned("sock") && !attachment_warned("rail"),
                  "an attachment in no skin has a warning for the weights of a skin bone");
        cli_check(attachment_warned("cape") && !attachment_warned("band"),
                  "an attachment of a skin has a warning for the weights of a bone of another skin");
        problems_checked();
    }
    return cli_on_check();
}
