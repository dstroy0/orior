// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_picks_test.c: the selection of more than one instance in the Hierarchy of the game editor, on a tree of its own.
// Control with a press puts a row into the selection or takes it out, and the last row that came in is the active one.
// Shift with a press selects the rows from the active one to the press.
//
// Only instances join. The selection stays through an edit of the text and through a write of the editor that gives
// the instances new names. The inspector shows the active instance
#include "game_picks_check.h"

// Control puts a row into the selection and takes it out
static void turned_checked(void)
{
    row_pressed(ROW_OF(ONE), 0u);
    cli_check(picks_are(BIT(ONE), ONE), "a press selects its row alone");
    row_pressed(ROW_OF(THREE), MOD_CONTROL);
    cli_check(picks_are(BIT(ONE) | BIT(THREE), THREE), "Control adds a row, and that row is the active one");
    row_pressed(ROW_OF(LEFT), MOD_CONTROL);
    row_pressed(ROW_OF(THREE), MOD_CONTROL);
    cli_check(picks_are(BIT(ONE) | BIT(LEFT), LEFT), "Control takes a row out, and the active one stays active");
    row_pressed(ROW_OF(LEFT), MOD_CONTROL);
    cli_check(picks_are(BIT(ONE), ONE), "where the active one goes out, the first one that is left is active");
    row_pressed(ROW_OF(ONE), MOD_CONTROL);
    cli_check((picks_read() == 0u) && (lit_at() == ROW_ROOM) && (selected_read() == R2D_GAME_EDITOR_NONE),
              "where the last one goes out, the room is the selection");
    row_pressed(ROW_OF(TWO), MOD_CONTROL);
    cli_check(picks_are(BIT(TWO), TWO), "Control with the room as the selection selects the row alone");
}

// Shift selects the rows from the active one to the press
static void through_checked(void)
{
    row_pressed(ROW_OF(TWO), 0u);
    row_pressed(ROW_OF(THREE), MOD_SHIFT);
    cli_check(picks_are(BIT(TWO) | BIT(LEFT) | BIT(RIGHT) | BIT(THREE), TWO),
              "Shift selects the rows down to the press");
    cli_check(tops_read() == 2u, "a selected instance below another one is no top");
    row_pressed(ROW_OF(ONE), MOD_SHIFT);
    cli_check(picks_are(BIT(ONE) | BIT(TWO), TWO), "a second press with Shift starts from the same row, and goes up");
    row_pressed(ROW_OF(THREE), 0u);
    row_pressed(ROW_OF(TWO), MOD_SHIFT);
    cli_check(picks_are(BIT(TWO) | BIT(LEFT) | BIT(RIGHT) | BIT(THREE), THREE),
              "Shift goes up over each row between the two");
    row_pressed(ROW_OF(RIGHT), 0u);
    row_pressed(ROW_OF(LEFT), MOD_CONTROL);
    cli_check(picks_are(BIT(LEFT) | BIT(RIGHT), LEFT) && (tops_read() == 2u), "two siblings are two tops");
    row_pressed(ROW_OF(TWO), MOD_CONTROL);
    cli_check(tops_read() == 1u, "their parent is the one top of the three");
    row_pressed(ROW_OF(LAMP), MOD_CONTROL);
    cli_check(tops_read() == 2u, "and an instance past them is a top again");
}

// a room, a light and a carried light are a selection of one row
static void alone_checked(void)
{
    row_pressed(ROW_OF(ONE), 0u);
    row_pressed(ROW_SUN, MOD_CONTROL);
    cli_check((picks_read() == 0u) && (lit_at() == ROW_SUN), "Control on a light selects it alone");
    row_pressed(ROW_OF(ONE), MOD_SHIFT);
    cli_check(picks_are(BIT(ONE), ONE), "Shift with a light as the selection selects the row alone");
    row_pressed(ROW_GLOW, MOD_SHIFT);
    cli_check((picks_read() == 0u) && (lit_at() == ROW_GLOW) && (selected_read() == LAMP),
              "Shift on a carried light selects it alone");
    row_pressed(ROW_OF(ONE), 0u);
    row_pressed(ROW_ROOM, MOD_CONTROL);
    cli_check((picks_read() == 0u) && (lit_at() == ROW_ROOM), "Control on the room selects it alone");
}

// the pixel at the right end of the row at the place `at`, past each name
static Color ground_at(unsigned int at)
{
    const Rect body = tree_body();
    // a row of the check is far inside an int, and each place of the body is inside the raster
    const unsigned int x = (unsigned int)(body.x + body.width - 8);
    const unsigned int y = (unsigned int)(body.y + ((int)at * GUI_PANE_ROW) + (GUI_PANE_ROW / 2));
    return s_check.raster.pixels[(y * s_check.raster.width) + x];
}

// 1 where a field of the inspector is open
static int field_open(void)
{
    R2dGameEditorShown shown;
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    (void)gameview_laid(&work, &shown);
    return shown.editing != R2D_GAME_EDITOR_NONE;
}

// A field belongs to one selection. The two instances have the same rows, and thus the row of the field alone does not
// end it
static void field_checked(void)
{
    row_pressed(ROW_OF(ONE), 0u);
    cli_check((EMBED_CALL(r2d_game_camera.commanded, R2dGameEditorCfg, .name = "rename") == 1) && field_open(),
              "Rename opens a field for the active instance");
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = ROW_OF(THREE), .how = R2D_GAME_PICK_TURNED);
    cli_check(!field_open() && picks_are(BIT(ONE) | BIT(THREE), THREE), "a new active instance ends the field");
}

// each selected row has the ground of a selected one
static void draw_checked(void)
{
    row_pressed(ROW_OF(ONE), 0u);
    row_pressed(ROW_OF(THREE), MOD_CONTROL);
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
               .raster = &s_check.raster, .glyphs = &s_check.glyphs, .icons = &s_icons,
               .palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK));
    cli_check((ground_at(ROW_OF(ONE)) == ground_at(ROW_OF(THREE))) &&
                  (ground_at(ROW_OF(ONE)) != ground_at(ROW_OF(TWO))) && (ground_at(ROW_ROOM) == ground_at(ROW_OF(TWO))),
              "each selected row has the ground of a selected one");
}

// the rows of a closed arrow do not join
static void closed_checked(void)
{
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = ROW_OF(TWO));
    row_pressed(ROW_OF(ONE), 0u);
    // the two limbs are off show, and the third one is two rows higher
    row_pressed(ROW_OF(THREE) - 2u, MOD_SHIFT);
    cli_check(r2d_game_picks.count(&(R2dGamePicksCfg){.tops = 0}) == 3u, "Shift leaves out the rows of a closed arrow");
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = ROW_OF(TWO));
    cli_check(picks_are(BIT(ONE) | BIT(TWO) | BIT(THREE), ONE), "and the arrow keeps the selection as it opens");
    row_pressed(ROW_OF(LEFT), 0u);
    row_pressed(ROW_OF(ONE), MOD_CONTROL);
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = ROW_OF(TWO));
    row_pressed(ROW_OF(TWO), MOD_SHIFT);
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = ROW_OF(TWO));
    cli_check(picks_are(BIT(ONE) | BIT(TWO), ONE), "Shift takes out a selected row below a closed arrow");
    row_pressed(ROW_OF(LEFT), 0u);
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = ROW_OF(TWO));
    row_pressed(ROW_OF(THREE) - 2u, MOD_SHIFT);
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = ROW_OF(TWO));
    cli_check(picks_are(BIT(LEFT) | BIT(THREE), LEFT), "and the active row stays selected below a closed arrow");
}

// the selection stays through the reads of the text
static void edits_checked(void)
{
    static const unsigned int places[INSTANCES] = {0u, 1u, 2u, 3u, 4u, 5u};
    row_pressed(ROW_OF(THREE), 0u);
    row_pressed(ROW_OF(ONE), MOD_CONTROL);
    lines_replaced(LINE_FIRST + 1u, LINE_FIRST + 2u, "instance crate 25 12 name two\n");
    cli_check(picks_are(BIT(ONE) | BIT(THREE), ONE), "an edit of another line keeps the selection");
    undone();
    cli_check(picks_are(BIT(ONE) | BIT(THREE), ONE), "and so does its undo");
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "");
    cli_check((picks_read() == BIT(ONE)) && (lit_at() == ROW_OF(ONE)), "an instance with no line goes out");
    undone();
    row_pressed(ROW_OF(ONE), 0u);
    row_pressed(ROW_OF(THREE), MOD_CONTROL);
    row_pressed(ROW_OF(LAMP), MOD_CONTROL);
    lines_replaced(LINE_FIRST + 5u, LINE_FIRST + 6u, "");
    cli_check((picks_read() == 0u) && (lit_at() == ROW_ROOM) && (selected_read() == R2D_GAME_EDITOR_NONE),
              "where the active one has no line, the room is the selection");
    undone();
    row_pressed(ROW_OF(THREE), 0u);
    row_pressed(ROW_OF(ONE), MOD_CONTROL);
    EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = places, .count = INSTANCES);
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 16 4 name third\n");
    cli_check(picks_are(BIT(ONE) | BIT(THREE), ONE), "a write of the editor keeps the selection by the places");
    undone();
    row_pressed(ROW_OF(ONE), 0u);
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 12 name first\n");
    cli_check(picks_are(BIT(ONE), ONE), "a selection of one stays on its place where its name changes");
    undone();
    lines_replaced(LINE_FIRST, LINE_FIRST + 2u, "instance crate 24 12 name two\ninstance crate 8 12 name one\n");
    cli_check(picks_are(BIT(ONE), ONE), "and a change of two lines leaves it a selection of one");
    undone();
    row_pressed(ROW_OF(THREE), MOD_CONTROL);
    lines_replaced(LINE_FIRST - 4u, LINE_FIRST - 3u, "light sky global color ffffff intensity 1\n");
    cli_check(picks_are(BIT(ONE) | BIT(THREE), THREE), "an edit of a light keeps the selection too");
    undone();
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = ROW_OF(TWO));
    cli_check(picks_are(BIT(TWO), TWO), "a selection by the editor is one of one row");
}

// 1 where the command `name` has a use, as the menus show it
static int offered(const char *name)
{
    return !EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = name);
}

// the command `name` run, as its key and its row of the menu run it
static void ran(const char *name)
{
    cli_check(EMBED_CALL(r2d_game_camera.commanded, R2dGameEditorCfg, .name = name) == 1, name);
}

// the commands of the selection in the menu Edit
static void commands_checked(void)
{
    static const unsigned int all = (1u << INSTANCES) - 1u;
    row_pressed(ROW_OF(THREE), 0u);
    ran("select-all");
    cli_check(picks_are(all, THREE), "Select All selects each instance, and the active one stays active");
    ran("deselect-all");
    cli_check((picks_read() == 0u) && (lit_at() == ROW_ROOM) && (selected_read() == R2D_GAME_EDITOR_NONE),
              "Deselect All leaves the room as the selection");
    cli_check(!offered("deselect-all") && !offered("select-children") && offered("select-all") &&
                  offered("invert-selection"),
              "with no selected instance, Deselect All and Select Children have no use");
    ran("select-children");
    cli_check(picks_read() == 0u, "and Select Children then changes nothing");
    ran("select-all");
    cli_check(picks_are(all, ONE), "Select All from the room makes the first instance the active one");
    row_pressed(ROW_SUN, 0u);
    cli_check(offered("deselect-all"), "a selected light has a use for Deselect All");
    ran("invert-selection");
    cli_check(picks_are(all, ONE), "Invert Selection of none selects each instance");
    ran("invert-selection");
    cli_check((picks_read() == 0u) && (lit_at() == ROW_ROOM), "and once more it leaves the room");
    row_pressed(ROW_OF(TWO), 0u);
    ran("invert-selection");
    cli_check(picks_are(all & ~BIT(TWO), ONE), "Invert Selection selects each other instance, the first one active");
    row_pressed(ROW_OF(THREE), 0u);
    row_pressed(ROW_OF(TWO), MOD_CONTROL);
    ran("select-children");
    cli_check(picks_are(BIT(TWO) | BIT(LEFT) | BIT(RIGHT) | BIT(THREE), TWO),
              "Select Children adds each instance below a selected one, and the active one stays active");
    row_pressed(ROW_OF(TWO), 0u);
    row_pressed(ROW_OF(LEFT), MOD_CONTROL);
    ran("select-children");
    cli_check(picks_are(BIT(TWO) | BIT(LEFT) | BIT(RIGHT), LEFT),
              "where one child is selected already, the others join it");
    row_pressed(ROW_OF(LAMP), 0u);
    ran("select-children");
    cli_check(picks_are(BIT(LAMP), LAMP), "a carried light is no child");
    row_pressed(ROW_OF(ONE), 0u);
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = ROW_OF(TWO));
    ran("select-all");
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = ROW_OF(TWO));
    cli_check(picks_are(all, ONE), "Select All takes the instances below a closed arrow too");
}

// the hand of the row at the place `at`
static unsigned int hand_off(unsigned int at)
{
    R2dGameTreeRow row = {0};
    (void)EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row);
    return row.off;
}

// the states of the rows through a change of the text: a new name, no name, a new parent and a new order
static void states_checked(void)
{
    row_pressed(ROW_OF(ONE), 0u);
    row_pressed(ROW_OF(THREE), MOD_CONTROL);
    EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = ROW_OF(TWO));
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 12 name box\n");
    cli_check(picks_are(BIT(ONE) | BIT(THREE), THREE), "a new name in the text keeps the selection");
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 12\n");
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 16 4\n");
    cli_check(picks_are(BIT(ONE) | BIT(THREE), THREE) && (hand_off(ROW_OF(TWO)) == 1u),
              "two instances that lose their names keep it too, and a hand that is off stays off");
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 12 name one\n");
    cli_check(picks_are(BIT(ONE) | BIT(THREE), THREE), "a name for one of two instances with none keeps it");
    undone();
    undone();
    undone();
    undone();
    cli_check(picks_are(BIT(ONE) | BIT(THREE), THREE), "and each undo keeps it");
    // the row of a child goes below that of its parent, and thus the rows have another order
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 16 4 name three parent one\n");
    cli_check((picks_read() == (BIT(ONE) | BIT(THREE))) && (selected_read() == THREE),
              "a new parent in the text keeps the selection and its active one");
    undone();
    lines_replaced(LINE_FIRST, LINE_FIRST + 2u, "instance crate 24 12 name two\ninstance crate 8 12 name one\n");
    cli_check(picks_read() == (BIT(TWO) | BIT(THREE)),
              "with a new order of the lines, the selection goes with the names");
    undone();
    row_pressed(ROW_OF(ONE), 0u);
    EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = ROW_OF(TWO));
    cli_check(hand_off(ROW_OF(TWO)) == 0u, "the hand is on again");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    if (!picks_begun("game_picks_tree"))
    {
        return cli_on_check();
    }
    turned_checked();
    through_checked();
    alone_checked();
    field_checked();
    draw_checked();
    closed_checked();
    edits_checked();
    commands_checked();
    states_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    cli_check((picks_read() == 0u) && (mmgr_owner_in_use(g_game_editor_owner) == 0u),
              "a close clears the selection and gives each cell back");
    cli_check(!offered("select-all") && !offered("invert-selection") && !offered("deselect-all"),
              "with no game, no command of the selection has a use");
    return cli_on_check();
}
