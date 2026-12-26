// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool_test.c: the tools of the Scene of r2d, on a tree of its own. A press on a button of the overlay or a key
// picks a tool, and the tool draws its gizmo at the selected instance. A drag of a part of a gizmo writes the place,
// the scales or the turn into the line of the instance. One undo takes the drag back. Pivot and Center, and Local and
// Global, move and turn the gizmo
#include "../../../../../includes/develop/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/input_event.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_hierarchy.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
#include "../../../../../ui/r2d/view/gameview_tool.h"
#include "../../../../../ui/r2d/view/viewpanels.h"
#include "../cli/cli_check.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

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

// The room and its view. The hero is at its middle with no key, and the crate has a turn of 90 degrees and a scale of 2
// across on its line. The sprite of the box has its origin at its top left
#define HERO_X 160
#define HERO_Y 90
static const char s_game[] = "game tools\n"
                             "view 320 180\n"
                             "atlas dot dot.skeleton\n"
                             "atlas side side.skeleton\n"
                             "light sun global\n"
                             "object hero sprite_index dot.dot.move image_yscale 2\n"
                             "object crate sprite_index dot.dot.move\n"
                             "object none\n"
                             "object flag sprite_index side.side.move\n"
                             "instance hero 160 90\n"
                             "instance crate 60 40  image_angle 90 depth 3 image_xscale 2\n"
                             "instance none 260 140\n"
                             "instance flag 100 140 name \"far flag\"\n";

// the instances of the game, in their order
#define HERO 0u
#define CRATE 1u
#define EMPTY 2u
#define FLAG 3u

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

// the same square at the right of its root
static const char s_side[] = "skeleton side\n"
                             "x -8\n"
                             "y -8\n"
                             "size 16 16\n"
                             "fps 2\n"
                             "bone root\n"
                             "slot root.body attachment square\n"
                             "skin default\n"
                             "attachment root.body.square region\n"
                             "rect 0 -4 8 8 color ff0000ff\n"
                             "end\n"
                             "end\n"
                             "animation move\n"
                             "time 0\n"
                             "root.translate(px 0 0)\n"
                             "end\n";

// what each part of the check reads: the view with its frame and its raster, and the file of the game
typedef struct
{
    Work work;
    WindowFrame frame;
    Raster raster;
    const Palette *palette;
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
} Check;

static Check s_check;
static char s_root[PATH_MAX_LEN];

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// what the editor shows for the middle of the view
static R2dGameEditorShown shown_read(void)
{
    R2dGameEditorShown shown;
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    (void)gameview_laid(&work, &shown);
    return shown;
}

// the event of the pointer at `x`, `y` of the frame with the modifiers `mods`
static WorkCfg pointer_at(int x, int y, unsigned int mods)
{
    R2dGameEditorShown shown;
    const WorkCfg laid = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    const Rect place = gameview_laid(&laid, &shown);
    WorkCfg event = {
        .work = &s_check.work, .frame = &s_check.frame, .x = place.x + x, .y = place.y + y, .clicks = 1u, .mods = mods};
    event.index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
                             .x = event.x, .y = event.y);
    return event;
}

// the step of the editor, which reads a changed text. A game that it refuses fails the check with the reason
static void stepped(void)
{
    (void)EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path);
    const R2dGameEditorShown shown = shown_read();
    if (shown.refusal_length != 0u)
    {
        cli_check(0, shown.refusal);
    }
}

// A drag of the left button with `mods` from `x0`, `y0` of the frame to `x1`, `y1`, through the middle of the two. The
// step between two moves reads the text, as the window does. 1 where the last move changed the text
static int dragged(int x0, int y0, int x1, int y1, unsigned int mods)
{
    const WorkCfg press = pointer_at(x0, y0, mods);
    (void)window_work.press(&press);
    const WorkCfg half = pointer_at((x0 + x1) / 2, (y0 + y1) / 2, mods);
    (void)window_work.moved(&half);
    stepped();
    const WorkCfg move = pointer_at(x1, y1, mods);
    const int edited = window_work.moved(&move) == WORK_EDITED;
    window_work.released(&move);
    stepped();
    return edited;
}

// the text of a view copied into the text of the context, cut at its room
static void text_copied(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the text of the check
    char *const out = (char *)args->context;
    const size_t bytes = (args->length < 1023ULL) ? (size_t)args->length : 1023u;
    memor.cpy(&(MemoriaCfg){.dst = out, .src = args->text, .bytes = bytes});
    out[bytes] = '\0';
}

// whether the text of the view holds `line`
static int view_holds(const char *line)
{
    char text[1024] = {0};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_check.key, .each = text_copied, .context = text);
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = line, .cap = sizeof(text)});
    return cellul.has(&(CatenaFinitaCfg){
        .src = text, .cap = sizeof(text), .other = line, .other_cap = length + 1u, .other_len = length});
}

// one undo of the view, and the step after it. 1 where the text is the game of the check again
static int undone(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    const int taken =
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_check.key, .input = &undo, .err_msg = &err_msg);
    stepped();
    return taken && view_holds(s_game);
}

// the key `name` to the view. 1 where the view took it
static int key_sent(const char *name)
{
    return EMBED_CALL(window_work.key, WorkCfg, .work = &s_check.work, .frame = &s_check.frame, .name = name) ==
           (int)WORK_TAKEN;
}

// the handle of the instance `index` on the frame
static R2dGameEditorHandle handle_read(unsigned int index)
{
    R2dGameEditorHandle handle = {0};
    (void)EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = index, .handle_out = &handle);
    return handle;
}

// the instance `index` selected by a press on its handle
static void selected(unsigned int index)
{
    const R2dGameEditorHandle handle = handle_read(index);
    const WorkCfg press = pointer_at(handle.x, handle.y, 0u);
    (void)window_work.press(&press);
    window_work.released(&press);
    cli_check(shown_read().selected == index, "a press on a handle selects its instance");
}

// the row of the instance `index` selected in the Hierarchy, or the row of the room for R2D_GAME_EDITOR_NONE
static void row_chosen(unsigned int index)
{
    unsigned int at = 0u;
    R2dGameTreeRow row = {0};
    while ((index != R2D_GAME_EDITOR_NONE) &&
           EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) &&
           ((row.kind != R2D_GAME_TREE_INSTANCE) || (row.index != index)))
    {
        at += 1u;
    }
    cli_check(EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = at), "the row takes the selection");
}

// the gizmo of the selection. A gizmo of no tool where none shows
static R2dSceneGizmo gizmo_read(void)
{
    R2dSceneGizmo gizmo = {.tool = R2D_SCENE_TOOLS};
    return EMBED_CALL(r2d_scene_tool.gizmo, R2dSceneToolCfg, .size = R2D_GAMEVIEW_TOOL_AXIS, .gizmo_out = &gizmo)
               ? gizmo
               : (R2dSceneGizmo){.tool = R2D_SCENE_TOOLS};
}

// a press on the control `at` of the two overlays
static void control_pressed(unsigned int at)
{
    WorkCfg laid = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    R2dGameEditorShown shown;
    // the Scene covers the whole body of the middle, and thus the frame begins at the corner of the body
    const Rect place = gameview_laid(&laid, &shown);
    // the sides of a frame are far inside an int
    const Rect panel = {place.x, place.y, (int)shown.width, (int)shown.height};
    Rect rects[R2D_GAMEVIEW_TOOL_CONTROLS];
    EMBED_CALL(gameview_tool.laid, GameviewToolCfg, .work = &laid, .panel = panel, .rects_out = rects);
    const Rect rect = rects[at];
    const WorkCfg press = pointer_at(rect.x + (rect.width / 2) - place.x, rect.y + (rect.height / 2) - place.y, 0u);
    cli_check((rect.width != 0) && (press.index == R2D_GAMEVIEW_TOOLS + at), "a control of the overlays takes a press");
    (void)window_work.press(&press);
    window_work.released(&press);
}

// the pixels of the window for `pixels` pixels of the room
static int room_pixels(int pixels)
{
    // the scale of a frame is a small whole number
    return pixels * (int)shown_read().scale;
}

// The buttons and the keys pick the tools, and the first one is Move
static void picked_checked(void)
{
    cli_check(EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u) == R2D_SCENE_TOOL_MOVE,
              "the Scene begins with the tool Move");
    static const char *const s_keys[R2D_SCENE_TOOLS] = {"Q", "W", "E", "R", "T", "Y"};
    int each = 1;
    for (unsigned int tool = 0u; tool < R2D_SCENE_TOOLS; tool += 1u)
    {
        each =
            each && key_sent(s_keys[tool]) && (EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u) == tool);
    }
    cli_check(each, "the keys Q, W, E, R, T and Y pick the tools in their order");
    each = 1;
    for (unsigned int tool = 0u; tool < R2D_SCENE_TOOLS; tool += 1u)
    {
        control_pressed(tool);
        each = each && (EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u) == tool);
    }
    cli_check(each, "a press on each button picks its tool");
    cli_check(gizmo_read().tool == R2D_SCENE_TOOLS, "with no selection no gizmo shows");
}

// Move goes along an axis or freely, by whole pixels of the room, and with Local along the turn of the instance
static void move_checked(void)
{
    (void)key_sent("W");
    selected(HERO);
    const R2dGameEditorHandle hero = handle_read(HERO);
    const R2dSceneGizmo gizmo = gizmo_read();
    cli_check((gizmo.x == hero.x) && (gizmo.y == hero.y) && (gizmo.across[0] == hero.x + R2D_GAMEVIEW_TOOL_AXIS) &&
                  (gizmo.across[1] == hero.y) && (gizmo.up[0] == hero.x) &&
                  (gizmo.up[1] == hero.y - R2D_GAMEVIEW_TOOL_AXIS) && (gizmo.ring == 0) && (gizmo.boxed == 0),
              "Move has an axis across and an axis up at the instance");
    cli_check(dragged(hero.x + 50, hero.y, hero.x + 50 + room_pixels(5), hero.y + room_pixels(9), 0u) &&
                  view_holds("instance hero 165 90\n") && undone(),
              "a drag of the axis across moves the instance across alone, and one undo takes it back");
    cli_check(dragged(hero.x, hero.y - 50, hero.x + room_pixels(7), hero.y - 50 - room_pixels(4), 0u) &&
                  view_holds("instance hero 160 86\n") && undone(),
              "a drag of the axis up moves the instance up alone");
    cli_check(dragged(hero.x, hero.y, hero.x + room_pixels(3), hero.y + room_pixels(2), 0u) &&
                  view_holds("instance hero 163 92\n") && undone(),
              "a drag of the middle moves the instance freely");
    selected(CRATE);
    const R2dGameEditorHandle crate = handle_read(CRATE);
    cli_check(dragged(crate.x, crate.y - 50, crate.x + room_pixels(6), crate.y - 50 - room_pixels(8), 0u) &&
                  view_holds("instance crate 60 32  image_angle 90 depth 3 image_xscale 2\n") && undone(),
              "with Local the axis across goes up on an instance that turns up, and the rest of the line stays");
    control_pressed(R2D_GAMEVIEW_TOOL_AXES);
    const R2dSceneGizmo global = gizmo_read();
    cli_check((global.across[0] == crate.x + R2D_GAMEVIEW_TOOL_AXIS) && (global.across[1] == crate.y),
              "with Global the axes go along the room");
    control_pressed(R2D_GAMEVIEW_TOOL_AXES);
}

// Rotate turns by the way of the pointer round the gizmo, counterclockwise
static void rotate_checked(void)
{
    (void)key_sent("E");
    selected(HERO);
    const R2dGameEditorHandle hero = handle_read(HERO);
    const int ring = gizmo_read().ring;
    cli_check(ring == R2D_GAMEVIEW_TOOL_AXIS, "Rotate has a ring");
    cli_check(dragged(hero.x + ring, hero.y, hero.x, hero.y - ring, 0u) &&
                  view_holds("instance hero 160 90 image_angle 90\n") && undone(),
              "a drag of a quarter of the ring turns the instance by 90 degrees, and the key goes in at the end");
    selected(CRATE);
    const R2dGameEditorHandle crate = handle_read(CRATE);
    cli_check(dragged(crate.x + ring, crate.y, crate.x, crate.y - ring, 0u) &&
                  view_holds("instance crate 60 40  image_angle 180 depth 3 image_xscale 2\n") && undone(),
              "a turn on the line takes its new value in its place");
    cli_check(dragged(crate.x, crate.y - ring, crate.x + ring, crate.y, 0u) &&
                  view_holds("instance crate 60 40  image_angle 0 depth 3 image_xscale 2\n") && undone(),
              "a drag back turns the other way");
}

// Scale changes the scale of its axis, or both scales from the middle
static void scale_checked(void)
{
    (void)key_sent("R");
    selected(HERO);
    const R2dGameEditorHandle hero = handle_read(HERO);
    const R2dSceneGizmo gizmo = gizmo_read();
    cli_check((gizmo.wider[0] == hero.x + R2D_GAMEVIEW_TOOL_AXIS) && (gizmo.across[0] == hero.x),
              "Scale has its own axes");
    cli_check(dragged(gizmo.wider[0], gizmo.wider[1], gizmo.wider[0] + 40, gizmo.wider[1], 0u) &&
                  view_holds("instance hero 160 90 image_xscale 1.5\n") && undone(),
              "a drag by half of the axis across adds half of the scale");
    cli_check(dragged(gizmo.taller[0], gizmo.taller[1], gizmo.taller[0], gizmo.taller[1] - 80, 0u) &&
                  view_holds("instance hero 160 90 image_yscale 4\n") && undone(),
              "a drag of the axis up scales from the value of the object");
    cli_check(dragged(hero.x, hero.y, hero.x + 50, hero.y, 0u) &&
                  view_holds("instance hero 160 90 image_xscale 1.5 image_yscale 3\n") && undone(),
              "a drag of the middle changes both scales");
}

// Each drag writes records of the undo over the cells of the game, and the read after it takes the game again. The
// drags go on past the cells of the persistent tier, and the game stays on show
#define RELOAD_DRAGS 400u
static void reload_checked(void)
{
    (void)key_sent("E");
    selected(HERO);
    const int ring = gizmo_read().ring;
    const R2dGameEditorHandle hero = handle_read(HERO);
    unsigned int framed = 0u;
    for (unsigned int at = 0u; at < RELOAD_DRAGS; at += 1u)
    {
        const int moved = dragged(hero.x + ring, hero.y, hero.x, hero.y - ring, 0u);
        framed += (moved && (shown_read().framed != 0u)) ? 1u : 0u;
    }
    cli_check(framed == RELOAD_DRAGS, "the game stays on show through drags that read it again each time");
    for (unsigned int at = 0u; (at < RELOAD_DRAGS) && !view_holds(s_game); at += 1u)
    {
        (void)undone();
    }
    cli_check(view_holds(s_game), "the undo takes back each of the drags");
}

// Rect moves an edge or a corner of the box, with the other side still. The box of the hero goes from 156, 82 to 164,
// 98
static void rect_checked(void)
{
    (void)key_sent("T");
    selected(HERO);
    const R2dSceneGizmo gizmo = gizmo_read();
    const R2dGameEditorHandle hero = handle_read(HERO);
    cli_check((gizmo.boxed != 0) && (gizmo.corner[0][0] == hero.x - room_pixels(4)) &&
                  (gizmo.corner[0][1] == hero.y - room_pixels(8)) && (gizmo.corner[2][0] == hero.x + room_pixels(4)) &&
                  (gizmo.corner[2][1] == hero.y + room_pixels(8)),
              "Rect has the box of the sprite with the scale of the instance");
    const int right = gizmo.corner[1][0];
    const int top = gizmo.corner[1][1];
    cli_check(dragged(right, hero.y, right + room_pixels(8), hero.y, 0u) &&
                  view_holds("instance hero 164 90 image_xscale 2\n") && undone(),
              "a drag of the right edge by the width doubles the scale, and the left edge stays");
    cli_check(dragged(right, top, right + room_pixels(4), top - room_pixels(4), 0u) &&
                  view_holds("instance hero 162 88 image_xscale 1.5 image_yscale 2.5\n") && undone(),
              "a drag of a corner changes both scales");
    cli_check(dragged(right, top, right + room_pixels(4), top - room_pixels(2), MOD_SHIFT) &&
                  view_holds("instance hero 162 86 image_xscale 1.5 image_yscale 3\n") && undone(),
              "Shift on a corner keeps the shape of the sprite");
    cli_check(dragged(hero.x, hero.y, hero.x + room_pixels(3), hero.y + room_pixels(1), 0u) &&
                  view_holds("instance hero 163 91\n") && undone(),
              "a drag of the inside moves the instance");
    cli_check(dragged(right + 12, top - 12, right + 12 + room_pixels(9), top + room_pixels(9), 0u) &&
                  view_holds("instance hero 160 90 image_angle -") && undone(),
              "a drag from just outside a corner turns the instance");
    selected(EMPTY);
    cli_check(gizmo_read().boxed == 0, "an instance with no sprite has no box");
}

// Center puts the gizmo at the middle of the sprite, and a turn then goes round that middle
static void center_checked(void)
{
    (void)key_sent("Y");
    selected(HERO);
    const R2dSceneGizmo whole = gizmo_read();
    cli_check((whole.ring != 0) && (whole.across[0] != whole.x) && (whole.wider[0] > whole.across[0]) &&
                  (whole.boxed == 0),
              "Transform has the axes, the ring and the squares of the scale");
    control_pressed(R2D_GAMEVIEW_TOOL_AXES);
    cli_check(gizmo_read().wider[0] == gizmo_read().x, "with Global, Transform has no part of Scale");
    control_pressed(R2D_GAMEVIEW_TOOL_AXES);
    const R2dGameEditorHandle hero = handle_read(HERO);
    control_pressed(R2D_GAMEVIEW_TOOL_PLACE);
    const R2dSceneGizmo center = gizmo_read();
    cli_check(EMBED_CALL(r2d_scene_tool.centered, R2dSceneToolCfg, .tool = 0u) && (center.x == hero.x) &&
                  (center.y == hero.y),
              "the middle of the square of the hero is its place");
    selected(FLAG);
    (void)key_sent("E");
    const R2dGameEditorHandle flag = handle_read(FLAG);
    const R2dSceneGizmo aside = gizmo_read();
    cli_check((aside.x == flag.x + room_pixels(4)) && (aside.y == flag.y),
              "with Center the gizmo is at the middle of a square beside its place");
    cli_check(dragged(aside.x + aside.ring, aside.y, aside.x, aside.y - aside.ring, 0u) &&
                  view_holds("instance flag 104 144 name \"far flag\" image_angle 90\n") && undone(),
              "with Center a turn goes round the middle of the square, and the place follows");
    control_pressed(R2D_GAMEVIEW_TOOL_PLACE);
    cli_check(dragged(flag.x + aside.ring, flag.y, flag.x, flag.y - aside.ring, 0u) &&
                  view_holds("instance flag 100 140 name \"far flag\" image_angle 90\n") && undone(),
              "with Pivot a turn keeps the place");
}

// A row whose hand is off shows no gizmo and takes no drag. A game that plays shows the gizmo of the selection
static void barred_checked(void)
{
    (void)key_sent("W");
    selected(HERO);
    const R2dGameEditorHandle hero = handle_read(HERO);
    cli_check(key_sent("L") && (gizmo_read().tool == R2D_SCENE_TOOLS), "a row whose hand is off shows no gizmo");
    (void)dragged(hero.x + 50, hero.y, hero.x + 90, hero.y, 0u);
    cli_check(view_holds(s_game), "and a drag at its axis writes nothing");
    row_chosen(HERO);
    (void)key_sent("L");
    selected(HERO);
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    cli_check((shown_read().playing != 0u) && (gizmo_read().tool == R2D_SCENE_TOOL_MOVE),
              "a game that plays shows the gizmo");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    cli_check(gizmo_read().tool == R2D_SCENE_TOOL_MOVE, "the gizmo stays after the play");
}

// With View a drag of the left button moves the camera, and no gizmo takes the press
static void view_checked(void)
{
    selected(HERO);
    (void)key_sent("Q");
    const R2dGameEditorShown before = shown_read();
    const R2dGameEditorHandle hero = handle_read(HERO);
    cli_check(!dragged(hero.x, hero.y, hero.x + 30, hero.y + 20, 0u) && view_holds(s_game) &&
                  (shown_read().view.x == before.view.x + 30) && (shown_read().view.y == before.view.y + 20),
              "with View a drag moves the camera and writes nothing");
    (void)key_sent("W");
}

// The room of the persistent tier taken whole, in cells from 64 MiB down to 4 KiB. The game that opens then has no cell
// and is off show. After the cells go back, the next step reads the game again with no change of its text
#define ROOM_CELLS 128u
static void room_checked(void)
{
    static unsigned char *s_cells[ROOM_CELLS];
    unsigned int taken = 0u;
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    for (size_t bytes = (size_t)64u << 20u; (bytes >= 4096u) && (taken < ROOM_CELLS);)
    {
        s_cells[taken] = g_platform_guard->persistent_buf_alloc(bytes, g_checks_owner);
        bytes = (s_cells[taken] == NULL) ? (bytes / 2u) : bytes;
        taken += (s_cells[taken] == NULL) ? 0u : 1u;
    }
    const R2dGameEditorCfg view = {.key = s_check.key, .path = s_check.path};
    (void)r2d_game_editor.opened(&view);
    (void)r2d_game_editor.step(&view);
    const R2dGameEditorShown refused = shown_read();
    cli_check((refused.framed == 0u) && (refused.refusal_length != 0u), "a game with no cell is a refusal");
    for (unsigned int at = 0u; at < taken; at += 1u)
    {
        g_platform_guard->buf_release(s_cells[at], g_checks_owner);
    }
    cli_check(r2d_game_editor.step(&view) != 0, "the step after the cells come back is a change");
    const R2dGameEditorShown shown = shown_read();
    cli_check((shown.framed != 0u) && (shown.refusal_length == 0u), "the game is on show again");
    cli_check(r2d_game_editor.step(&view) == 0, "the step after that changes nothing");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    // the catalog read first, as main.c reads it
    if (!EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &why) ||
        !EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    s_check.palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_check.frame, .width = 1440u, .height = 920u,
               .scale = 100);
    cli_check_folder("game_tool_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/tools.game", s_game);
    file_written("room/dot.skeleton", s_skeleton);
    file_written("room/side.skeleton", s_side);
    const int place = view_file_open(s_root, "room/tools.game", 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = s_check.key}),
              "the view of the game opens");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/tools.game",
               .joined = s_check.path);
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path),
              "the editor opens and reads the game");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = r2d_gameview_work_table(),
               .frame = &s_check.frame);
    picked_checked();
    move_checked();
    rotate_checked();
    scale_checked();
    reload_checked();
    rect_checked();
    center_checked();
    barred_checked();
    view_checked();
    room_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
