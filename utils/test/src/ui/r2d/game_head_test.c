// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_head_test.c: the rows of the head of a game in the game editor, on a tree of its own. The game gives blend
// style 1 and the HDR emulation scale, and no other head statement.
//
// With no selection, the inspector shows the rows of the line of each given head statement. It shows one empty row for
// each head statement that no line gives. Enter on such a row writes its line after the statement `game`, and one undo
// takes the line back. The last row is the Current Pixel Ratio, which takes no edit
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

// a room of 32 by 24 under a white global light, with blend style 1 and an HDR emulation scale of 2
static const char s_game[] = "game head\n"
                             "view 32 24\n"
                             "blend_style 1 additive\n"
                             "hdr_emulation_scale 2\n"
                             "light sun global color ffffff intensity 1\n";

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the editor of the view `key` stepped. 1 where the frame or the refusal changed
static int editor_stepped(const char *key)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/head.game", .joined = path);
    return EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = key, .path = path);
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

// whether the row `index` of the inspector has the key `name` and the value `value`, and whether the line gives it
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

// The rows of the head before an edit. Blend style 1 shows the four keys of its line, and the HDR emulation scale
// shows its one key. Each other head statement shows one empty row
static void head_checked(const WindowFrame *frame)
{
    R2dGameEditorShown shown;
    shown_read(frame, &shown);
    cli_check((shown.selected == R2D_GAME_EDITOR_NONE) && (shown.rows == 13u),
              "with no selection the inspector shows the rows of the head");
    cli_check(row_holds(0u, "blend_style 0", "", 0u) && row_holds(5u, "blend_style 2", "", 0u) &&
                  row_holds(6u, "blend_style 3", "", 0u) && row_holds(8u, "light_render_scale", "", 0u),
              "a head statement that no line gives shows one empty row");
    cli_check(row_holds(1u, "index", "1", 1u) && row_holds(2u, "mode", "additive", 1u) &&
                  row_holds(3u, "mask", "", 0u) && row_holds(4u, "inverted", "", 0u),
              "a given blend style shows the keys of its line");
    cli_check(row_holds(7u, "scale", "2", 1u), "the given HDR emulation scale shows its value");
    cli_check(row_holds(9u, "crop_frame", "", 0u) && row_holds(10u, "grid_snapping", "", 0u) &&
                  row_holds(11u, "filter_mode", "", 0u),
              "the statements of the camera come after the light render scale");
    char scale[16];
    VerbaLinea text = mmgr_line_over(scale, sizeof(scale));
    mmgr_line_decimal(&text, shown.scale, 1u);
    (void)mmgr_line_finish(&text);
    cli_check((shown.scale > 1u) && row_holds(12u, "Current Pixel Ratio", scale, 0u),
              "the Current Pixel Ratio is the whole scale of the frame");
}

// Enter on the row of the crop writes its line. The line then has a section with the word of the statement as its head,
// and its mode as its one row
static void crop_checked(Work *work, const WindowFrame *frame, Glyphs *glyphs, const char *key)
{
    row_pressed(work, frame, glyphs, 9u);
    (void)text_sent(work, frame, glyphs, "letterbox");
    cli_check((key_sent(work, frame, glyphs, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "game head\ncrop_frame letterbox\nview 32 24\n") && editor_stepped(key),
              "Enter on the row of the crop writes its line");
    R2dGameEditorShown shown;
    shown_read(frame, &shown);
    cli_check((shown.rows == 13u) && row_holds(9u, "mode", "letterbox", 1u), "the given crop shows its mode");
    R2dGameSectionLine line = {0};
    const unsigned int at = line_of(9u);
    cli_check((at > 0u) && EMBED_CALL(r2d_game_sections.line, R2dGameSectionsCfg, .at = at - 1u, .line_out = &line) &&
                  (line.head == 1u) && (line.length == 10u) &&
                  (memor.cmp(&(MemoriaCfg){.src = line.text, .other = "crop_frame", .bytes = 10u}) == 0),
              "the head of its section is the word of the statement alone");
    cli_check(undone(key) && editor_stepped(key), "one undo takes the crop back");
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
    cli_check_folder("game_head_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/head.game", s_game);
    char key[NAME_MAX_LEN];
    char why_open_text[ERR_MSG_MAX_LEN];
    VerbaLinea why_open = {why_open_text, sizeof(why_open_text), 0ULL};
    const int place = view_file_open(s_root, "room/head.game", 40u, 120u, NULL, &why_open);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key}),
              "the view of the game opens");
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = key) && editor_stepped(key),
              "the editor opens and reads the game");
    Work work;
    EMBED_CALL(window_work.init, WorkCfg, .work = &work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &work, .table = &r2d_gameview_table, .frame = &frame);
    head_checked(&frame);
    row_pressed(&work, &frame, &glyphs, 5u);
    (void)text_sent(&work, &frame, &glyphs, "multiply");
    cli_check((key_sent(&work, &frame, &glyphs, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "game head\nblend_style 2 multiply\nview 32 24\n"),
              "Enter on the row of a blend style that no line gives writes its line after the statement game");
    R2dGameEditorShown shown;
    cli_check(editor_stepped(key), "the step reads the new blend style");
    shown_read(&frame, &shown);
    cli_check((shown.rows == 16u) && row_holds(5u, "index", "2", 1u) && row_holds(6u, "mode", "multiply", 1u),
              "the new blend style shows the keys of its line");
    cli_check(undone(key) && view_holds(key, "game head\nview 32 24\n") && editor_stepped(key),
              "one undo takes the line back");
    head_checked(&frame);
    crop_checked(&work, &frame, &glyphs, key);
    row_pressed(&work, &frame, &glyphs, 12u);
    shown_read(&frame, &shown);
    cli_check((shown.editing == R2D_GAME_EDITOR_NONE) && !text_sent(&work, &frame, &glyphs, "2"),
              "the Current Pixel Ratio takes no edit");
    row_pressed(&work, &frame, &glyphs, 8u);
    cli_check(key_sent(&work, &frame, &glyphs, "Enter") == (int)WORK_TAKEN,
              "an empty field on a head statement that no line gives writes nothing");
    (void)key_sent(&work, &frame, &glyphs, "Escape");
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = key);
    shown_read(&frame, &shown);
    cli_check(shown.rows == 0u, "a close clears the rows of the head");
    return cli_on_check();
}
