// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_live_test.c: the Scene of r2d while the game plays, on a tree of its own. The handles, the gizmo, the bodies and
// the Inspector follow the instances of the world. A drag of a gizmo and an edit of a row move the instance in the
// world, and the text of the game stays. The end of the play puts each instance back. In the Game, a handle also goes
// with a view of another size
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/input_event.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_live.h"
#include "../../../../../ui/r2d/game/game_tool.h"
#include "../../../../../ui/r2d/game/game_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
#include "../../../../../ui/r2d/view/gameview_tool.h"
#include "../../../../../ui/r2d/view/viewpanels.h"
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

// The room and its view. The bomb leaves the world at its second step, and thus the rows of the world after it move up.
// The hero goes 2 pixels across at each step and has a mask. The crate stands still. The key B gives the view another
// size, which is not in the shape of the first one
static const char s_game[] = "game live\n"
                             "view 320 180\n"
                             "atlas dot dot.skeleton\n"
                             "light sun global\n"
                             "object bomb\n"
                             "variable bomb age 0\n"
                             "object hero sprite_index dot.dot.move hspeed 2\n"
                             "object crate sprite_index dot.dot.move\n"
                             "step.bomb self.age.add(1)\n"
                             "step.bomb self.age.equal(2) self.destroy\n"
                             "key.B.pressed view.size.set(px 240 120)\n"
                             "instance bomb 40 40\n"
                             "instance hero 100 90\n"
                             "instance crate 200 90 depth 3\n";

// the instances of the game, in their order
#define BOMB 0u
#define HERO 1u
#define CRATE 2u

// the rows of an instance in the Inspector that the check reads
#define ROW_X 1u
#define ROW_DEPTH 3u
#define ROW_VISIBLE 4u
#define ROW_ACTIVE 10u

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

// the event of the pointer at `x`, `y` of the frame with the modifiers `mods`
static WorkCfg pointer_at(int x, int y, unsigned int mods)
{
    R2dGameEditorShown shown;
    const WorkCfg laid = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    const Rect place = gameview_laid(&laid, &shown);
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

// the step of the editor, which reads a changed text
static void stepped(void)
{
    (void)EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path);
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

// the key `name` to the view. 1 where the view took it
static int key_sent(const char *name)
{
    return EMBED_CALL(window_work.key, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                      .glyphs = &s_check.glyphs, .name = name) == (int)WORK_TAKEN;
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

// the gizmo of the selection. A gizmo of no tool where none shows
static R2dSceneGizmo gizmo_read(void)
{
    R2dSceneGizmo gizmo = {.tool = R2D_SCENE_TOOLS};
    return EMBED_CALL(r2d_scene_tool.gizmo, R2dSceneToolCfg, .size = R2D_GAMEVIEW_TOOL_AXIS, .gizmo_out = &gizmo)
               ? gizmo
               : (R2dSceneGizmo){.tool = R2D_SCENE_TOOLS};
}

// the pixels of the window for `pixels` pixels of the room
static int room_pixels(int pixels)
{
    // the scale of a frame is a small whole number
    return pixels * (int)shown_read().scale;
}

// the time of a wait in the play, and the most waits of the check
#define WAIT_MS 4ULL
#define WAITS 200u

// `count` steps of the world, each by the button Step. 1 where the world took each of them
static int world_steps(unsigned int count)
{
    unsigned int moved = 0u;
    for (unsigned int step = 0u; step < count; step += 1u)
    {
        EMBED_CALL(r2d_game_play.stepped, R2dGameEditorCfg, .key = s_check.key);
        unsigned int took = 0u;
        for (unsigned int wait = 0u; (wait < WAITS) && (took == 0u); wait += 1u)
        {
            platform_paused(WAIT_MS);
            took =
                EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path) ? 1u : 0u;
        }
        moved += took;
        (void)shown_read();
    }
    return moved == count;
}

// 1 where `one` and `other` lie `most` apart at most
static int near(int one, int other, int most)
{
    return (one - other <= most) && (other - one <= most);
}

// the row `at` of the Inspector
static R2dGameEditorRow row_read(unsigned int at)
{
    R2dGameEditorRow row = {0};
    (void)EMBED_CALL(r2d_game_editor.inspected, R2dGameEditorCfg, .index = at, .row_out = &row);
    return row;
}

// whether the row `at` of the Inspector has the value `value`
static int row_is(unsigned int at, const char *value)
{
    const R2dGameEditorRow row = row_read(at);
    return cellul.eq(&(CatenaFinitaCfg){.src = row.value, .other = value, .cap = R2D_GAME_EDITOR_VALUE_BYTES}) != 0;
}

// the row `at` of the Inspector pressed, its value taken out and `value` typed, then Enter. The answer of the key
static int row_typed(unsigned int at, const char *value)
{
    cli_check(EMBED_CALL(r2d_game_editor.row_pressed, R2dGameEditorCfg, .index = at), "a row takes a press");
    for (unsigned int byte = 0u; byte < 16u; byte += 1u)
    {
        (void)EMBED_CALL(r2d_game_editor.keyed, R2dGameEditorCfg, .key = s_check.key, .name = "Backspace");
    }
    (void)EMBED_CALL(r2d_game_editor.typed, R2dGameEditorCfg, .text = value,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = 32u}));
    return EMBED_CALL(r2d_game_editor.keyed, R2dGameEditorCfg, .key = s_check.key, .name = "Enter");
}

// 1 where a box of a mask has its middle at `x`, `y` of the frame, inside `most` pixels
static int boxed(int x, int y, int most)
{
    int found = 0;
    const unsigned int bodies = shown_read().bodies;
    for (unsigned int index = 0u; index < bodies; index += 1u)
    {
        R2dGameEditorBody body = {0};
        (void)EMBED_CALL(r2d_game_editor.body, R2dGameEditorCfg, .index = index, .body_out = &body);
        found = found || ((body.kind == R2D_GAME_EDITOR_BOX) && near((body.x0 + body.x1) / 2, x, most) &&
                          near((body.y0 + body.y1) / 2, y, most));
    }
    return found;
}

// the pixel of the frame at `x`, `y`, which lies inside the frame
static Color pixel_read(int x, int y)
{
    Color color = 0u;
    (void)r2d_game_editor_row(
        &(WindowImageRowCfg){.x = (unsigned int)x, .y = (unsigned int)y, .width = 1u, .out = &color});
    return color;
}

// The handles, the bodies and the Inspector while the world moves
static void followed_checked(void)
{
    selected(HERO);
    const R2dGameEditorHandle start = handle_read(HERO);
    const R2dGameEditorHandle still = handle_read(CRATE);
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    cli_check(world_steps(5u), "the world takes five steps");
    const R2dGameEditorHandle now = handle_read(HERO);
    // five steps of 2 pixels, less the part of the last step that the frame does not show yet
    cli_check((now.x > start.x + room_pixels(7)) && (now.x <= start.x + room_pixels(10)) && (now.y == start.y),
              "the handle goes with its instance");
    cli_check((gizmo_read().tool != R2D_SCENE_TOOLS) && near(gizmo_read().x, now.x, 1),
              "the gizmo of the selection goes with it");
    cli_check(boxed(now.x, now.y, room_pixels(1)) && !boxed(start.x, start.y, room_pixels(1)),
              "the box of its mask goes with it");
    cli_check((handle_read(CRATE).x == still.x) && boxed(still.x, still.y, room_pixels(1)),
              "an instance that stands keeps its handle and its box");
    cli_check(row_is(ROW_X, "110") && row_is(ROW_DEPTH, "0") && row_is(ROW_VISIBLE, "true"),
              "the Inspector shows the values of the world");
    cli_check(view_holds("instance hero 100 90\n"), "the text of the game stays");
}

// A drag of the gizmo and an edit of a row while the game plays
static void written_checked(void)
{
    (void)key_sent("W");
    const R2dGameEditorHandle hero = handle_read(HERO);
    cli_check(dragged(hero.x, hero.y, hero.x + room_pixels(30), hero.y + room_pixels(20), 0u) &&
                  near(handle_read(HERO).x, hero.x + room_pixels(30), room_pixels(1)) &&
                  near(handle_read(HERO).y, hero.y + room_pixels(20), room_pixels(1)),
              "a drag of the gizmo moves the instance of the world");
    const R2dGameEditorHandle moved = handle_read(HERO);
    (void)shown_read();
    cli_check(boxed(moved.x, moved.y, room_pixels(1)) && (pixel_read(moved.x + 6, moved.y + 6) == 0xffff0000u),
              "the next frame shows it there with its box");
    cli_check(view_holds(s_game) && (shown_read().playing != 0u), "the drag writes no text, and the play goes on");
    cli_check((row_typed(ROW_X, "60") == R2D_GAME_EDITOR_WRITTEN) && row_is(ROW_X, "60") && view_holds(s_game),
              "an edit of a row goes to the world and not to the text");
    (void)shown_read();
    cli_check(near(handle_read(HERO).x, handle_read(CRATE).x - room_pixels(140), 1), "the handle is at the new place");
    cli_check(world_steps(1u) && row_is(ROW_X, "62"), "the instance goes on from there");
    (void)row_typed(ROW_X, "wide");
    cli_check((shown_read().field_refusal != NULL) && (shown_read().editing == ROW_X),
              "a word that is no number does not go in, and the edit stays open");
    (void)EMBED_CALL(r2d_game_editor.keyed, R2dGameEditorCfg, .key = s_check.key, .name = "Escape");
    (void)row_typed(ROW_VISIBLE, "false");
    (void)shown_read();
    const R2dGameEditorHandle dark = handle_read(HERO);
    cli_check(row_is(ROW_VISIBLE, "false") && (pixel_read(dark.x + 6, dark.y + 6) != 0xffff0000u),
              "an instance that is not visible does not draw");
    (void)row_typed(ROW_VISIBLE, "true");
    (void)row_typed(ROW_ACTIVE, "false");
    // the handle goes to the place of the last step, and then it stands
    cli_check(world_steps(1u), "the world takes a step");
    (void)shown_read();
    const R2dGameEditorHandle off = handle_read(HERO);
    cli_check(row_is(ROW_ACTIVE, "false") && (pixel_read(off.x + 6, off.y + 6) != 0xffff0000u) &&
                  !boxed(off.x, off.y, room_pixels(1)) && world_steps(3u) && (handle_read(HERO).x == off.x),
              "an instance that is not active does not draw, and it has no box and no motion");
    (void)row_typed(ROW_ACTIVE, "true");
    cli_check(row_is(ROW_ACTIVE, "true") && world_steps(2u) && (handle_read(HERO).x > off.x),
              "the instance goes on as the Inspector makes it active");
}

// the row of the instance `index` in the Hierarchy
static unsigned int row_of(unsigned int index)
{
    unsigned int at = 0u;
    R2dGameTreeRow row = {0};
    while (EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) &&
           ((row.kind != R2D_GAME_TREE_INSTANCE) || (row.index != index)))
    {
        at += 1u;
    }
    return at;
}

// The bomb is no more in the world, and the rows of the world after it moved up
static void gone_checked(void)
{
    const R2dGameEditorHandle bomb = handle_read(BOMB);
    cli_check(bomb.hidden == 1u, "an instance that left the world has no handle on show");
    cli_check(EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = row_of(BOMB)) &&
                  (gizmo_read().tool == R2D_SCENE_TOOLS) && row_is(ROW_X, "") && (row_read(ROW_X).refused == 1u),
              "its row in the Hierarchy gives no gizmo and no value");
    selected(CRATE);
    cli_check(row_is(ROW_X, "200") && row_is(ROW_DEPTH, "3"), "the instance after it keeps its own values");
    cli_check(EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = "lock-view-to-selected") == 1,
              "the command locks the view");
    const R2dGameEditorShown shown = shown_read();
    // the width of a frame is far inside an int
    cli_check(near(handle_read(CRATE).x, (int)shown.width / 2, 2), "the camera follows it and not the instance before");
}

// The end of the play puts each instance back at its line of the text
static void ended_checked(void)
{
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    // the camera is close to the crate, and the hero is outside the Scene
    cli_check(EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = row_of(HERO)) &&
                  (EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = "frame-selected") == 1),
              "the camera goes to the hero");
    const R2dGameEditorShown shown = shown_read();
    selected(HERO);
    cli_check((shown.playing == 0u) && (handle_read(BOMB).hidden == 0u) && row_is(ROW_X, "100") &&
                  (handle_read(CRATE).x - handle_read(HERO).x == room_pixels(100)) && view_holds(s_game),
              "after the play each instance is back at its place");
    const R2dGameEditorHandle hero = handle_read(HERO);
    cli_check(dragged(hero.x, hero.y, hero.x + room_pixels(10), hero.y, 0u) && view_holds("instance hero 110 90\n"),
              "and a drag writes the text again");
}

// The Game while a rule gives the view another size. The frame shows three quarters of the room across and two thirds
// of it down, and each handle stands on its instance
static void zoomed_checked(void)
{
    cli_check(EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = "r2d-game") == 1, "the Game shows");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    (void)shown_read();
    cli_check((handle_read(CRATE).x == room_pixels(200)) && (handle_read(CRATE).y == room_pixels(90)),
              "a handle of the Game is at its place in the view");
    EMBED_CALL(r2d_game_play.given, R2dGameEditorCfg, .input = &(Input){.type = INPUT_KEY_PRESSED, .name = "B"});
    cli_check(world_steps(3u), "the world takes three steps");
    const R2dGameEditorHandle crate = handle_read(CRATE);
    cli_check((crate.x == ((room_pixels(200) * 4) / 3)) && (crate.y == ((room_pixels(90) * 3) / 2)),
              "a handle goes with the size of the view");
    cli_check((pixel_read(crate.x + 6, crate.y + 6) == 0xffff0000u) &&
                  (pixel_read(room_pixels(200), room_pixels(90)) != 0xffff0000u),
              "and the frame shows its instance there");
    cli_check(EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = "r2d-scene") == 1, "the Scene shows");
    const R2dGameEditorShown scene = shown_read();
    cli_check((scene.view.width == room_pixels(320)) && (scene.view.height == room_pixels(180)) &&
                  (scene.visible.width == room_pixels(240)) && (scene.visible.height == room_pixels(120)) &&
                  (scene.view.x == scene.visible.x) && (scene.view.y == scene.visible.y),
              "the Scene shows the Reference Resolution of the game and the area of the view beside it");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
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
    cli_check_folder("game_live_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/live.game", s_game);
    file_written("room/dot.skeleton", s_skeleton);
    const int place = view_file_open(s_root, "room/live.game", 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = s_check.key}),
              "the view of the game opens");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/live.game",
               .joined = s_check.path);
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path),
              "the editor opens and reads the game");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = &r2d_gameview_table, .frame = &s_check.frame);
    followed_checked();
    written_checked();
    gone_checked();
    ended_checked();
    zoomed_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
