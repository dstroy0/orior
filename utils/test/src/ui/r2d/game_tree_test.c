// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tree_test.c: the Hierarchy of the game editor, on a tree of its own. The room stands at the top. Under it stand
// the layers of its map, the light that no object carries, and the instances with their carried lights.
//
// A press on a row selects it, and the inspector shows its keys. A press on an arrow closes or opens its row. A press
// on a handle of the frame opens the rows over its own. The selection stays on its statement through an edit of the
// text. A refusal takes the rows off show, and a close gives their cell back.
//
// A press on the hand of a row turns it off or on, with each row under it. Alt changes the row alone. The key L does it
// for the selection. The Scene selects no row whose hand is off.
//
// The eye goes off and on as the hand does, and the key H does it for the selection. The Scene draws no row whose eye
// is off. Shift and H isolate the selection until they end that
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/gui/src/pane.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_sections.h"
#include "../../../../../ui/r2d/game/game_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
#include "../../../../../ui/r2d/view/gameview_inspector.h"
#include "../../../../../ui/r2d/view/gameview_tree.h"
#include "../../../../../ui/r2d/view/viewpanels.h"
#include "../cli/cli_check.h"

// The state that main.c of r2d defines. The script gui_test.sh links the sources of r2d without main.c, and this check
// runs the editor alone, with no window of r2d
R2d g_r2d;

// The editor of the check gives no text of r2d, and thus a text is a failure
void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

// The editor of the check refuses nothing of r2d, and thus a refusal is a failure. The answer is 1, as main.c gives it
int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// the parts that each step of the check takes: the host of the view, its frame, its glyphs and the key of the game
typedef struct
{
    Work work;
    WindowFrame frame;
    Glyphs glyphs;
    char key[NAME_MAX_LEN];
    int place;
} TreeCheck;

static TreeCheck s_check;
static char s_root[PATH_MAX_LEN];

// the rows of the whole tree of the game, and the rows of a layer in the inspector: its order, then its seven keys
#define TREE_ROWS 9u
#define TREE_LAYER_ROWS 8u

// Two layers, one free light, and three instances of two objects. The hero carries a light
static const char s_game[] = "game tree\n"
                             "view 32 24\n"
                             "atlas dot dot.skeleton\n"
                             "map one one.tmx\n"
                             "light sun global color ffffff intensity 1\n"
                             "light glow spot color ffffff intensity 1 outer_radius 8\n"
                             "object hero sprite_index dot.dot.move light glow\n"
                             "object crate sprite_index dot.dot.move\n"
                             "instance hero 8 12\n"
                             "instance crate 24 12\n"
                             "instance hero 16 4\n";

// a map of 2 by 2 tiles: the tile layer ground, then the object group things
static const char s_map[] =
    "<map orientation=\"orthogonal\" width=\"2\" height=\"2\" tilewidth=\"16\" tileheight=\"16\">\n"
    " <layer name=\"ground\" offsetx=\"4\" width=\"2\" height=\"2\"><data encoding=\"csv\">0,0,0,0</data></layer>\n"
    " <objectgroup name=\"things\"/>\n"
    "</map>\n";

// a red square of eight units round its root, and an animation that holds it still
static const char s_skeleton[] = "skeleton dot\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root\n"
                                 "slot root.body attachment square\n"
                                 "skin default\n"
                                 "attachment root.body.square region\n"
                                 "rect -4 -4 8 8 color ff0000ff\n"
                                 "end\n"
                                 "end\n"
                                 "animation move\n"
                                 "time 0\n"
                                 "root.translate(px 0 0)\n"
                                 "end\n";

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the editor stepped. 1 where the frame or the refusal changed
static int editor_stepped(void)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/tree.game", .joined = path);
    return EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = path);
}

// the body of the panel `panel` of the game view
static Rect panel_body(unsigned int panel)
{
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    R2dViewPanels laid;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = &work, .laid_out = &laid, .shows = R2D_GAMEVIEW_PANELS);
    return laid.body[panel];
}

// what the editor shows for the room of the Scene
static R2dGameEditorShown shown_read(void)
{
    R2dGameEditorShown shown;
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    (void)gameview_laid(&work, &shown);
    return shown;
}

// the count of the rows on show
static unsigned int rows_seen(void)
{
    return EMBED_CALL(r2d_game_tree.seen, R2dGameTreeCfg, .at = 0u);
}

// whether the row at the place `at` has the name `name`, the kind `kind` and the depth `depth`
static int row_is(unsigned int at, const char *name, unsigned int kind, unsigned int depth)
{
    R2dGameTreeRow row;
    return EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) &&
           cellul.eq(&(CatenaFinitaCfg){.src = row.name, .other = name, .cap = sizeof(row.name)}) &&
           (row.kind == kind) && (row.depth == depth);
}

// the place of the selection among the rows on show, or R2D_GAME_EDITOR_NONE
static unsigned int lit_at(void)
{
    R2dGameTreeRow row;
    unsigned int found = R2D_GAME_EDITOR_NONE;
    for (unsigned int at = 0u; EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) != 0; at += 1u)
    {
        found = (row.lit != 0u) ? at : found;
    }
    return found;
}

// whether the row `index` of the inspector has the key `name` and the value `value`
static int key_holds(unsigned int index, const char *name, const char *value)
{
    R2dGameEditorRow row;
    return EMBED_CALL(r2d_game_editor.inspected, R2dGameEditorCfg, .index = index, .row_out = &row) &&
           cellul.eq(&(CatenaFinitaCfg){.src = row.key, .other = name, .cap = R2D_GAME_EDITOR_VALUE_BYTES}) &&
           cellul.eq(&(CatenaFinitaCfg){.src = row.value, .other = value, .cap = R2D_GAME_EDITOR_VALUE_BYTES});
}

// a press at `x`, `y` of the window with the keys `mods` down, let go at once. The answer is the number of the hit
static unsigned int pressed(int x, int y, unsigned int mods)
{
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
                                          .glyphs = &s_check.glyphs, .x = x, .y = y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .index = index, .x = x, .y = y, .mods = mods);
    EMBED_CALL(window_work.released, WorkCfg, .work = &s_check.work, .frame = &s_check.frame, .glyphs = &s_check.glyphs,
               .x = x, .y = y);
    return index;
}

// a press on the name of the row at the place `at` of the Hierarchy, which starts at its first row
static void row_pressed(unsigned int at)
{
    const Rect body = panel_body(R2D_PANEL_HIERARCHY);
    // a row of the check is far inside an int
    const int y = body.y + ((int)at * GUI_PANE_ROW) + (GUI_PANE_ROW / 2);
    cli_check(pressed(body.x + body.width - 8, y, 0u) == R2D_GAMEVIEW_TREE_ROWS + at, "a row takes a press");
}

// a press on the arrow of the row at the place `at` and the depth `depth`, with the keys `mods` down
static void arrow_pressed(unsigned int at, unsigned int depth, unsigned int mods)
{
    const Rect body = panel_body(R2D_PANEL_HIERARCHY);
    // a row and a depth of the check are far inside an int
    const int y = body.y + ((int)at * GUI_PANE_ROW) + (GUI_PANE_ROW / 2);
    const int x = body.x + (2 * R2D_GAMEVIEW_TREE_HAND) + GUI_PANE_PAD_LEFT + ((int)depth * GUI_PANE_GUIDE) + 8;
    cli_check(pressed(x, y, mods) == R2D_GAMEVIEW_TREE_ARROWS + at, "an arrow takes a press");
}

// a press on the hand of the row at the place `at`, with the keys `mods` down
static void hand_pressed(unsigned int at, unsigned int mods)
{
    const Rect body = panel_body(R2D_PANEL_HIERARCHY);
    // a row of the check is far inside an int
    const int y = body.y + ((int)at * GUI_PANE_ROW) + (GUI_PANE_ROW / 2);
    cli_check(pressed(body.x + ((3 * R2D_GAMEVIEW_TREE_HAND) / 2), y, mods) == R2D_GAMEVIEW_TREE_HANDS + at,
              "a hand takes a press");
}

// whether the Scene presses the row at the place `at`: `off` is 1 where it does not, and `mixed` is 1 where a row under
// it has the other state
static int hand_is(unsigned int at, unsigned int off, unsigned int mixed)
{
    R2dGameTreeRow row;
    return EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) && (row.off == off) &&
           (row.mixed == mixed);
}

// a press on the eye of the row at the place `at`, with the keys `mods` down
static void eye_pressed(unsigned int at, unsigned int mods)
{
    const Rect body = panel_body(R2D_PANEL_HIERARCHY);
    // a row of the check is far inside an int
    const int y = body.y + ((int)at * GUI_PANE_ROW) + (GUI_PANE_ROW / 2);
    cli_check(pressed(body.x + (R2D_GAMEVIEW_TREE_HAND / 2), y, mods) == R2D_GAMEVIEW_TREE_EYES + at,
              "an eye takes a press");
    (void)editor_stepped();
}

// whether the eye of the row at the place `at` is off, for `hidden` of 1. `mixed` is 1 where a row under it has the
// other state
static int eye_is(unsigned int at, unsigned int hidden, unsigned int mixed)
{
    R2dGameTreeRow row;
    return EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) && (row.hidden == hidden) &&
           (row.hidden_mixed == mixed);
}

// the state of the eyes
static R2dGameTreeEyes eyes_read(void)
{
    R2dGameTreeEyes eyes;
    EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
    return eyes;
}

// whether the frame of the Scene has the red of the sprites at `x`, `y` of the room
static int red_at(int x, int y)
{
    const R2dGameEditorShown shown = shown_read();
    // the scale of the frame is far inside an int, and a place of the check is inside the frame
    const int across = shown.view.x + (x * (int)shown.scale);
    const int down = shown.view.y + (y * (int)shown.scale);
    Color color = 0u;
    const int read = r2d_game_editor_row(
        &(WindowImageRowCfg){.x = (unsigned int)across, .y = (unsigned int)down, .width = 1u, .out = &color});
    return read && ((color >> 16u) & 0xffu) > (((color >> 8u) & 0xffu) + 64u);
}

// a press on the handle at `x`, `y` of the room
static void handle_pressed(int x, int y)
{
    const R2dGameEditorShown shown = shown_read();
    const Rect scene = panel_body(R2D_PANEL_SCENE);
    // the scale of the frame is far inside an int
    const int left = scene.x + shown.view.x;
    const int top = scene.y + shown.view.y;
    (void)pressed(left + (x * (int)shown.scale), top + (y * (int)shown.scale), 0u);
}

// The text from the start of the line `from` to the start of the line `to`, from 0, replaced with `text` in the view
// of the game. Then the step that reads it
static void lines_replaced(unsigned long long from, unsigned long long to, const char *text)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = text,
                                .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 256u}),
                                .from = {from, 0ULL},
                                .to = {to, 0ULL},
                                .drag = VIEW_DRAG_NONE};
    cli_check(
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_check.key, .input = &replaced, .err_msg = &err_msg) &&
            editor_stepped(),
        "the view takes the edit, and the step reads it");
}

// one undo in the view of the game, then the step that reads it
static void undone(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    cli_check(
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_check.key, .input = &undo, .err_msg = &err_msg) &&
            editor_stepped(),
        "the view takes the undo, and the step reads it");
}

static void rows_checked(void)
{
    cli_check(rows_seen() == TREE_ROWS, "the tree has a row for each part of the room");
    cli_check(row_is(0u, "one", R2D_GAME_TREE_ROOM, 0u), "the room stands at the top with the name of its map");
    cli_check(row_is(1u, "ground", R2D_GAME_TREE_LAYER, 1u) && row_is(2u, "things", R2D_GAME_TREE_LAYER, 1u),
              "the layers of the map stand under the room");
    cli_check(row_is(3u, "sun", R2D_GAME_TREE_LIGHT, 1u), "the light that no object carries follows");
    cli_check(row_is(4u, "hero", R2D_GAME_TREE_INSTANCE, 1u) && row_is(5u, "glow", R2D_GAME_TREE_CARRIED, 2u) &&
                  row_is(6u, "crate", R2D_GAME_TREE_INSTANCE, 1u) && row_is(7u, "hero", R2D_GAME_TREE_INSTANCE, 1u) &&
                  row_is(8u, "glow", R2D_GAME_TREE_CARRIED, 2u),
              "the instances follow, each with the light of its object under it");
    cli_check(lit_at() == 0u, "with no selection, the row of the room is lit");
}

static void selection_checked(void)
{
    row_pressed(6u);
    cli_check((shown_read().selected == 1u) && (lit_at() == 6u) && key_holds(0u, "object", "crate"),
              "a press on the row of an instance selects it");
    row_pressed(3u);
    cli_check((shown_read().selected == R2D_GAME_EDITOR_NONE) && (lit_at() == 3u) && key_holds(0u, "name", "sun"),
              "a press on the row of a free light shows the keys of the light alone");
    row_pressed(5u);
    cli_check((shown_read().selected == 0u) && (lit_at() == 5u) && key_holds(0u, "name", "glow"),
              "a press on the row of a carried light selects its instance and shows the keys of the light");
    row_pressed(2u);
    cli_check((shown_read().rows == TREE_LAYER_ROWS) && key_holds(0u, "order", "1") && key_holds(1u, "offsetx", ""),
              "a press on the row of a layer shows its rows alone");
    row_pressed(0u);
    cli_check((shown_read().rows > (2u * TREE_LAYER_ROWS)) && (lit_at() == 0u),
              "a press on the row of the room shows the rows of the head and of each layer");
    handle_pressed(16, 4);
    cli_check((shown_read().selected == 2u) && (lit_at() == 7u), "a press on a handle lights the row of its instance");
}

// A press on the line `at` of the inspector, which starts at its first line, with the keys `mods` down. The answer is
// the number of the hit
static unsigned int line_pressed(unsigned int at, unsigned int mods)
{
    const Rect inspector = panel_body(R2D_PANEL_INSPECTOR);
    // the text size and a line of the check are far inside an int
    const int height = 2 * (int)R2D_GAMEVIEW_TEXT_SIZE;
    return pressed(inspector.x + (inspector.width / 2),
                   inspector.y + R2D_GAMEVIEW_PAD + ((int)at * height) + (height / 2), mods);
}

// whether the line at the place `at` of the inspector is the head `text`
static int head_is(unsigned int at, const char *text)
{
    R2dGameSectionLine line;
    return EMBED_CALL(r2d_game_sections.line, R2dGameSectionsCfg, .at = at, .line_out = &line) && (line.head != 0u) &&
           cellul.eq(&(CatenaFinitaCfg){.src = line.text, .other = text, .cap = R2D_GAME_SECTION_BYTES});
}

// the count of the lines of the inspector
static unsigned int lines_seen(void)
{
    return EMBED_CALL(r2d_game_sections.lines, R2dGameSectionsCfg, .at = 0u);
}

// The hero has a section for its instance, for its object and for its light. A press on a head closes its section, and
// the section stays closed for the next selection
static void sections_checked(void)
{
    row_pressed(4u);
    const unsigned int rows = shown_read().rows;
    cli_check((lines_seen() == rows + 3u) && head_is(0u, "instance hero") &&
                  head_is(4u + REDDO2D_PLACEMENT_KEYS, "object hero"),
              "each statement of the instance has a head with its words");
    cli_check((line_pressed(1u, 0u) == 1u) && (shown_read().editing == 0u), "a press on a row under a head opens it");
    cli_check((line_pressed(0u, 0u) == R2D_GAMEVIEW_SECTIONS) && (lines_seen() == rows - REDDO2D_PLACEMENT_KEYS) &&
                  head_is(1u, "object hero") && (shown_read().editing == R2D_GAME_EDITOR_NONE),
              "a press on a head closes its section, and an open edit under it ends");
    row_pressed(6u);
    cli_check(head_is(0u, "instance crate") && head_is(1u, "object crate"),
              "the section stays closed for the next instance");
    (void)line_pressed(0u, MOD_ALT);
    cli_check(lines_seen() == shown_read().rows + 2u, "Alt on a head opens each section");
    row_pressed(3u);
    cli_check(head_is(0u, "light sun"), "a free light is one section");
    row_pressed(2u);
    cli_check(head_is(0u, "things"), "a layer is one section with its name");
}

// an edit of the row of the second layer goes into that layer
static void layer_checked(void)
{
    row_pressed(2u);
    (void)line_pressed(2u, 0u);
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .text = "3", .length = 1ULL);
    cli_check((EMBED_CALL(window_work.key, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                          .glyphs = &s_check.glyphs, .name = "Enter") == (int)WORK_EDITED) &&
                  editor_stepped() && (lit_at() == 2u) && key_holds(1u, "offsetx", "3"),
              "Enter writes the key of the selected layer, and the layer stays selected");
    row_pressed(1u);
    cli_check(key_holds(1u, "offsetx", "4"), "the other layer keeps its key");
}

static void folds_checked(void)
{
    arrow_pressed(4u, 1u, 0u);
    cli_check((rows_seen() == 8u) && row_is(5u, "crate", R2D_GAME_TREE_INSTANCE, 1u), "an arrow closes its row");
    lines_replaced(1ULL, 2ULL, "view 32 24 \n");
    cli_check(rows_seen() == 8u, "a closed row stays closed after an edit");
    arrow_pressed(0u, 0u, 0u);
    cli_check(rows_seen() == 1u, "the arrow of the room closes each row under it");
    handle_pressed(24, 12);
    cli_check((rows_seen() == 8u) && (lit_at() == 5u), "a press on a handle opens the rows over its own alone");
    arrow_pressed(0u, 0u, MOD_ALT);
    arrow_pressed(0u, 0u, MOD_ALT);
    cli_check(rows_seen() == TREE_ROWS, "Alt on an arrow opens each row under it too");
}

// a key pressed over the view
static int key_pressed(const char *name)
{
    return EMBED_CALL(window_work.key, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                      .glyphs = &s_check.glyphs, .name = name);
}

// The hands: the hero of the row 4 with its light in the row 5, the crate of the row 6 and the hero of the row 7
static void hands_checked(void)
{
    row_pressed(0u);
    cli_check(hand_is(0u, 0u, 0u) && hand_is(4u, 0u, 0u) && hand_is(6u, 0u, 0u), "the Scene presses each row at first");
    hand_pressed(6u, 0u);
    cli_check(hand_is(6u, 1u, 0u) && hand_is(0u, 0u, 1u) && (lit_at() == 0u),
              "a press on a hand takes its row off the Scene, and selects nothing");
    handle_pressed(24, 12);
    cli_check((shown_read().selected == R2D_GAME_EDITOR_NONE) && (lit_at() == 0u),
              "a press on the handle of that instance selects nothing");
    row_pressed(6u);
    cli_check((shown_read().selected == 1u) && (lit_at() == 6u), "a press on its row still selects it");
    lines_replaced(1ULL, 2ULL, "view 32 24  \n");
    cli_check(hand_is(6u, 1u, 0u), "the hand stays off after an edit");
    hand_pressed(4u, 0u);
    cli_check(hand_is(4u, 1u, 0u) && hand_is(5u, 1u, 0u) && hand_is(7u, 0u, 0u),
              "the hand of an instance takes its light too, and no other instance of its object");
    hand_pressed(4u, MOD_ALT);
    cli_check(hand_is(4u, 0u, 1u) && hand_is(5u, 1u, 0u), "Alt on a hand changes its row alone");
    hand_pressed(0u, 0u);
    cli_check(hand_is(0u, 1u, 0u) && hand_is(3u, 1u, 0u) && hand_is(8u, 1u, 0u),
              "the hand of the room takes each row under it");
    handle_pressed(8, 12);
    cli_check(shown_read().selected == R2D_GAME_EDITOR_NONE, "and the Scene then selects nothing");
    row_pressed(4u);
    cli_check((key_pressed("L") != 0) && hand_is(4u, 0u, 0u) && hand_is(5u, 0u, 0u) && hand_is(0u, 1u, 1u),
              "the key L gives the selection and the rows under it back");
    handle_pressed(8, 12);
    cli_check((shown_read().selected == 0u) && (lit_at() == 4u), "the Scene selects that instance again");
    hand_pressed(0u, 0u);
    cli_check(hand_is(0u, 0u, 0u) && hand_is(6u, 0u, 0u), "the hand of the room gives each row back");
    undone();
}

// the selection stays on the crate at the line 10 of the game
static void edits_checked(void)
{
    row_pressed(6u);
    lines_replaced(8ULL, 8ULL, "instance hero 4 4\n");
    cli_check((shown_read().selected == 2u) && key_holds(0u, "object", "crate"),
              "a new instance over the selection moves the selection with its statement");
    undone();
    cli_check((shown_read().selected == 1u) && key_holds(0u, "object", "crate"), "the undo moves it back");
    lines_replaced(9ULL, 10ULL, "instance hero 24 12\n");
    cli_check((shown_read().selected == 1u) && key_holds(0u, "object", "hero"),
              "an instance that takes another object stays selected");
    undone();
    lines_replaced(9ULL, 10ULL, "");
    cli_check((shown_read().selected == R2D_GAME_EDITOR_NONE) && (lit_at() == 0u),
              "an edit that takes the selected statement out selects the room");
    undone();
    lines_replaced(1ULL, 2ULL, "wobble 3\n");
    cli_check((rows_seen() == 0u) && (shown_read().refusal_length != 0u), "a refusal takes the rows off show");
    undone();
    cli_check(rows_seen() == TREE_ROWS, "the rows come back with the game");
}

static void play_checked(void)
{
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    (void)editor_stepped();
    row_pressed(6u);
    cli_check((shown_read().playing != 0u) && (shown_read().selected == 1u) && (rows_seen() == TREE_ROWS),
              "the tree stays while the game plays, and takes a selection");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    (void)editor_stepped();
}

// The eyes of the same rows. The Scene draws no hidden instance and has no handle for it
static void eyes_checked(void)
{
    cli_check(eye_is(0u, 0u, 0u) && eye_is(6u, 0u, 0u) && red_at(26, 12) && red_at(10, 12),
              "the Scene shows each row at first");
    eye_pressed(6u, 0u);
    cli_check(eye_is(6u, 1u, 0u) && eye_is(0u, 0u, 1u) && !red_at(26, 12) && red_at(10, 12),
              "a press on an eye takes its instance out of the Scene");
    row_pressed(0u);
    handle_pressed(24, 12);
    cli_check(shown_read().selected == R2D_GAME_EDITOR_NONE, "a hidden instance has no handle");
    lines_replaced(9ULL, 9ULL, "instance hero 2 2\n");
    cli_check(eye_is(8u, 1u, 0u) && eye_is(6u, 0u, 0u) && !red_at(26, 12), "an edit of the game keeps the eyes");
    lines_replaced(9ULL, 10ULL, "");
    cli_check(eye_is(6u, 1u, 0u) && !red_at(26, 12), "and the eye stays off after the next one");
    EMBED_CALL(r2d_scene_visibility.opened, R2dGameEditorCfg, .key = NULL);
    (void)editor_stepped();
    cli_check(eye_is(6u, 1u, 0u) && red_at(26, 12) && (eyes_read().opened == 1u) && (eyes_read().hidden == 1u),
              "the switch of the eyes shows each row, and the eyes keep their states");
    EMBED_CALL(r2d_scene_visibility.opened, R2dGameEditorCfg, .key = NULL);
    (void)editor_stepped();
    cli_check(!red_at(26, 12), "the switch hides it again");
    eye_pressed(4u, MOD_ALT);
    cli_check(eye_is(4u, 1u, 1u) && eye_is(5u, 0u, 0u), "Alt on an eye changes its row alone");
    eye_pressed(4u, MOD_ALT);
    eye_pressed(0u, 0u);
    cli_check(eye_is(0u, 1u, 0u) && !red_at(10, 12) && !red_at(26, 12), "the eye of the room takes each row under it");
    eye_pressed(0u, 0u);
    cli_check(eye_is(6u, 0u, 0u) && red_at(26, 12) && (eyes_read().hidden == 0u), "and gives each one back");
    row_pressed(6u);
    cli_check((key_pressed("H") != 0) && (editor_stepped() >= 0) && eye_is(6u, 1u, 0u) && !red_at(26, 12),
              "the key H turns the eye of the selection off");
    row_pressed(4u);
    cli_check((key_pressed("Shift+H") != 0) && (editor_stepped() >= 0) && eye_is(4u, 0u, 0u) && eye_is(5u, 0u, 0u) &&
                  eye_is(1u, 1u, 0u) && eye_is(7u, 1u, 0u) && red_at(10, 12) && (eyes_read().isolating == 1u),
              "Shift and H show the selection and the rows under it alone");
    lines_replaced(9ULL, 9ULL, "\n");
    cli_check(eye_is(7u, 1u, 0u) && (eyes_read().isolating == 1u), "an edit keeps the isolation");
    eye_pressed(7u, 0u);
    cli_check((key_pressed("Shift+H") != 0) && (editor_stepped() >= 0) && eye_is(1u, 0u, 0u) && eye_is(6u, 1u, 0u) &&
                  eye_is(7u, 0u, 0u) && (eyes_read().isolating == 0u),
              "they end it too, and each eye has its state from before");
    lines_replaced(9ULL, 10ULL, "");
    row_pressed(6u);
    (void)key_pressed("H");
    row_pressed(0u);
    cli_check((key_pressed("Shift+H") != 0) && (eyes_read().isolating == 0u) && (eyes_read().hidden == 0u),
              "with the room as the selection no isolation begins");
}

// The milliseconds after which the pool closed the gaps between its cells. The mover of the pool reads it each 100 ms,
// and it moves cells after three quiet reads
#define TREE_QUIET_MS 500u

// A view so low that the rows pass the foot of the Hierarchy. It is so wide that the room stands clear of the overlays.
//
// The pool of the check has no gap for the larger cells of that view after its mover ran. The editor then begins the
// game again in its next step, and the window of r2d takes a step for each frame. The wait gives the same pool to each
// run of the check
static void scroll_checked(void)
{
    platform_paused(TREE_QUIET_MS);
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_check.frame, .width = 2200u, .height = 260u,
               .scale = 100);
    const Rect body = panel_body(R2D_PANEL_HIERARCHY);
    // the height of a body is not negative
    const unsigned int held = (unsigned int)(body.height / GUI_PANE_ROW);
    cli_check((held > 0u) && (held < TREE_ROWS), "the low view holds a part of the rows");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .x = body.x + 4, .y = body.y + 4, .rows = 100);
    cli_check(pressed(body.x + body.width - 8, body.y + 4, 0u) == R2D_GAMEVIEW_TREE_ROWS + (TREE_ROWS - held),
              "the wheel moves the rows until the last one stands at the foot");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .x = body.x + 4, .y = body.y + 4, .rows = -100);
    // the camera keeps its zoom in the low view. The command puts the whole room into it
    (void)shown_read();
    cli_check(EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = 0u) &&
                  EMBED_CALL(r2d_game_camera.commanded, R2dGameEditorCfg, .name = "frame-selected"),
              "Frame Selected shows the room");
    (void)shown_read();
    (void)editor_stepped();
    cli_check((shown_read().framed != 0u) && (shown_read().refusal_length == 0u),
              "the game shows in the low view after a step");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .x = body.x + 4, .y = body.y + 4, .rows = -100);
    handle_pressed(16, 4);
    cli_check((s_check.work.scroll > 0u) && (lit_at() < s_check.work.scroll + held),
              "a press on a handle moves the rows until its own shows");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &s_check.glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_check.frame, .width = 1440u, .height = 920u,
               .scale = 100);
    cli_check_folder("game_tree_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/tree.game", s_game);
    file_written("room/one.tmx", s_map);
    file_written("room/dot.skeleton", s_skeleton);
    s_check.place = view_file_open(s_root, "room/tree.game", 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((s_check.place >= 0) &&
                  editor_view_key(&(ViewAtCfg){.at = (unsigned int)s_check.place, .key_out = s_check.key}),
              "the view of the game opens");
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) && editor_stepped(),
              "the editor opens and reads the game");
    // the bytes of a refusal have no end mark, and so its length goes with them
    cli_check_text(shown_read().refusal, shown_read().refusal_length, "", "the read gives no refusal");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = &r2d_gameview_table, .frame = &s_check.frame);
    rows_checked();
    selection_checked();
    sections_checked();
    layer_checked();
    folds_checked();
    hands_checked();
    eyes_checked();
    edits_checked();
    play_checked();
    scroll_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    cli_check((rows_seen() == 0u) && (mmgr_owner_in_use(g_game_editor_owner) == 0u),
              "a close clears the tree and gives each cell back");
    return cli_on_check();
}
