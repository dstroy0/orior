// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gutter_test.c: the gutter's change marks. A view's text differs from its last commit's file in a changed line, a
// line put in and a line taken out. The editor draws a mark on each of those rows, each of the three in a color of
// its own. A row that the change leaves has no mark. A press on the marks' column lands on it, and a press on the
// numbers does not. A text stored against the same file leaves no mark.
//
// A line of a font that steps west puts its caret and its presses from its right. The text entry of the comms layer
// shows its composition and its candidate list at the caret
#include "../../../../../includes/arith/arith.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/frame.h"
#include "../../../../../ui/cli/src/editor/document_changes.h"
#include "../../../../../ui/gui/src/editor.h"
#include "../../../../../ui/gui/src/gutter.h"
#include "../../../../../includes/comms/comms.h"
#include "../../../../../ui/cli/src/comms/entry.h"
#include "../../../../../includes/plugins/plugins.h"
#include "../../../../../ui/gui/src/problems.h"
#include "../../../../../includes/system_calls/query_internal.h"
#include "../cli/cli_check.h"

static const char s_key[] = "gutter_check";
static const char s_head[] = "one\ntwo\nthree\nfour\nfive\nsix\n";

// the pixel at x, y of `raster`
static GuiColor pixel_at(const GuiRaster *raster, int x, int y)
{
    return raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x];
}

// the store told nothing of a change: the call stores the head alone
static void head_stored_each(const CliEachHunkCfg *args)
{
    (void)args;
}

// the last commit's file of the text stored under the key set to `head`
static void head_stored(const char *head, unsigned long long size)
{
    (void)EMBED_CALL(cli_document_out_key_head_input.changes, CliDocumentOutKeyHeadInputCfg, .key = s_key,
                     .head_given = 1, .head = head, .head_size = size, .each = head_stored_each, .context = NULL);
}

// `text` written to the file `name` of the folder `folder`
static void file_written(const char *folder, const char *name, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                         .bytes = text, .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES})),
              name);
}

// how many changes the text stored under the key has against its last commit's file
static unsigned int changes_count(void)
{
    unsigned int count = 0u;
    (void)EMBED_CALL(cli_document_change.find, CliChangeCfg, .key = s_key, .at = 0u, .count_out = &count);
    return count;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    cli_check(EMBED_CALL(gui_block_size.init, GuiBlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    GuiGlyphs glyphs;
    if (!EMBED_CALL(gui_glyphs.init, GuiGlyphsCfg, .glyphs = &glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const GuiPalette *const palette = EMBED_CALL(gui_palette_scheme.palette, GuiPaletteCfg, .scheme = GUI_SCHEME_DARK);

    // the second line changed, a line put in after the fourth, and the sixth taken out
    static const char s_now[] = "one\nTWO\nthree\nfour\nnew\nfive\n";
    CliShape shape;
    cli_check(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key, .text = s_now,
                         .size = sizeof(s_now) - 1u, .shape = &shape) &&
                  EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key, .path = "check/gutter.txt"),
              "the text is stored with a view open on it");
    char view_why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea view_err = {view_why, sizeof(view_why), 0ULL};
    const CliViewInput sized = {.type = CLI_VIEW_SIZE, .rows = 20u, .columns = 80u};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = s_key, .input = &sized, .err_msg = &view_err);
    head_stored(s_head, sizeof(s_head) - 1u);
    cli_check(changes_count() == 3u, "the text has three changes");

    GuiEditor editor;
    EMBED_CALL(gui_editor_table.init, GuiEditorCfg, .editor = &editor);
    editor.frame = cli_check_frame(s_key);
    cli_check(editor.frame != NULL, "the view's frame is taken");
    GuiRaster raster;
    cli_check(EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &raster, .width = 800u, .height = 400u),
              "the raster is taken");
    const GuiRect place = {0, 0, 800, 400};
    EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .editor = &editor, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .place = place, .scale = 100, .key = s_key);
    const unsigned int size =
        (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_CODE_SIZE, .scale = 100);
    const float cell =
        EMBED_CALL(gui_glyphs_face_character.cell, GuiGlyphsFaceLetterCfg, .glyphs = &glyphs, .size = size);
    const int text_x = place.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                            .editor_read = &editor, .cell = cell, .scale = 100);
    const int column = text_x - GUI_GUTTER_MARK_RIGHT - 1;
    const GuiColor plain = pixel_at(&raster, column, (0 * GUI_CODE_LINE) + (GUI_CODE_LINE / 2));
    const GuiColor changed = pixel_at(&raster, column, (1 * GUI_CODE_LINE) + (GUI_CODE_LINE / 2));
    const GuiColor added = pixel_at(&raster, column, (4 * GUI_CODE_LINE) + (GUI_CODE_LINE / 2));
    const GuiColor removed = pixel_at(&raster, column, (6 * GUI_CODE_LINE) - 1);
    cli_check(changed != plain, "the line changed is marked");
    cli_check(added != plain, "the line put in is marked");
    cli_check(removed != plain, "the lines taken out are marked at the foot of the row above them");
    cli_check((changed != added) && (added != removed) && (changed != removed), "the three marks are each of a color");
    cli_check(pixel_at(&raster, column, (2 * GUI_CODE_LINE) + (GUI_CODE_LINE / 2)) == plain,
              "a line the changes leave carries no mark");

    cli_check(EMBED_CALL(gui_gutter.mark_hit, GuiGutterCfg, .x = column, .text_x = text_x, .scale = 100),
              "a press on the marks' column lands on it");
    // the caret drawn again with nothing saved under it answers an empty rectangle, and once drawn, its own
    editor.caret_saved = 0;
    const GuiRect not_saved = EMBED_CALL(gui_editor_raster.caret_redrawn, GuiEditorRasterCfg, .editor = &editor,
                                         .raster = &raster, .palette = palette);
    cli_check((not_saved.width == 0) || (not_saved.height == 0), "a caret never drawn is not drawn again");
    const GuiRect caret_at = {text_x, 0, 2, GUI_CODE_LINE};
    const GuiRect drawn_caret = EMBED_CALL(gui_editor_raster.caret_draw, GuiEditorRasterCfg, .editor = &editor,
                                           .raster = &raster, .palette = palette, .caret = caret_at);
    const GuiRect again = EMBED_CALL(gui_editor_raster.caret_redrawn, GuiEditorRasterCfg, .editor = &editor,
                                     .raster = &raster, .palette = palette);
    cli_check((drawn_caret.width > 0) && (again.x == drawn_caret.x) && (again.y == drawn_caret.y) &&
                  (again.width == drawn_caret.width) && (again.height == drawn_caret.height),
              "a caret drawn is drawn again at its own rectangle");
    // a file with no problem in it has no span underlined
    memor.set(&(MemoriaCfg){.dst = raster.pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster.width * raster.height * sizeof(*raster.pixels)});
    EMBED_CALL(gui_problems_path_raster.underlined, GuiProblemsPathRasterCfg, .raster = &raster, .palette = palette,
               .editor = &editor, .place = place, .cell = cell, .scale = 100);
    int underlined = 0;
    for (unsigned long long at = 0ULL; at < (unsigned long long)raster.width * raster.height; at += 1ULL)
    {
        underlined |= raster.pixels[at] != 0u;
    }
    cli_check(!underlined, "a file no problem is located in has no span underlined");
    // the token colors retained for the names and palette, a name past them the text's color
    EMBED_CALL(gui_editor_palette.colors_retain, GuiEditorPaletteCfg, .editor = &editor, .palette = palette);
    EMBED_CALL(gui_editor_palette.colors_retain, GuiEditorPaletteCfg, .editor = &editor, .palette = palette);
    cli_check(EMBED_CALL(gui_editor_palette.color, GuiEditorPaletteCfg, .editor_read = &editor, .palette = palette,
                         .name = 1000000u) == palette->text,
              "a token name past the names retained is in the text's color");
    // a unit's pixels: one cell wide and a row tall at its place, none for a line past the rows drawn
    GuiRect unit = {0, 0, 0, 0};
    cli_check(EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = &editor,
                         .place = place, .cell = cell, .scale = 100, .line = 1ULL, .col = 2ULL, .rect = &unit) &&
                  (unit.y >= GUI_CODE_LINE) && (unit.y < (2 * GUI_CODE_LINE)) && (unit.x > text_x) &&
                  (unit.width > 0) && (unit.height > 0),
              "a unit's pixels lie in its row past the text's left edge");
    cli_check(!EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = &editor,
                          .place = place, .cell = cell, .scale = 100, .line = 900ULL, .col = 0ULL, .rect = &unit),
              "a line past the rows drawn has no pixels");
    unsigned long long sticky_row = 0ULL;
    cli_check(!EMBED_CALL(gui_editor_position_cell_scale.sticky_at, GuiEditorPositionCellScaleCfg,
                          .editor_read = &editor, .place = place, .cell = cell, .scale = 100, .x = text_x + 4,
                          .y = GUI_CODE_LINE / 2, .row = &sticky_row),
              "a text with no scope pinned has no sticky row under the pointer");
    cli_check(EMBED_CALL(gui_editor_position_cell_scale.column_edge, GuiEditorPositionCellScaleCfg,
                         .editor_read = &editor, .place = place, .cell = cell, .scale = 100, .x = text_x + 4,
                         .y = GUI_CODE_LINE / 2) == 0u,
              "a text that is no table has no column line under the pointer");
    cli_check(!EMBED_CALL(gui_gutter.mark_hit, GuiGutterCfg, .x = place.x + 2, .text_x = text_x, .scale = 100),
              "a press on the numbers does not");

    // the text stored against itself: no change and no mark
    head_stored(s_now, sizeof(s_now) - 1u);
    cli_check(changes_count() == 0u, "a text the same as its last commit's has no change");
    // the editor's ground is see-through: a frame starts clear, as the window's frame starts from the ground
    memor.set(&(MemoriaCfg){.dst = raster.pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster.width * raster.height * sizeof(*raster.pixels)});
    EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .editor = &editor, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .place = place, .scale = 100, .key = s_key);
    cli_check(pixel_at(&raster, column, (1 * GUI_CODE_LINE) + (GUI_CODE_LINE / 2)) == plain,
              "a text the same as its last commit's carries no mark");

    // a mark drawn on its own row: the mark none draws nothing, and a changed line's mark colors the marks' column
    const GuiRect row = {0, 0, 800, GUI_CODE_LINE};
    memor.set(&(MemoriaCfg){.dst = raster.pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster.width * raster.height * sizeof(*raster.pixels)});
    EMBED_CALL(gui_gutter.mark_draw, GuiGutterCfg, .raster = &raster, .palette = palette, .mark = CLI_CHANGE_MARK_NONE,
               .rect = row, .text_x = text_x, .scale = 100, .clip = place);
    cli_check(pixel_at(&raster, column, GUI_CODE_LINE / 2) == 0u, "the mark none draws nothing");
    EMBED_CALL(gui_gutter.mark_draw, GuiGutterCfg, .raster = &raster, .palette = palette,
               .mark = CLI_CHANGE_MARK_CHANGED, .rect = row, .text_x = text_x, .scale = 100, .clip = place);
    cli_check(pixel_at(&raster, column, GUI_CODE_LINE / 2) != 0u, "a changed line's mark colors the marks' column");
    cli_check(pixel_at(&raster, text_x + 4, GUI_CODE_LINE / 2) == 0u, "and leaves the text's own column");

    // A font of the reader that steps west, over the Hebrew letters alef to gimel. The line of the three goes west. The
    // caret before its first letter stands at its right. The caret past its end stands at its left
    char home[CLI_PATH_MAX_LEN];
    cli_check_folder("gutter_fonts", home);
    char plugin[CLI_PATH_MAX_LEN];
    VerbaLinea plugin_line = {plugin, sizeof(plugin), 0ULL};
    mmgr_line_put(&plugin_line, home);
    mmgr_line_put(&plugin_line, "/plugins");
    (void)mmgr_line_finish(&plugin_line);
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = plugin);
    mmgr_line_put(&plugin_line, "/west");
    (void)mmgr_line_finish(&plugin_line);
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = plugin);
    file_written(plugin, "plugin.json", "{\"id\": \"west\", \"name\": \"West\", \"version\": \"1.0.0\", \"type\": \"font\"}");
    file_written(plugin, "font.pen", "font west\nstep w s\ncategory letter U+05D0..U+05EA\nend\n");
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    cli_plugins_languages_changed();
    const FontProgram *programs[CLI_PLUGINS_FONTS];
    unsigned int loaded = 0u;
    EMBED_CALL(cli_plugins_font.load, CliPluginsFontCfg, .programs_out = programs, .count_out = &loaded);
    cli_check(EMBED_CALL(cli_plugins_font.west, CliPluginsFontCfg, .code = 0u), "the font of the reader steps west");
    static const char s_west_key[] = "gutter_west";
    static const char s_west[] = "\xd7\x90\xd7\x91\xd7\x92\n";
    cli_check(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_west_key, .text = s_west,
                         .size = sizeof(s_west) - 1u, .shape = &shape) &&
                  EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_west_key, .path = "check/west.txt"),
              "the letters are stored with a view open on them");
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = s_west_key, .input = &sized,
                     .err_msg = &view_err);
    GuiEditor west;
    EMBED_CALL(gui_editor_table.init, GuiEditorCfg, .editor = &west);
    west.frame = cli_check_frame(s_west_key);
    const int west_text_x = place.x + EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg,
                                                 .editor_read = &west, .cell = cell, .scale = 100);
    GuiRect before = {0, 0, 0, 0};
    GuiRect after = {0, 0, 0, 0};
    cli_check((west.frame != NULL) &&
                  EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = &west,
                             .place = place, .cell = cell, .scale = 100, .line = 0ULL, .col = 0ULL, .rect = &before) &&
                  EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = &west,
                             .place = place, .cell = cell, .scale = 100, .line = 0ULL, .col = 3ULL, .rect = &after) &&
                  (before.x == west_text_x + (int)arith_round_f32(3.0f * cell)) && (after.x == west_text_x),
              "the caret before a line that goes west stands at its right, and the caret past its end at its left");
    unsigned long long west_row = 9ULL;
    unsigned long long west_column = 9ULL;
    cli_check(EMBED_CALL(gui_editor_position_cell_scale.cell_at, GuiEditorPositionCellScaleCfg, .editor_read = &west,
                         .place = place, .cell = cell, .scale = 100,
                         .x = west_text_x + (int)arith_round_f32(2.75f * cell), .y = GUI_CODE_LINE / 2,
                         .row = &west_row, .column = &west_column) &&
                  (west_row == 0ULL) && (west_column == 0ULL),
              "a press on the right half of the rightmost letter goes before the first letter");
    cli_check(EMBED_CALL(gui_editor_position_cell_scale.cell_at, GuiEditorPositionCellScaleCfg, .editor_read = &west,
                         .place = place, .cell = cell, .scale = 100,
                         .x = west_text_x + (int)arith_round_f32(0.25f * cell), .y = GUI_CODE_LINE / 2,
                         .row = &west_row, .column = &west_column) &&
                  (west_column == 3ULL),
              "a press on the left half of the leftmost letter goes after the last letter");

    // A composition and a candidate list that a font's key sends on the comms layer show at the caret of the view on
    // display. A cancel lets them go
    for (unsigned int view_at = 0u; view_at < cli_view_count(); view_at += 1u)
    {
        char named[CLI_NAME_MAX_LEN];
        if (cli_view_key(&(CliViewAtCfg){.at = view_at, .key_out = named}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = named, .other = s_west_key, .cap = CLI_NAME_MAX_LEN}))
        {
            cli_view_show(&(CliViewAtCfg){.at = view_at});
        }
    }
    char sender[CLI_COMMS_KEY];
    static const char *const s_send[1] = {CLI_ENTRY_GRANT};
    cli_check(EMBED_CALL(cli_comms_name.comms_register, CliCommsNameCfg, .name = "font/gutter-check",
                         .send_grant = s_send, .send_grants = 1u, .key_out = sender, .err_msg = &view_err),
              "a part that sends the macros of text entry registers");
    static const char *const s_bodies[2][2] = {{"input/compose", "{\"text\": \"ni\"}"},
                                               {"input/candidates", "{\"items\": [\"\xe4\xbd\xa0\", \"\xe5\xb0\xbc\"]}"}};
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        unsigned long long delivered = 0ULL;
        (void)EMBED_CALL(cli_comms_channel_err_msg.send, CliCommsChannelErrMsgCfg, .key = sender,
                         .channel = s_bodies[each][0], .body = s_bodies[each][1],
                         .size = cellul.len(&(CatenaFinitaCfg){.src = s_bodies[each][1], .cap = 256u}),
                         .delivered = &delivered, .err_msg = &view_err);
    }
    cli_check((cli_entry_state()->length == 2ULL) && (cli_entry_state()->candidates == 2u),
              "the text entry takes the composition and the list");
    const int list_x = before.x + (int)arith_round_f32(cell);
    const int list_y = GUI_CODE_LINE + (GUI_CODE_LINE / 2);
    memor.set(&(MemoriaCfg){.dst = raster.pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster.width * raster.height * sizeof(*raster.pixels)});
    EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .editor = &west, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .place = place, .scale = 100, .key = s_west_key);
    cli_check(pixel_at(&raster, list_x, list_y) != 0u, "the candidate list shows under the caret's row");
    cli_check(pixel_at(&raster, before.x + 1, GUI_CODE_LINE - 2) == palette->editor_text,
              "a line goes under the composition");
    unsigned long long cancelled = 0ULL;
    (void)EMBED_CALL(cli_comms_channel_err_msg.send, CliCommsChannelErrMsgCfg, .key = sender,
                     .channel = "input/cancel", .body = "{}", .size = 2ULL, .delivered = &cancelled,
                     .err_msg = &view_err);
    memor.set(&(MemoriaCfg){.dst = raster.pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster.width * raster.height * sizeof(*raster.pixels)});
    EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .editor = &west, .raster = &raster,
               .glyphs = &glyphs, .palette = palette, .place = place, .scale = 100, .key = s_west_key);
    cli_check(pixel_at(&raster, list_x, list_y) == 0u, "a cancel lets the list go");
    EMBED_CALL(cli_comms_process.leave, CliCommsProcessCfg, .key = sender);
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_west_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_west_key);

    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
    return cli_on_check();
}
