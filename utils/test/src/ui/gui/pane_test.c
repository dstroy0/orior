// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pane_test.c: the side pane's check through the explorer's and the problems' tables: a tool without a pane has no
// table and the side draws its title alone; the explorer's table lists a tree's folder and file as rows headed by the
// tree's name, a folder's row pressed opens it and a file's opens the file; the problems' table draws its own head in
// place of the pane's, the whole head offering the check, its rows of two heights; and a pointer leaving the side
// marks no row
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/command_line/commands.h"
#include "../../../../../ui/cli/src/text/text.h"
#include "../../../../../ui/gui/src/explorer.h"
#include "../../../../../ui/gui/src/problems.h"
#include "../cli/cli_check.h"

// the row `at` of the part's own rows: its label, command and args in `text`, with room for
// CLI_LABEL_MAX_LEN, CLI_LABEL_MAX_LEN and CLI_PATH_MAX_LEN, and the three pointers into it. 1, or 0 past the rows
static int own_row(unsigned int at, CliItem *item, char *text)
{
    if (!cli_menus_own_read(&(CliMenusCfg){.at = at, .item = item}))
    {
        return 0;
    }
    char *const label = text;
    char *const command = text + CLI_LABEL_MAX_LEN;
    char *const args = command + CLI_LABEL_MAX_LEN;
    VerbaLinea label_line = {label, CLI_LABEL_MAX_LEN, 0ULL};
    mmgr_line_put(&label_line, (item->label != NULL) ? item->label : "");
    (void)mmgr_line_finish(&label_line);
    VerbaLinea command_line = {command, CLI_LABEL_MAX_LEN, 0ULL};
    mmgr_line_put(&command_line, (item->command != NULL) ? item->command : "");
    (void)mmgr_line_finish(&command_line);
    VerbaLinea args_line = {args, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&args_line, (item->args != NULL) ? item->args : "");
    (void)mmgr_line_finish(&args_line);
    item->label = label;
    item->command = command;
    item->args = args;
    return 1;
}
#define OWN_ROW_TEXT (2u * CLI_LABEL_MAX_LEN + CLI_PATH_MAX_LEN)

// the file `relative` of the tree at `root` written with `text`, its folder put in place first
// every pixel of `raster` cleared to 0
static void raster_cleared(GuiRaster *raster)
{
    memor.set(&(MemoriaCfg){.dst = raster->pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster->width * raster->height * sizeof(*raster->pixels)});
}

// how many pixels of `rect` in `raster` are not 0
static unsigned int lit_count(const GuiRaster *raster, GuiRect rect)
{
    unsigned int lit = 0u;
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            // the rect lies inside the raster
            lit += (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] != 0u) ? 1u : 0u;
        }
    }
    return lit;
}

static void file_written(const char *root, const char *relative, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = relative, .joined = path);
    // the place past the path's last slash, 0 where it has none
    const unsigned long long past_slash =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}), .set = "/");
    if (past_slash != 0ULL)
    {
        path[past_slash - 1ULL] = '\0';
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
        path[past_slash - 1ULL] = '/';
    }
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES})),
              relative);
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
    GuiFrame frame = {0};
    EMBED_CALL(gui_frame_scale.layout, GuiFrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    EMBED_CALL(gui_frame_displayed.side, GuiFrameDisplayedCfg, .frame = &frame, .displayed = 1);
    GuiIcons icons;
    EMBED_CALL(gui_icons.init, GuiIconsCfg, .icons = &icons);
    GuiRaster raster;
    cli_check(EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");

    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "more") == NULL, "a tool without a pane has no table");
    GuiPane pane;
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &pane);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = NULL, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .icons = &icons, .palette = palette, .title = "Debug", .tree = "");
    cli_check(1, "the side draws its title alone for a tool without a pane");

    static char s_root[CLI_PATH_MAX_LEN];
    cli_check_folder("pane_tree", s_root);
    file_written(s_root, "src/main.c", "int main(void)\n{\n    return 0;\n}\n");
    file_written(s_root, "notes.txt", "one\n");
    const GuiPaneTable *const explorer = EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "explorer");
    cli_check(explorer == &gui_explorer_table, "the explorer tool has its table");
    EMBED_CALL(gui_pane.read, GuiPaneCfg, .table = explorer, .event = GUI_PANE_DISPLAYED, .root = s_root);
    cli_check(EMBED_CALL(explorer->rows, GuiPaneCfg, .table = explorer) == 2u, "the tree's folder and file are rows");
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(explorer->title, GuiPaneCfg, .tree = "pane_tree"),
                                           .cap = CLI_POOL_BYTES,
                                           .other = "pane_tree",
                                           .other_cap = 10u}),
              "the explorer's pane is headed by the tree's name");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = explorer, .pane_read = &pane, .frame = &frame, .raster = &raster,
               .glyphs = &glyphs, .icons = &icons, .palette = palette, .title = "Explorer", .tree = "pane_tree");
    GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0};
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = explorer, .row = 0u, .open_out = &open) &&
                  (EMBED_CALL(explorer->rows, GuiPaneCfg, .table = explorer) == 3u),
              "the folder's row pressed opens it, its file a row under it");
    cli_check(EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = explorer, .row = 1u, .open_out = &open) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = open.path, .cap = CLI_POOL_BYTES, .other = "src/main.c", .other_cap = 11u}) &&
                  !open.placed,
              "the file's row pressed opens the file");
    const GuiRect first =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = explorer, .frame = &frame, .pane_read = &pane, .row = 0u);
    cli_check(EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = explorer, .pane = &pane, .frame = &frame,
                         .glyphs = &glyphs, .x = first.x + 20, .y = first.y + 3) &&
                  (pane.pointed == 0),
              "the pointer on the folder's row marks it");
    cli_check(EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = explorer, .pane = &pane, .frame = &frame,
                         .glyphs = &glyphs, .x = frame.side.x + frame.side.width + 40, .y = first.y + 3) &&
                  (pane.pointed == GUI_PANE_NONE),
              "the pointer leaving the side marks no row");
    // the rows' menus are the catalog's Files and Explorer popups, each row run with the row's own path
    char read_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea read_err_msg = {read_text, sizeof(read_text), 0ULL};
    cli_check(EMBED_CALL(cli_commands.read, CliCommandsCfg, .err_msg = &read_err_msg), "the catalog is read");
    CliItem own_first;
    CliItem own_second;
    CliItem own_fourth;
    CliItem own_ninth;
    char own_first_text[OWN_ROW_TEXT];
    char own_second_text[OWN_ROW_TEXT];
    char own_fourth_text[OWN_ROW_TEXT];
    char own_ninth_text[OWN_ROW_TEXT];
    cli_check(EMBED_CALL(gui_pane.menu, GuiPaneCfg, .table = explorer, .row = 0u, .root = s_root) &&
                  (cli_menus_own_count() > 8u) && own_row(0u, &own_first, own_first_text) &&
                  own_row(3u, &own_fourth, own_fourth_text) && own_row(8u, &own_ninth, own_ninth_text) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.label, .cap = CLI_POOL_BYTES, .other = "Close", .other_cap = 6u}) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.args, .cap = CLI_POOL_BYTES, .other = "src", .other_cap = 4u}) &&
                  own_fourth.line &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_ninth.command, .cap = CLI_POOL_BYTES, .other = "file-copy-path", .other_cap = 15u}) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_ninth.args, .cap = CLI_POOL_BYTES, .other = "src", .other_cap = 4u}),
              "the open folder's menu closes it and copies its path");
    cli_check(EMBED_CALL(gui_pane.menu, GuiPaneCfg, .table = explorer, .row = 1u, .root = s_root) &&
                  own_row(0u, &own_first, own_first_text) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.label, .cap = CLI_POOL_BYTES, .other = "Open", .other_cap = 5u}) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.command, .cap = CLI_POOL_BYTES, .other = "file-open", .other_cap = 10u}) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.args, .cap = CLI_POOL_BYTES, .other = "src/main.c", .other_cap = 11u}),
              "the file's menu opens it");
    cli_check(
        EMBED_CALL(gui_pane.menu, GuiPaneCfg, .table = explorer, .row = GUI_PANE_OFF_ROWS, .root = s_root) &&
            (cli_menus_own_count() >= 2u) && own_row(0u, &own_first, own_first_text) &&
            own_row(1u, &own_second, own_second_text) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = own_first.command, .cap = CLI_POOL_BYTES, .other = "explorer-refresh", .other_cap = 17u}) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = own_second.command, .cap = CLI_POOL_BYTES, .other = "explorer-collapse", .other_cap = 18u}),
        "the pane's own menu lists again and collapses");
    cli_files_explorer_refresh();
    cli_check(EMBED_CALL(explorer->rows, GuiPaneCfg, .table = explorer) == 3u,
              "the explorer listed again is with its folder open");
    cli_files_explorer_collapse();
    cli_check(EMBED_CALL(explorer->rows, GuiPaneCfg, .table = explorer) == 2u, "the folders collapsed close");
    cli_check(cli_files_explorer_open(&(CliFilesExplorerCfg){.path = "src"}) &&
                  (EMBED_CALL(explorer->rows, GuiPaneCfg, .table = explorer) == 3u) &&
                  !cli_files_explorer_open(&(CliFilesExplorerCfg){.path = "notes.txt"}),
              "a folder opened by its path, a file not");
    CliExplorerRow listed;
    cli_check(cli_files_explorer_row(&(CliFilesExplorerCfg){.at = 1u, .row = &listed}) && (listed.depth == 1u) &&
                  !listed.dir &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = listed.path, .cap = CLI_PATH_MAX_LEN, .other = "src/main.c", .other_cap = 11u}) &&
                  cli_files_explorer_row(&(CliFilesExplorerCfg){.at = 0u, .row = &listed}) && listed.dir &&
                  listed.open && !cli_files_explorer_row(&(CliFilesExplorerCfg){.at = 3u, .row = &listed}),
              "the rows are the open folder's entries a level deeper, none past them");
    cli_check(cli_files_explorer_press(&(CliFilesExplorerCfg){.at = 0u}) && (cli_files_explorer_rows() == 2u) &&
                  cli_files_explorer_row(&(CliFilesExplorerCfg){.at = 0u, .row = &listed}) && !listed.open &&
                  cli_files_explorer_row(&(CliFilesExplorerCfg){.at = 1u, .row = &listed}) && (listed.depth == 0u) &&
                  cli_files_explorer_press(&(CliFilesExplorerCfg){.at = 0u}) && (cli_files_explorer_rows() == 3u),
              "a press closes the folder and the rows close over it, and a press opens it again");

    const GuiPaneTable *const problems = EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "problems");
    cli_check((problems == &gui_problems_table) && (problems->title == NULL), "the problems' table draws its own head");
    GuiPane problems_pane;
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane = &problems_pane);
    cli_check(EMBED_CALL(gui_pane.rows_top, GuiPaneCfg, .table = problems, .frame = &frame) ==
                  frame.side.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + GUI_PROBLEMS_HEAD,
              "the problems' rows are under the side's head, the line and the problems' head");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = problems, .pane_read = &problems_pane, .frame = &frame,
                         .glyphs = &glyphs, .x = frame.side.x + 20,
                         .y = frame.side.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE + (GUI_PROBLEMS_HEAD / 2)) ==
                  GUI_PROBLEMS_CHECK,
              "the whole problems' head offers the check");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = problems, .pane_read = &problems_pane, .frame = &frame,
                         .glyphs = &glyphs, .x = frame.side.x + 20, .y = frame.side.y + 10) == 0u,
              "the group's title offers no action");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = problems, .pane_read = &problems_pane, .frame = &frame,
               .raster = &raster, .glyphs = &glyphs, .icons = &icons, .palette = palette, .title = "Problems",
               .tree = "");
    unsigned int hit_row = 0u;
    cli_check(!EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = problems, .pane_read = &problems_pane, .frame = &frame,
                          .x = frame.side.x + 20, .y = frame.side.y + frame.side.height - 10, .row_pointer = &hit_row),
              "no problem is, so no row is pressed");

    // a field's rectangle in its row, inside the row's padding; a field drawn with the keys has its caret and a border
    // of its own; a button drawn colors its rectangle; and a choice the pointer is on is drawn apart from one it is not
    const GuiRect side = frame.side;
    const GuiPaneCfg drawing = {
        .frame = &frame, .raster = &raster, .glyphs = &glyphs, .palette = palette, .rect = side, .clip = side};
    const GuiRect field = EMBED_CALL(gui_pane_field.field_rect, GuiPaneFieldCfg, .pane = &drawing, .y = side.y + 40);
    cli_check((field.x > side.x) && ((field.x + field.width) < (side.x + side.width)) && (field.y >= side.y + 40) &&
                  (field.height > 0),
              "a field's rectangle lies in its row inside the row's padding");
    raster_cleared(&raster);
    EMBED_CALL(gui_pane_field.field_draw, GuiPaneFieldCfg, .pane = &drawing, .rect = field,
               .right = field.x + field.width, .text = "", .length = 0ULL, .placeholder = "Search", .keys = 0);
    const unsigned int quiet = lit_count(&raster, field);
    raster_cleared(&raster);
    EMBED_CALL(gui_pane_field.field_draw, GuiPaneFieldCfg, .pane = &drawing, .rect = field,
               .right = field.x + field.width, .text = "", .length = 0ULL, .placeholder = "Search", .keys = 1);
    const GuiColor keyed_edge = raster.pixels[((unsigned int)field.y * raster.width) + (unsigned int)field.x + 8u];
    cli_check((quiet != 0u) && (lit_count(&raster, field) != 0u), "a field is drawn with and without the keys");
    raster_cleared(&raster);
    EMBED_CALL(gui_pane_field.field_draw, GuiPaneFieldCfg, .pane = &drawing, .rect = field,
               .right = field.x + field.width, .text = "", .length = 0ULL, .placeholder = "Search", .keys = 0);
    cli_check(raster.pixels[((unsigned int)field.y * raster.width) + (unsigned int)field.x + 8u] != keyed_edge,
              "a field with the keys has a border of its own");
    raster_cleared(&raster);
    const GuiRect button = {side.x + 20, side.y + 100, 80, 24};
    EMBED_CALL(gui_pane_field.button_draw, GuiPaneFieldCfg, .pane = &drawing, .rect = button, .radius = 4,
               .color = palette->line);
    cli_check(lit_count(&raster, button) != 0u, "a button drawn colors its rectangle");
    const GuiRect choice = {side.x, side.y + 140, side.width, 26};
    raster_cleared(&raster);
    EMBED_CALL(gui_pane_field.choice_draw, GuiPaneFieldCfg, .pane = &drawing, .rect = choice, .text = "one",
               .length = 3ULL, .pointed = 0);
    const GuiColor plain_edge = raster.pixels[((unsigned int)(choice.y + 1) * raster.width) + (unsigned int)side.x +
                                              (unsigned int)(choice.width / 2)];
    raster_cleared(&raster);
    EMBED_CALL(gui_pane_field.choice_draw, GuiPaneFieldCfg, .pane = &drawing, .rect = choice, .text = "one",
               .length = 3ULL, .pointed = 1);
    cli_check(raster.pixels[((unsigned int)(choice.y + 1) * raster.width) + (unsigned int)side.x +
                            (unsigned int)(choice.width / 2)] != plain_edge,
              "a choice the pointer is on is drawn apart from one it is not");
    // a row's guides: none at depth 0, and each level further moves the x past them on by a guide's width
    const GuiRect guided = {0, 0, 400, 22};
    const int bare = EMBED_CALL(gui_pane.guides, GuiPaneCfg, .frame = &frame, .raster = &raster, .palette = palette,
                                .rect = guided, .clip = guided, .depth = 0u);
    const int one_deep = EMBED_CALL(gui_pane.guides, GuiPaneCfg, .frame = &frame, .raster = &raster, .palette = palette,
                                    .rect = guided, .clip = guided, .depth = 1u);
    const int two_deep = EMBED_CALL(gui_pane.guides, GuiPaneCfg, .frame = &frame, .raster = &raster, .palette = palette,
                                    .rect = guided, .clip = guided, .depth = 2u);
    cli_check((one_deep > bare) && ((two_deep - one_deep) == (one_deep - bare)),
              "each level of a row's guides moves the x past them on by one guide");
    // an arrow drawn whole inside its clip, and none where the clip cuts it
    memor.set(&(MemoriaCfg){.dst = raster.pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster.width * raster.height * sizeof(*raster.pixels)});
    EMBED_CALL(gui_pane.arrow_draw, GuiPaneCfg, .raster = &raster, .x = 100, .y = 100, .side = 10, .open = 1,
               .color = palette->text, .clip = (GuiRect){0, 0, 1440, 920});
    int lit = 0;
    for (unsigned int y = 100u; y < 110u; y += 1u)
    {
        for (unsigned int x = 100u; x < 110u; x += 1u)
        {
            lit |= raster.pixels[(y * raster.width) + x] != 0u;
        }
    }
    cli_check(lit, "an arrow inside its clip is drawn");
    memor.set(&(MemoriaCfg){.dst = raster.pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster.width * raster.height * sizeof(*raster.pixels)});
    EMBED_CALL(gui_pane.arrow_draw, GuiPaneCfg, .raster = &raster, .x = 100, .y = 100, .side = 10, .open = 0,
               .color = palette->text, .clip = (GuiRect){0, 0, 105, 920});
    lit = 0;
    for (unsigned int y = 100u; y < 110u; y += 1u)
    {
        for (unsigned int x = 100u; x < 110u; x += 1u)
        {
            lit |= raster.pixels[(y * raster.width) + x] != 0u;
        }
    }
    cli_check(!lit, "an arrow its clip cuts is not drawn at all");

    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    for (unsigned int at = 0u; at < GUI_ICON_CACHE_ENTRIES; at += 1u)
    {
        if (icons.entry[at].used)
        {
            icons.entry[at].mask_bits.cover = NULL;
            icons.entry[at].used = 0;
        }
    }
    icons.count = 0u;
    EMBED_CALL(gui_glyphs.free, GuiGlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
    return cli_on_check();
}
