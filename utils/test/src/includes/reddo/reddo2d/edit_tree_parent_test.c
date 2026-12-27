// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_parent_test.c: the check of Set Parent of bones and slots. Each case gives the nodes, the new parent, and
// the whole text that the move must give. The new text must read, and each bone must have the same matrix in the world
// before and after the move. The skeleton in memory takes the same pieces
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 4096u
// the round of a place in a text is a hundredth, and a matrix of the check differs by less than this
#define CHECK_NEAR 0.02f
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// The arm has a child bone before the body, and one after it. A `slot`, a placeholder, two constraints, a weight, a
// skin and the keys name the arm or a thing under it. The `slot` root.armor only begins as the arm does
static const char s_text[] = "skeleton t\n"
                             "bone root\n"
                             "bone root.arm x 10\n"
                             "; a note between two bones\n"
                             "bone root.arm.hand x 5 color ff0000ff\n"
                             "bone root.body x 2 rotation 90\n"
                             "bone root.arm.tip x 1\n"
                             "slot root.arm.sleeve attachment sleeve\n"
                             "placeholder root.arm.sleeve.hair\n"
                             "slot root.armor attachment cut\n"
                             "ik root.grab bones root.arm.hand target root.body\n"
                             "transform root.arm.pull bones root.arm.tip target root.arm\n"
                             "skin default\n"
                             "attachment root.arm.sleeve.sleeve region width 4 height 4 path root.arm.png\n"
                             "attachment root.armor.cut clipping end root.arm.sleeve\n"
                             "vertices 0 0 4 0 0 4\n"
                             "end\n"
                             "attachment root.armor.rope path\n"
                             "vertices 1 root.arm.hand 0 0 1 2 root.body 4 0 0.5 root.arm 4 0 0.5\n"
                             "vertices 1 root 0 1 1 1 root 0 2 1 1 root 0 3 1 1 root.arm 0 4 1\n"
                             "end\n"
                             "end\n"
                             "skin girl bones root.arm root.arm.hand transform root.arm.pull\n"
                             "end\n"
                             "animation bend\n"
                             "time 0\n"
                             "root.arm.rotate(deg 20)\n"
                             "root.arm.sleeve.attachment(sleeve)\n"
                             "root.armor.attachment()\n"
                             "root.arm.pull.mix(1 1 1 1 1 1)\n"
                             "end\n";
static const char s_moved[] = "skeleton t\n"
                              "bone root\n"
                              "; a note between two bones\n"
                              "bone root.body x 2 rotation 90\n"
                              "bone root.body.arm x 0 y -8 rotation -90\n"
                              "bone root.body.arm.hand x 5 color ff0000ff\n"
                              "bone root.body.arm.tip x 1\n"
                              "slot root.body.arm.sleeve attachment sleeve\n"
                              "placeholder root.body.arm.sleeve.hair\n"
                              "slot root.armor attachment cut\n"
                              "ik root.grab bones root.body.arm.hand target root.body\n"
                              "transform root.body.arm.pull bones root.body.arm.tip target root.body.arm\n"
                              "skin default\n"
                              "attachment root.body.arm.sleeve.sleeve region width 4 height 4 path root.arm.png\n"
                              "attachment root.armor.cut clipping end root.body.arm.sleeve\n"
                              "vertices 0 0 4 0 0 4\n"
                              "end\n"
                              "attachment root.armor.rope path\n"
                              "vertices 1 root.body.arm.hand 0 0 1 2 root.body 4 0 0.5 root.body.arm 4 0 0.5\n"
                              "vertices 1 root 0 1 1 1 root 0 2 1 1 root 0 3 1 1 root.body.arm 0 4 1\n"
                              "end\n"
                              "end\n"
                              "skin girl bones root.body.arm root.body.arm.hand transform root.body.arm.pull\n"
                              "end\n"
                              "animation bend\n"
                              "time 0\n"
                              "root.body.arm.rotate(deg 20)\n"
                              "root.body.arm.sleeve.attachment(sleeve)\n"
                              "root.armor.attachment()\n"
                              "root.body.arm.pull.mix(1 1 1 1 1 1)\n"
                              "end\n";

// A bone that stands after its new parent keeps its line. The `slot` has the name, and thus the bone takes a number.
// The last line has no line end
static const char s_named[] = "skeleton t\n"
                              "bone root scaleX 2\n"
                              "slot root.hand\n"
                              "bone root.arm x 3 y 1 rotation 30\n"
                              "  bone root.arm.hand x 5 shearY 10";
static const char s_numbered[] = "skeleton t\n"
                                 "bone root scaleX 2\n"
                                 "slot root.hand\n"
                                 "bone root.arm x 3 y 1 rotation 30\n"
                                 "  bone root.hand2 x 7.33 shearY 10 y 3.5 rotation 30\n";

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

// the place of the record `name` in its table, or REDDO2D_NONE
static unsigned int place_of(const char *name)
{
    const unsigned int code =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
    return (code != REDDO2D_NONE) ? REDDO2D_SKELETON_INDEX(code) : REDDO2D_NONE;
}

// the matrix of the bone `bone` of the skeleton of the check in its setup pose, with its place, into `matrix`
static void matrix_read(unsigned int bone, float *matrix)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    const Reddo2dPoseBone *const posed = &s_pose.bones[bone];
    const float own[6] = {posed->a, posed->b, posed->c, posed->d, posed->world_x, posed->world_y};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = matrix, .src = own, .bytes = EMBED_SIZEOF(own));
}

// one step of the move: the bytes of its text with their count, and the edit
typedef struct
{
    const char *text;
    unsigned int length;
    int (*edit)(const Reddo2dEditTreeCfg *args);
    unsigned int way;
} ParentStep;

// The nodes `names` of the text of `step` under the bone `parent`, by the edit of the step. The new text goes into
// `made`, and the new chains into `chains`. 1, or 0 for no change
static int stepped(const ParentStep *step, const char *const *names, unsigned int count, const char *parent, char *made,
                   char (*chains)[REDDO2D_CHAIN_BYTES])
{
    static char s_change[CHECK_TEXT];
    unsigned int nodes[4] = {0u};
    unsigned int places[2] = {0u, 0u};
    unsigned int given = 0u;
    const PiecesLines lines = {.text = step->text, .length = step->length, .given = &given};
    if (!text_read(step->text, step->length))
    {
        cli_check(0, "the text of the case reads");
        return 0;
    }
    for (unsigned int node = 0u; node < count; node += 1u)
    {
        nodes[node] =
            EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = names[node]);
    }
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    VerbaLinea out;
    pieces_out_begun(&out, s_change, EMBED_SIZEOF(s_change));
    VerbaLinea whole = mmgr_line_over(made, CHECK_TEXT);
    PlatformArray *const pieces = pieces_begun();
    if (!EMBED_CALL(step->edit, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton, .poses = &s_pose,
                    .parent = place_of(parent), .lines = pieces_line_read, .context = &lines, .nodes_read = nodes,
                    .names_out = chains, .nodes = count, .out = &out, .places_out = places, .pieces_out = pieces,
                    .owner = g_view_owner))
    {
        return 0;
    }
    cli_check(pieces_applied(pieces, step->text, step->length, s_change, &whole), "the pieces go into the text");
    cli_check(pieces_follow(pieces, step->text, step->length, s_change, made, step->way),
              "the pieces put into the skeleton give that of the new text");
    return 1;
}

// The nodes `names` of `text` moved under the bone `parent`: first the order of the text, and then the new chains. 1
// where the text changes to `whole`, which reads with the chain `name` for the first node. A bone keeps its matrix. The
// new text goes to the log of a failed case
static int parented(const char *text, const char *const *names, unsigned int count, const char *parent,
                    const char *whole, const char *name)
{
    static char s_ordered[CHECK_TEXT];
    static char s_new[CHECK_TEXT];
    char chains[4][REDDO2D_CHAIN_BYTES];
    float before[6] = {0.0f};
    float after[6] = {0.0f};
    // a text of the check is under CHECK_TEXT
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
    const int boned =
        text_read(text, length) &&
        (REDDO2D_SKELETON_KIND(EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
                                          .name = names[0])) == REDDO2D_SKELETON_BONE);
    if (boned)
    {
        matrix_read(place_of(names[0]), before);
    }
    ParentStep step = {.text = text, .length = length, .edit = reddo2d_edit_tree.ordered, .way = REDDO2D_PIECES_ORDER};
    if (stepped(&step, names, count, parent, s_ordered, chains))
    {
        step.text = s_ordered;
        step.length =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_ordered, .cap = EMBED_SIZEOF(s_ordered));
    }
    step.edit = reddo2d_edit_tree.parented;
    step.way = REDDO2D_PIECES_RENAME;
    if (!stepped(&step, names, count, parent, s_new, chains))
    {
        return 0;
    }
    const int same =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_new, .other = whole, .cap = EMBED_SIZEOF(s_new)) != EMBED_FALSE;
    if (!same)
    {
        cli_check(0, s_new);
    }
    const int reads = text_read(
        s_new, (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_new, .cap = EMBED_SIZEOF(s_new)));
    const unsigned int made = reads ? place_of(name) : REDDO2D_NONE;
    if (made == REDDO2D_NONE)
    {
        return 0;
    }
    if (boned)
    {
        matrix_read(made, after);
    }
    int kept = 1;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        kept = kept && (arith_abs_f32(after[at] - before[at]) < CHECK_NEAR);
    }
    return same && kept &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = chains[0], .other = name, .cap = REDDO2D_CHAIN_BYTES) !=
            EMBED_FALSE);
}

// the bone `bone` alone, as parented moves it
static int bone_parented(const char *text, const char *bone, const char *parent, const char *whole, const char *name)
{
    return parented(text, &bone, 1u, parent, whole, name);
}

// Set Parent of slots. Their names follow in each statement, and a name that something else has takes a number
static void slots_checked(void)
{
    static const char s_hats[] = "skeleton t\n"
                                 "bone root\n"
                                 "bone root.arm x 4\n"
                                 "bone root.leg x 2\n"
                                 "slot root.arm.hat attachment hat\n"
                                 "slot root.leg.hat\n"
                                 "slot root.arm.cuff\n"
                                 "skin default\n"
                                 "attachment root.arm.hat.hat region width 4 height 4\n"
                                 "end\n"
                                 "animation bend\n"
                                 "time 0\n"
                                 "root.arm.hat.attachment(hat)\n"
                                 "end\n";
    static const char s_moved[] = "skeleton t\n"
                                  "bone root\n"
                                  "bone root.arm x 4\n"
                                  "bone root.leg x 2\n"
                                  "slot root.leg.hat2 attachment hat\n"
                                  "slot root.leg.hat\n"
                                  "slot root.leg.cuff\n"
                                  "skin default\n"
                                  "attachment root.leg.hat2.hat region width 4 height 4\n"
                                  "end\n"
                                  "animation bend\n"
                                  "time 0\n"
                                  "root.leg.hat2.attachment(hat)\n"
                                  "end\n";
    static const char *const s_slots[3] = {"root.arm.hat", "root.arm.cuff", "root.leg.hat"};
    cli_check(parented(s_hats, s_slots, 2u, "root.leg", s_moved, "root.leg.hat2"),
              "slots go to another bone, and what names them follows");
    cli_check(parented(s_hats, s_slots, 3u, "root.leg", s_moved, "root.leg.hat2"),
              "a slot that the bone has already keeps its name");
    cli_check(!parented(s_hats, &s_slots[2], 1u, "root.leg", s_moved, "root.leg.hat"),
              "a move of a slot to its own bone changes nothing");
}

// several bones and a `slot` move as one change, and a bone under one of them goes with it
static void several_checked(void)
{
    static const char s_some[] = "skeleton t\n"
                                 "bone root\n"
                                 "bone root.arm x 4\n"
                                 "bone root.arm.hand x 1\n"
                                 "bone root.toe x 6\n"
                                 "slot root.hat\n"
                                 "bone root.leg x 2\n"
                                 "animation bend\n"
                                 "time 0\n"
                                 "root.arm.hand.rotate(deg 5)\n"
                                 "root.toe.rotate(deg 5)\n"
                                 "end\n";
    static const char s_all[] = "skeleton t\n"
                                "bone root\n"
                                "slot root.leg.hat\n"
                                "bone root.leg x 2\n"
                                "bone root.leg.arm x 2\n"
                                "bone root.leg.arm.hand x 1\n"
                                "bone root.leg.toe x 4\n"
                                "animation bend\n"
                                "time 0\n"
                                "root.leg.arm.hand.rotate(deg 5)\n"
                                "root.leg.toe.rotate(deg 5)\n"
                                "end\n";
    static const char *const s_names[4] = {"root.arm", "root.arm.hand", "root.toe", "root.hat"};
    cli_check(parented(s_some, s_names, 4u, "root.leg", s_all, "root.leg.arm"),
              "several bones and a slot go to a bone as one change");
}

// a move of a bone with one key of a long animation. The setup and that key come in alone
static void long_checked(void)
{
    static Reddo2dPose s_still;
    Reddo2dSkeleton skeleton;
    PiecesLines lines;
    unsigned int given = 0u;
    const int ready = pieces_long_read(&skeleton, &lines, &given);
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &skeleton, .pose = &s_still, .skin = REDDO2D_NONE);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_still);
    const unsigned int node = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 2u);
    unsigned int places[2] = {0u, 0u};
    char chain[1][REDDO2D_CHAIN_BYTES];
    char change[256];
    VerbaLinea out;
    pieces_out_begun(&out, change, EMBED_SIZEOF(change));
    PlatformArray *const pieces = pieces_begun();
    cli_check(ready &&
                  EMBED_CALL(reddo2d_edit_tree.parented, Reddo2dEditTreeCfg, .skeleton_read = &skeleton,
                             .poses = &s_still, .parent = 1u, .lines = pieces_line_read, .context = &lines,
                             .nodes_read = &node, .names_out = chain, .nodes = 1u, .out = &out, .places_out = places,
                             .pieces_out = pieces, .owner = g_view_owner) &&
                  (pieces->count == 2ULL) && (given <= 8u),
              "a move of a bone takes its one key of a long animation, and no other key");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(bone_parented(s_text, "root.arm", "root.body", s_moved, "root.body.arm"),
              "a bone goes after its new parent with its child bones, and what names them follows");
    cli_check(bone_parented(s_named, "root.arm.hand", "root", s_numbered, "root.hand2"),
              "a bone after its new parent keeps its line, and a name that is taken gets a number");
    cli_check(!bone_parented(s_text, "root", "root.body", s_text, "root"), "a root takes no parent");
    cli_check(!bone_parented(s_text, "root.arm", "root.arm.hand", s_text, "root.arm"),
              "a bone does not go under its own child bone");
    cli_check(!bone_parented(s_text, "root.arm", "root.arm", s_text, "root.arm"), "a bone does not go under itself");
    cli_check(!bone_parented(s_text, "root.arm", "root", s_text, "root.arm"),
              "a bone under its own parent stays as it is");
    slots_checked();
    several_checked();
    long_checked();
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no move needs a read of the whole text");
    return cli_on_check();
}
