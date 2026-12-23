// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_batch_test.c: the light batches of the game editor, on a tree of its own. A room of 320 by 180 has a global
// light on each layer, and a hero whose spot lights the instances and the front alone. The spot reaches 20 units about
// the middle of the room. A crate of 8 units inside that reach casts the box of its mask.
//
// The command r2d-batching opens the batches in place of the keys. The far and the near layer are one batch, and the
// instances and the front are the next. The spot parts them. A press on the row of the spot gives its tiles and the
// four sides of the crate. The view draws them over the frame.
//
// The Game shows a drawn view at another size, and the tiles and the edges then stand at their places on its frame.
//
// An edit that takes the layers of the spot out joins the batches. The command again gives the keys back. The strip of
// a game holds the tools of the game editor, and a command of the skeleton editor is no command of a game
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview_bar.h"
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

static char s_root[PATH_MAX_LEN];

#define BATCH_HEAD                                                                                                     \
    "game batches\n"                                                                                                   \
    "view 320 180\n"                                                                                                   \
    "atlas dot dot.skeleton\n"                                                                                         \
    "light sun global color ffffff intensity 0.5\n"
#define BATCH_TAIL                                                                                                     \
    "object hero sprite_index dot.dot.move light lantern\n"                                                            \
    "object crate sprite_index dot.dot.move shadow_caster collider_2d\n"                                               \
    "instance hero 160 90\n"                                                                                           \
    "instance crate 172 100\n"

static const char s_game[] = BATCH_HEAD "light lantern spot layers instances,front outer_radius 20\n" BATCH_TAIL;
static const char s_joined[] = BATCH_HEAD "light lantern spot outer_radius 20\n" BATCH_TAIL;
// The view of the world is 240 by 120 pixels, and it draws at the scale 1. The Game shows it at the size of the first
// view
static const char s_zoomed[] = BATCH_HEAD "light lantern spot layers instances,front outer_radius 20\n"
                                          "grid_snapping upscale_render_texture\n"
                                          "create view.size.set(px 240 120)\n" BATCH_TAIL;

// the skeleton of the hero and of the crate: a red square of eight units round its root, and an animation that holds
// it still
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

// the body of the panel `panel` of the game view
static Rect panel_body(const WindowFrame *frame, unsigned int panel)
{
    const WorkCfg work = {.frame = frame, .rect = frame->editor};
    R2dViewPanels laid;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = &work, .laid_out = &laid, .shows = R2D_GAMEVIEW_PANELS);
    return laid.body[panel];
}

// what the editor shows for the Scene of the view of `frame`
static void shown_read(const WindowFrame *frame, R2dGameEditorShown *shown)
{
    const WorkCfg work = {.frame = frame, .rect = frame->editor};
    (void)gameview_laid(&work, shown);
}

// whether the row `index` has the kind `kind`, the name `key` and a value that begins with `value`
static int row_is(unsigned int index, unsigned int kind, const char *key, const char *value)
{
    R2dGameEditorRow row;
    return EMBED_CALL(r2d_game_editor.inspected, R2dGameEditorCfg, .index = index, .row_out = &row) &&
           (row.kind == kind) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row.key, .other = key, .cap = R2D_GAME_EDITOR_VALUE_BYTES) &&
           EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = row.value, .cap = R2D_GAME_EDITOR_VALUE_BYTES,
                      .other = value);
}

// The tiles along a side of `pixels` pixels that the spot reaches, about `middle` in units of the room, at `scale`. The
// view of the game starts at `start` on the frame. The light has half the scale of the window. A texel
// of it thus reaches 2 pixels, and 3 along a side with one pixel more. The first goes into `first_out`
static int tiles_reached(int middle, int scale, int start, int pixels, int *first_out)
{
    const int side = (int)COMPOSITOR_TILE;
    const int reach = 2 + (pixels % 2);
    const int low = start + ((middle - 20) * scale) - reach;
    const int high = start + ((middle + 20) * scale) + reach;
    const int last = (((high < pixels) ? high : pixels) - 1) / side;
    *first_out = low / side;
    return last - *first_out + 1;
}

// The count of the edges of the selected lamp whose two ends are corners of the crate, at `scale`. The view of the game
// starts at `x`, `y` on the frame
static unsigned int crate_edges(int scale, int x, int y)
{
    const int left = x + (168 * scale);
    const int right = x + (176 * scale);
    const int top = y + (96 * scale);
    const int bottom = y + (104 * scale);
    unsigned int found = 0u;
    R2dGameEditorBody edge;
    for (unsigned int index = 0u;
         EMBED_CALL(r2d_game_editor.edge, R2dGameEditorCfg, .index = index, .body_out = &edge) != 0; index += 1u)
    {
        const int across = ((edge.x0 == left) || (edge.x0 == right)) && ((edge.x1 == left) || (edge.x1 == right));
        const int down = ((edge.y0 == top) || (edge.y0 == bottom)) && ((edge.y1 == top) || (edge.y1 == bottom));
        found += (across && down && (edge.kind == R2D_GAME_EDITOR_EDGE)) ? 1u : 0u;
    }
    return found;
}

// the command `name` of r2d run, as the strip, a key or the door runs it
static int command_run(const char *name)
{
    return EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = name);
}

// The middle of the row `index` of the inspector pressed in the view, as the window presses it
static int row_pressed(Work *work, const WindowFrame *frame, Glyphs *glyphs, unsigned int index)
{
    const int x = panel_body(frame, R2D_PANEL_INSPECTOR).x + (panel_body(frame, R2D_PANEL_INSPECTOR).width / 2);
    // the row of the check is one of the first few, far inside an int
    const int y = panel_body(frame, R2D_PANEL_INSPECTOR).y + R2D_GAMEVIEW_PAD +
                  ((int)R2D_GAMEVIEW_TEXT_SIZE * ((2 * (int)index) + 1));
    const unsigned int hit =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .glyphs = glyphs, .x = x, .y = y);
    return EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .index = hit, .x = x,
                      .y = y, .clicks = 1u);
}

// The whole text of the view `key` replaced by `text`, of a game of nine lines
static int text_replaced(const char *key, const char *text)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u});
    const ViewInput replace = {.type = VIEW_REPLACE,
                               .text = text,
                               .length = length,
                               .from = {0ULL, 0ULL},
                               .to = {9ULL, 0ULL},
                               .drag = VIEW_DRAG_NONE};
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replace, .err_msg = &why);
}

// the rows of the two batches, with the tiles and the edges of the spot at `shown`
static void batches_checked(const R2dGameEditorShown *shown)
{
    cli_check((shown->batching != 0u) && (shown->rows == 5u) && (shown->batch_row == R2D_GAME_EDITOR_NONE) &&
                  (shown->batch_edges == 0u),
              "the batches open with a row for each batch and each lamp of it, and no lamp selected");
    cli_check(row_is(0u, R2D_GAME_EDITOR_ROW_BATCH, "Batch", "0 far near") &&
                  row_is(2u, R2D_GAME_EDITOR_ROW_BATCH, "Batch", "1 instances front"),
              "the layers that the same lamps light are one batch");
    cli_check(row_is(1u, R2D_GAME_EDITOR_ROW_LAMP, "sun", "global, ") &&
                  row_is(3u, R2D_GAME_EDITOR_ROW_LAMP, "sun", "global, "),
              "the global light lights each batch, and parts none");
    cli_check(row_is(4u, R2D_GAME_EDITOR_ROW_PARTS, "lantern", "spot, "),
              "the spot lights the second batch alone, and parts the two");
}

// The light batches of the Game, whose frame is the drawn view at another size. The edges and the tiles of the spot
// stand where the frame shows them
static void zoomed_checked(Work *work, const WindowFrame *frame, Glyphs *glyphs, Raster *raster, const Palette *palette)
{
    cli_check((command_run("r2d-game") == 1) && (command_run("r2d-batching") == 1), "the Game shows the batches");
    R2dGameEditorShown shown;
    shown_read(frame, &shown);
    cli_check(row_pressed(work, frame, glyphs, 4u) == WORK_TAKEN, "the spot of the smaller view takes a press");
    const WorkCfg laid = {.frame = frame, .rect = frame->editor};
    const Rect place = gameview_laid(&laid, &shown);
    // the scale is far inside an int
    const int scale = (int)shown.scale;
    const int left = (168 * scale * 4) / 3;
    const int right = (176 * scale * 4) / 3;
    const int top = (96 * scale * 3) / 2;
    const int bottom = (104 * scale * 3) / 2;
    unsigned int found = 0u;
    R2dGameEditorBody edge;
    for (unsigned int index = 0u;
         EMBED_CALL(r2d_game_editor.edge, R2dGameEditorCfg, .index = index, .body_out = &edge) != 0; index += 1u)
    {
        const int across = ((edge.x0 == left) || (edge.x0 == right)) && ((edge.x1 == left) || (edge.x1 == right));
        const int down = ((edge.y0 == top) || (edge.y0 == bottom)) && ((edge.y1 == top) || (edge.y1 == bottom));
        found += (across && down) ? 1u : 0u;
    }
    cli_check((scale > 1) && (shown.batch_edges == 4u) && (found == 4u),
              "the edges of the spot are the sides of the crate on the frame of the Game");
    cli_check((shown.batch_tiles.x == 2) && (shown.batch_tiles.y == 1) && (shown.batch_tiles.width == 1) &&
                  (shown.batch_tiles.height == 1),
              "the spot reaches one tile of the drawn view");
    const WorkCfg gizmos = {
        .frame = frame, .rect = frame->editor, .index = R2D_GAMEVIEW_BARS + R2D_GAMEVIEW_BAR_GIZMOS};
    cli_check(EMBED_CALL(gameview_bar.pressed, GameviewBarCfg, .work = &gizmos), "the Gizmos of the Game go on");
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster, .glyphs = glyphs,
               .palette = palette);
    // each place of the check is on the frame, inside the raster
    const Color *const grid = &raster->pixels[((unsigned int)(place.y + (100 * scale)) * raster->width) +
                                              (unsigned int)(place.x + ((128 * scale * 4) / 3))];
    const Color *const side =
        &raster->pixels[((unsigned int)(place.y + (150 * scale)) * raster->width) + (unsigned int)(place.x + left)];
    cli_check((*grid == palette->guide) && (*side == palette->warning),
              "the Game draws the tile and the edges over the pixels that they name");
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
    Glyphs glyphs;
    // the catalog read first, as main.c reads it
    if (!EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &why) ||
        !EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    cli_check_folder("game_batch_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/batches.game", s_game);
    file_written("room/dot.skeleton", s_skeleton);
    char key[NAME_MAX_LEN];
    const int place = view_file_open(s_root, "room/batches.game", 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key}),
              "the view of the game opens");
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/batches.game", .joined = path);
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = key) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = key, .path = path),
              "the editor opens and reads the game");
    Work work;
    EMBED_CALL(window_work.init, WorkCfg, .work = &work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &work, .table = &r2d_gameview_table, .frame = &frame);
    R2dGameEditorShown shown;
    shown_read(&frame, &shown);
    const unsigned int keys = shown.rows;
    cli_check((shown.framed != 0u) && (shown.batching == 0u) && (keys > 5u), "the inspector shows the keys at first");
    g_r2d.game = 1;
    const R2dToolSet *const set = EMBED_CALL(r2d_tool_set, R2dCfg, .r2d = &g_r2d);
    cli_check((set->count == R2D_GAME_TOOLS) &&
                  (EMBED_CALL(r2d_tool_of, R2dCfg, .r2d = &g_r2d, .text = "r2d-batching") == R2D_GAME_TOOL_BATCHING) &&
                  (EMBED_CALL(r2d_tool_of, R2dCfg, .r2d = &g_r2d, .text = "r2d-setup") == set->count),
              "the strip of a game holds the tools of the game editor alone");
    cli_check(command_run("r2d-setup") == REACH_NONE, "a command of the skeleton editor is no command of a game");
    cli_check(command_run("r2d-batching") == 1, "the command opens the light batches");
    EMBED_CALL(r2d_tools_lit, R2dCfg, .r2d = &g_r2d);
    cli_check(g_r2d.chrome.side_menu.window_lit == (1u << R2D_GAME_TOOL_BATCHING),
              "the strip lights the tool while the batches are open");
    shown_read(&frame, &shown);
    batches_checked(&shown);
    cli_check(row_pressed(&work, &frame, &glyphs, 4u) == WORK_TAKEN, "a press on the row of the spot is taken");
    shown_read(&frame, &shown);
    // the scale and the sides of the frame are far inside an int
    const int scale = (int)shown.scale;
    int tiles_x = 0;
    int tiles_y = 0;
    const int tiles_wide = tiles_reached(160, scale, shown.view.x, (int)shown.width, &tiles_x);
    const int tiles_high = tiles_reached(90, scale, shown.view.y, (int)shown.height, &tiles_y);
    cli_check((shown.batch_row == 4u) && (shown.batch_tiles.x == tiles_x) && (shown.batch_tiles.y == tiles_y) &&
                  (shown.batch_tiles.width == tiles_wide) && (shown.batch_tiles.height == tiles_high),
              "the spot reaches the tiles about its box, with the reach of a texel of its light");
    cli_check((shown.batch_edges == 4u) && (crate_edges(scale, shown.view.x, shown.view.y) == 4u),
              "the edges of the spot are the four sides of the crate");
    memor.set(&(MemoriaCfg){
        .dst = raster.pixels, .val = 0, .bytes = (unsigned long long)raster.width * raster.height * sizeof(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &work, .frame = &frame, .raster = &raster, .glyphs = &glyphs,
               .palette = palette);
    // the frame covers the Scene, and each place of the check lies inside the raster
    const int left = panel_body(&frame, R2D_PANEL_SCENE).x;
    const int top = panel_body(&frame, R2D_PANEL_SCENE).y;
    const Color grid = raster.pixels[((unsigned int)(top + (tiles_y * (int)COMPOSITOR_TILE) + 5) * raster.width) +
                                     (unsigned int)(left + (tiles_x * (int)COMPOSITOR_TILE))];
    const Color side = raster.pixels[((unsigned int)(top + shown.view.y + (100 * scale)) * raster.width) +
                                     (unsigned int)(left + shown.view.x + (168 * scale))];
    cli_check((grid == palette->guide) && (side == palette->warning),
              "the view draws the tiles in the guide color and the edges in the warning color");
    (void)row_pressed(&work, &frame, &glyphs, 0u);
    shown_read(&frame, &shown);
    cli_check((shown.batch_row == R2D_GAME_EDITOR_NONE) && (shown.batch_tiles.width == 0),
              "a press on the row of a batch selects no lamp");
    cli_check(text_replaced(key, s_joined) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = key, .path = path),
              "an edit takes the layers of the spot out");
    shown_read(&frame, &shown);
    cli_check((shown.rows == 3u) && row_is(0u, R2D_GAME_EDITOR_ROW_BATCH, "Batch", "0 far near instances front") &&
                  row_is(2u, R2D_GAME_EDITOR_ROW_LAMP, "lantern", "spot, "),
              "a spot on each layer leaves one batch");
    cli_check(command_run("r2d-batching") == 1, "the command again closes the light batches");
    shown_read(&frame, &shown);
    cli_check((shown.batching == 0u) && (shown.rows == keys) &&
                  row_is(0u, R2D_GAME_EDITOR_ROW_KEY, "blend_style 0", ""),
              "the inspector shows the keys again");
    cli_check(text_replaced(key, s_zoomed) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = key, .path = path),
              "an edit gives the view another size and an upscale");
    zoomed_checked(&work, &frame, &glyphs, &raster, palette);
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = key);
    return cli_on_check();
}
