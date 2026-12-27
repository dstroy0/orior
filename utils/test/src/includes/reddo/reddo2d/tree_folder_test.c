// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tree_folder_test.c: the check of the folders in the names of a skeleton. It takes the folders of a name apart, puts
// names into groups, and reads the tree of a skeleton with folders of each kind
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/tree.h"
#include "../../../../../../includes/reddo/reddo2d/tree_folder.h"
#include "../../../ui/cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_ROOM 64u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// The events of the folder `a` stand apart in the file. The constraint `free` stands between two of the folder `ik`
static const char s_text[] = "skeleton t\n"
                             "bone hero\n"
                             "bone hero.arm length 10\n"
                             "bone hero.aim\n"
                             "skin default\n"
                             "end\n"
                             "skin hair/long/brown\n"
                             "end\n"
                             "skin hair/red\n"
                             "end\n"
                             "event a/one\n"
                             "event loose\n"
                             "event a/two\n"
                             "ik ik/left target hero.aim bones hero.arm order 0\n"
                             "ik free target hero.aim bones hero.arm order 1\n"
                             "ik ik/right target hero.aim bones hero.arm order 2\n"
                             "animation emotes/wave\n"
                             "end\n";

// A row that the tree must give: its kind, its depth, and its name. The name of a folder is its path
typedef struct
{
    unsigned int kind;
    unsigned int depth;
    const char *name;
} FolderRequired;

#define CHECK_ROWS 26u
static const FolderRequired s_required[CHECK_ROWS] = {
    {REDDO2D_TREE_BONE, 0u, "hero"},
    {REDDO2D_TREE_BONE, 1u, "arm"},
    {REDDO2D_TREE_BONE, 1u, "aim"},
    {REDDO2D_TREE_GROUP, 0u, "Constraints"},
    {REDDO2D_TREE_FOLDER, 1u, "ik/"},
    {REDDO2D_TREE_CONSTRAINT, 2u, "ik/left"},
    {REDDO2D_TREE_CONSTRAINT, 1u, "free"},
    {REDDO2D_TREE_FOLDER, 1u, "ik/"},
    {REDDO2D_TREE_CONSTRAINT, 2u, "ik/right"},
    {REDDO2D_TREE_GROUP, 0u, "Draw Order"},
    {REDDO2D_TREE_GROUP, 0u, "Skins"},
    {REDDO2D_TREE_SKIN, 1u, "default"},
    {REDDO2D_TREE_FOLDER, 1u, "hair/"},
    {REDDO2D_TREE_FOLDER, 2u, "hair/long/"},
    {REDDO2D_TREE_SKIN, 3u, "hair/long/brown"},
    {REDDO2D_TREE_SKIN, 2u, "hair/red"},
    {REDDO2D_TREE_GROUP, 0u, "Events"},
    {REDDO2D_TREE_FOLDER, 1u, "a/"},
    {REDDO2D_TREE_EVENT, 2u, "a/one"},
    {REDDO2D_TREE_EVENT, 2u, "a/two"},
    {REDDO2D_TREE_EVENT, 1u, "loose"},
    {REDDO2D_TREE_GROUP, 0u, "Animations"},
    {REDDO2D_TREE_FOLDER, 1u, "emotes/"},
    {REDDO2D_TREE_ANIMATION, 2u, "emotes/wave"},
    {REDDO2D_TREE_GROUP, 0u, "Images"},
    {REDDO2D_TREE_GROUP, 0u, "Audio"},
};

static unsigned int next_of(const char *name, unsigned int from)
{
    return EMBED_CALL(reddo2d_tree_folder.next, Reddo2dTreeFolderCfg, .name = name, .from = from);
}

static void parts_checked(void)
{
    cli_check((next_of("hair/long/brown", 0u) == 5u) && (next_of("hair/long/brown", 5u) == 10u) &&
                  (next_of("hair/long/brown", 10u) == 0u),
              "each folder of a name ends after its slash, and the record has none");
    cli_check((next_of("brown", 0u) == 0u) && (next_of("/brown", 0u) == 0u) && (next_of("brown/", 0u) == 0u) &&
                  (next_of("a//b", 0u) == 0u) && (next_of("", 0u) == 0u),
              "a slash with no name before it or after it ends no folder");
    cli_check((EMBED_CALL(reddo2d_tree_folder.path, Reddo2dTreeFolderCfg, .name = "hair/long/brown") == 10u) &&
                  (EMBED_CALL(reddo2d_tree_folder.path, Reddo2dTreeFolderCfg, .name = "brown") == 0u) &&
                  (EMBED_CALL(reddo2d_tree_folder.depth, Reddo2dTreeFolderCfg, .name = "hair/long/brown") == 2u),
              "the path of a record has each of its folders");
    cli_check(
        (EMBED_CALL(reddo2d_tree_folder.shared, Reddo2dTreeFolderCfg, .name = "hair/long/brown",
                    .other = "hair/long/red") == 10u) &&
            (EMBED_CALL(reddo2d_tree_folder.shared, Reddo2dTreeFolderCfg, .name = "hair/long/brown",
                        .other = "hair/longer") == 5u) &&
            (EMBED_CALL(reddo2d_tree_folder.shared, Reddo2dTreeFolderCfg, .name = "hair/long", .other = "hairy") == 0u),
        "two names have their first folders in common");
}

// The names `a/b/x`, `z`, `a/c/1`, `a/2`, `a/c/3`, `y/1`, `a/b/z` and `y/2` go into the order of their folders
static void groups_checked(void)
{
    static const char *const s_names[8] = {"a/b/x", "z", "a/c/1", "a/2", "a/c/3", "y/1", "a/b/z", "y/2"};
    static const unsigned int s_order[8] = {0u, 6u, 2u, 4u, 3u, 1u, 5u, 7u};
    unsigned int order[8] = {0u};
    EMBED_CALL(reddo2d_tree_folder.grouped, Reddo2dTreeFolderCfg, .names_read = s_names, .count = 8u,
               .order_out = order);
    int same = 1;
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        same &= order[at] == s_order[at];
    }
    cli_check(same, "each folder stands at its first record with each of its records in one run");
}

static void tree_checked(void)
{
    Reddo2dSkeletonCounts counts;
    Reddo2dTreeRow rows[CHECK_ROOM];
    const unsigned int length = (unsigned int)(sizeof(s_text) - 1u);
    unsigned int line = 0u;
    (void)EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                     .counts_out = &counts);
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    const int read = (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) <= sizeof(s_cell)) &&
                     (EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                                 .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ);
    cli_check(read, "the skeleton with folders reads whole");
    if (!read)
    {
        return;
    }
    const unsigned int count = EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton,
                                          .rows_out = rows, .room = CHECK_ROOM, .deepest = 8u);
    cli_check((count == CHECK_ROWS) &&
                  (EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = &s_skeleton) >= CHECK_ROWS),
              "the tree has a row for each folder, and its room holds them");
    int same = count == CHECK_ROWS;
    for (unsigned int at = 0u; same && (at < CHECK_ROWS); at += 1u)
    {
        const Reddo2dTreeRow *const row = &rows[at];
        const char *const name =
            EMBED_CALL(reddo2d_tree.name, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .row = row);
        const embed_word bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_required[at].name, .cap = 32u);
        same = (row->kind == s_required[at].kind) && (row->depth == s_required[at].depth) &&
               EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name, .other = s_required[at].name, .cap = 32u) &&
               ((row->kind != REDDO2D_TREE_FOLDER) || ((row->path == bytes) && (row->line == 0u)));
    }
    cli_check(same, "each folder stands over its records, and a constraint outside a folder parts it");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    parts_checked();
    groups_checked();
    tree_checked();
    return cli_on_check();
}
