// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_offers_test.c: the check of the options that the nodes of the tree have a use for, and of the names that
// Rename takes
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

static const char s_text[] = "skeleton t\n"
                             "bone root\n"
                             "bone root.arm length 10\n"
                             "bone root.arm.hand x 10 length 10\n"
                             "bone root.goal x 30\n"
                             "slot root.arm.arm attachment arm\n"
                             "slot root.hat attachment hat\n"
                             "slot root.dot attachment dot\n"
                             "ik root.arm.reach bones root.arm root.arm.hand target root.goal\n"
                             "transform follow bones root.goal target root.arm.hand\n"
                             "event step\n"
                             "skin default\n"
                             "attachment root.arm.arm.arm mesh hull 3 width 4 height 4\n"
                             "uvs 0 0 1 0 0 1\n"
                             "triangles 0 1 2\n"
                             "vertices 0 0 4 0 0 4\n"
                             "end\n"
                             "attachment root.dot.dot point\n"
                             "end\n"
                             "skin red\n"
                             "attachment root.hat.hat region path red-hat width 4 height 4\n"
                             "attachment root.hat.cap region width 4 height 4\n"
                             "end\n"
                             "skin blue\n"
                             "attachment root.hat.hat region path blue-hat width 4 height 4\n"
                             "end\n"
                             "animation walk\n"
                             "time 0\n"
                             "root.arm.arm.deform(arm)\n"
                             "vertices 1\n"
                             "root.arm.reach.mix(1 0 true false false)\n"
                             "end\n";

static int taken(void)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    // the text of the check is far inside an unsigned int
    const unsigned int length = (unsigned int)EMBED_SIZEOF(s_text) - 1u;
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

// the place of the thing `name` of the table of names, REDDO2D_NONE for none
static unsigned int placed(const char *name)
{
    return EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
}

// the attachment `name` of the skin `skin` as a node of the kind `kind`, REDDO2D_NONE for none
static unsigned int attached(const char *name, const char *skin, unsigned int kind)
{
    const unsigned int owner = REDDO2D_SKELETON_INDEX(placed(skin));
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_skeleton.count.attachments; at += 1u)
    {
        const int same = (s_skeleton.attachments[at].skin == owner) &&
                         (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_skeleton.attachments[at].name, .other = name,
                                     .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE);
        found = same ? REDDO2D_SKELETON_PLACE(kind, at) : found;
    }
    return found;
}

// the active skin of the offers
static unsigned int s_current = REDDO2D_NONE;

static unsigned int offered(unsigned int node, unsigned int options)
{
    return EMBED_CALL(reddo2d_edit_tree.offered, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton, .nodes_read = &node,
                      .nodes = 1u, .options = options, .skin = s_current);
}

// 1 where Rename shows the name `name` for the node `node`
static int shows(unsigned int node, const char *name)
{
    const char *const own = EMBED_CALL(reddo2d_edit_tree.named, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton,
                                       .nodes_read = &node, .nodes = 1u);
    return (own != EMBED_NULL) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = name,
                                              .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE);
}

static void named_checked(void)
{
    cli_check(shows(placed("root"), "root") && shows(placed("root.arm.hand"), "hand") &&
                  shows(placed("root.arm.arm"), "arm") && shows(placed("root.arm.reach"), "reach") &&
                  shows(placed("follow"), "follow"),
              "a bone, a slot and a constraint show the part of their chain after their bone");
    cli_check(shows(placed("step"), "step") && shows(placed("red"), "red") && shows(placed("walk"), "walk"),
              "an event, a skin and an animation show their names");
    cli_check(shows(attached("hat", "red", REDDO2D_NODE_ATTACHMENT), "red-hat") &&
                  shows(attached("hat", "red", REDDO2D_NODE_PLACEHOLDER), "hat") &&
                  shows(attached("arm", "default", REDDO2D_NODE_ATTACHMENT), "arm"),
              "an image of a skin shows a name of its own, and its placeholder shows the name of the slot");
    const unsigned int none = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, s_skeleton.count.bones);
    cli_check(!shows(none, "root") && !shows(REDDO2D_NONE, "root") && (offered(none, 0u) == 0u),
              "a node that is not in its table has no name and no option");
}

static void renamed_checked(void)
{
    const unsigned int renames = REDDO2D_RENAME_KEEP_PATH | REDDO2D_RENAME_SLOT | REDDO2D_RENAME_ATTACHMENT;
    const unsigned int arm = placed("root.arm");
    cli_check(
        ((offered(arm, 0u) & renames) == REDDO2D_RENAME_SLOT) &&
            ((offered(arm, REDDO2D_RENAME_SLOT) & renames) == (REDDO2D_RENAME_SLOT | REDDO2D_RENAME_ATTACHMENT)) &&
            ((offered(arm, renames) & renames) == renames),
        "a bone offers its slot, then the attachment of that slot, and then the image of it");
    cli_check(((offered(placed("root.arm.arm"), 0u) & renames) == REDDO2D_RENAME_ATTACHMENT) &&
                  ((offered(placed("root.arm.hand"), renames) & renames) == 0u),
              "a slot offers its attachment, and a bone with no slot of its name offers nothing");
    cli_check((offered(attached("arm", "default", REDDO2D_NODE_ATTACHMENT), 0u) & renames) == REDDO2D_RENAME_KEEP_PATH,
              "a mesh of the skin default offers to keep its image");
    cli_check(((offered(attached("dot", "default", REDDO2D_NODE_ATTACHMENT), 0u) & renames) == 0u) &&
                  ((offered(attached("hat", "red", REDDO2D_NODE_ATTACHMENT), 0u) & renames) == 0u),
              "a point and an image of another skin offer nothing");
}

static void others_checked(void)
{
    const unsigned int hat = attached("hat", "red", REDDO2D_NODE_PLACEHOLDER);
    const unsigned int cap = attached("cap", "red", REDDO2D_NODE_PLACEHOLDER);
    cli_check((offered(hat, 0u) & REDDO2D_DELETE_KEEP) == 0u, "with no active skin, no attachment is the current one");
    s_current = REDDO2D_SKELETON_INDEX(placed("blue"));
    cli_check(((offered(hat, 0u) & REDDO2D_DELETE_KEEP) != 0u) && ((offered(cap, 0u) & REDDO2D_DELETE_KEEP) == 0u),
              "a placeholder that the active skin fills offers to keep its attachment");
    s_current = REDDO2D_SKELETON_INDEX(placed("default"));
    cli_check((offered(attached("dot", "default", REDDO2D_NODE_PLACEHOLDER), 0u) & REDDO2D_DELETE_KEEP) == 0u,
              "an attachment of the skin default is in the slot already");
    s_current = REDDO2D_NONE;
    cli_check((offered(placed("red"), 0u) == REDDO2D_DELETE_PLACEHOLDERS) && (offered(placed("blue"), 0u) == 0u),
              "a skin offers its placeholders where no other skin fills one of them");
    const unsigned int copies = REDDO2D_DUPLICATE_KEYS | REDDO2D_DUPLICATE_CONSTRAINTS | REDDO2D_DUPLICATE_BONES;
    cli_check(((offered(placed("root.arm"), 0u) & copies) == REDDO2D_DUPLICATE_CONSTRAINTS) &&
                  ((offered(placed("root.arm"), REDDO2D_DUPLICATE_CONSTRAINTS) & copies) ==
                   (REDDO2D_DUPLICATE_CONSTRAINTS | REDDO2D_DUPLICATE_KEYS)) &&
                  ((offered(placed("root.arm.hand"), 0u) & copies) == 0u),
              "a bone offers a constraint whose bones are all under it, and then the keys of the constraint");
    cli_check(
        ((offered(placed("root.arm.reach"), 0u) & copies) == (REDDO2D_DUPLICATE_KEYS | REDDO2D_DUPLICATE_BONES)) &&
            ((offered(placed("follow"), 0u) & copies) == REDDO2D_DUPLICATE_BONES),
        "a constraint offers its bones, and its keys where it has some");
    cli_check(((offered(attached("arm", "default", REDDO2D_NODE_ATTACHMENT), 0u) & copies) == REDDO2D_DUPLICATE_KEYS) &&
                  ((offered(attached("hat", "red", REDDO2D_NODE_ATTACHMENT), 0u) & copies) == 0u),
              "an attachment offers its deform keys where it has some");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(taken(), "the skeleton of the check reads");
    named_checked();
    renamed_checked();
    others_checked();
    return cli_on_check();
}
