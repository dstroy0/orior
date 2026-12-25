// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tree_test.c: the check of the tree of a skeleton. A skeleton has two root bones, a chain of three bones, and two
// skins. Each row has its kind, its name, its depth and its line, in the order of Spine's tree. A group with no records
// has line 0. A depth past the deepest is the deepest, and the room holds the count of rows.
//
// The attachment of the skin `red` shows as a skin placeholder. While `red` is the active skin, its attachment stands
// under the placeholder
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/tree.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// the skeleton of the check, and the rows that its tree must give
static const char s_text[] = "skeleton t\n"
                             "bone hero\n"
                             "bone hero.arm\n"
                             "bone hero.leg\n"
                             "bone hero.arm.hand\n"
                             "bone loose\n"
                             "slot hero.body\n"
                             "slot hero.arm.sleeve\n"
                             "skin default\n"
                             "attachment hero.arm.sleeve.cuff point\n"
                             "attachment hero.body.mark point\n"
                             "end\n"
                             "skin red\n"
                             "attachment hero.arm.sleeve.cuff point\n"
                             "end\n"
                             "event step\n"
                             "animation walk\n"
                             "time 0\n"
                             "hero.rotate(deg 1)\n"
                             "end\n";

// A row that the tree must give: its kind, its name, its depth and its line
typedef struct
{
    unsigned int kind;
    const char *name;
    unsigned int depth;
    unsigned int line;
} TreeRequired;

#define CHECK_ROWS 23u
static const TreeRequired s_required[CHECK_ROWS] = {
    {REDDO2D_TREE_BONE, "hero", 0u, 2u},         {REDDO2D_TREE_SLOT, "body", 1u, 7u},
    {REDDO2D_TREE_ATTACHMENT, "mark", 2u, 11u},  {REDDO2D_TREE_BONE, "arm", 1u, 3u},
    {REDDO2D_TREE_SLOT, "sleeve", 2u, 8u},       {REDDO2D_TREE_ATTACHMENT, "cuff", 3u, 10u},
    {REDDO2D_TREE_PLACEHOLDER, "cuff", 3u, 14u}, {REDDO2D_TREE_BONE, "hand", 2u, 5u},
    {REDDO2D_TREE_BONE, "leg", 1u, 4u},          {REDDO2D_TREE_BONE, "loose", 0u, 6u},
    {REDDO2D_TREE_GROUP, "Constraints", 0u, 0u}, {REDDO2D_TREE_GROUP, "Draw Order", 0u, 8u},
    {REDDO2D_TREE_DRAWN, "sleeve", 1u, 8u},      {REDDO2D_TREE_DRAWN, "body", 1u, 7u},
    {REDDO2D_TREE_GROUP, "Skins", 0u, 9u},       {REDDO2D_TREE_SKIN, "default", 1u, 9u},
    {REDDO2D_TREE_SKIN, "red", 1u, 13u},         {REDDO2D_TREE_GROUP, "Events", 0u, 16u},
    {REDDO2D_TREE_EVENT, "step", 1u, 16u},       {REDDO2D_TREE_GROUP, "Animations", 0u, 17u},
    {REDDO2D_TREE_ANIMATION, "walk", 1u, 17u},   {REDDO2D_TREE_GROUP, "Images", 0u, 0u},
    {REDDO2D_TREE_GROUP, "Audio", 0u, 0u},
};

// the room of the rows: each record and each group, and each attachment again for the attachment under a placeholder
#define CHECK_ROOM (CHECK_ROWS + 3u)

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

// The row `row` against the row `required`, with its depth at most `deepest`
static int row_match(const Reddo2dTreeRow *row, const TreeRequired *required, unsigned int deepest)
{
    const char *const name = EMBED_CALL(reddo2d_tree.name, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .row = row);
    const unsigned int depth = (required->depth < deepest) ? required->depth : deepest;
    return (row->kind == required->kind) && (row->depth == depth) && (row->line == required->line) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = required->name, .cap = REDDO2D_CHAIN_BYTES);
}

// each row of `rows` against the rows that the tree must give, each depth at most `deepest`
static int rows_match(const Reddo2dTreeRow *rows, unsigned int deepest)
{
    int matched = 1;
    for (unsigned int at = 0u; at < CHECK_ROWS; at += 1u)
    {
        matched &= row_match(&rows[at], &s_required[at], deepest);
    }
    return matched;
}

static void tree_checked(void)
{
    Reddo2dTreeRow rows[CHECK_ROOM];
    cli_check(skeleton_read(), "the skeleton of the check reads whole");
    cli_check(EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = &s_skeleton) == CHECK_ROOM,
              "the room of the rows is each record and each group, and each attachment again");
    cli_check(EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                         .room = CHECK_ROOM, .deepest = 8u) == CHECK_ROWS,
              "the tree gives each row");
    cli_check(rows_match(rows, 8u), "each row has its kind, name, depth and line in the order of Spine's tree");
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg,
                         .src = EMBED_CALL(reddo2d_tree.kind, Reddo2dTreeCfg, .row = &rows[5]), .other = "attachment",
                         .cap = 16u),
              "the kind of a row is its word");
    cli_check(EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                         .room = CHECK_ROWS, .deepest = 2u) == CHECK_ROWS,
              "the tree fills a room of its count");
    cli_check(rows_match(rows, 2u), "a depth past the deepest is the deepest");
    cli_check(EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows, .room = 3u,
                         .deepest = 8u) == 3u,
              "the tree stops at its room");
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg,
                         .src = EMBED_CALL(reddo2d_tree.kind, Reddo2dTreeCfg,
                                           .row = &(Reddo2dTreeRow){REDDO2D_TREE_PLACEHOLDER, 0u, 0u, 0u}),
                         .other = "placeholder", .cap = 16u),
              "the kind of a skin placeholder is its word");
}

// The active skin `red` puts its attachment under its placeholder. The skin `default` shows no attachment under a
// placeholder, and a place past the skins gives no active skin
static void placeholder_checked(void)
{
    Reddo2dTreeRow rows[CHECK_ROOM];
    cli_check(EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                         .room = CHECK_ROOM, .deepest = 8u, .active = 2u) == CHECK_ROWS + 1u,
              "the active skin adds one row under its placeholder");
    cli_check(row_match(&rows[6], &s_required[6], 8u) &&
                  row_match(&rows[7], &(TreeRequired){REDDO2D_TREE_ATTACHMENT, "cuff", 4u, 14u}, 8u) &&
                  row_match(&rows[8], &s_required[7], 8u),
              "the attachment of the active skin stands one deeper under its placeholder");
    cli_check(EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                         .room = CHECK_ROOM, .deepest = 8u, .active = 1u) == CHECK_ROWS,
              "the skin default as the active skin shows no attachment under a placeholder");
    cli_check(EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                         .room = CHECK_ROOM, .deepest = 8u, .active = 9u) == CHECK_ROWS,
              "a place past the skins gives no active skin");
    cli_check((EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                          .room = CHECK_ROOM, .deepest = 8u, .every_skin = 1u) == CHECK_ROWS + 1u) &&
                  row_match(&rows[6], &s_required[6], 8u) &&
                  row_match(&rows[7], &(TreeRequired){REDDO2D_TREE_ATTACHMENT, "cuff", 4u, 14u}, 8u) &&
                  row_match(&rows[8], &s_required[7], 8u),
              "with every skin, a placeholder shows the attachment of each skin but default, with no active skin");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    tree_checked();
    placeholder_checked();
    return cli_on_check();
}
