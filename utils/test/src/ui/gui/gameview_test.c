// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_test.c: the game editor of a .game on a tree of its own, open as a view of the work over its text. Before
// the first step the editor shows no frame. The step reads the text, and a second step with no change reads nothing.
//
// After the step the frame of the room stands in the middle of the view, at the largest whole scale that fits. The
// red square of the hero stands at the middle of the frame, and the well stays round the frame. A change of the text
// begins the game again. A text that the read refuses shows its refusal with its path and its line, and no frame
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/game_editor/game_editor.h"
#include "../../../../../ui/gui/src/gameview.h"
#include "../cli/cli_check.h"

static char s_root[PATH_MAX_LEN];

// A room of 32 by 24 under a white global light. The hero stands at its middle, a red square of eight units
static const char s_game[] = "game lit\n"
                             "view 32 24\n"
                             "atlas dot dot.skeleton\n"
                             "light sun global color ffffff intensity 1\n"
                             "object hero sprite_index dot.dot.move\n"
                             "instance hero 16 12\n";

// the skeleton of the hero: a red square of eight units round its root, and an animation that holds it still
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

// a game with a statement that the grammar does not hold, at the line 3
static const char s_bad[] = "game bad\n"
                            "view 32 24\n"
                            "wobble 3\n";

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the view of the file `relative` opened, its key into `key`. NULL where the view does not open
static const char *view_opened(const char *relative, char *key)
{
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    const int place = view_file_open(s_root, relative, 40u, 120u, NULL, &why);
    cli_check(place >= 0, relative);
    // the place of the view is not negative, as checked
    return ((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key})) ? key : NULL;
}

// the editor of the view `key` of the file `relative` stepped. 1 where the frame or the refusal changed
static int editor_stepped(const char *key, const char *relative)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    return EMBED_CALL(cli_game_editor.step, CliGameEditorCfg, .key = key, .path = path);
}

// the raster cleared and the view drawn over it
static void drawn(Raster *raster, const Work *work, const WindowFrame *frame, Glyphs *glyphs, const Palette *palette)
{
    memor.set(&(MemoriaCfg){
        .dst = raster->pixels, .val = 0, .bytes = (unsigned long long)raster->width * raster->height * sizeof(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster, .glyphs = glyphs,
               .palette = palette);
}

// the pixel at x, y of the raster, both inside it
static Color pixel_at(const Raster *raster, int x, int y)
{
    // the places of the check are inside the raster, and so not negative
    return raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x];
}

// what the editor shows for the room of the view of `frame` inside the pad
static void shown_read(const WindowFrame *frame, CliGameEditorShown *shown)
{
    const Rect rect = frame->editor;
    // the room of the check is far wider and taller than twice the pad
    EMBED_CALL(cli_game_editor.view, CliGameEditorCfg, .width = (unsigned int)(rect.width - (2 * GUI_GAMEVIEW_PAD)),
               .height = (unsigned int)(rect.height - (2 * GUI_GAMEVIEW_PAD)), .shown_out = shown);
}

// The frame of the room at the largest whole scale inside the pad, in the middle of the view. The hero's red square
// stands at the middle, and the well stays at the corner of the view
static void frame_checked(Raster *raster, const Work *work, const WindowFrame *frame, Glyphs *glyphs,
                          const Palette *palette)
{
    drawn(raster, work, frame, glyphs, palette);
    CliGameEditorShown shown;
    shown_read(frame, &shown);
    const Rect rect = frame->editor;
    // the room of the check is far inside an unsigned int
    const unsigned int across = (unsigned int)(rect.width - (2 * GUI_GAMEVIEW_PAD)) / 32u;
    const unsigned int down = (unsigned int)(rect.height - (2 * GUI_GAMEVIEW_PAD)) / 24u;
    const unsigned int scale = (across < down) ? across : down;
    cli_check((shown.framed != 0u) && (shown.refusal_length == 0u), "the game shows a frame and no refusal");
    cli_check((shown.width == 32u * scale) && (shown.height == 24u * scale),
              "the frame comes at the largest whole scale that fits the room");
    const Color middle = pixel_at(raster, rect.x + (rect.width / 2), rect.y + (rect.height / 2));
    cli_check((middle != palette->well) && (middle != 0u), "the hero's square stands at the middle of the frame");
    cli_check(pixel_at(raster, rect.x + 2, rect.y + 2) == palette->well, "the well stays round the frame");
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

// whether the text of the view `key` holds `line`. The text clears first. Thus no text of an earlier read stays past
// the end of this one
static int view_holds(const char *key, const char *line)
{
    char text[1024];
    memor.set(&(MemoriaCfg){.dst = text, .val = 0, .bytes = sizeof(text)});
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = text);
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = line, .cap = sizeof(text)});
    return cellul.has(&(CatenaFinitaCfg){
        .src = text, .cap = sizeof(text), .other = line, .other_cap = length + 1u, .other_len = length});
}

// The press on the hero's handle selects it, and a drag writes the new place of the instance into its statement. One
// pixel of the game is `scale` pixels of the window. One undo takes back the whole drag, and a press on no handle
// selects nothing
static void drag_checked(Work *work, const WindowFrame *frame, Glyphs *glyphs, const char *key)
{
    CliGameEditorShown shown;
    shown_read(frame, &shown);
    const Rect rect = frame->editor;
    // the sides and the scale of the frame are far inside an int
    const int scale = (int)shown.scale;
    const int x = rect.x + ((rect.width - (int)shown.width) / 2) + (16 * scale);
    const int y = rect.y + ((rect.height - (int)shown.height) / 2) + (12 * scale);
    CliGameEditorHandle handle;
    cli_check((shown.handles == 1u) && (shown.selected == CLI_GAME_EDITOR_NONE) &&
                  EMBED_CALL(cli_game_editor.handle, CliGameEditorCfg, .index = 0u, .handle_out = &handle) &&
                  (handle.line == 6u) && (handle.lit == 0u),
              "the hero has one handle, on its statement at the line 6, and none is selected");
    const unsigned int index =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .glyphs = glyphs, .x = x, .y = y);
    cli_check(index == 0u, "the frame takes a press");
    cli_check(EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .index = index,
                         .x = x, .y = y) == (int)WORK_TAKEN,
              "a press on the frame is taken");
    shown_read(frame, &shown);
    cli_check(shown.selected == 0u, "a press on the hero's handle selects it");
    cli_check(EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .x = x, .y = y) ==
                  WORK_TAKEN,
              "a drag that does not move writes nothing");
    cli_check((EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs,
                          .x = x + (3 * scale), .y = y - (2 * scale)) == WORK_EDITED) &&
                  view_holds(key, "instance hero 19 10\n"),
              "a drag writes the new place of the instance in its statement");
    cli_check(editor_stepped(key, "room/lit.game"), "the step reads the moved game");
    cli_check((EMBED_CALL(window_work.moved, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs,
                          .x = x + (5 * scale) + 1, .y = y - (2 * scale)) == WORK_EDITED) &&
                  view_holds(key, "instance hero 21 10\n"),
              "a later move writes the place again, from the place at the press");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .x = x, .y = y);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    cli_check(EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &undo, .err_msg = &err_msg) &&
                  view_holds(key, "instance hero 16 12\n"),
              "one undo takes back the whole drag");
    cli_check(editor_stepped(key, "room/lit.game"), "the step reads the game as it was");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .index = index,
                     .x = rect.x + (rect.width / 2) - (10 * scale), .y = y);
    shown_read(frame, &shown);
    cli_check(shown.selected == CLI_GAME_EDITOR_NONE, "a press on no handle selects nothing");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .x = x, .y = y);
    EMBED_CALL(cli_game_editor.closed, CliGameEditorCfg, .key = key);
    cli_check(mmgr_owner_in_use(g_game_editor_owner) == 0u, "a close gives back each cell of the game");
}

// a text that the read refuses shows its refusal, with the path and the line, in place of the frame
static void refusal_checked(Raster *raster, Work *work, const WindowFrame *frame, Glyphs *glyphs,
                            const Palette *palette)
{
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("room/bad.game", key_text);
    cli_check(EMBED_CALL(cli_game_editor.opened, CliGameEditorCfg, .key = key), "the editor opens on the bad game");
    cli_check(editor_stepped(key, "room/bad.game"), "the step reads the bad game");
    drawn(raster, work, frame, glyphs, palette);
    CliGameEditorShown shown;
    shown_read(frame, &shown);
    cli_check(shown.framed == 0u, "a refused game shows no frame");
    cli_check(cellul.has(&(CatenaFinitaCfg){.src = shown.refusal,
                                            .cap = shown.refusal_length,
                                            .other = "bad.game:3: ",
                                            .other_cap = 13u,
                                            .other_len = 12u}),
              "the refusal names the file and the line");
    EMBED_CALL(cli_game_editor.closed, CliGameEditorCfg, .key = key);
    shown_read(frame, &shown);
    cli_check((shown.key[0] == '\0') && (shown.refusal_length == 0u), "a close leaves no editor and no refusal");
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
    Glyphs glyphs;
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &glyphs, .faces = &g_gui_faces, .err_msg = &why))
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
    cli_check_folder("gameview_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/lit.game", s_game);
    file_written("room/dot.skeleton", s_skeleton);
    file_written("room/bad.game", s_bad);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("room/lit.game", key_text);
    cli_check(EMBED_CALL(cli_game_editor.opened, CliGameEditorCfg, .key = key), "the tab opens as a game");
    Work work;
    EMBED_CALL(window_work.init, WorkCfg, .work = &work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &work, .table = &gui_gameview_table, .frame = &frame);
    CliGameEditorShown shown;
    shown_read(&frame, &shown);
    cli_check((shown.framed == 0u) && (shown.refusal_length == 0u), "before the first step the editor shows nothing");
    cli_check(editor_stepped(key, "room/lit.game"), "the first step reads the game");
    cli_check(!editor_stepped(key, "room/lit.game"), "a step with no change reads nothing");
    frame_checked(&raster, &work, &frame, &glyphs, palette);
    drag_checked(&work, &frame, &glyphs, key);
    refusal_checked(&raster, &work, &frame, &glyphs, palette);
    return cli_on_check();
}
