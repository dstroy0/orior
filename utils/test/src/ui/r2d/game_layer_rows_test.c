// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_layer_rows_test.c: the rows of the layers of the map of the room in the game editor, on a tree of its own. The
// game gives no head statement. Thus the head shows six empty rows. The map gives a tile layer with an offset of 4
// across, and an object group with no keys.
//
// With no selection, the rows of the layers come after the rows of the head. Enter on a row writes its key into the
// view of the map, which opens behind the view of the game. Enter on the order of a layer moves its text among its
// siblings. One undo in the view of the map takes each write back. Last, a tint goes into a map in TMJ with its quotes
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_sections.h"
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

static char s_root[PATH_MAX_LEN];

// the rows of the head of a game that gives no head statement: one for each statement, and the Current Pixel Ratio
#define LAYERS_HEAD_ROWS (REDDO2D_HEAD_GAME + 1u)

// the rows of a layer: its order, then its seven keys. The tint is the last of them
#define LAYERS_EACH 8u
#define LAYERS_TINT 7u

// a room of 32 by 24 with the map one
static const char s_game[] = "game layers\n"
                             "view 32 24\n"
                             "map one one.tmx\n";

// a map of 2 by 2 tiles: the tile layer ground with an offset of 4 across, then the object group things
static const char s_map[] =
    "<map orientation=\"orthogonal\" width=\"2\" height=\"2\" tilewidth=\"16\" tileheight=\"16\">\n"
    " <layer name=\"ground\" offsetx=\"4\" width=\"2\" height=\"2\"><data encoding=\"csv\">0,0,0,0</data></layer>\n"
    " <objectgroup name=\"things\"/>\n"
    "</map>\n";

// the map after a move of the object group before the tile layer
static const char s_moved[] =
    " <objectgroup name=\"things\"/>\n"
    " <layer name=\"ground\" offsetx=\"4\" width=\"2\" height=\"2\"><data encoding=\"csv\">0,0,0,0</data></layer>\n"
    "</map>\n";

// a room of 32 by 24 with the map two, in TMJ with a tile layer that gives no tint
static const char s_json_game[] = "game json\n"
                                  "view 32 24\n"
                                  "map two two.tmj\n";
static const char s_json_map[] = "{\"width\": 1, \"height\": 1, \"tilewidth\": 16, \"tileheight\": 16, \"layers\": [\n"
                                 " {\"type\": \"tilelayer\", \"name\": \"ground\", \"data\": [0]}]}\n";

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the editor of the view `key` on the file `relative` of the tree stepped. 1 where the frame or the refusal changed
static int file_stepped(const char *key, const char *relative)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    return EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = key, .path = path);
}

// the editor of the view `key` of the game stepped, as file_stepped
static int editor_stepped(const char *key)
{
    return file_stepped(key, "room/layers.game");
}

// the body of the panel `panel` of the game view
static Rect panel_body(const WindowFrame *frame, unsigned int panel)
{
    const WorkCfg work = {.frame = frame, .rect = frame->editor};
    R2dViewPanels laid;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = &work, .laid_out = &laid, .shows = R2D_GAMEVIEW_PANELS);
    return laid.body[panel];
}

// what the editor shows for the room of the frame of the view of `frame`
static void shown_read(const WindowFrame *frame, R2dGameEditorShown *shown)
{
    const WorkCfg work = {.frame = frame, .rect = frame->editor};
    (void)gameview_laid(&work, shown);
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

// whether the text of the view `key` holds `lines`. The text clears first. Thus no text of an earlier read stays past
// the end of this one
static int view_holds(const char *key, const char *lines)
{
    char text[1024];
    memor.set(&(MemoriaCfg){.dst = text, .val = 0, .bytes = sizeof(text)});
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = text);
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = lines, .cap = sizeof(text)});
    return cellul.has(&(CatenaFinitaCfg){
        .src = text, .cap = sizeof(text), .other = lines, .other_cap = length + 1u, .other_len = length});
}

// One undo of the view `key`. 1 where the view took it
static int undone(const char *key)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &undo, .err_msg = &err_msg);
}

// whether the row `index` of the inspector has the key `name` and the value `value`, and whether the file gives it
static int row_holds(unsigned int index, const char *name, const char *value, unsigned int given)
{
    R2dGameEditorRow row;
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = R2D_GAME_EDITOR_VALUE_BYTES});
    return EMBED_CALL(r2d_game_editor.inspected, R2dGameEditorCfg, .index = index, .row_out = &row) &&
           cellul.eq(&(CatenaFinitaCfg){.src = row.key, .other = name, .cap = R2D_GAME_EDITOR_VALUE_BYTES}) &&
           (row.length == length) && (row.given == given) &&
           ((length == 0u) || (memor.cmp(&(MemoriaCfg){.src = row.value, .other = value, .bytes = length}) == 0));
}

// the key `name` sent to the view, and the answer of the view
static int key_sent(Work *work, const WindowFrame *frame, Glyphs *glyphs, const char *name)
{
    return EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .name = name);
}

// the text `text` typed into the view, and the answer of the view
static int text_sent(Work *work, const WindowFrame *frame, Glyphs *glyphs, const char *text)
{
    return EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .text = text,
                      .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = R2D_GAME_EDITOR_VALUE_BYTES}));
}

// the line of the inspector that shows the row `row`
static unsigned int line_of(unsigned int row)
{
    R2dGameSectionLine line;
    unsigned int at = 0u;
    while (EMBED_CALL(r2d_game_sections.line, R2dGameSectionsCfg, .at = at, .line_out = &line) &&
           ((line.head != 0u) || (line.index != row)))
    {
        at += 1u;
    }
    return at;
}

// a press on the row `row` of the inspector, which the view shows from its first row
static void row_pressed(Work *work, const WindowFrame *frame, Glyphs *glyphs, unsigned int row)
{
    const Rect rect = panel_body(frame, R2D_PANEL_INSPECTOR);
    const int height = 2 * (int)R2D_GAMEVIEW_TEXT_SIZE;
    // a row of the check is far inside an int
    const int x = rect.x + (rect.width / 2);
    const int y = rect.y + R2D_GAMEVIEW_PAD + ((int)line_of(row) * height) + (height / 2);
    const unsigned int index =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .glyphs = glyphs, .x = x, .y = y);
    cli_check(index == (1u + row), "the row of the inspector takes a press");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .index = index, .x = x,
                     .y = y);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame, .glyphs = glyphs, .x = x, .y = y);
}

// The rows of the layers before an edit. Each layer shows its order first. The ground gives its offset across, and
// each other key shows an empty row
static void layers_checked(const WindowFrame *frame)
{
    R2dGameEditorShown shown;
    shown_read(frame, &shown);
    cli_check((shown.selected == R2D_GAME_EDITOR_NONE) && (shown.rows == (LAYERS_HEAD_ROWS + (2u * LAYERS_EACH))),
              "with no selection the rows of the layers come after the rows of the head");
    cli_check(row_holds(LAYERS_HEAD_ROWS, "order", "0", 1u) && row_holds(LAYERS_HEAD_ROWS + 1u, "offsetx", "4", 1u) &&
                  row_holds(LAYERS_HEAD_ROWS + 2u, "offsety", "", 0u) &&
                  row_holds(LAYERS_HEAD_ROWS + 6u, "visible", "", 0u) &&
                  row_holds(LAYERS_HEAD_ROWS + LAYERS_TINT, "tintcolor", "", 0u),
              "the tile layer shows its order, its keys, and the offset that the map gives");
    cli_check(row_holds(LAYERS_HEAD_ROWS + LAYERS_EACH, "order", "1", 1u) &&
                  row_holds(LAYERS_HEAD_ROWS + LAYERS_EACH + 1u, "offsetx", "", 0u) &&
                  row_holds(LAYERS_HEAD_ROWS + LAYERS_EACH + 5u, "opacity", "", 0u),
              "the object group shows its order and its keys");
}

// The order of the layer at the row `row` set to `order`. The view of the map then holds the object group before the
// tile layer, and the step shows the new order of each. One undo takes the move back
static void order_moved(Work *work, const WindowFrame *frame, Glyphs *glyphs, const char *key, const char *map_key,
                        unsigned int row, const char *order)
{
    row_pressed(work, frame, glyphs, row);
    (void)key_sent(work, frame, glyphs, "Backspace");
    (void)text_sent(work, frame, glyphs, order);
    cli_check((key_sent(work, frame, glyphs, "Enter") == (int)WORK_EDITED) && view_holds(map_key, s_moved),
              "Enter on the order of a layer moves its text to that place among its siblings");
    R2dGameEditorShown shown;
    (void)editor_stepped(key);
    shown_read(frame, &shown);
    cli_check(row_holds(LAYERS_HEAD_ROWS, "order", "0", 1u) &&
                  row_holds(LAYERS_HEAD_ROWS + LAYERS_EACH, "order", "1", 1u) &&
                  row_holds(LAYERS_HEAD_ROWS + LAYERS_EACH + 1u, "offsetx", "4", 1u),
              "the step reads the layers in their new order");
    cli_check(undone(map_key) && view_holds(map_key, s_map) && editor_stepped(key),
              "one undo in the view of the map takes the move back");
    layers_checked(frame);
}

// The view of the map at `relative` in the tree: opened by the first write, behind the view of the game at `place`. Its
// key goes into `key_out`
static void map_view_checked(int place, const char *relative, char *key_out)
{
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < editor_view_count(); at += 1u)
    {
        char path[PATH_MAX_LEN];
        const int named = view_path_at(&(ViewAtCfg){.at = at, .path_out = path});
        if (named && cellul.eq(&(CatenaFinitaCfg){.src = path, .other = relative, .cap = sizeof(path)}))
        {
            (void)editor_view_key(&(ViewAtCfg){.at = at, .key_out = key_out});
            found = 1u;
        }
    }
    cli_check(found && (editor_view_displayed() == place), "the write opens the map behind the view of the game");
}

// The tint of the tile layer of a map in TMJ. Enter writes the member with the quotes of a string. A second write
// takes the place of the color inside those quotes, and an empty field takes out the member
static void json_checked(Work *work, const WindowFrame *frame, Glyphs *glyphs)
{
    file_written("room/json.game", s_json_game);
    file_written("room/two.tmj", s_json_map);
    char key[NAME_MAX_LEN];
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    const int place = view_file_open(s_root, "room/json.game", 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key}) &&
                  EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = key) &&
                  file_stepped(key, "room/json.game"),
              "the editor opens and reads a game with a map in TMJ");
    EMBED_CALL(window_work.open, WorkCfg, .work = work, .table = &r2d_gameview_table, .frame = frame);
    cli_check(row_holds(LAYERS_HEAD_ROWS + LAYERS_TINT, "tintcolor", "", 0u),
              "the tile layer of TMJ shows an empty row for its tint");
    row_pressed(work, frame, glyphs, LAYERS_HEAD_ROWS + LAYERS_TINT);
    (void)text_sent(work, frame, glyphs, "#ff8040");
    cli_check(key_sent(work, frame, glyphs, "Enter") == (int)WORK_EDITED, "Enter on the tint writes it into the map");
    char map_key[NAME_MAX_LEN];
    map_view_checked(place, "room/two.tmj", map_key);
    cli_check(view_holds(map_key, "{\"tintcolor\":\"#ff8040\",\"type\": \"tilelayer\""),
              "a tint that the layer of TMJ does not give goes in with the quotes of a string");
    (void)file_stepped(key, "room/json.game");
    cli_check(row_holds(LAYERS_HEAD_ROWS + LAYERS_TINT, "tintcolor", "#ff8040", 1u),
              "the step reads the map with its tint from its view");
    row_pressed(work, frame, glyphs, LAYERS_HEAD_ROWS + LAYERS_TINT);
    (void)text_sent(work, frame, glyphs, "00");
    cli_check((key_sent(work, frame, glyphs, "Enter") == (int)WORK_EDITED) &&
                  view_holds(map_key, "\"#ff804000\",\"type\"") && file_stepped(key, "room/json.game"),
              "a write of a tint that the map gives keeps the quotes of the file");
    (void)key_sent(work, frame, glyphs, "Escape");
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = key);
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
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    cli_check_folder("game_layer_rows_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/layers.game", s_game);
    file_written("room/one.tmx", s_map);
    char key[NAME_MAX_LEN];
    char why_open_text[ERR_MSG_MAX_LEN];
    VerbaLinea why_open = {why_open_text, sizeof(why_open_text), 0ULL};
    const int place = view_file_open(s_root, "room/layers.game", 40u, 120u, NULL, &why_open);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key}),
              "the view of the game opens");
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = key) && editor_stepped(key),
              "the editor opens and reads the game");
    Work work;
    EMBED_CALL(window_work.init, WorkCfg, .work = &work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &work, .table = &r2d_gameview_table, .frame = &frame);
    layers_checked(&frame);
    row_pressed(&work, &frame, &glyphs, LAYERS_HEAD_ROWS + 2u);
    (void)text_sent(&work, &frame, &glyphs, "8");
    cli_check(key_sent(&work, &frame, &glyphs, "Enter") == (int)WORK_EDITED,
              "Enter on the row of a key that the map does not give writes the key");
    char map_key[NAME_MAX_LEN];
    map_view_checked(place, "room/one.tmx", map_key);
    cli_check(view_holds(map_key, "<layer name=\"ground\" offsetx=\"4\" width=\"2\" height=\"2\" offsety=\"8\">"),
              "the key goes after the last attribute of the layer");
    R2dGameEditorShown shown;
    (void)editor_stepped(key);
    shown_read(&frame, &shown);
    cli_check(row_holds(LAYERS_HEAD_ROWS + 2u, "offsety", "8", 1u) &&
                  row_holds(LAYERS_HEAD_ROWS + 1u, "offsetx", "4", 1u),
              "the step reads the map from its view and shows the new key");
    row_pressed(&work, &frame, &glyphs, LAYERS_HEAD_ROWS + 1u);
    (void)key_sent(&work, &frame, &glyphs, "Backspace");
    cli_check((key_sent(&work, &frame, &glyphs, "Enter") == (int)WORK_EDITED) &&
                  view_holds(map_key, "<layer name=\"ground\" width=\"2\" height=\"2\" offsety=\"8\">"),
              "an empty field takes out the key that the map gives");
    cli_check(undone(map_key) && undone(map_key) && view_holds(map_key, s_map) && editor_stepped(key),
              "two undos in the view of the map take both writes back");
    layers_checked(&frame);
    row_pressed(&work, &frame, &glyphs, LAYERS_HEAD_ROWS + LAYERS_EACH + 2u);
    cli_check(key_sent(&work, &frame, &glyphs, "Enter") == (int)WORK_TAKEN,
              "an empty field on a key that the map does not give writes nothing");
    order_moved(&work, &frame, &glyphs, key, map_key, LAYERS_HEAD_ROWS, "1");
    order_moved(&work, &frame, &glyphs, key, map_key, LAYERS_HEAD_ROWS + LAYERS_EACH, "0");
    row_pressed(&work, &frame, &glyphs, LAYERS_HEAD_ROWS);
    (void)key_sent(&work, &frame, &glyphs, "Backspace");
    (void)text_sent(&work, &frame, &glyphs, "2");
    cli_check((key_sent(&work, &frame, &glyphs, "Enter") == (int)WORK_TAKEN) && view_holds(map_key, s_map),
              "an order past the last sibling writes nothing");
    (void)key_sent(&work, &frame, &glyphs, "Escape");
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = key);
    shown_read(&frame, &shown);
    cli_check(shown.rows == 0u, "a close clears the rows of the layers");
    json_checked(&work, &frame, &glyphs);
    return cli_on_check();
}
