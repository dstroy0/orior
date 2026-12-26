// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_edit_test.c: the check of Delete, Rename and Duplicate of the tree nodes, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_tree_edit.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static const char s_text[] = "skeleton o\nfps 10\nbone root\nbone root.arm\nbone root.arm.hand\n"
                             "ik root.aim bones root.arm.hand target root.arm\n";

// the nodes of an edit, and the names of its copies
static unsigned int s_nodes[4];
static char s_names[4][REDDO2D_CHAIN_BYTES];

// the lines of the text at the context of `args`, as a view gives them
static int text_lines(const Reddo2dSkeletonLinesCfg *args)
{
    const char *const text = (const char *)args->context;
    const char *const end = text + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 1024u);
    const char *const from = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = text, .end = end,
                                        .lines = args->first - 1u);
    const char *const last = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = text, .end = end,
                                        .lines = args->last - 1u);
    if ((from == NULL) || (last == NULL))
    {
        return 0;
    }
    const char *const stop = EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = last, .end = end);
    // the lines lie inside the text
    (void)mmgr_line_put_n(args->out, from, (size_t)(stop - from));
    return 1;
}

// the read of the edit `action` of the one bone at `bone`
static R2dSkeletonTreeEditRead read_of(unsigned int action, unsigned int bone)
{
    s_nodes[0] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, bone);
    return (R2dSkeletonTreeEditRead){.run = {.text = s_text, .length = sizeof(s_text) - 1u, .owner = g_view_owner},
                                     .key = s_text,
                                     .lines = text_lines,
                                     .action = action,
                                     .plain = REDDO2D_NONE,
                                     .nodes = s_nodes,
                                     .count = 1u,
                                     .names = s_names};
}

// the use `use` of `read` in the skeleton of the `length` bytes at `text`
static void used(void (*use)(const Reddo2dSkeleton *skeleton, void *context), R2dSkeletonTreeEditRead *read,
                 const char *text, size_t length)
{
    cli_check(EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = text, .length = length, .use = use,
                         .context = read, .owner = g_view_owner),
              "the text reads");
}

// 1 where the run of `read` has `said` in it
static int writes(const R2dSkeletonTreeEditRead *read, const char *said)
{
    return (read->run.cell != NULL) && (read->run.line != 0u) &&
           (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = read->run.cell, .cap = read->run.bytes, .other = said,
                       .other_len = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = said, .cap = REDDO2D_CHAIN_BYTES)) !=
            NULL);
}

static int equals(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

// the cell of the run of `read` given back
static void run_ended(R2dSkeletonTreeEditRead *read)
{
    if (read->run.cell != NULL)
    {
        g_platform_guard->buf_release(read->run.cell, g_view_owner);
        read->run.cell = NULL;
    }
}

static void panes_checked(void)
{
    R2dSkeletonTreeEditRead read = read_of(R2D_SKELETON_TREE_DELETE, 2u);
    used(r2d_skeleton_tree_edit_opened, &read, s_text, sizeof(s_text) - 1u);
    cli_check(read.ready && equals(read.title, "hand") && equals(read.note, "Constraints 1") && (read.run.cell == NULL),
              "the pane of Delete has the name of the bone and what else goes");
    read = read_of(R2D_SKELETON_TREE_DELETE, 0u);
    used(r2d_skeleton_tree_edit_opened, &read, s_text, sizeof(s_text) - 1u);
    cli_check(!read.ready, "the first root bone takes no Delete");
    read = read_of(R2D_SKELETON_TREE_DUPLICATE, 0u);
    used(r2d_skeleton_tree_edit_opened, &read, s_text, sizeof(s_text) - 1u);
    cli_check(!read.ready, "a root bone takes no Duplicate");
    read = read_of(R2D_SKELETON_TREE_DELETE, 1u);
    s_nodes[1] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 2u);
    read.count = 2u;
    used(r2d_skeleton_tree_edit_opened, &read, s_text, sizeof(s_text) - 1u);
    cli_check(read.ready && equals(read.title, "2"), "the pane of two nodes has their count");
    read = read_of(R2D_SKELETON_TREE_RENAME, 1u);
    s_nodes[1] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 2u);
    read.count = 2u;
    read.at = 1u;
    used(r2d_skeleton_tree_edit_opened, &read, s_text, sizeof(s_text) - 1u);
    cli_check(read.ready && (read.count == 1u) && equals(read.title, "hand"), "Rename asks for one node at a time");
    cli_check((r2d_skeleton_tree_edit_option(0u) == REDDO2D_DELETE_PLACEHOLDERS) &&
                  (r2d_skeleton_tree_edit_option(R2D_SKELETON_TREE_OPTIONS) == 0u),
              "each row of the panes has its option");
    cli_check(r2d_skeleton_tree_edit_rows(REDDO2D_DELETE_PLACEHOLDERS | REDDO2D_RENAME_KEEP_PATH) == 9u,
              "each option has the bit of its row");
}

static void edits_checked(void)
{
    R2dSkeletonTreeEditRead read = read_of(R2D_SKELETON_TREE_RENAME, 1u);
    read.name = "arm";
    read.typed = "leg";
    used(r2d_skeleton_tree_edit_put, &read, s_text, sizeof(s_text) - 1u);
    cli_check(writes(&read, "bone root.leg.hand"), "a rename takes each chain under the bone");
    run_ended(&read);
    read = read_of(R2D_SKELETON_TREE_RENAME, 1u);
    read.name = "arm";
    read.typed = "a b";
    used(r2d_skeleton_tree_edit_put, &read, s_text, sizeof(s_text) - 1u);
    cli_check(read.run.line == 0u, "a name with a blank changes nothing");
    run_ended(&read);
    read = read_of(R2D_SKELETON_TREE_DELETE, 2u);
    used(r2d_skeleton_tree_edit_put, &read, s_text, sizeof(s_text) - 1u);
    cli_check((read.run.line != 0u) && !writes(&read, "hand"), "a delete takes the bone and its constraint");
    run_ended(&read);
    read = read_of(R2D_SKELETON_TREE_DELETE, 0u);
    used(r2d_skeleton_tree_edit_put, &read, s_text, sizeof(s_text) - 1u);
    cli_check((read.run.cell == NULL) && (read.run.line == 0u), "an edit with no node writes nothing");
}

static void copies_checked(void)
{
    static const char s_copied[] = "skeleton o\nfps 10\nbone root\nbone root.arm\nbone root.arm.hand\n"
                                   "bone root.arm.hand2\n";
    R2dSkeletonTreeEditRead read = read_of(R2D_SKELETON_TREE_DUPLICATE, 2u);
    used(r2d_skeleton_tree_edit_put, &read, s_text, sizeof(s_text) - 1u);
    cli_check(writes(&read, "bone root.arm.hand2") && equals(s_names[0], "root.arm.hand2"),
              "a copy takes the first free number");
    run_ended(&read);
    used(r2d_skeleton_tree_edit_copied, &read, s_copied, sizeof(s_copied) - 1u);
    cli_check((read.copies == 1u) && (read.kind == REDDO2D_SKELETON_BONE) && (read.place == 3u) &&
                  (s_nodes[0] == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 3u)),
              "the copy is the selection after Duplicate");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    panes_checked();
    edits_checked();
    copies_checked();
    return cli_on_check();
}
