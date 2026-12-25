// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_drawn_row_test.c: the check of the rows under Draw Order in the tree, with no editor
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_drawn_row.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// a row of bones, then Draw Order with a `slot`, a folder of two slots and a `slot`, and then the next group
static const R2dSkeletonTreeRow s_rows[8] = {
    {.kind = REDDO2D_TREE_BONE, .depth = 1u},  {.kind = REDDO2D_TREE_GROUP, .depth = 1u},
    {.kind = REDDO2D_TREE_DRAWN, .depth = 2u}, {.kind = REDDO2D_TREE_FOLDER, .depth = 2u},
    {.kind = REDDO2D_TREE_DRAWN, .depth = 3u}, {.kind = REDDO2D_TREE_DRAWN, .depth = 3u},
    {.kind = REDDO2D_TREE_DRAWN, .depth = 2u}, {.kind = REDDO2D_TREE_GROUP, .depth = 1u},
};

static void rows_checked(void)
{
    R2dSkeletonDrawnRowCfg read = {.rows_read = s_rows, .count = 8u, .first = 1u, .row = 6u};
    cli_check(r2d_skeleton_drawn_row.end(&read) == 7u, "Draw Order ends at the next group");
    cli_check(r2d_skeleton_drawn_row.before(&read) == 3u, "a row has the slots over it before it");
    read.place = 2u;
    cli_check(r2d_skeleton_drawn_row.at(&read) == 5u, "a place from the front has its row, past a folder");
    read.place = 4u;
    cli_check(r2d_skeleton_drawn_row.at(&read) == 8u, "a place past the last `slot` has no row");
    read.row = 3u;
    const R2dSkeletonDrawnRun folder = r2d_skeleton_drawn_row.run(&read);
    cli_check((folder.from == 1u) && (folder.count == 2u), "a folder has each `slot` under it");
    read.row = 2u;
    const R2dSkeletonDrawnRun alone = r2d_skeleton_drawn_row.run(&read);
    cli_check((alone.from == 0u) && (alone.count == 1u), "a `slot` has itself alone");
    read.first = REDDO2D_NONE;
    cli_check(r2d_skeleton_drawn_row.end(&read) == 8u, "a tree with no Draw Order has no rows for it");
}

static void order_checked(void)
{
    // three slots, the last one in front, each with its number as its line
    static R2dSkeletonTreeRow s_moved[4];
    unsigned int places[4] = {0u, 2u, 1u, 0u};
    for (unsigned int row = 1u; row < 4u; row += 1u)
    {
        s_moved[row] = (R2dSkeletonTreeRow){.kind = REDDO2D_TREE_DRAWN, .line = places[row]};
    }
    static const unsigned int s_order[3] = {2u, 0u, 1u};
    EMBED_CALL(r2d_skeleton_drawn_row.ordered, R2dSkeletonDrawnRowCfg, .rows = s_moved, .places = places, .first = 0u,
               .slots = 3u, .order_read = s_order);
    cli_check((places[1] == 1u) && (places[2] == 0u) && (places[3] == 2u), "the slots stand in the new order");
    cli_check((s_moved[1].line == 1u) && (s_moved[2].line == 0u) && (s_moved[3].line == 2u),
              "each row goes with its `slot`");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    rows_checked();
    order_checked();
    return cli_on_check();
}
