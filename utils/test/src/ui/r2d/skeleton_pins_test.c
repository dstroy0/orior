// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_pins_test.c: the check of the pinned skins, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_pins.h"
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

#define ROWS 5u

// the skin `default`, a folder with two skins, and a skin after it
static const R2dSkeletonTreeRow s_rows[ROWS] = {
    {.kind = REDDO2D_TREE_SKIN, .depth = 1u, .name = "default"},
    {.kind = REDDO2D_TREE_FOLDER, .records = REDDO2D_TREE_SKIN, .depth = 1u, .name = "hair"},
    {.kind = REDDO2D_TREE_SKIN, .depth = 2u, .name = "hair/red"},
    {.kind = REDDO2D_TREE_SKIN, .depth = 2u, .name = "hair/long"},
    {.kind = REDDO2D_TREE_SKIN, .depth = 1u, .name = "eyes"}};
static const unsigned int s_places[ROWS] = {0u, 0u, 1u, 2u, 3u};

static R2dSkeletonPins s_pins;

static void row_turned(unsigned int row)
{
    EMBED_CALL(r2d_skeleton_pins.turned, R2dSkeletonPinsCfg, .pins = &s_pins, .rows_read = s_rows,
               .places_read = s_places, .rows = ROWS, .row = row);
}

static int named(const char *name, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = other, .cap = REDDO2D_CHAIN_BYTES);
}

static void turns_checked(void)
{
    cli_check(!r2d_skeleton_pins.dotted(&s_rows[0]) && !r2d_skeleton_pins.dotted(&s_rows[1]) &&
                  r2d_skeleton_pins.dotted(&s_rows[2]),
              "each skin but the plain one has a dot");
    row_turned(4u);
    row_turned(2u);
    cli_check((s_pins.count == 2u) && (s_pins.places[0] == 1u) && (s_pins.places[1] == 3u) &&
                  named(s_pins.names[1], "eyes"),
              "a new pin goes on top");
    row_turned(1u);
    cli_check((s_pins.count == 3u) && (s_pins.places[0] == 2u) && (s_pins.places[1] == 1u),
              "a folder pins the skins in it that have no pin");
    row_turned(1u);
    cli_check((s_pins.count == 1u) && (s_pins.places[0] == 3u) && named(s_pins.names[0], "eyes"),
              "a folder with a pin on each skin takes them off");
    row_turned(1u);
    cli_check((s_pins.places[0] == 1u) && (s_pins.places[1] == 2u) && (s_pins.places[2] == 3u),
              "a folder pins its skins in the order of the tree");
    EMBED_CALL(r2d_skeleton_pins.moved, R2dSkeletonPinsCfg, .pins = &s_pins, .from = 0u, .to = 2u);
    cli_check((s_pins.places[0] == 2u) && (s_pins.places[1] == 3u) && (s_pins.places[2] == 1u) &&
                  named(s_pins.names[2], "hair/red") && named(s_pins.names[0], "hair/long"),
              "a pin moves with its name, and the others close up");
    cli_check((EMBED_CALL(r2d_skeleton_pins.at, R2dSkeletonPinsCfg, .pins_read = &s_pins, .place = 3u) == 1u) &&
                  (EMBED_CALL(r2d_skeleton_pins.at, R2dSkeletonPinsCfg, .pins_read = &s_pins, .place = 0u) == 3u),
              "a skin gives its pin");
}

static void reads_checked(void)
{
    static Reddo2dSkin s_before[4] = {{.name = "default"}, {.name = "red"}, {.name = "hair/long"}, {.name = "eyes"}};
    static Reddo2dSkin s_after[3] = {{.name = "eyes"}, {.name = "default"}, {.name = "red"}};
    Reddo2dSkeleton skeleton = {.skins = s_before};
    skeleton.count.skins = 4u;
    R2dSkeletonPinsCfg read = {.pins = &s_pins, .skeleton_read = &skeleton, .known = 4u};
    cli_check(r2d_skeleton_pins.followed(&read) && named(s_pins.names[2], "red"),
              "a skin with a new name keeps its pin by its place");
    skeleton.skins = s_after;
    skeleton.count.skins = 3u;
    cli_check(!r2d_skeleton_pins.followed(&read) && (s_pins.count == 2u) && (s_pins.places[0] == 0u) &&
                  (s_pins.places[1] == 2u) && named(s_pins.names[0], "eyes"),
              "a pin finds its skin at a new place, and a pin with no skin goes");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    turns_checked();
    reads_checked();
    return cli_on_check();
}
