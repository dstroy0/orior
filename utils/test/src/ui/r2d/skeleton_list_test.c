// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_list_test.c: the lists of the Animations view and of the Skins view, with their folders and their pins
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_list.h"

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

// The rows of the check. The folder `hair` has a skin and a folder, and a bone stands under one skin. An animation
// stands in a folder too
static R2dSkeletonTreeRow s_rows[11] = {
    {.kind = REDDO2D_TREE_GROUP, .name = "Skins"},
    {.kind = REDDO2D_TREE_SKIN, .depth = 1u, .name = "default"},
    {.kind = REDDO2D_TREE_FOLDER, .records = REDDO2D_TREE_SKIN, .depth = 1u, .name = "hair"},
    {.kind = REDDO2D_TREE_SKIN, .depth = 2u, .name = "hair/red"},
    {.kind = REDDO2D_TREE_BONE, .depth = 3u, .name = "strand"},
    {.kind = REDDO2D_TREE_FOLDER, .records = REDDO2D_TREE_SKIN, .depth = 2u, .name = "hair/long"},
    {.kind = REDDO2D_TREE_SKIN, .depth = 3u, .name = "hair/long/brown"},
    {.kind = REDDO2D_TREE_SKIN, .depth = 1u, .name = "eyes"},
    {.kind = REDDO2D_TREE_GROUP, .name = "Animations"},
    {.kind = REDDO2D_TREE_FOLDER, .records = REDDO2D_TREE_ANIMATION, .depth = 1u, .name = "emotes"},
    {.kind = REDDO2D_TREE_ANIMATION, .depth = 2u, .name = "emotes/wave"}};
static const unsigned int s_places[11] = {0u, 0u, 1u, 1u, 4u, 2u, 2u, 3u, 3u, 0u, 0u};

// the lists of the rows of the check with the `count` pins `pins`, the skins from the entry `first` on
static R2dSkeletonListsShown lists_read(const unsigned int *pins, unsigned int count, unsigned int first)
{
    R2dSkeletonListsShown shown = {.first = {[R2D_SKELETON_LIST_SKINS] = first}};
    EMBED_CALL(r2d_skeleton_list.read, R2dSkeletonListCfg, .rows_read = s_rows, .places_read = s_places, .count = 11u,
               .skin = 2u, .animation = "emotes/wave", .pins_read = pins, .pins = count, .shown_out = &shown);
    return shown;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    static const unsigned int s_pins[2] = {2u, 1u};
    R2dSkeletonListsShown shown = lists_read(s_pins, 2u, 0u);
    const unsigned int *const skins = shown.rows[R2D_SKELETON_LIST_SKINS];
    cli_check((shown.count[R2D_SKELETON_LIST_SKINS] == 6u) && (skins[0] == 1u) && (skins[1] == 2u) &&
                  (skins[2] == 3u) && (skins[3] == 5u) && (skins[4] == 6u) && (skins[5] == 7u) &&
                  (skins[6] == REDDO2D_NONE),
              "the skins list has each skin and each folder, and no bone");
    cli_check((shown.count[R2D_SKELETON_LIST_ANIMATIONS] == 2u) &&
                  (shown.count[R2D_SKELETON_LIST_ANIMATION_NAMES] == 1u) &&
                  (shown.rows[R2D_SKELETON_LIST_ANIMATION_NAMES][0] == 10u) &&
                  (shown.count[R2D_SKELETON_LIST_SKIN_NAMES] == 4u),
              "the lists of the names have no folder");
    cli_check((shown.active[R2D_SKELETON_LIST_SKINS] == 6u) && (shown.active[R2D_SKELETON_LIST_ANIMATIONS] == 10u),
              "the active skin and the active animation have their rows");
    cli_check(shown.pinned == 0x1Eu, "a folder has a pin where each skin in it has one");
    cli_check((shown.rows[R2D_SKELETON_LIST_PINS][0] == 6u) && (shown.rows[R2D_SKELETON_LIST_PINS][1] == 3u) &&
                  (shown.count[R2D_SKELETON_LIST_PINS] == 2u),
              "the pinned skins stand in the order of the pins");
    shown = lists_read(s_pins, 1u, 0u);
    cli_check(shown.pinned == 0x18u, "a folder with a skin that has no pin has none");
    shown = lists_read(s_pins, 2u, 4u);
    cli_check((shown.rows[R2D_SKELETON_LIST_SKINS][0] == 6u) && (shown.rows[R2D_SKELETON_LIST_SKINS][1] == 7u) &&
                  (shown.pinned == 1u),
              "a scrolled list begins at its first entry on show");
    s_rows[2].closed = 1u;
    shown = lists_read(s_pins, 2u, 0u);
    cli_check((shown.count[R2D_SKELETON_LIST_SKINS] == 3u) && (shown.rows[R2D_SKELETON_LIST_SKINS][2] == 7u) &&
                  (shown.pinned == 2u) && (shown.active[R2D_SKELETON_LIST_SKINS] == 6u) &&
                  (shown.rows[R2D_SKELETON_LIST_PINS][1] == 3u) && (shown.count[R2D_SKELETON_LIST_SKIN_NAMES] == 4u),
              "a closed folder hides its skins, and the pins and the names stay");
    return cli_on_check();
}
