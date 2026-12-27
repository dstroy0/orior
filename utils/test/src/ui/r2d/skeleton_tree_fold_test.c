// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_fold_test.c: the check of the arrows, the filters and the list of the tree, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_tree_fold.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// the rows of this check, and the place of each in its table
#define ROWS 8u

static R2dSkeletonTreeRow s_rows[ROWS];
static unsigned int s_places[ROWS];
static unsigned int s_seen[ROWS];
static unsigned int s_count;

// a row of the kind `kind` at the depth `depth` put after the rows
static void row_put(unsigned int kind, unsigned int depth, unsigned int filter, unsigned int place, const char *name)
{
    R2dSkeletonTreeRow *const row = &s_rows[s_count];
    *row = (R2dSkeletonTreeRow){.kind = kind, .depth = depth, .filter = filter, .matched = 0u};
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->name, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    s_places[s_count] = place;
    s_count += 1u;
}

// Two bones with a `slot` each, then Draw Order with the slots, the second one in front. `second` is the name of the
// second bone
static void rows_put(const char *second)
{
    s_count = 0u;
    row_put(REDDO2D_TREE_BONE, 0u, R2D_SKELETON_TREE_FILTER_BONES, 0u, "root");
    row_put(REDDO2D_TREE_SLOT, 1u, R2D_SKELETON_TREE_FILTER_SLOTS, 0u, "body");
    row_put(REDDO2D_TREE_BONE, 1u, R2D_SKELETON_TREE_FILTER_BONES, 1u, second);
    row_put(REDDO2D_TREE_SLOT, 2u, R2D_SKELETON_TREE_FILTER_SLOTS, 1u, "sleeve");
    row_put(REDDO2D_TREE_GROUP, 0u, R2D_SKELETON_TREE_FILTERS, REDDO2D_TREE_DRAW_ORDER, "Draw Order");
    row_put(REDDO2D_TREE_DRAWN, 1u, R2D_SKELETON_TREE_FILTERS, 1u, "sleeve");
    row_put(REDDO2D_TREE_DRAWN, 1u, R2D_SKELETON_TREE_FILTERS, 0u, "body");
}

// the rows made new with the states of `folds`, or with their own where `stays` is 1
static void rows_made(const R2dSkeletonFolds *folds, int stays)
{
    EMBED_CALL(r2d_skeleton_tree_fold.put, R2dSkeletonTreeFoldCfg, .rows_out = s_rows, .count = s_count, .folds = folds,
               .stays = stays);
}

// 1 where the list with the filters `bits` has the `count` rows at `rows`
static int shows(unsigned int bits, int matching, const unsigned int *rows, unsigned int count)
{
    EMBED_CALL(r2d_skeleton_tree_fold.filtered, R2dSkeletonTreeFoldCfg, .rows_out = s_rows, .count = s_count,
               .places_read = s_places, .bits = bits, .matching = matching);
    const unsigned int seen = EMBED_CALL(r2d_skeleton_tree_fold.listed, R2dSkeletonTreeFoldCfg, .rows_read = s_rows,
                                         .count = s_count, .places_read = s_places, .bits = bits, .seen_out = s_seen);
    return (seen == count) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_seen, .other = rows,
                                          .bytes = count * EMBED_SIZEOF(rows[0])) == 0);
}

static void states_checked(void)
{
    const R2dSkeletonFolds none = {{EMBED_NULL}, {0u}};
    rows_put("arm");
    rows_made(&none, 0);
    cli_check((s_rows[0].parent == 1u) && (s_rows[1].parent == 0u) && (s_rows[2].parent == 1u),
              "a row with rows under it is a parent");
    cli_check((s_rows[1].viewport == R2D_SKELETON_TREE_DOT_ON) && (s_rows[4].viewport == R2D_SKELETON_TREE_DOT_NONE) &&
                  (s_rows[5].viewport == R2D_SKELETON_TREE_DOT_ON),
              "a bone and a slot have a dot, and a group has none");
    s_rows[2].closed = 1u;
    s_rows[1].viewport = R2D_SKELETON_TREE_DOT_OFF;
    s_rows[3].taken = 1u;
    const R2dSkeletonFolds folds = EMBED_CALL(r2d_skeleton_tree_fold.taken, R2dSkeletonTreeFoldCfg, .rows_read = s_rows,
                                              .count = s_count, .owner = g_view_owner);
    rows_put("arm");
    rows_made(&folds, 0);
    cli_check((s_rows[2].closed == 1u) && (s_rows[0].closed == 0u) && (s_rows[3].taken == 1u) &&
                  (s_rows[1].viewport == R2D_SKELETON_TREE_DOT_OFF),
              "each row keeps its states over a read");
    rows_put("leg");
    rows_made(&folds, 0);
    cli_check((s_rows[2].closed == 0u) && (s_rows[3].taken == 0u),
              "a new name is a new row, and so are those under it");
    EMBED_CALL(r2d_skeleton_tree_fold.ended, R2dSkeletonTreeFoldCfg, .folds = &folds, .owner = g_view_owner);
    s_rows[2].closed = 1u;
    rows_made(&none, 1);
    cli_check(s_rows[2].closed == 1u, "a rename keeps the states of each row at its place");
}

static void lists_checked(void)
{
    const R2dSkeletonFolds none = {{EMBED_NULL}, {0u}};
    rows_put("arm");
    rows_made(&none, 0);
    cli_check(shows(0u, 0, (const unsigned int[]){0u, 1u, 2u, 3u, 4u, 5u, 6u}, 7u), "each row shows with no filter");
    s_rows[2].closed = 1u;
    cli_check(shows(0u, 0, (const unsigned int[]){0u, 1u, 2u, 4u, 5u, 6u}, 6u), "a closed row hides those under it");
    s_rows[2].closed = 0u;
    cli_check(shows(1u << R2D_SKELETON_TREE_FILTER_SLOTS, 0, (const unsigned int[]){0u, 2u, 4u, 5u, 6u}, 5u) &&
                  (s_rows[2].leads == 0u) && (s_rows[0].leads == 1u),
              "a filter takes the slots out, and a bone with no row on show under it leads none");
    cli_check(shows(1u << R2D_SKELETON_TREE_FILTER_BONES, 0, (const unsigned int[]){3u, 1u}, 2u) &&
                  (s_rows[3].indent == 0u),
              "with no bones, the slots stand in the draw order at the left");
    s_rows[3].matched = 1u;
    cli_check(shows(0u, 1, (const unsigned int[]){3u}, 1u), "a search leaves the rows that match");
}

// the call on the row `at` of the rows of this check
static R2dSkeletonTreeFoldCfg row_of(unsigned int at)
{
    return (R2dSkeletonTreeFoldCfg){.rows_out = s_rows, .count = s_count, .places_read = s_places, .at = at};
}

static void turns_checked(void)
{
    const R2dSkeletonFolds none = {{EMBED_NULL}, {0u}};
    rows_put("arm");
    rows_made(&none, 0);
    R2dSkeletonTreeFoldCfg turn = row_of(0u);
    r2d_skeleton_tree_fold.turned(&turn);
    cli_check((s_rows[0].closed == 1u) && (s_rows[2].closed == 0u), "a press on an arrow closes its row alone");
    turn.every = 1;
    r2d_skeleton_tree_fold.turned(&turn);
    r2d_skeleton_tree_fold.turned(&turn);
    cli_check((s_rows[0].closed == 1u) && (s_rows[2].closed == 1u) && (s_rows[3].closed == 0u),
              "with each row under it, a row with none under it has no arrow to close");
    turn = row_of(3u);
    r2d_skeleton_tree_fold.revealed(&turn);
    cli_check((s_rows[0].closed == 0u) && (s_rows[2].closed == 0u), "a row on show has each row over it open");
    turn = row_of(2u);
    turn.closing = 1u;
    r2d_skeleton_tree_fold.chosen(&turn);
    cli_check((s_rows[0].closed == 0u) && (s_rows[2].closed == 1u), "a close takes the row of the selection");
    turn.at = s_count;
    r2d_skeleton_tree_fold.chosen(&turn);
    cli_check((s_rows[0].closed == 1u) && (s_rows[4].closed == 1u), "with no selection it takes each row");
    s_rows[3].matched = 1u;
    turn = row_of(0u);
    r2d_skeleton_tree_fold.matched(&turn);
    cli_check((s_rows[0].closed == 0u) && (s_rows[2].closed == 0u) && (s_rows[4].closed == 1u),
              "the rows over a match open, and the others stay");
    static const unsigned int s_shown[3] = {0u, 2u, 5u};
    turn = (R2dSkeletonTreeFoldCfg){.seen_read = s_shown, .seen = 3u, .at = 2u};
    cli_check(r2d_skeleton_tree_fold.place(&turn) == 1u, "a row on show has its place");
    turn.at = 3u;
    cli_check(r2d_skeleton_tree_fold.place(&turn) == 2u, "another row has the place of the next one");
}

static void ranges_checked(void)
{
    static const R2dSkeletonTreeRow s_line[5] = {{.kind = REDDO2D_TREE_BONE},
                                                 {.kind = REDDO2D_TREE_BONE},
                                                 {.kind = REDDO2D_TREE_GROUP},
                                                 {.kind = REDDO2D_TREE_BONE},
                                                 {.kind = REDDO2D_TREE_BONE}};
    static const unsigned int s_numbers[5] = {0u, 1u, 0u, 2u, 3u};
    static const unsigned int s_shown[4] = {0u, 2u, 3u, 4u};
    unsigned int nodes[6] = {0u};
    R2dSkeletonTreeFoldCfg range = {.rows_read = s_line,
                                    .places_read = s_numbers,
                                    .count = 5u,
                                    .seen_read = s_shown,
                                    .seen = 4u,
                                    .from = 0u,
                                    .at = 3u,
                                    .nodes_out = nodes};
    cli_check((r2d_skeleton_tree_fold.ranged(&range) == 3u) &&
                  (nodes[0] == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u)) &&
                  (nodes[2] == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 2u)),
              "a range has the nodes on show between its two rows, and no group");
    range.from = 3u;
    range.at = 0u;
    cli_check((r2d_skeleton_tree_fold.ranged(&range) == 3u) &&
                  (nodes[0] == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 2u)),
              "a range goes up the rows too");
    range.from = 1u;
    cli_check((r2d_skeleton_tree_fold.ranged(&range) == 2u) &&
                  (nodes[0] == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u)) &&
                  (nodes[1] == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u)),
              "a hidden first row stays in the range, and the row after it stays out");
}

static void dots_checked(void)
{
    const R2dSkeletonFolds none = {{EMBED_NULL}, {0u}};
    rows_put("arm");
    rows_made(&none, 0);
    R2dSkeletonTreeFoldCfg turn = row_of(2u);
    turn.every = 1;
    r2d_skeleton_tree_fold.dotted(&turn);
    cli_check((s_rows[2].viewport == R2D_SKELETON_TREE_DOT_OFF) && (s_rows[3].viewport == R2D_SKELETON_TREE_DOT_OFF) &&
                  (s_rows[1].viewport == R2D_SKELETON_TREE_DOT_ON),
              "a dot takes the dots under it");
    static const unsigned long long s_hidden[REDDO2D_SLOTS / 64u] = {2ULL};
    turn.hidden_read = s_hidden;
    r2d_skeleton_tree_fold.drawn(&turn);
    cli_check((s_rows[5].viewport == R2D_SKELETON_TREE_DOT_OFF) && (s_rows[6].viewport == R2D_SKELETON_TREE_DOT_ON),
              "a hidden `slot` has its dot off under Draw Order");
    r2d_skeleton_tree_fold.undotted(&turn);
    cli_check((s_rows[2].viewport == R2D_SKELETON_TREE_DOT_ON) && (s_rows[4].viewport == R2D_SKELETON_TREE_DOT_NONE),
              "each dot goes on, and a row with no dot gets none");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    states_checked();
    lists_checked();
    turns_checked();
    ranges_checked();
    dots_checked();
    return cli_on_check();
}
