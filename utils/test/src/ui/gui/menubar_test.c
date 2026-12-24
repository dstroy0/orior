// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// menubar_test.c: the menu bar's check. A menu asked for at a point is there, turned in from the window's edges. A
// menu too long for the window is no taller than the window less 3.5rem, and it scrolls. The wheel over it moves its
// rows a hundred pixels a notch, no further than its last. The menu scrolls a row marked anew into view, and a menu
// opened anew is at its first row
#include "../../../../../includes/command_line/commands.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/top_menu.h"
#include "../../../../../ui/gui/src/menubar.h"
#include "../cli/cli_check.h"

// The row `at` of the part's own rows: its label, command and args in `text`, and the three pointers into it. The text
// has room for LABEL_MAX_LEN, LABEL_MAX_LEN and PATH_MAX_LEN. 1, or 0 past the rows
static int own_row(unsigned int at, CommandLineItem *item, char *text)
{
    if (!menus_own_read(&(MenusCfg){.at = at, .item = item}))
    {
        return 0;
    }
    char *const label = text;
    char *const command = text + LABEL_MAX_LEN;
    char *const args = command + LABEL_MAX_LEN;
    VerbaLinea label_line = {label, LABEL_MAX_LEN, 0ULL};
    mmgr_line_put(&label_line, (item->label != NULL) ? item->label : "");
    (void)mmgr_line_finish(&label_line);
    VerbaLinea command_line = {command, LABEL_MAX_LEN, 0ULL};
    mmgr_line_put(&command_line, (item->command != NULL) ? item->command : "");
    (void)mmgr_line_finish(&command_line);
    VerbaLinea args_line = {args, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&args_line, (item->args != NULL) ? item->args : "");
    (void)mmgr_line_finish(&args_line);
    item->label = label;
    item->command = command;
    item->args = args;
    return 1;
}
#define OWN_ROW_TEXT (2u * LABEL_MAX_LEN + PATH_MAX_LEN)

#define MENUBAR_TEST_ROWS 60u

static CommandLineItem s_rows[MENUBAR_TEST_ROWS];
// rows that the reader cannot choose, so that a menu of them opens with no row marked
static CommandLineItem s_lines[MENUBAR_TEST_ROWS];

// the row of the open menu the pixel at x, y is on, the rows' count where it is on none
static unsigned int row_at(const GuiMenubar *menubar, int x, int y)
{
    unsigned int level = 0u;
    unsigned int index = MENUBAR_TEST_ROWS;
    const unsigned int hit = EMBED_CALL(gui_menubar_x.hit, GuiMenubarXCfg, .menubar_read = menubar, .scale = 100,
                                        .x = x, .y = y, .level = &level, .index = &index);
    return (hit == CLI_HIT_MENU_ROW) ? index : MENUBAR_TEST_ROWS + 1u;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = gui_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    Glyphs glyphs;
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &glyphs, .faces = gui_glyph_faces(), .err_msg = &why))
    {
        mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    WindowFrame frame = {0};
    // the check's bar holds the most tools a bar holds
    frame.top_menu_tools_count = TOP_MENU_TOOLS;
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    // The bar's tools: the first tool stands in the tools row, and the pointer on its middle is on it. Off the tools
    // the pointer is on none
    const Rect first_tool =
        EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = &frame, .tools = &frame.top_menu_tools, .which = 0u);
    cli_check((first_tool.width > 0) && EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                                   .rect = frame.top_menu_tools, .x = first_tool.x, .y = first_tool.y),
              "the first tool stands in the tools row");
    cli_check(EMBED_CALL(window_top_menu.tools_hit, TopMenuCfg, .frame = &frame, .tools = &frame.top_menu_tools,
                         .x = first_tool.x + (first_tool.width / 2), .y = first_tool.y + (first_tool.height / 2)) == 0u,
              "the pointer on the first tool's middle is on it");
    cli_check(EMBED_CALL(window_top_menu.tools_hit, TopMenuCfg, .frame = &frame, .tools = &frame.top_menu_tools,
                         .x = frame.top_menu_tools.x - 30,
                         .y = first_tool.y + (first_tool.height / 2)) == TOP_MENU_TOOL_NONE,
              "and off the tools is on none");
    for (unsigned int at = 0u; at < MENUBAR_TEST_ROWS; at += 1u)
    {
        s_rows[at] = (CommandLineItem){"Row", "row", "", "", "", "", 0, 0, 0, 0, 0u};
        s_lines[at] = (CommandLineItem){"Row", "", "", "", "", "", 0, 0, 0, 0, 0u};
    }
    menus_own_open(
        &(MenusCfg){.rows = s_rows, .count = MENUBAR_TEST_ROWS, .place = MENU_PLACE_POINT, .x = 300, .y = 100});
    static GuiMenubar menubar;
    EMBED_CALL(gui_menubar.init, GuiMenubarCfg, .menubar = &menubar);
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = &menubar, .glyphs = &glyphs, .frame = &frame);
    const Rect menu = menubar.menu_rect[0];
    cli_check(menu.height == (920 - 56), "a menu too long for the window is no taller than the window less 3.5rem");
    cli_check((menu.x == 300) && (menu.y == 4),
              "turned up from the window's foot, it is at the window's top edge less its margin");
    const int first_y = menu.y + MENU_PAD + (ITEM_HEIGHT / 2);
    cli_check(row_at(&menubar, 310, first_y) == 0u, "unscrolled, its first row is at its top");

    cli_check(EMBED_CALL(gui_menubar_glyphs_frame_x.wheel, GuiMenubarGlyphsFrameXCfg, .menubar = &menubar,
                         .glyphs = &glyphs, .frame = &frame, .x = 310, .y = first_y, .rows = 3),
              "the wheel over a menu is the menu's");
    cli_check(row_at(&menubar, 310, first_y) == (unsigned int)((100 + (ITEM_HEIGHT / 2)) / ITEM_HEIGHT),
              "a notch scrolls its rows a hundred pixels");
    cli_check(!EMBED_CALL(gui_menubar_glyphs_frame_x.wheel, GuiMenubarGlyphsFrameXCfg, .menubar = &menubar,
                          .glyphs = &glyphs, .frame = &frame, .x = 100, .y = 400, .rows = 3),
              "the wheel away from the menus is not theirs");
    (void)EMBED_CALL(gui_menubar_glyphs_frame_x.wheel, GuiMenubarGlyphsFrameXCfg, .menubar = &menubar,
                     .glyphs = &glyphs, .frame = &frame, .x = 310, .y = first_y, .rows = 300);
    const int last_y = menu.y + menu.height - MENU_PAD - (ITEM_HEIGHT / 2);
    cli_check(row_at(&menubar, 310, last_y) == (MENUBAR_TEST_ROWS - 1u),
              "scrolled to its end, its last row is at its foot and no further");

    menus_row_move(&(MenusCfg){.level = 0u, .at = 2u});
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = &menubar, .glyphs = &glyphs, .frame = &frame);
    cli_check(row_at(&menubar, 310, menu.y + 1 + (ITEM_HEIGHT / 2)) == 2u,
              "a row marked anew above the rows displayed is scrolled to the top");
    (void)EMBED_CALL(gui_menubar_glyphs_frame_x.wheel, GuiMenubarGlyphsFrameXCfg, .menubar = &menubar,
                     .glyphs = &glyphs, .frame = &frame, .x = 310, .y = first_y, .rows = 3);
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = &menubar, .glyphs = &glyphs, .frame = &frame);
    cli_check(row_at(&menubar, 310, first_y) != 0u,
              "the same row still marked leaves the rows where the wheel moved them");

    menus_own_open(
        &(MenusCfg){.rows = s_rows, .count = MENUBAR_TEST_ROWS, .place = MENU_PLACE_POINT, .x = 300, .y = 100});
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = &menubar, .glyphs = &glyphs, .frame = &frame);
    cli_check(row_at(&menubar, 310, first_y) == 0u, "a menu opened anew is at its first row");

    // A menu at a point drawn: its line has a round turn at every corner. Thus each corner pixel is short of the line's
    // color at the edge's middle, at the top and the foot alike
    static PaletteOwn own;
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &own, .scheme = SCHEME_DARK);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "a raster to draw the menu on");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1440, 920},
               .color = own.colors.deep);
    menus_own_open(
        &(MenusCfg){.rows = s_lines, .count = MENUBAR_TEST_ROWS, .place = MENU_PLACE_POINT, .x = 300, .y = 100});
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = &menubar, .glyphs = &glyphs, .frame = &frame);
    EMBED_CALL(gui_menubar_glyphs_frame.menus_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &menubar,
               .raster = &raster, .glyphs = &glyphs, .palette = &own.colors, .frame = &frame);
    const Rect drawn = menubar.menu_rect[0];
    const Color line_pixel =
        raster.pixels[((unsigned int)(drawn.y + (drawn.height / 2)) * raster.width) + (unsigned int)drawn.x];
    const Color head_corner = raster.pixels[((unsigned int)drawn.y * raster.width) + (unsigned int)drawn.x];
    const Color foot_corner =
        raster.pixels[((unsigned int)(drawn.y + drawn.height - 1) * raster.width) + (unsigned int)drawn.x];
    cli_check(line_pixel != own.colors.deep, "the menu's line colors its left edge");
    cli_check((head_corner != line_pixel) && (foot_corner != line_pixel),
              "the menu's corners are short of its line's color at the top and the foot alike");
    cli_check(head_corner == foot_corner, "the foot's corner is rounded as the top's is");

    // the catalog's titles positioned across the bar, each wide and in a row, and drawn on it. And titles given as a
    // stage of the claim positioned them, taken as they are
    char catalog_text[ERR_MSG_MAX_LEN];
    VerbaLinea catalog_err_msg = {catalog_text, sizeof(catalog_text), 0ULL};
    cli_check(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &catalog_err_msg), "the catalog is read");
    EMBED_CALL(gui_menubar_bar.titles_layout, GuiMenubarBarCfg, .menubar = &menubar, .glyphs = &glyphs,
               .frame = &frame);
    int titles_in_row = menubar.titles != 0u;
    for (unsigned int at = 1u; at < menubar.titles; at += 1u)
    {
        titles_in_row = titles_in_row && (menubar.title[at].rect.width > 0) &&
                        (menubar.title[at].rect.x >= menubar.title[at - 1u].rect.x + menubar.title[at - 1u].rect.width);
    }
    cli_check(titles_in_row, "the titles are positioned one after another across the bar");
    const Rect first_title = menubar.title[0].rect;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1440, 920},
               .color = own.colors.deep);
    EMBED_CALL(gui_menubar_glyphs_frame.titles_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &menubar,
               .raster = &raster, .glyphs = &glyphs, .palette = &own.colors, .frame = &frame);
    int title_drawn = 0;
    for (int y = first_title.y; y < first_title.y + first_title.height; y += 1)
    {
        for (int x = first_title.x; x < first_title.x + first_title.width; x += 1)
        {
            // the title's rect lies inside the raster
            title_drawn |= raster.pixels[((unsigned int)y * raster.width) + (unsigned int)x] != own.colors.deep;
        }
    }
    cli_check(title_drawn, "the first title is drawn on the bar");
    const GuiTitle staged[1] = {{0u, 0, (Rect){100, 2, 40, 20}}};
    EMBED_CALL(gui_menubar_frame.titles_alloc, GuiMenubarFrameCfg, .menubar = &menubar, .glyphs = &glyphs,
               .frame = &frame, .title = staged, .count = 1u, .folded_from = 1u);
    cli_check((menubar.titles == 1u) && (menubar.title[0].rect.x == 100) && (menubar.folded_from == 1u),
              "titles a stage positioned are taken as they are");

    // a part's own rows built as a press asks for its menu: a row with its words, a line and the catalog's item
    char read_text[ERR_MSG_MAX_LEN];
    VerbaLinea read_err_msg = {read_text, sizeof(read_text), 0ULL};
    cli_check(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &read_err_msg), "the catalog is read");
    menus_own_begin();
    menus_own_row(&(MenusCfg){.item = &(CommandLineItem){"Open", "file-open", "", "a b.txt", "", "", 0, 0, 0, 0, 0u}});
    menus_own_line();
    cli_check(menus_own_named(&(MenusCfg){.command = "close-all", .item_args = ""}),
              "the catalog's item is added by its command");
    const unsigned int built = menus_own_count();
    CommandLineItem own_first;
    CommandLineItem own_second;
    CommandLineItem own_third;
    char own_first_text[OWN_ROW_TEXT];
    char own_second_text[OWN_ROW_TEXT];
    char own_third_text[OWN_ROW_TEXT];
    cli_check((built == 3u) && own_row(0u, &own_first, own_first_text) && own_row(1u, &own_second, own_second_text) &&
                  own_row(2u, &own_third, own_third_text) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.label, .cap = POOL_BYTES, .other = "Open", .other_cap = 5u}) &&
                  own_second.line &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_third.command, .cap = POOL_BYTES, .other = "close-all", .other_cap = 10u}) &&
                  (own_third.label[0] != '\0'),
              "the rows are as built, the catalog's with its label");
    cli_check((menus_own_word(&(MenusCfg){.item_args = own_first.args}) != NULL) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = menus_own_word(&(MenusCfg){.item_args = own_first.args}),
                                               .cap = POOL_BYTES,
                                               .other = "a b.txt",
                                               .other_cap = 8u}),
              "a row's word is its args as the part passed them, a path with a space one word");
    cli_check(menus_own_word(&(MenusCfg){.item_args = own_third.args}) == NULL,
              "a catalog item's pattern reads as no word");
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = menus_own_word(&(MenusCfg){.item_args = "[on|off]"}),
                                           .cap = POOL_BYTES,
                                           .other = "[on|off]",
                                           .other_cap = 9u}),
              "a word located outside the catalog is the row's, whatever it reads as");
    menus_own_open(&(MenusCfg){.rows = NULL, .count = built, .place = MENU_PLACE_POINT, .x = 300, .y = 100});
    CommandLineItem read;
    cli_check(menus_row(&(MenusCfg){.level = 0u, .at = 0u, .item = &read}) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = read.command, .cap = POOL_BYTES, .other = "file-open", .other_cap = 10u}) &&
                  !menus_selectable(&(MenusCfg){.level = 0u, .at = 1u}),
              "the rows built open as a menu, its line not selectable");

    EMBED_CALL(window_glyphs.free, GlyphsCfg, .glyphs = &glyphs);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
