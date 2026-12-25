// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sheet_pick_test.c: the check of the selection of the keys of the Dopesheet, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_sheet_pick.h"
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

// the overview with a key at the frames 0 and 5, two of them at 0, and a row for each of two timelines
static R2dSkeletonSheetKey s_keys[6] = {{.frame = 0u, .line = 12u}, {.frame = 0u, .line = 10u},
                                        {.frame = 5u, .line = 14u}, {.frame = 0u, .line = 10u},
                                        {.frame = 5u, .line = 14u}, {.frame = 0u, .line = 12u}};
static const R2dSkeletonSheetRow s_rows[3] = {
    {.first = 0u, .keys = 3u}, {.first = 3u, .keys = 2u}, {.first = 5u, .keys = 1u}};
static unsigned int s_lines[8];

static R2dSkeletonSheetPickCfg key_of(unsigned int at)
{
    return (R2dSkeletonSheetPickCfg){.rows_read = s_rows,
                                     .count = 3u,
                                     .keys_read = s_keys,
                                     .key_count = 6u,
                                     .at = at,
                                     .lines_out = s_lines,
                                     .owner = g_view_owner};
}

static void press_checked(void)
{
    R2dSkeletonSheetPickCfg pick = key_of(4u);
    cli_check(r2d_skeleton_sheet_pick.row(&pick) == 1u, "a key has its row");
    pick = key_of(6u);
    cli_check(r2d_skeleton_sheet_pick.row(&pick) == REDDO2D_NONE, "a place past the keys has no row");
    pick = key_of(0u);
    cli_check((r2d_skeleton_sheet_pick.under(&pick) == 2u) && (s_lines[0] == 10u) && (s_lines[1] == 12u),
              "a key of the overview takes each key at its frame");
    static const unsigned int s_under[1] = {12u};
    s_lines[0] = 10u;
    s_lines[1] = 14u;
    pick = key_of(0u);
    pick.under_read = s_under;
    pick.under = 1u;
    pick.picked = 2u;
    pick.adds = 1;
    cli_check((r2d_skeleton_sheet_pick.chosen(&pick) == 3u) && (s_lines[2] == 12u), "Ctrl adds a key to the selection");
    pick.picked = 3u;
    pick.held = 1;
    cli_check((r2d_skeleton_sheet_pick.chosen(&pick) == 2u) && (s_lines[0] == 10u) && (s_lines[1] == 14u),
              "Ctrl takes a selected key out");
    pick.picked = 2u;
    pick.adds = 0;
    pick.held = 0;
    cli_check((r2d_skeleton_sheet_pick.chosen(&pick) == 1u) && (s_lines[0] == 12u),
              "a press on another key makes it the whole selection");
}

static void sweep_checked(void)
{
    float ends[2] = {0.0f, 0.0f};
    static const unsigned int s_base[1] = {12u};
    R2dSkeletonSheetPickCfg pick = key_of(0u);
    pick.box = (Reddo2dSelectBox){.left = 4.0f, .top = 1.2f, .right = 6.0f, .bottom = 1.8f};
    pick.ends_out = ends;
    cli_check((r2d_skeleton_sheet_pick.swept(&pick) == 1u) && (s_lines[0] == 14u) && (ends[0] == 5.0f) &&
                  (ends[1] == 5.0f),
              "a box takes the keys of its frames and its rows");
    pick.under_read = s_base;
    pick.under = 1u;
    cli_check(r2d_skeleton_sheet_pick.swept(&pick) == 3u, "a box with Ctrl keeps the selection that it began with");
    pick.under = 0u;
    pick.box.right = 4.5f;
    cli_check((r2d_skeleton_sheet_pick.swept(&pick) == 0u) && (ends[0] > ends[1]), "a box over no key has no ends");
    pick = key_of(1u);
    cli_check((r2d_skeleton_sheet_pick.all(&pick) == 2u) && (s_lines[0] == 10u), "Ctrl+A takes the keys of the row");
    s_keys[3].selected = 1u;
    s_keys[4].selected = 1u;
    cli_check(r2d_skeleton_sheet_pick.all(&pick) == 6u, "a second Ctrl+A takes each key");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    press_checked();
    sweep_checked();
    return cli_on_check();
}
