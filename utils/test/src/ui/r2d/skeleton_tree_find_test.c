// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_find_test.c: the check of the finds in the rows of the tree, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_tree_find.h"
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

#define ROWS 11u

// A bone with a `slot`, its placeholder and an attachment. Then come the `slot` under Draw Order, a skin with a
// constraint and a bone under it, the constraint, and two animations
static const R2dSkeletonTreeRow s_rows[ROWS] = {
    {.id = 10ULL, .kind = REDDO2D_TREE_BONE, .depth = 0u, .line = 2u, .viewport = R2D_SKELETON_TREE_DOT_OFF},
    {.id = 11ULL, .kind = REDDO2D_TREE_SLOT, .depth = 1u, .line = 3u, .viewport = R2D_SKELETON_TREE_DOT_ON},
    {.id = 12ULL, .kind = REDDO2D_TREE_PLACEHOLDER, .depth = 2u, .line = 5u},
    {.id = 13ULL, .kind = REDDO2D_TREE_ATTACHMENT, .depth = 3u, .line = 5u},
    {.id = 18ULL, .kind = REDDO2D_TREE_CONSTRAINT, .depth = 1u, .line = 7u},
    {.id = 14ULL, .kind = REDDO2D_TREE_GROUP, .depth = 0u, .line = 4u},
    {.id = 15ULL, .kind = REDDO2D_TREE_SKIN, .depth = 1u, .line = 4u},
    {.id = 16ULL, .kind = REDDO2D_TREE_CONSTRAINT, .depth = 2u, .line = 7u},
    {.id = 17ULL, .kind = REDDO2D_TREE_BONE, .depth = 2u, .line = 2u},
    {.id = 19ULL, .kind = REDDO2D_TREE_ANIMATION, .depth = 1u, .line = 9u, .name = "walk"},
    {.id = 20ULL, .kind = REDDO2D_TREE_ANIMATION, .depth = 1u, .line = 12u, .name = "run"}};
static const unsigned int s_places[ROWS] = {0u, 0u, 0u, 4u, 0u, REDDO2D_TREE_SKINS, 1u, 0u, 0u, 0u, 1u};

// a find in the rows
#define FOUND(find_, ...)                                                                                              \
    EMBED_CALL(r2d_skeleton_tree_find.find_, R2dSkeletonTreeFindCfg, .rows_read = s_rows, .places_read = s_places,     \
               .count = ROWS, __VA_ARGS__)

static Reddo2dSkin s_skins[2] = {{.name = "default"}, {.name = "red"}};
static Reddo2dConstraint s_constraints[1] = {{.name = "reach"}};

static void slotted_checked(void)
{
    static const unsigned int s_owners[REDDO2D_ATTACHMENTS] = {4u, 70u};
    const unsigned int nodes[4] = {
        REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u), REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, 1u),
        REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, 3u), REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, 0u)};
    unsigned long long bits[2] = {~0ULL, ~0ULL};
    R2dSkeletonTreeFindCfg find = {
        .nodes_read = nodes, .count = 4u, .places_read = s_owners, .slots = 80u, .bits_out = bits, .words = 2u};
    cli_check((r2d_skeleton_tree_find.slotted(&find) == 70u) && (bits[0] == 24ULL) && (bits[1] == 64ULL),
              "a slot and an attachment give their slot, and a bone gives none");
    find.slots = 4u;
    cli_check((r2d_skeleton_tree_find.slotted(&find) == 3u) && (bits[0] == 8ULL) && (bits[1] == 0ULL),
              "a slot past the last one stays out");
}

static void gathered_checked(void)
{
    static const R2dSkeletonTreeRow s_inside[5] = {
        {.kind = REDDO2D_TREE_FOLDER, .records = REDDO2D_TREE_EVENT, .depth = 1u},
        {.kind = REDDO2D_TREE_FOLDER, .records = REDDO2D_TREE_EVENT, .depth = 2u},
        {.kind = REDDO2D_TREE_EVENT, .depth = 3u},
        {.kind = REDDO2D_TREE_EVENT, .depth = 2u},
        {.kind = REDDO2D_TREE_EVENT, .depth = 1u}};
    static const unsigned int s_numbers[5] = {0u, 0u, 4u, 5u, 6u};
    unsigned int nodes[6] = {0u};
    unsigned int first = 0u;
    R2dSkeletonTreeFindCfg find = {.rows_read = s_inside,
                                   .places_read = s_numbers,
                                   .count = 5u,
                                   .every = 1,
                                   .nodes_out = nodes,
                                   .first_out = &first};
    cli_check((r2d_skeleton_tree_find.gathered(&find) == 2u) && (first == 2u) &&
                  (nodes[0] == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, 4u)) &&
                  (nodes[1] == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, 5u)),
              "a folder gives each record under it");
    find.every = 0;
    cli_check((r2d_skeleton_tree_find.gathered(&find) == 1u) && (first == 3u), "or its own records alone");
    find.at = 4u;
    cli_check((r2d_skeleton_tree_find.gathered(&find) == 0u) && (first == 5u), "a row with none under it gives none");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    cli_check(FOUND(lined, .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ATTACHMENT), .line = 5ULL) == 3u,
              "a line gives the row of the kind");
    cli_check((FOUND(lined, .kinds = R2D_SKELETON_TREE_KINDS_RECORDS, .line = 4ULL) == 6u) &&
                  (FOUND(lined, .kinds = R2D_SKELETON_TREE_KINDS_ALL, .line = 4ULL) == 5u),
              "a group is no record");
    cli_check((FOUND(lined, .kinds = R2D_SKELETON_TREE_KINDS_ALL, .line = 0ULL) == ROWS) &&
                  (FOUND(lined, .kinds = R2D_SKELETON_TREE_KINDS_ALL, .line = 8ULL) == ROWS),
              "a line with no statement gives no row");
    cli_check((FOUND(placed, .kind = REDDO2D_TREE_CONSTRAINT, .place = 0u) == 4u) &&
                  (FOUND(placed, .kind = REDDO2D_TREE_CONSTRAINT, .place = 1u) == ROWS),
              "a constraint gives its row under Constraints");
    Reddo2dSkeleton skeleton = {.skins = s_skins, .constraints = s_constraints};
    skeleton.count.skins = 2u;
    skeleton.count.constraints = 1u;
    cli_check((FOUND(named, .skeleton_read = &skeleton, .kind = REDDO2D_TREE_SKIN, .name = "red") == 6u) &&
                  (FOUND(named, .skeleton_read = &skeleton, .kind = REDDO2D_TREE_CONSTRAINT, .name = "reach") == 4u) &&
                  (FOUND(named, .skeleton_read = &skeleton, .kind = REDDO2D_TREE_SKIN, .name = "blue") == ROWS),
              "the name of a record gives its row");
    cli_check((FOUND(identified, .id = 17ULL) == 8u) && (FOUND(identified, .id = 0ULL) == ROWS),
              "an identity gives its row, and 0 gives none");
    unsigned int ordinal = 0u;
    cli_check((FOUND(animation, .name = "run", .ordinal_out = &ordinal) == 10u) && (ordinal == 1u),
              "an animation gives its row and its place among the animations");
    static const R2dSkeletonTreeRow s_folders[2] = {
        {.kind = REDDO2D_TREE_FOLDER, .records = REDDO2D_TREE_SKIN, .name = "a"},
        {.kind = REDDO2D_TREE_FOLDER, .records = REDDO2D_TREE_EVENT, .name = "a"}};
    cli_check((EMBED_CALL(r2d_skeleton_tree_find.foldered, R2dSkeletonTreeFindCfg, .rows_read = s_folders, .count = 2u,
                          .kind = REDDO2D_TREE_EVENT, .name = "a") == 1u) &&
                  (EMBED_CALL(r2d_skeleton_tree_find.foldered, R2dSkeletonTreeFindCfg, .rows_read = s_folders,
                              .count = 2u, .kind = REDDO2D_TREE_EVENT, .name = "b") == 2u),
              "the path of a folder gives its row among the folders of its records");
    const unsigned int attachment = REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, 4u);
    cli_check((FOUND(node, .at = 3u) == attachment) && (FOUND(noded, .node = attachment) == 3u),
              "a row gives its node, and the node its row");
    cli_check((FOUND(node, .at = 5u) == REDDO2D_NONE) && (FOUND(node, .at = ROWS) == REDDO2D_NONE) &&
                  (FOUND(noded, .node = REDDO2D_NONE) == ROWS),
              "a group is no node");
    cli_check((FOUND(skin, .at = 8u) == 1u) && (FOUND(skin, .at = 0u) == REDDO2D_NONE) &&
                  (FOUND(skin, .at = 4u) == REDDO2D_NONE),
              "a bone under a skin gives the skin");
    cli_check((FOUND(slot, .at = 3u) == 0u) && (FOUND(slot, .at = ROWS) == REDDO2D_NONE) &&
                  (FOUND(slot, .at = 0u) == REDDO2D_NONE),
              "an attachment gives its slot");
    unsigned long long bits[2] = {~0ULL, ~0ULL};
    FOUND(undotted, .kind = REDDO2D_TREE_BONE, .bits_out = bits, .words = 2u);
    cli_check((bits[0] == 1ULL) && (bits[1] == 0ULL), "a bone with its dot off has a bit");
    FOUND(undotted, .kind = REDDO2D_TREE_SLOT, .bits_out = bits, .words = 2u);
    cli_check(bits[0] == 0ULL, "a slot with its dot on has none");
    slotted_checked();
    gathered_checked();
    return cli_on_check();
}
