// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_options_test.c: the View Options of the Scene of r2d, on a tree of its own. The light of the Scene goes off and
// on, and the game keeps its lights. The switch of the eyes shows what they hide, with their count. The gizmos go off
// together or by their kind, and one that does not show takes no press. The button of an isolation ends it.
//
// The state of the Scene goes out as a text. The editor of the same game takes it back after a close
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/icons.h"
#include "../../../../../includes/window/input_event.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_options.h"
#include "../../../../../ui/r2d/game/game_snap.h"
#include "../../../../../ui/r2d/game/game_state.h"
#include "../../../../../ui/r2d/game/game_tool.h"
#include "../../../../../ui/r2d/game/game_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
#include "../../../../../ui/r2d/view/gameview_options.h"
#include "../../../../../ui/r2d/view/gameview_tool.h"
#include "../cli/cli_check.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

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

// A room whose one light gives half of each color. The hero is at the middle, and it carries a light at its right. The
// crate is at the left of it, and its skeleton gives it a box of the collisions
#define HERO_X 160
#define HERO_Y 90
#define CRATE_X 60
static const char s_game[] = "game options\n"
                             "view 320 180\n"
                             "atlas dot dot.skeleton\n"
                             "atlas box box.skeleton\n"
                             "light sun global color ffffff intensity 0.5\n"
                             "light lamp spot color ffffff outer_radius 4 intensity 0.1\n"
                             "object hero sprite_index dot.dot.move light lamp light_x 40\n"
                             "object crate sprite_index box.box.move\n"
                             "instance hero 160 90\n"
                             "instance crate 60 90\n";

// the instances of the game, in their order
#define HERO 0u
#define CRATE 1u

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

// the same square, with a box of the collisions that goes 8 units each way from its root
static const char s_boxed[] = "skeleton box\n"
                              "x -8\n"
                              "y -8\n"
                              "size 16 16\n"
                              "fps 2\n"
                              "bone root\n"
                              "slot root.box attachment bounds\n"
                              "slot root.body attachment square\n"
                              "skin default\n"
                              "attachment root.box.bounds boundingbox\n"
                              "vertices -8 -8 8 -8 8 8 -8 8\n"
                              "end\n"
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

// the icons of the overlays
static Icons s_icons;

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the place of the frame in the window, with the editor into `shown`
static Rect frame_place(R2dGameEditorShown *shown)
{
    const WorkCfg laid = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    return gameview_laid(&laid, shown);
}

// what the editor shows for the middle of the view, which also puts the camera to work
static R2dGameEditorShown shown_read(void)
{
    R2dGameEditorShown shown;
    (void)frame_place(&shown);
    return shown;
}

// the event of the pointer at `x`, `y` of the window
static WorkCfg pointer_at(int x, int y)
{
    WorkCfg event = {
        .work = &s_check.work, .frame = &s_check.frame, .glyphs = &s_check.glyphs, .x = x, .y = y, .clicks = 1u};
    event.index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
                             .glyphs = &s_check.glyphs, .x = x, .y = y);
    return event;
}

// the step of the editor, which reads a changed text and draws what an input changed
static void stepped(void)
{
    (void)EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path);
}

// the rectangle of the control `at` of View Options in the window
static Rect control_rect(unsigned int at)
{
    const WorkCfg laid = {.frame = &s_check.frame, .rect = s_check.frame.editor, .glyphs = &s_check.glyphs};
    R2dGameEditorShown shown;
    const Rect place = frame_place(&shown);
    Rect rects[R2D_GAMEVIEW_OPTIONS_CONTROLS];
    // the Scene covers the whole body of the middle, and the sides of a frame are far inside an int
    EMBED_CALL(gameview_options.laid, GameviewOptionsCfg, .work = &laid,
               .panel = {place.x, place.y, (int)shown.width, (int)shown.height}, .rects_out = rects);
    return rects[at];
}

// a press on the control `at` of View Options, and the step after it
static void control_pressed(unsigned int at)
{
    const Rect rect = control_rect(at);
    const WorkCfg press = pointer_at(rect.x + (rect.width / 2), rect.y + (rect.height / 2));
    cli_check((rect.width != 0) && (press.index == R2D_GAMEVIEW_OPTIONS + at),
              "a control of View Options takes a press");
    (void)window_work.press(&press);
    window_work.released(&press);
    stepped();
}

// the raster cleared and the view drawn over it
static void drawn(void)
{
    memor.set(&(MemoriaCfg){.dst = s_check.raster.pixels,
                            .val = 0,
                            .bytes = (embed_word)s_check.raster.width * s_check.raster.height * sizeof(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
               .raster = &s_check.raster, .glyphs = &s_check.glyphs, .icons = &s_icons, .palette = s_check.palette);
}

// the pixel of the window at `across`, `down` pixels of it from the place `x`, `y` of the room, after a draw
static Color pixel_at(int x, int y, int across, int down)
{
    drawn();
    R2dGameEditorShown shown;
    const Rect place = frame_place(&shown);
    // the scale of a frame is a small whole number
    const int scale = (int)shown.scale;
    const int column = place.x + shown.view.x + (x * scale) + across;
    const int row = place.y + shown.view.y + (y * scale) + down;
    // the places of the check are inside the raster, and thus not negative
    return s_check.raster.pixels[((unsigned int)row * s_check.raster.width) + (unsigned int)column];
}

// the red of the sprite of the crate, off the square of its handle and off the lines of the grid
static unsigned int crate_red(void)
{
    return (pixel_at(CRATE_X, HERO_Y, 9, 9) >> 16u) & 0xffu;
}

// 1 where the square of a handle at `x`, `y` of the room has its top left corner, `side` pixels wide
static int squared(int x, int y, int side)
{
    const Color color = pixel_at(x, y, -(side / 2), -(side / 2));
    return (color == s_check.palette->link) || (color == s_check.palette->signal);
}

// the light of the Scene off and on again
static void lit_checked(void)
{
    const unsigned int lit = crate_red();
    cli_check((lit > 100u) && (lit < 160u), "the light of the room gives half of the red");
    control_pressed(R2D_GAMEVIEW_OPTIONS_LIT);
    cli_check(crate_red() == 255u, "with the light of the Scene off a sprite has its own colors");
    control_pressed(R2D_GAMEVIEW_OPTIONS_LIT);
    cli_check(crate_red() == lit, "the light goes on again");
}

// the switch of the eyes
static void eyes_checked(void)
{
    R2dGameTreeRow row = {0};
    unsigned int at = 0u;
    while (EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) &&
           ((row.kind != R2D_GAME_TREE_INSTANCE) || (row.index != CRATE)))
    {
        at += 1u;
    }
    EMBED_CALL(r2d_scene_visibility.eyed, R2dGameEditorCfg, .index = at, .every = 1);
    stepped();
    cli_check(crate_red() < 100u, "the eye hides the crate");
    control_pressed(R2D_GAMEVIEW_OPTIONS_EYES);
    cli_check(crate_red() > 100u, "the switch of the eyes shows it");
    control_pressed(R2D_GAMEVIEW_OPTIONS_EYES);
    cli_check(crate_red() < 100u, "and hides it again");
    EMBED_CALL(r2d_scene_visibility.eyed, R2dGameEditorCfg, .index = at, .every = 1);
    stepped();
}

// the gizmos off together, and then the kinds of the panel
static void gizmos_checked(void)
{
    cli_check(squared(CRATE_X, HERO_Y, R2D_GAME_EDITOR_GRIP) && squared(HERO_X + 40, HERO_Y, R2D_GAME_EDITOR_GRIP / 2),
              "the handles and the place of a light show at first");
    control_pressed(R2D_GAMEVIEW_OPTIONS_GIZMOS);
    cli_check(!squared(CRATE_X, HERO_Y, R2D_GAME_EDITOR_GRIP) &&
                  !squared(HERO_X + 40, HERO_Y, R2D_GAME_EDITOR_GRIP / 2),
              "with the gizmos off none of them shows");
    control_pressed(R2D_GAMEVIEW_OPTIONS_GIZMOS);
    cli_check(control_rect(R2D_GAMEVIEW_OPTIONS_KINDS).width == 0, "the panel is closed at first");
    control_pressed(R2D_GAMEVIEW_OPTIONS_OPEN);
    // the kinds of the panel are in the order of the options
    control_pressed(R2D_GAMEVIEW_OPTIONS_KINDS + (R2D_OPTION_LIGHTS - R2D_OPTION_INSTANCES));
    cli_check(squared(CRATE_X, HERO_Y, R2D_GAME_EDITOR_GRIP) && !squared(HERO_X + 40, HERO_Y, R2D_GAME_EDITOR_GRIP / 2),
              "a kind goes off alone");
    control_pressed(R2D_GAMEVIEW_OPTIONS_KINDS + (R2D_OPTION_LIGHTS - R2D_OPTION_INSTANCES));
    control_pressed(R2D_GAMEVIEW_OPTIONS_KINDS);
    cli_check(!squared(CRATE_X, HERO_Y, R2D_GAME_EDITOR_GRIP) && squared(HERO_X + 40, HERO_Y, R2D_GAME_EDITOR_GRIP / 2),
              "and so does another");
    control_pressed(R2D_GAMEVIEW_OPTIONS_KINDS);
    // the box of the collisions of the crate goes 8 pixels each way from its place
    const Color boxed = pixel_at(CRATE_X + 8, HERO_Y, 0, 0);
    control_pressed(R2D_GAMEVIEW_OPTIONS_KINDS + (R2D_OPTION_COLLIDERS - R2D_OPTION_INSTANCES));
    cli_check((boxed == s_check.palette->note) && (pixel_at(CRATE_X + 8, HERO_Y, 0, 0) != boxed),
              "the box of the collisions goes off with its kind");
    control_pressed(R2D_GAMEVIEW_OPTIONS_KINDS + (R2D_OPTION_COLLIDERS - R2D_OPTION_INSTANCES));
    control_pressed(R2D_GAMEVIEW_OPTIONS_OPEN);
}

// A drag of `across` pixels from the axis of Move of the hero. 1 where it changed the text
static int axis_dragged(int across)
{
    R2dGameEditorShown shown;
    const Rect place = frame_place(&shown);
    R2dGameEditorHandle handle = {0};
    (void)EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = HERO, .handle_out = &handle);
    const int x = place.x + handle.x + (R2D_GAMEVIEW_TOOL_AXIS / 2);
    const WorkCfg press = pointer_at(x, place.y + handle.y);
    (void)window_work.press(&press);
    const WorkCfg move = pointer_at(x + across, place.y + handle.y);
    const int edited = window_work.moved(&move) == WORK_EDITED;
    window_work.released(&move);
    stepped();
    return edited;
}

// a gizmo that does not show takes no press
static void press_checked(void)
{
    R2dGameEditorShown shown;
    const Rect place = frame_place(&shown);
    R2dGameEditorHandle handle = {0};
    (void)EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = HERO, .handle_out = &handle);
    const WorkCfg press = pointer_at(place.x + handle.x, place.y + handle.y);
    (void)window_work.press(&press);
    window_work.released(&press);
    (void)frame_place(&shown);
    cli_check(shown.selected == HERO, "a press on a handle selects its instance");
    control_pressed(R2D_GAMEVIEW_OPTIONS_GIZMOS);
    cli_check(!axis_dragged(60), "a drag where the axis of a tool stood moves nothing with the gizmos off");
    control_pressed(R2D_GAMEVIEW_OPTIONS_GIZMOS);
    (void)window_work.press(&press);
    window_work.released(&press);
    cli_check(axis_dragged(60), "the axis moves the instance again");
}

// the button that ends an isolation, which shows while one runs
static void isolated_checked(void)
{
    cli_check(control_rect(R2D_GAMEVIEW_OPTIONS_EXIT).width == 0, "with no isolation its button does not show");
    EMBED_CALL(r2d_scene_visibility.isolated, R2dGameEditorCfg, .key = NULL);
    stepped();
    cli_check(crate_red() < 100u, "the isolation of the hero hides the crate");
    control_pressed(R2D_GAMEVIEW_OPTIONS_EXIT);
    cli_check((crate_red() > 100u) && (control_rect(R2D_GAMEVIEW_OPTIONS_EXIT).width == 0),
              "its button ends it, and then goes");
}

// the state of the Scene into the `capacity` bytes at `out`. Its bytes, or 0 where the editor shows no game
static unsigned int state_written(char *out, size_t capacity)
{
    VerbaLinea line = mmgr_line_over(out, capacity);
    const int written = EMBED_CALL(r2d_scene_state.written, R2dSceneStateCfg, .out = &line);
    // the text of the check is a few hundred bytes
    return written ? (unsigned int)mmgr_line_finish(&line) : 0u;
}

// whether the `length` bytes at `text` are those of `other`
static int state_same(const char *text, unsigned int length, const char *other, unsigned int other_length)
{
    return (length == other_length) &&
           (memor.cmp(&(MemoriaCfg){.src = text, .other = other, .bytes = (embed_word)length}) == 0);
}

// The state changed in each of its parts, then put back after a close and an open
static void state_checked(void)
{
    static char s_first[4096];
    static char s_changed[4096];
    static char s_again[4096];
    const unsigned int first = state_written(s_first, sizeof(s_first));
    cli_check((first != 0u) && (first < EMBED_CALL(r2d_scene_state.room, R2dSceneStateCfg, .length = 0u)),
              "the state of the Scene is a text inside its room");
    EMBED_CALL(r2d_scene_tool.used, R2dSceneToolCfg, .tool = R2D_SCENE_TOOL_SCALE);
    EMBED_CALL(r2d_scene_tool.globalizing, R2dSceneToolCfg, .tool = 0u);
    EMBED_CALL(r2d_game_camera.panned, R2dGameEditorCfg, .x = 48, .y = -32);
    EMBED_CALL(r2d_scene_snap.switched, R2dSceneSnapCfg, .at = R2D_SNAP_GRIDDED);
    EMBED_CALL(r2d_scene_snap.valued, R2dSceneSnapCfg, .at = R2D_SNAP_ANGLE, .value = 22.5);
    EMBED_CALL(r2d_scene_options.switched, R2dSceneOptionsCfg, .at = R2D_OPTION_BONES);
    // the row 2 is the hero, with its light under it
    EMBED_CALL(r2d_scene_visibility.eyed, R2dGameEditorCfg, .index = 2u, .every = 1);
    EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = 4u, .every = 1);
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = 2u);
    (void)shown_read();
    stepped();
    const unsigned int changed = state_written(s_changed, sizeof(s_changed));
    cli_check((changed != 0u) && !state_same(s_first, first, s_changed, changed), "each part changes the text");

    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    cli_check((state_written(s_again, sizeof(s_again)) == 0u) &&
                  !EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = s_changed, .length = changed),
              "with no game there is no state");
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) != 0, "the editor opens again");
    stepped();
    (void)shown_read();
    cli_check(EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = s_first, .length = first) &&
                  EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = s_changed, .length = changed),
              "the editor takes a state");
    (void)shown_read();
    stepped();
    cli_check(state_same(s_changed, changed, s_again, state_written(s_again, sizeof(s_again))),
              "the state comes back whole, with the eye, the hand and the arrow of its rows");
    R2dGameTreeRow row = {0};
    (void)EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = 2u, .row_out = &row);
    cli_check((row.kind == R2D_GAME_TREE_INSTANCE) && (row.index == HERO) && (row.hidden == 1u) && (row.closed == 1u) &&
                  (EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u) == R2D_SCENE_TOOL_SCALE),
              "the row and the tool have it");
    static const char s_broken[] = "tool nine\ncamera 1 2\nrow 99 12\nrow 4 x\noptions 1\n\nmoon 1 2 3\n";
    cli_check(EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = s_broken, .length = sizeof(s_broken) - 1u) &&
                  (EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u) == R2D_SCENE_TOOL_SCALE),
              "a line that does not read changes nothing");
    static const char s_few[] = "options 0\n";
    static const char s_many[] = "options 1 0 0 0 0 0 0 0 0 0 0 0\n";
    const int read = EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = s_few, .length = sizeof(s_few) - 1u);
    cli_check(read && !EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_LIT) &&
                  EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_GIZMOS) &&
                  EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_OUTLINE),
              "a line of options with one number changes one option");
    cli_check(EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = s_many, .length = sizeof(s_many) - 1u) &&
                  !EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_LIT) &&
                  EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_GIZMOS),
              "a line with more numbers than the options changes none");
    EMBED_CALL(r2d_scene_options.switched, R2dSceneOptionsCfg, .at = R2D_OPTION_LIT);
}

// the overlay goes under Grid and Snap where the Scene is not wide enough for both
static void narrow_checked(void)
{
    const int wide = control_rect(R2D_GAMEVIEW_OPTIONS_LIT).y;
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_check.frame, .width = 1240u, .height = 920u,
               .scale = 100);
    const Rect rect = control_rect(R2D_GAMEVIEW_OPTIONS_LIT);
    cli_check((rect.width != 0) && (rect.y == (wide + R2D_GAMEVIEW_TOOL_BUTTON + R2D_GAMEVIEW_PAD)),
              "a narrow Scene has View Options one line down");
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
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &s_icons);
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_check.raster, .width = 1840u, .height = 920u),
              "the raster is taken");
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_check.frame, .width = 1840u, .height = 920u,
               .scale = 100);
    cli_check_folder("game_options_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/options.game", s_game);
    file_written("room/dot.skeleton", s_skeleton);
    file_written("room/box.skeleton", s_boxed);
    const int place = view_file_open(s_root, "room/options.game", 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = s_check.key}),
              "the view of the game opens");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/options.game",
               .joined = s_check.path);
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path),
              "the editor opens and reads the game");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = &r2d_gameview_table, .frame = &s_check.frame);
    lit_checked();
    eyes_checked();
    gizmos_checked();
    press_checked();
    isolated_checked();
    narrow_checked();
    state_checked();
    return cli_on_check();
}
