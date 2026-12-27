// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_constraint_test.c: the check of the statement of a new constraint, and of new bones or a new target for one that
// is there. Each kind has its statement, and the bones and the target that it refuses. Each statement goes back into
// the text at its line, and the text must read
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/constraint_order.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 1024u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// the bones root, arm, palm, tip and goal by their places, and the `slot` rail
#define CHECK_ROOT 0u
#define CHECK_ARM 1u
#define CHECK_PALM 2u
#define CHECK_TIP 3u
#define CHECK_GOAL 4u
// the line of the event of the head, from 1
#define CHECK_EVENT_LINE 8u
#define CHECK_HEAD                                                                                                     \
    "skeleton t\nbone root\nbone root.arm length 4\nbone root.arm.palm length 2\nbone root.arm.palm.tip\n"             \
    "bone \"far goal\"\nslot root.rail\n"
#define CHECK_TAIL "event step\nanimation go\ntime 0\nroot.rotate(deg 0)\nend\n"
static const char s_text[] = CHECK_HEAD CHECK_TAIL;

// 1 where the `length` bytes at `text` read whole into the skeleton of the check
static int text_read(const char *text, embed_word length)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    // a text of the check is under CHECK_TEXT
    const unsigned int bytes = (unsigned int)length;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = bytes,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = bytes, .skeleton = &s_skeleton,
                      .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// 1 where a new constraint of the kind `kind` for the `count` bones at `bones` and the target `target` has the
// statement `statement`. An empty statement stands for a refusal. The whole text with it must read
static int made_matches(unsigned int kind, const unsigned int *bones, unsigned int count, unsigned int target,
                        const char *statement)
{
    if (!text_read(s_text, EMBED_SIZEOF(s_text) - 1u))
    {
        return 0;
    }
    char block[CHECK_TEXT] = {0};
    VerbaLinea out = mmgr_line_over(block, EMBED_SIZEOF(block));
    unsigned int line = 0u;
    const int made =
        EMBED_CALL(reddo2d_edit_constraint.made, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .kind = kind,
                   .bones = bones, .count = count, .target = target, .out = &out, .lines_out = &line);
    if (statement[0] == '\0')
    {
        return !made;
    }
    char text[CHECK_TEXT] = {0};
    VerbaLinea whole = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&whole, CHECK_HEAD);
    mmgr_line_put(&whole, block);
    mmgr_line_put(&whole, CHECK_TAIL);
    return made && (line == CHECK_EVENT_LINE) &&
           cellul.eq(&(CatenaFinitaCfg){.src = block, .other = statement, .cap = CHECK_TEXT}) &&
           text_read(text, whole.at) && (s_skeleton.count.constraints == 1u);
}

// 1 where the constraint of the statement `statement` has the statement `changed` after it takes the `count` bones at
// `bones` and the target `target`. An empty text stands for a refusal
static int named_matches(const char *statement, const unsigned int *bones, unsigned int count, unsigned int target,
                         const char *changed)
{
    char text[CHECK_TEXT] = {0};
    VerbaLinea whole = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&whole, CHECK_HEAD);
    mmgr_line_put(&whole, statement);
    mmgr_line_put(&whole, "\n");
    mmgr_line_put(&whole, CHECK_TAIL);
    if (!text_read(text, whole.at) || (s_skeleton.count.constraints != 1u))
    {
        return 0;
    }
    char put[CHECK_TEXT] = {0};
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    const int named = EMBED_CALL(
        reddo2d_edit_constraint.named, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .constraint = 0u,
        .kind = s_skeleton.constraints[0].kind, .bones = bones, .count = count, .target = target, .text = statement,
        // a statement of the check is under CHECK_TEXT
        .length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = statement, .cap = CHECK_TEXT}), .out = &out);
    return (changed[0] == '\0')
               ? !named
               : (named && cellul.eq(&(CatenaFinitaCfg){.src = put, .other = changed, .cap = CHECK_TEXT}));
}

// three constraints under the head, with an order that is not the order of their lines
#define CHECK_THREE                                                                                                    \
    "ik a bones root.arm target \"far goal\" order 2\ntransform b bones \"far goal\" target root\n"                    \
    "physics c bone root.arm.palm order 1\n"

// 1 where the order `order` gives the three constraints the statements `changed`. An empty text stands for a refusal
static int ordered_matches(const unsigned int *order, const char *changed)
{
    static const char s_three[] = CHECK_HEAD CHECK_THREE CHECK_TAIL;
    if (!text_read(s_three, EMBED_SIZEOF(s_three) - 1u))
    {
        return 0;
    }
    char put[CHECK_TEXT] = {0};
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(
        reddo2d_edit_constraint.ordered, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .order_read = order,
        .text = s_three, .length = (unsigned int)(EMBED_SIZEOF(s_three) - 1u), .out = &out, .places_out = places);
    if (changed[0] == '\0')
    {
        return !made;
    }
    char text[CHECK_TEXT] = {0};
    VerbaLinea whole = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&whole, CHECK_HEAD);
    mmgr_line_put(&whole, put);
    mmgr_line_put(&whole, CHECK_TAIL);
    unsigned int now[REDDO2D_CONSTRAINTS] = {0u};
    const int read = made && (places[0] == CHECK_EVENT_LINE) && (places[1] == (CHECK_EVENT_LINE + 3u)) &&
                     cellul.eq(&(CatenaFinitaCfg){.src = put, .other = changed, .cap = CHECK_TEXT}) &&
                     text_read(text, whole.at) && (s_skeleton.count.constraints == 3u);
    if (read)
    {
        constraint_order_read(&s_skeleton, now);
    }
    return read && (now[0] == order[0]) && (now[1] == order[1]) && (now[2] == order[2]);
}

// The order of the constraints: the read of it, the one that Reset gives, a new one, and the place of a new constraint
static void order_checked(void)
{
    static const char s_three[] = CHECK_HEAD CHECK_THREE CHECK_TAIL;
    unsigned int now[REDDO2D_CONSTRAINTS] = {0u};
    unsigned int settled[REDDO2D_CONSTRAINTS] = {0u};
    const int read = text_read(s_three, EMBED_SIZEOF(s_three) - 1u);
    if (read)
    {
        constraint_order_read(&s_skeleton, now);
        constraint_order_settled(&s_skeleton, settled);
    }
    cli_check(read && (now[0] == 1u) && (now[1] == 2u) && (now[2] == 0u),
              "constraints apply by `order`, and one with no `order` has 0");
    cli_check(read && (settled[0] == 1u) && (settled[1] == 0u) && (settled[2] == 2u),
              "Reset puts a constraint after those that move its target or a bone over its bones");
    static const char s_foldered[] =
        CHECK_HEAD "ik legs/a bones root.arm target \"far goal\" order 0\ntransform legs/b bones \"far goal\" "
                   "target root order 2\nphysics c bone root.arm.palm order 1\n" CHECK_TAIL;
    const int nested = text_read(s_foldered, EMBED_SIZEOF(s_foldered) - 1u);
    if (nested)
    {
        constraint_order_foldered(&s_skeleton, "legs/", now);
        constraint_order_foldered(&s_skeleton, "arms/", settled);
    }
    cli_check(nested && (now[0] == 1u) && (now[1] == 2u) && (now[2] == 0u),
              "Reset of a folder changes the places of its constraints alone");
    cli_check(nested && (settled[0] == 0u) && (settled[1] == 2u) && (settled[2] == 1u),
              "Reset of a folder with no constraint changes nothing");
    static const unsigned int s_reset[3] = {1u, 0u, 2u};
    static const unsigned int s_lines[3] = {0u, 1u, 2u};
    static const unsigned int s_twice[3] = {1u, 1u, 2u};
    cli_check(ordered_matches(s_reset, "ik a bones root.arm target \"far goal\" order 1\ntransform b bones \"far "
                                       "goal\" target root\nphysics c bone root.arm.palm order 2\n") &&
                  ordered_matches(s_lines, "ik a bones root.arm target \"far goal\" order 0\ntransform b bones \"far "
                                           "goal\" target root order 1\nphysics c bone root.arm.palm order 2\n") &&
                  ordered_matches(s_twice, ""),
              "a new order changes the statements that need it alone, and each constraint is in it once");
    char block[CHECK_TEXT] = {0};
    VerbaLinea out = mmgr_line_over(block, EMBED_SIZEOF(block));
    unsigned int line = 0u;
    static const unsigned int s_arm[1] = {CHECK_ARM};
    const int made = text_read(s_three, EMBED_SIZEOF(s_three) - 1u) &&
                     EMBED_CALL(reddo2d_edit_constraint.made, Reddo2dEditCfg, .skeleton_read = &s_skeleton,
                                .kind = REDDO2D_CONSTRAINT_IK, .bones = s_arm, .count = 1u, .target = CHECK_GOAL,
                                .out = &out, .lines_out = &line);
    cli_check(made && (line == (CHECK_EVENT_LINE + 3u)) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = block, .other = "ik ik bones root.arm target \"far goal\" order 2\n", .cap = CHECK_TEXT}),
              "a new constraint applies after each of the others");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    static const unsigned int s_pair[2] = {CHECK_ARM, CHECK_PALM};
    static const unsigned int s_apart[2] = {CHECK_ARM, CHECK_TIP};
    static const unsigned int s_goal[1] = {CHECK_GOAL};
    cli_check(made_matches(REDDO2D_CONSTRAINT_IK, s_pair, 2u, CHECK_GOAL,
                           "ik ik bones root.arm root.arm.palm target \"far goal\"\n"),
              "a new ik has its two bones and its target, before the first event");
    cli_check(made_matches(REDDO2D_CONSTRAINT_TRANSFORM, s_apart, 2u, CHECK_GOAL,
                           "transform transform bones root.arm root.arm.palm.tip target \"far goal\"\n") &&
                  made_matches(REDDO2D_CONSTRAINT_PATH, s_pair, 2u, 0u,
                               "path path bones root.arm root.arm.palm target root.rail\n") &&
                  made_matches(REDDO2D_CONSTRAINT_PHYSICS, s_pair, 1u, REDDO2D_NONE, "physics physics bone root.arm\n"),
              "a transform, a path and a physics constraint each have a statement");
    cli_check(made_matches(REDDO2D_CONSTRAINT_IK, s_apart, 2u, CHECK_GOAL, "") &&
                  made_matches(REDDO2D_CONSTRAINT_PHYSICS, s_pair, 2u, REDDO2D_NONE, "") &&
                  made_matches(REDDO2D_CONSTRAINT_IK, s_pair, 0u, CHECK_GOAL, ""),
              "an ik takes a bone and its child alone, a physics constraint one bone, and none takes no bone");
    cli_check(made_matches(REDDO2D_CONSTRAINT_IK, s_pair, 1u, CHECK_TIP, "") &&
                  made_matches(REDDO2D_CONSTRAINT_TRANSFORM, s_pair, 1u, CHECK_ARM, "") &&
                  made_matches(REDDO2D_CONSTRAINT_PATH, s_pair, 1u, 1u, "") &&
                  !made_matches(REDDO2D_CONSTRAINT_IK, s_goal, 1u, CHECK_ROOT, ""),
              "a target is not a bone of the constraint or under one, and a path has a target `slot`");
    cli_check(named_matches("ik reach mix 0.5 bones root.arm target \"far goal\" softness 2", s_pair, 2u, CHECK_ROOT,
                            "ik reach mix 0.5 bones root.arm root.arm.palm target root softness 2"),
              "new bones and a new target take the place of those of the statement");
    cli_check(named_matches("physics sway bone root.arm wind 3", s_goal, 1u, REDDO2D_NONE,
                            "physics sway bone \"far goal\" wind 3") &&
                  named_matches("ik reach bones root.arm target \"far goal\"", s_apart, 2u, CHECK_GOAL, ""),
              "a physics constraint takes a new bone, and a refusal changes nothing");
    order_checked();
    return cli_on_check();
}
