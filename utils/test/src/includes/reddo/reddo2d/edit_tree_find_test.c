// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_find_test.c: the check of the nodes that Find and replace looks at, and of the judge of their new names.
// One skeleton has a thing of each kind, two skins and one animation
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double, and the most nodes of a list
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_NODES 32u
#define CHECK_TEXT 4096u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

static const char s_whole[] = "skeleton t\n"
                              "bone root\n"
                              "bone root.arm x 10\n"
                              "bone root.goal x 30\n"
                              "slot root.body attachment sheet\n"
                              "slot root.hat attachment hat\n"
                              "ik reach bones root.arm target root.goal\n"
                              "event step\n"
                              "event jump\n"
                              "skin default\n"
                              "attachment root.body.sheet region path art width 4 height 4\n"
                              "attachment root.body.spare region width 4 height 4\n"
                              "attachment root.body.zone boundingbox\n"
                              "vertices 0 0 4 0 4 4\n"
                              "end\n"
                              "end\n"
                              "skin red bones root.arm\n"
                              "attachment root.hat.hat region path red-hat width 4 height 4\n"
                              "end\n"
                              "animation walk\n"
                              "time 0\n"
                              "root.arm.rotate(deg 0)\n"
                              "root.body.attachment(sheet)\n"
                              "event step\n"
                              "end\n";

// the skeleton of the check read: 1 where it reads
static int taken(void)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_whole) - 1u);
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_whole, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_whole, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// 1 where the list of the call has the names `wanted`, each with a blank after it
static int lists(Reddo2dEditTreeCfg call, const char *wanted)
{
    unsigned int nodes[CHECK_NODES];
    call.skeleton_read = &s_skeleton;
    call.nodes_out = nodes;
    call.room = CHECK_NODES;
    const unsigned int count = reddo2d_edit_tree_listed(&call);
    char text[CHECK_TEXT];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    for (unsigned int at = 0u; (at < count) && (at < CHECK_NODES); at += 1u)
    {
        const char *const name = EMBED_CALL(reddo2d_edit_tree.named, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton,
                                            .nodes_read = &nodes[at], .nodes = 1u);
        mmgr_line_put(&line, (name != EMBED_NULL) ? name : "?");
        mmgr_line_ch(&line, ' ');
    }
    (void)mmgr_line_finish(&line);
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = wanted, .cap = CHECK_TEXT) != EMBED_FALSE;
}

static void listed_checked(void)
{
    cli_check(lists((Reddo2dEditTreeCfg){.types = REDDO2D_FIND_ALL, .skin = REDDO2D_NONE},
                    "root arm goal body hat sheet spare zone hat red-hat reach step jump default red walk "),
              "the list has each node in the order of the tree, and a skin attachment after its placeholder");
    cli_check(lists((Reddo2dEditTreeCfg){.types = (1u << REDDO2D_FIND_REGION) | (1u << REDDO2D_FIND_EVENTS),
                                         .skin = REDDO2D_NONE},
                    "sheet spare red-hat step jump "),
              "the types of the call choose the nodes");
    cli_check(
        lists((Reddo2dEditTreeCfg){.types = REDDO2D_FIND_ALL, .skin = REDDO2D_NONE, .paths = 1}, "art spare red-hat "),
        "the paths are those of the attachments with an image, and the name is the path with none given");
    cli_check(lists((Reddo2dEditTreeCfg){.types = REDDO2D_FIND_ALL, .skin = REDDO2D_NONE, .unused = 1},
                    "root goal hat spare zone reach jump "),
              "the unused nodes have no key, and the setup pose does not show them");
    cli_check(lists((Reddo2dEditTreeCfg){.types = REDDO2D_FIND_ALL, .skin = 1u}, "arm hat red-hat red "),
              "the nodes of a skin are its bones, its placeholders and its attachments");
    unsigned int node = 0u;
    cli_check(EMBED_CALL(reddo2d_edit_tree.listed, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton,
                         .types = REDDO2D_FIND_ALL, .skin = REDDO2D_NONE, .nodes_out = &node, .room = 1u) == 16u,
              "the count goes on past the room of the list");
}

// the thing `name` of the table of names, REDDO2D_NONE for none
static unsigned int placed(const char *name)
{
    return EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
}

// 1 where the judge of the `count` nodes with their new names gives `wanted`, a digit for each node
static int judges(const unsigned int *nodes, const char *const *names, unsigned int count, const char *wanted)
{
    unsigned char fits[CHECK_NODES] = {0};
    int same =
        EMBED_CALL(reddo2d_edit_tree.judged, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton, .nodes_read = nodes,
                   .names_read = names, .nodes = count, .fits_out = fits, .owner = g_view_owner);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        same = same && (fits[at] == (unsigned char)(wanted[at] - '0'));
    }
    return same;
}

static void judged_checked(void)
{
    const unsigned int bones[2] = {placed("root.arm"), placed("root.goal")};
    static const char *const s_swap[2] = {"goal", "arm"};
    static const char *const s_same[2] = {"leg", "leg"};
    static const char *const s_taken[2] = {"goal", "goals"};
    static const char *const s_wrong[2] = {"", "a\"b"};
    cli_check(judges(bones, s_swap, 2u, "11") && judges(bones, s_same, 2u, "00") && judges(bones, s_taken, 2u, "11"),
              "two bones can take each other's names, and not the same name");
    cli_check(judges(bones, s_taken, 1u, "0") && judges(bones, s_wrong, 2u, "00"),
              "a name of another thing, an empty name and a name with a quote do not fit");
    static const char *const s_slot[1] = {"body"};
    cli_check(judges(bones, s_slot, 1u, "0"), "a bone does not take the name of a slot beside it");
    const unsigned int things[3] = {REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, 0u), placed("default"),
                                    REDDO2D_SKELETON_PLACE(REDDO2D_NODE_PATH, 0u)};
    static const char *const s_names[3] = {"spare", "plain", "my art/sheet"};
    cli_check(
        judges(things, s_names, 3u, "001"),
        "an attachment does not take a name of its slot, the skin default keeps its name, and a path has a blank");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(taken() != 0, "the skeleton of the check reads");
    listed_checked();
    judged_checked();
    return cli_on_check();
}
