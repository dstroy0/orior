// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_camera_test.c: the camera of the Scene of r2d, on a tree of its own. The camera begins on the view of the game.
// A drag, the wheel and the arrow keys move it, and the handles go with it. Frame Selected puts it on the selection.
// Lock View to Selected follows an instance while the game plays. The Game shows the view of the game at each camera
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/input_event.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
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

// the most waits of WAIT_MS that the check takes for a step of the world, and the steps that it waits for
#define WAITS 400u
#define WAIT_MS 5ULL
#define STEPS 5u

// the most steps of the zoom from its largest share to its largest scale, and more
#define ZOOMS 64

// The room and its view, and the places of the hero and of the crate. The hero moves 2 pixels across in each step
#define ROOM_WIDTH 320
#define ROOM_HEIGHT 180
#define HERO_X 140
#define HERO_Y 90
static const char s_game[] = "game camera\n"
                             "view 320 180\n"
                             "atlas dot dot.skeleton\n"
                             "light sun global\n"
                             "object hero sprite_index dot.dot.move hspeed 2\n"
                             "object crate sprite_index dot.dot.move\n"
                             "instance hero 140 90\n"
                             "instance crate 200 40\n";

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

// what each part of the check reads: the view with its frame and its raster, and the file of the game
typedef struct
{
    Work work;
    WindowFrame frame;
    Raster raster;
    Glyphs glyphs;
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

// the place of the frame of the middle in the window
static Rect place_read(void)
{
    R2dGameEditorShown shown;
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    return gameview_laid(&work, &shown);
}

// the event of the pointer at `x`, `y` of the Scene with the modifiers `mods`
static WorkCfg pointer_at(int x, int y, unsigned int mods)
{
    const Rect place = place_read();
    WorkCfg event = {.work = &s_check.work,
                     .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs,
                     .x = place.x + x,
                     .y = place.y + y,
                     .clicks = 1u,
                     .mods = mods};
    event.index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
                             .glyphs = &s_check.glyphs, .x = event.x, .y = event.y);
    return event;
}

// A drag of the button `button` with `mods` from the place 40, 30 of the Scene, by `x`, `y` pixels. 1 where the press
// moves the camera
static int dragged(unsigned int button, unsigned int mods, int x, int y)
{
    const WorkCfg press = pointer_at(40, 30, mods);
    const WorkCfg move = pointer_at(40 + x, 30 + y, mods);
    const unsigned int answer =
        (button == BUTTON_MIDDLE)
            ? window_work.middle_press(&press)
            : ((button == BUTTON_RIGHT) ? window_work.right_press(&press) : (unsigned int)window_work.press(&press));
    (void)window_work.moved(&move);
    window_work.released(&move);
    return answer != WORK_PASSED;
}

// the wheel turned over the place `x`, `y` of the Scene, toward the room where `rows` is below 0
static void wheeled(int x, int y, int rows)
{
    WorkCfg turn = pointer_at(x, y, 0u);
    turn.rows = rows;
    (void)window_work.wheel(&turn);
}

// the key `name` to the view. 1 where the view took it
static int key_sent(const char *name)
{
    return EMBED_CALL(window_work.key, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                      .glyphs = &s_check.glyphs, .name = name) != 0;
}

// the command `name` of r2d run, as the menu, a key or the door runs it
static int command_run(const char *name)
{
    return EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = name);
}

// the handle of the instance `index` on the frame
static R2dGameEditorHandle handle_read(unsigned int index)
{
    R2dGameEditorHandle handle = {0};
    (void)EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = index, .handle_out = &handle);
    return handle;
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

// the steps of the editor until the world moved STEPS times. 1 where it did
static int world_stepped(void)
{
    unsigned int moved = 0u;
    for (unsigned int wait = 0u; (wait < WAITS) && (moved < STEPS); wait += 1u)
    {
        platform_paused(WAIT_MS);
        moved += EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path) ? 1u : 0u;
    }
    return moved == STEPS;
}

// 1 where `one` and `other` lie `most` apart at most
static int near(int one, int other, int most)
{
    return ((one - other) <= most) && ((other - one) <= most);
}

// The Scene begins on the view of the game, in the middle of the frame. The frame covers the Scene
static void home_checked(void)
{
    const R2dGameEditorShown shown = shown_read();
    const int right = (int)shown.width - (shown.view.x + shown.view.width);
    const int foot = (int)shown.height - (shown.view.y + shown.view.height);
    cli_check((shown.framed != 0u) && (shown.shrink == 1u) && near(shown.view.x, right, 1) &&
                  near(shown.view.y, foot, 1) && (shown.view.width == ROOM_WIDTH * (int)shown.scale) &&
                  (shown.view.width < (int)shown.width),
              "the Scene begins with the view of the game in its middle");
    cli_check((shown.room.x == shown.view.x) && (shown.room.width == shown.view.width) &&
                  (shown.room.height == ROOM_HEIGHT * (int)shown.scale),
              "the room stands at its place on the frame");
}

// each drag that moves the camera, and each one that does not
static void drags_checked(void)
{
    const R2dGameEditorShown first = shown_read();
    const R2dGameEditorHandle hero = handle_read(0u);
    cli_check(dragged(BUTTON_MIDDLE, 0u, 37, -21), "a press of the middle button moves the camera");
    const R2dGameEditorShown moved = shown_read();
    const R2dGameEditorHandle after = handle_read(0u);
    cli_check((moved.view.x == first.view.x + 37) && (moved.view.y == first.view.y - 21) && (after.x == hero.x + 37) &&
                  (after.y == hero.y - 21) && (moved.scale == first.scale),
              "a drag moves the room and its handles with the pointer, pixel for pixel");
    cli_check(dragged(BUTTON_RIGHT, 0u, -30, 40) && dragged(BUTTON_LEFT, MOD_CONTROL | MOD_ALT, -7, -19),
              "the right button moves the camera too, and so does the left one with Control and Alt");
    const R2dGameEditorShown back = shown_read();
    cli_check((back.view.x == first.view.x) && (back.view.y == first.view.y), "the drags add up to no move");
    (void)dragged(BUTTON_LEFT, 0u, 25, 25);
    const R2dGameEditorShown still = shown_read();
    cli_check((still.view.x == first.view.x) && (still.view.y == first.view.y), "the left button alone moves nothing");
    const WorkCfg late = pointer_at(300, 200, 0u);
    (void)window_work.moved(&late);
    cli_check(shown_read().view.x == first.view.x, "the pointer moves nothing after the release");
}

// the wheel and the drag that zoom, with the place under the pointer still
static void zoom_checked(void)
{
    const R2dGameEditorShown first = shown_read();
    const R2dGameEditorHandle hero = handle_read(0u);
    wheeled(hero.x, hero.y, -3);
    const R2dGameEditorShown nearer = shown_read();
    const R2dGameEditorHandle held = handle_read(0u);
    cli_check((nearer.scale == first.scale + 1u) && near(held.x, hero.x, 2) && near(held.y, hero.y, 2),
              "the wheel makes the room one step larger, and the place at the pointer stays");
    const R2dGameEditorHandle crate = handle_read(1u);
    cli_check((crate.x - held.x == 60 * (int)nearer.scale) && (held.y - crate.y == 50 * (int)nearer.scale),
              "each handle stands at its place at the new scale");
    // the press on the handle right after a zoom takes the handle
    const WorkCfg press = pointer_at(crate.x, crate.y, 0u);
    (void)window_work.press(&press);
    window_work.released(&press);
    cli_check(shown_read().selected == 1u, "a press takes the handle at its new place");
    wheeled(hero.x, hero.y, 3);
    const R2dGameEditorShown again = shown_read();
    cli_check((again.scale == first.scale) && near(again.view.x, first.view.x, 2) &&
                  near(again.view.y, first.view.y, 2),
              "the wheel the other way takes the step back");
    cli_check(dragged(BUTTON_RIGHT, MOD_ALT, 64, 0) && (shown_read().scale == first.scale + 2u) &&
                  dragged(BUTTON_RIGHT, MOD_ALT, -64, 0) && (shown_read().scale == first.scale),
              "a drag of the right button with Alt zooms by its pixels");
}

// the zoom below 1 and its two ends
static void ends_checked(void)
{
    const R2dGameEditorShown first = shown_read();
    for (int turn = 0; turn < ZOOMS; turn += 1)
    {
        wheeled((int)first.width / 2, (int)first.height / 2, 1);
        (void)EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path);
    }
    const R2dGameEditorShown far = shown_read();
    // the share is a small number, far inside an int
    const int shrink = (int)far.shrink;
    cli_check((far.framed != 0u) && (far.refusal_length == 0u) && (far.scale == 1u) && (shrink > 1) &&
                  near(far.view.width, ROOM_WIDTH / shrink, 1) && (far.width == first.width),
              "the room gets smaller than its own pixels, on a frame of the same size");
    const R2dGameEditorHandle hero = handle_read(0u);
    cli_check(near(hero.x - far.view.x, HERO_X / shrink, 1) && near(hero.y - far.view.y, HERO_Y / shrink, 1),
              "the handles go with the small room");
    Color row[16];
    // the hero stands inside the frame, and its place is not negative
    const int read = r2d_game_editor_row(
        &(WindowImageRowCfg){.x = (unsigned int)hero.x - 8u, .y = (unsigned int)hero.y, .width = 16u, .out = row});
    unsigned int red = 0u;
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        red += (((row[at] >> 16u) & 0xffu) > 0x40u) && ((row[at] & 0xffu) < 0x20u) ? 1u : 0u;
    }
    cli_check(read && (red > 0u) && (red <= 8u), "the small room still shows the hero, no wider than its share");
    for (int turn = 0; turn < ZOOMS; turn += 1)
    {
        wheeled((int)first.width / 2, (int)first.height / 2, -1);
        (void)EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path);
    }
    const R2dGameEditorShown close = shown_read();
    cli_check((close.framed != 0u) && (close.refusal_length == 0u) && (close.scale > first.scale) &&
                  (close.width == first.width),
              "the zoom stops at the largest scale that the game takes, and the game goes on");
}

// Frame Selected on the hero, on the crate and on the room, and a barred command with no game
static void framed_checked(void)
{
    row_chosen(1u);
    cli_check(!EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = "frame-selected") &&
                  (command_run("frame-selected") == 1),
              "Frame Selected runs");
    const R2dGameEditorShown crate = shown_read();
    const R2dGameEditorHandle at_crate = handle_read(1u);
    const int side = 8 * (int)crate.scale;
    cli_check(near(at_crate.x, (int)crate.width / 2, 2) && near(at_crate.y, (int)crate.height / 2, 2) &&
                  (2 * side <= (int)crate.height),
              "the selected instance stands in the middle, no larger than half of the Scene");
    row_chosen(R2D_GAME_EDITOR_NONE);
    (void)command_run("frame-selected");
    const R2dGameEditorShown room = shown_read();
    cli_check(near(room.room.x + (room.room.width / 2), (int)room.width / 2, 2) &&
                  (2 * room.room.width <= (int)room.width),
              "the row of the room frames the whole room");
}

// the arrow keys, with Shift and without
static void keys_checked(void)
{
    const R2dGameEditorShown first = shown_read();
    cli_check(key_sent("Right") && (shown_read().view.x == first.view.x - 32), "an arrow key moves the camera");
    cli_check(key_sent("Shift+Left") && (shown_read().view.x == first.view.x + 96), "Shift moves it faster");
    cli_check(key_sent("Down") && key_sent("Up") && (shown_read().view.y == first.view.y) && !key_sent("Alt+Up"),
              "each arrow has its way, and Alt with an arrow is another key");
}

// Lock View to Selected on the hero while the game plays, and the ways to let it go
static void lock_checked(void)
{
    row_chosen(0u);
    (void)command_run("lock-view-to-selected");
    const int middle = (int)shown_read().width / 2;
    cli_check(near(handle_read(0u).x, middle, 2), "the command puts the camera on the instance");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    const int start = shown_read().view.x;
    cli_check(world_stepped() && (shown_read().view.x < start), "the camera follows the instance while the game plays");
    (void)dragged(BUTTON_MIDDLE, 0u, 5, 0);
    const int free = shown_read().view.x;
    cli_check(world_stepped() && (shown_read().view.x == free), "a move of the camera lets the instance go");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    (void)EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path);
    (void)shown_read();
}

// the Game shows the view of the game alone, at each camera, and the Scene keeps its camera
static void game_checked(void)
{
    const R2dGameEditorShown scene = shown_read();
    (void)command_run("r2d-game");
    const R2dGameEditorShown game = shown_read();
    cli_check((game.view.x == 0) && (game.view.y == 0) && (game.view.width == (int)game.width) &&
                  (game.width == ROOM_WIDTH * game.scale) && (game.height == ROOM_HEIGHT * game.scale),
              "the Game shows the view of the game");
    const WorkCfg press = pointer_at(4, 4, 0u);
    cli_check((window_work.middle_press(&press) == WORK_PASSED) && !key_sent("Left"),
              "the camera of the Scene takes no press and no key in the Game");
    (void)command_run("r2d-scene");
    const R2dGameEditorShown back = shown_read();
    cli_check((back.view.x == scene.view.x) && (back.view.y == scene.view.y) && (back.scale == scene.scale) &&
                  (back.width == scene.width),
              "the Scene comes back with its camera");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    // the catalog read first, as main.c reads it
    if (!EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &why) ||
        !EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &s_check.glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    s_check.palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_check.frame, .width = 1440u, .height = 920u,
               .scale = 100);
    cli_check_folder("game_camera_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/camera.game", s_game);
    file_written("room/dot.skeleton", s_skeleton);
    const int place = view_file_open(s_root, "room/camera.game", 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = s_check.key}),
              "the view of the game opens");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/camera.game",
               .joined = s_check.path);
    cli_check(EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = "frame-selected") != 0,
              "Frame Selected has nothing to run on with no game");
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path),
              "the editor opens and reads the game");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = &r2d_gameview_table, .frame = &s_check.frame);
    home_checked();
    drags_checked();
    zoom_checked();
    ends_checked();
    framed_checked();
    keys_checked();
    lock_checked();
    game_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
