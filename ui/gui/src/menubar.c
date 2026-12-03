// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// menubar.c: the menu bar. What is open, the marks, and what the reader can choose are the menus' own, read where they
// are (commands.c). This file works out where each title and menu is, and which pixel is on what.
#include "menubar.h"
#include "../../../includes/arith/arith.h"
#include "../../cli/src/command_line/pool.h"

#include "../../../includes/glass/glass.h"
#include "../../../includes/window/top_menu.h"

// the max titles the bar shows at a window width in the page's pixels, narrowest last, as the page folds them
typedef struct
{
    int width;
    unsigned int titles;
} GuiTitlesAt;

static const GuiTitlesAt s_titles_at[] = {{1600, GUI_MENUBAR_TITLES}, {1440, 13u}, {1280, 11u}, {1120, 9u}, {0, 7u}};

void gui_menubar_init(const GuiMenubarCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = args->menubar, .val = 0, .bytes = sizeof(*args->menubar)});
    args->menubar->pointed = -1;
}

typedef struct
{
    unsigned long long *length;
    const GuiMenubar *menubar;
    const GuiTitle *title;
    GuiGlyphs *glyphs;
    unsigned int size;
    int scale;
    const CliItem *row;
    unsigned int level;
    unsigned int index;
    int x;
    int y;
    GuiMenubar *menubar_out;
    const GuiFrame *frame;
    const GuiRect *adjacent;
    GuiRaster *raster;
} MenubarCtx;

// a title's label: the menu's title, or the folded mark
EMBED_INLINE const char *menubar_title_text(const MenubarCtx *args)
{
    unsigned long long *length = args->length;
    if (args->title->folded)
    {
        *length = 3ULL;
        return "\xe2\x80\xa6";
    }
    const char *const title =
        cli_menu_title_text(&(CliMenusCfg){.menu = cli_menu_title_menu(&(CliMenusCfg){.at = args->title->menu})});
    *length = cellul.len(&(CatenaFinitaCfg){.src = title, .cap = CLI_LABEL_MAX_LEN});
    return title;
}

// the row `index` of the menu open at `level`, an empty line past its rows
EMBED_INLINE CliItem menubar_row(const MenubarCtx *args)
{
    CliItem item = {"", "", "", "", "", "", 0, 1, 0, 0, 0u};
    (void)cli_menus_row(&(CliMenusCfg){.level = args->level, .at = args->index, .item = &item});
    return item;
}

// a title's width for its text: the text and its padding each side
EMBED_INLINE int menubar_title_width(const MenubarCtx *args)
{
    GuiGlyphs *glyphs = args->glyphs;
    unsigned int size = args->size;
    int scale = args->scale;
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(menubar_title_text, MenubarCtx, .menubar = args->menubar, .title = args->title, .length = &length);
    return (int)arith_round_f32(EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = glyphs,
                                           .face = GUI_FACE_HEAD, .size = size, .text = text, .length = length)) +
           (2 * EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TITLE_PAD, .scale = scale));
}

// a row's height: a line's or an item's
EMBED_INLINE int menubar_row_height(const MenubarCtx *args)
{
    int scale = args->scale;
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                      .pixels = args->row->line ? GUI_MENU_LINE_HEIGHT : GUI_ITEM_HEIGHT, .scale = scale);
}

// a row's label's start from its left at the scale. It is further in where any row of the open menu at `level` shows a
// state on or off, which sets every label in
EMBED_INLINE int menubar_label_x(const MenubarCtx *args)
{
    const unsigned int level_rows = cli_menus_level_rows(&(CliMenusCfg){.level = args->level});
    int checks = 0;
    unsigned int at = 0u;
    while ((at < level_rows) && !checks)
    {
        const CliItem row = EMBED_CALL(menubar_row, MenubarCtx, .level = args->level, .index = at);
        checks = row.checks[0] != '\0';
        at += 1u;
    }
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                      .pixels = checks ? GUI_ITEM_CHECKS_PAD_X : GUI_ITEM_PAD_X, .scale = args->scale);
}

// the rectangle of the row `index` of the open menu at `level`, at its rows' scroll
EMBED_INLINE GuiRect menubar_row_rect(const MenubarCtx *args)
{
    const GuiMenubar *menubar = args->menubar;
    int scale = args->scale;
    const GuiRect menu = menubar->menu_rect[args->level];
    const int pad = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_PAD, .scale = scale);
    int y = menu.y + pad - menubar->scrolled[args->level];
    for (unsigned int at = 0u; at < args->index; at += 1u)
    {
        const CliItem row = EMBED_CALL(menubar_row, MenubarCtx, .level = args->level, .index = at);
        y += EMBED_CALL(menubar_row_height, MenubarCtx, .row = &row, .scale = scale);
    }
    const CliItem row = EMBED_CALL(menubar_row, MenubarCtx, .level = args->level, .index = args->index);
    return (GuiRect){menu.x + pad, y, menu.width - (2 * pad),
                     EMBED_CALL(menubar_row_height, MenubarCtx, .row = &row, .scale = scale)};
}

// the menu at `level` sized for its rows, no taller than the window less GUI_MENU_HEIGHT_SPARE, with the height its
// rows take kept. Its top left goes at x, y, turned in from the window's edges. Where it opens beside an item,
// `adjacent` is that item's rectangle. It goes to the item's other side where the right has no room
static void menubar_menu_position(const MenubarCtx *args)
{
    GuiMenubar *menubar = args->menubar_out;
    GuiGlyphs *glyphs = args->glyphs;
    const unsigned int level_rows = cli_menus_level_rows(&(CliMenusCfg){.level = args->level});
    const int scale = args->frame->scale;
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = (int)GUI_HEAD_SIZE, .scale = scale);
    const unsigned int keys_size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                            .pixels = (int)GUI_KEYS_SIZE, .scale = scale);
    const int pad = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_PAD, .scale = scale);
    const int item_pad =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_ITEM_PAD_X, .scale = scale);
    const int label_x =
        EMBED_CALL(menubar_label_x, MenubarCtx, .menubar = menubar, .level = args->level, .scale = scale);
    const int gap = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_ITEM_GAP, .scale = scale);
    int pixel_width =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_WIDTH_MIN, .scale = scale);
    int pixel_height = 2 * pad;
    for (unsigned int at = 0u; at < level_rows; at += 1u)
    {
        const CliItem row = EMBED_CALL(menubar_row, MenubarCtx, .level = args->level, .index = at);
        pixel_height += EMBED_CALL(menubar_row_height, MenubarCtx, .row = &row, .scale = scale);
        if (row.line)
        {
            continue;
        }
        const float label =
            EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = glyphs, .face = GUI_FACE_HEAD,
                       .size = size, .text = row.label,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = row.label, .cap = CLI_LABEL_MAX_LEN}));
        const float right =
            (row.list != 0u)
                ? (float)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 8, .scale = scale)
                : EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = glyphs,
                             .face = GUI_FACE_CODE, .size = keys_size, .text = row.keys,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = row.keys, .cap = CLI_LABEL_MAX_LEN}));
        const int needed = (int)arith_round_f32(label + (float)gap + right) + label_x + item_pad + (2 * pad);
        pixel_width = (needed > pixel_width) ? needed : pixel_width;
    }
    const int edge = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_EDGE, .scale = scale);
    // the window's sides are far inside what an int represents
    const int window_width = (int)args->frame->width;
    const int window_height = (int)args->frame->height;
    int left = args->x;
    if ((args->adjacent != NULL) && (left + pixel_width > window_width - edge))
    {
        left = args->adjacent->x - pixel_width +
               EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_ADJACENT, .scale = scale);
    }
    left = (left > window_width - pixel_width - edge) ? window_width - pixel_width - edge : left;
    left = (left < edge) ? edge : left;
    menubar->content[args->level] = pixel_height;
    const int tallest = window_height - EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                   .pixels = GUI_MENU_HEIGHT_SPARE, .scale = scale);
    pixel_height = (pixel_height > tallest) ? tallest : pixel_height;
    int top = args->y;
    if (top + pixel_height > window_height - edge)
    {
        top = (args->adjacent != NULL) ? window_height - edge - pixel_height : args->y - pixel_height;
    }
    top = (top < edge) ? edge : top;
    menubar->menu_rect[args->level] = (GuiRect){left, top, pixel_width, pixel_height};
}

// the rows of the open menu at `level` scrolled no further than their ends
EMBED_INLINE void menubar_scroll_clamp(const MenubarCtx *args)
{
    GuiMenubar *const menubar = args->menubar_out;
    const int max = menubar->content[args->level] - menubar->menu_rect[args->level].height;
    int scrolled = menubar->scrolled[args->level];
    scrolled = (scrolled > max) ? max : scrolled;
    menubar->scrolled[args->level] = (scrolled < 0) ? 0 : scrolled;
}

// the rows of the open menu at `level` scrolled as it takes its place. A menu opened anew is at its first row. A row
// marked anew scrolls into view by the least that shows it whole, as a browser scrolls what takes the keys
static void menubar_scroll_layout(const MenubarCtx *args)
{
    GuiMenubar *const menubar = args->menubar_out;
    const unsigned int at_level = args->level;
    const int level_pointed = cli_menus_level_pointed(&(CliMenusCfg){.level = at_level});
    const unsigned int level_rows = cli_menus_level_rows(&(CliMenusCfg){.level = at_level});
    const unsigned int level_serial = cli_menus_level_serial(&(CliMenusCfg){.level = at_level});
    if (level_serial != menubar->serial[at_level])
    {
        menubar->serial[at_level] = level_serial;
        menubar->scrolled[at_level] = 0;
        menubar->pointed_seen[at_level] = -1;
    }
    // the marked row is among the rows past the test
    if ((level_pointed >= 0) && (level_pointed != menubar->pointed_seen[at_level]) &&
        ((unsigned int)level_pointed < level_rows))
    {
        int top = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_PAD, .scale = args->scale);
        for (unsigned int at = 0u; at < (unsigned int)level_pointed; at += 1u)
        {
            const CliItem row = EMBED_CALL(menubar_row, MenubarCtx, .level = at_level, .index = at);
            top += EMBED_CALL(menubar_row_height, MenubarCtx, .row = &row, .scale = args->scale);
        }
        const CliItem pointed =
            EMBED_CALL(menubar_row, MenubarCtx, .level = at_level, .index = (unsigned int)level_pointed);
        const int bottom = top + EMBED_CALL(menubar_row_height, MenubarCtx, .row = &pointed, .scale = args->scale);
        const int visible = menubar->menu_rect[at_level].height;
        if (top < menubar->scrolled[at_level])
        {
            menubar->scrolled[at_level] = top;
        }
        else if (bottom > (menubar->scrolled[at_level] + visible))
        {
            menubar->scrolled[at_level] = bottom - visible;
        }
    }
    menubar->pointed_seen[at_level] = level_pointed;
    EMBED_CALL(menubar_scroll_clamp, MenubarCtx, .menubar_out = menubar, .level = at_level);
}

void gui_menubar_menus_layout(const GuiMenubarBarCfg *args)
{
    GuiMenubar *const menubar = args->menubar;
    if ((cli_menus_levels() == 0u) || ((cli_menus_open_title() >= 0) && (menubar->titles == 0u)))
    {
        return;
    }
    if (cli_menus_open_title() < 0)
    {
        // a menu that the reader asked for has its top left at its point, or at the terminal's key field. That is the
        // panel's foot at its left, the one-pixel field that it gives the keys
        const int keys = cli_menus_place() == CLI_MENU_PLACE_TERMINAL_KEYS;
        EMBED_CALL(menubar_menu_position, MenubarCtx, .menubar_out = menubar, .glyphs = args->glyphs,
                   .frame = args->frame, .level = 0u, .x = keys ? args->frame->terminal.x : cli_menus_x(),
                   .y = keys ? (args->frame->terminal.y + args->frame->terminal.height) : cli_menus_y(),
                   .adjacent = NULL);
    }
    else
    {
        // the open title is not negative past the test, and a title the bar no longer shows opens from the last it
        // does
        const unsigned int open = ((unsigned int)cli_menus_open_title() < menubar->titles)
                                      ? (unsigned int)cli_menus_open_title()
                                      : (menubar->titles - 1u);
        EMBED_CALL(menubar_menu_position, MenubarCtx, .menubar_out = menubar, .glyphs = args->glyphs,
                   .frame = args->frame, .level = 0u, .x = menubar->title[open].rect.x,
                   .y = args->frame->top_menu.y + args->frame->top_menu.height +
                        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_BELOW,
                                   .scale = args->frame->scale),
                   .adjacent = NULL);
    }
    EMBED_CALL(menubar_scroll_layout, MenubarCtx, .menubar_out = menubar, .level = 0u, .scale = args->frame->scale);
    for (unsigned int level = 1u; (level < cli_menus_levels()) && (level < GUI_MENU_LEVELS); level += 1u)
    {
        const int opened = cli_menus_level_opened(&(CliMenusCfg){.level = level - 1u});
        // the row that its items open from is among the rows. Where nothing names it, the menu follows the one before
        const GuiRect adjacent = (opened >= 0)
                                     ? EMBED_CALL(menubar_row_rect, MenubarCtx, .menubar = menubar, .level = level - 1u,
                                                  .index = (unsigned int)opened, .scale = args->frame->scale)
                                     : menubar->menu_rect[level - 1u];
        EMBED_CALL(menubar_menu_position, MenubarCtx, .menubar_out = menubar, .glyphs = args->glyphs,
                   .frame = args->frame, .level = level,
                   .x = adjacent.x + adjacent.width -
                        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_ADJACENT,
                                   .scale = args->frame->scale),
                   .y = adjacent.y - EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_ABOVE,
                                                .scale = args->frame->scale),
                   .adjacent = &adjacent);
        EMBED_CALL(menubar_scroll_layout, MenubarCtx, .menubar_out = menubar, .level = level,
                   .scale = args->frame->scale);
    }
}

void gui_menubar_titles_alloc(const GuiMenubarFrameCfg *args)
{
    memor.cpy(&(MemoriaCfg){
        .dst = args->menubar->title, .src = args->title, .bytes = (unsigned long long)args->count * sizeof(GuiTitle)});
    args->menubar->titles = args->count;
    args->menubar->folded_from = args->folded_from;
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = args->menubar, .glyphs = args->glyphs,
               .frame = args->frame);
}

void gui_menubar_titles_layout(const GuiMenubarBarCfg *args)
{
    GuiMenubar *const menubar = args->menubar;
    const unsigned int count = cli_menu_titles();
    menubar->titles = 0u;
    // the bar moves under a pointer stationary, which marks no title until it moves, while a menu open saves its
    // own
    if (cli_menus_levels() == 0u)
    {
        menubar->pointed = -1;
    }
    if (count == 0u)
    {
        return;
    }
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = (int)GUI_HEAD_SIZE, .scale = args->frame->scale);
    unsigned int max = GUI_MENUBAR_TITLES;
    for (unsigned int at = 0u; at < sizeof(s_titles_at) / sizeof(s_titles_at[0]); at += 1u)
    {
        if ((int)args->frame->width >= EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                  .pixels = s_titles_at[at].width, .scale = args->frame->scale))
        {
            max = s_titles_at[at].titles;
            break;
        }
    }
    // the room that the titles have: from the bar's start to where the tree's name keeps its room, with the eye's room
    // before it. The claim gives the eye's room up as it runs
    const long long logo_capacity =
        ((long long)(GUI_FIXED_ONE - args->frame->claim.claim) *
         (long long)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENUBAR_LOGO_CAPACITY,
                               .scale = args->frame->scale)) /
        GUI_FIXED_ONE;
    // the capacity is less than the window's width: it is far inside what an int represents
    const int start = args->frame->top_menu.x +
                      EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENUBAR_START,
                                 .scale = args->frame->scale) +
                      (int)logo_capacity;
    const int capacity_end =
        args->frame->controls.x - EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                             .pixels = GUI_MENUBAR_NAME_CAPACITY, .scale = args->frame->scale);
    const int margin_x = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TITLE_MARGIN_X,
                                    .scale = args->frame->scale);
    const int margin_y = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TITLE_MARGIN_Y,
                                    .scale = args->frame->scale);
    const int pixel_height = args->frame->top_menu.height - (2 * margin_y);
    GuiTitle folded = {0u, 1, {0, 0, 0, 0}};
    const int folded_width = EMBED_CALL(menubar_title_width, MenubarCtx, .menubar = menubar, .title = &folded,
                                        .glyphs = args->glyphs, .size = size, .scale = args->frame->scale);
    int x = start;
    menubar->folded_from = count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        GuiTitle title = {at, 0, {0, 0, 0, 0}};
        const int pixel_width = EMBED_CALL(menubar_title_width, MenubarCtx, .menubar = menubar, .title = &title,
                                           .glyphs = args->glyphs, .size = size, .scale = args->frame->scale);
        // the title fits where it and the folded title after it would, or it is the last and fits alone
        const int reach =
            x + margin_x + pixel_width + margin_x + (((at + 1u) < count) ? (margin_x + folded_width + margin_x) : 0);
        const int fits =
            (menubar->titles < max) && (reach <= capacity_end) && ((menubar->titles + 1u) < GUI_MENUBAR_TITLES);
        if (!fits)
        {
            menubar->folded_from = at;
            break;
        }
        title.rect = (GuiRect){x + margin_x, args->frame->top_menu.y + margin_y, pixel_width, pixel_height};
        menubar->title[menubar->titles] = title;
        menubar->titles += 1u;
        x += margin_x + pixel_width + margin_x;
    }
    if (menubar->folded_from < count)
    {
        folded.rect = (GuiRect){x + margin_x, args->frame->top_menu.y + margin_y, folded_width, pixel_height};
        menubar->title[menubar->titles] = folded;
        menubar->titles += 1u;
    }
    EMBED_CALL(gui_menubar_bar.menus_layout, GuiMenubarBarCfg, .menubar = menubar, .glyphs = args->glyphs,
               .frame = args->frame);
}

// the title at x, y, -1 for none
EMBED_INLINE int menubar_title_at(const MenubarCtx *args)
{
    for (unsigned int at = 0u; at < args->menubar->titles; at += 1u)
    {
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->menubar->title[at].rect,
                       .x = args->x, .y = args->y))
        {
            // the titles are fewer than an int counts
            return (int)at;
        }
    }
    return -1;
}

int gui_menubar_holds(const GuiMenubarXCfg *args)
{
    unsigned int level = 0u;
    unsigned int index = 0u;
    return EMBED_CALL(gui_menubar_x.hit, GuiMenubarXCfg, .menubar_read = args->menubar_read, .scale = args->scale,
                      .x = args->x, .y = args->y, .level = &level, .index = &index) != CLI_HIT_NONE;
}

// Whether the list `list`, or a list of its rows, holds an item that runs the command `command`. The rows of each list
// go in a cell of the read's own, given back before the call returns. The search goes CLI_MENU_LEVELS lists deep
static int menubar_list_holds(unsigned int list, const char *command, unsigned int depth)
{
    const unsigned int count = cli_rows_count(&(CliMenusCfg){.list = list});
    CliItem *const rows =
        ((depth < CLI_MENU_LEVELS) && (count != 0u)) ? cli_items_alloc(&(CliMenusCfg){.count = count}) : NULL;
    const unsigned int read =
        (rows != NULL) ? cli_menu_rows(&(CliMenusCfg){.list = list, .items = rows, .capacity = count}) : 0u;
    int holds = 0;
    unsigned int at = 0u;
    while (!holds && (at < read))
    {
        holds = ((rows[at].command != NULL) &&
                 cellul.eq(&(CatenaFinitaCfg){.src = rows[at].command, .other = command, .cap = CLI_LABEL_MAX_LEN})) ||
                ((rows[at].list != 0u) && menubar_list_holds(rows[at].list, command, depth + 1u));
        at += 1u;
    }
    if (rows != NULL)
    {
        cli_items_release(&(CliMenusCfg){.items = rows});
    }
    return holds;
}

// the item's row in the open menu at `level`, scrolled into the menu's view by the least that shows it whole. On pass
// 0 the row is the item's own, and on pass 1 the row of a list on the way to it. 1, or 0 where the menu has none
static int menubar_level_item_rect(const GuiMenubarItemCfg *args, unsigned int pass, unsigned int level)
{
    for (unsigned int at = 0u; at < cli_menus_level_rows(&(CliMenusCfg){.level = level - 1u}); at += 1u)
    {
        const CliItem row = EMBED_CALL(menubar_row, MenubarCtx, .level = level - 1u, .index = at);
        int found = 0;
        if (pass == 0u)
        {
            found = !row.line && (row.command != NULL) &&
                    cellul.eq(&(CatenaFinitaCfg){.src = row.command, .other = args->command, .cap = CLI_LABEL_MAX_LEN});
        }
        else
        {
            found = (row.list != 0u) && (row.command == NULL || row.command[0] == '\0') &&
                    menubar_list_holds(row.list, args->command, 0u);
        }
        if (found)
        {
            const GuiRect menu = args->menubar->menu_rect[level - 1u];
            const GuiRect row_at = EMBED_CALL(menubar_row_rect, MenubarCtx, .menubar = args->menubar,
                                              .level = level - 1u, .index = at, .scale = args->scale);
            const int pad =
                EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_PAD, .scale = args->scale);
            const int above = (menu.y + pad) - row_at.y;
            const int below = (row_at.y + row_at.height) - (menu.y + menu.height - pad);
            args->menubar->scrolled[level - 1u] -= (above > 0) ? above : 0;
            args->menubar->scrolled[level - 1u] += (below > 0) ? below : 0;
            EMBED_CALL(menubar_scroll_clamp, MenubarCtx, .menubar_out = args->menubar, .level = level - 1u);
            *args->rect_out = EMBED_CALL(menubar_row_rect, MenubarCtx, .menubar = args->menubar, .level = level - 1u,
                                         .index = at, .scale = args->scale);
            return 1;
        }
    }
    return 0;
}

int gui_menubar_item_rect(const GuiMenubarItemCfg *args)
{
    // the item's own row where an open menu shows it, else the row of a list on the way to it, the deepest menu first
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        for (unsigned int level = cli_menus_levels(); level > 0u; level -= 1u)
        {
            if (menubar_level_item_rect(args, pass, level))
            {
                return 1;
            }
        }
    }
    // where no menu is open, the title of the menu that holds it on the bar
    for (unsigned int at = 0u; (cli_menus_levels() == 0u) && (at < args->menubar->titles); at += 1u)
    {
        const unsigned int menu = cli_menu_title_menu(&(CliMenusCfg){.at = args->menubar->title[at].menu});
        if (menubar_list_holds(cli_menu_list(&(CliMenusCfg){.menu = menu}), args->command, 0u))
        {
            *args->rect_out = args->menubar->title[at].rect;
            return 1;
        }
    }
    return 0;
}

unsigned int gui_menubar_hit(const GuiMenubarXCfg *args)
{
    const GuiMenubar *const menubar = args->menubar_read;
    const int title = EMBED_CALL(menubar_title_at, MenubarCtx, .menubar = menubar, .x = args->x, .y = args->y);
    if (title >= 0)
    {
        // the title is among the titles
        *args->index = (unsigned int)title;
        return CLI_HIT_MENU_TITLE;
    }
    for (unsigned int level = cli_menus_levels(); level > 0u; level -= 1u)
    {
        if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = menubar->menu_rect[level - 1u],
                        .x = args->x, .y = args->y))
        {
            continue;
        }
        *args->level = level - 1u;
        // a pixel in the menu on no row names a place past its rows, where the reader can choose nothing
        *args->index = cli_menus_level_rows(&(CliMenusCfg){.level = level - 1u});
        for (unsigned int at = 0u; at < cli_menus_level_rows(&(CliMenusCfg){.level = level - 1u}); at += 1u)
        {
            if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                           .rect = EMBED_CALL(menubar_row_rect, MenubarCtx, .menubar = menubar, .level = level - 1u,
                                              .index = at, .scale = args->scale),
                           .x = args->x, .y = args->y))
            {
                *args->index = at;
                break;
            }
        }
        return CLI_HIT_MENU_ROW;
    }
    return CLI_HIT_NONE;
}

int gui_menubar_move(const GuiMenubarGlyphsFrameXCfg *args)
{
    const int title = EMBED_CALL(menubar_title_at, MenubarCtx, .menubar = args->menubar, .x = args->x, .y = args->y);
    const int changed = title != args->menubar->pointed;
    args->menubar->pointed = title;
    return changed;
}

int gui_menubar_wheel(const GuiMenubarGlyphsFrameXCfg *args)
{
    GuiMenubar *const menubar = args->menubar;
    for (unsigned int level = cli_menus_levels(); level > 0u; level -= 1u)
    {
        if ((level <= GUI_MENU_LEVELS) &&
            EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = menubar->menu_rect[level - 1u],
                       .x = args->x, .y = args->y))
        {
            // a notch's pixels at the scale, a third of them a row: a wheel's turn and a scale are far inside an int
            menubar->scrolled[level - 1u] +=
                (args->rows * EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_MENU_NOTCH_PIXELS,
                                         .scale = args->frame->scale)) /
                GUI_MENU_NOTCH_ROWS;
            EMBED_CALL(menubar_scroll_clamp, MenubarCtx, .menubar_out = menubar, .level = level - 1u);
            return 1;
        }
    }
    return 0;
}

void gui_menubar_titles_draw(const GuiMenubarGlyphsFrameCfg *args)
{
    GuiRaster *raster = args->raster;
    GuiGlyphs *glyphs = args->glyphs;
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = (int)GUI_HEAD_SIZE, .scale = args->frame->scale);
    // the titles are in the bar's pane, the slat its edge shows
    const GuiRect pane = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->frame->top_menu_band,
                                    .other = args->frame->top_menu);
    const int open = cli_menus_open_title();
    for (unsigned int at = 0u; at < args->menubar_read->titles; at += 1u)
    {
        const GuiTitle *const title = &args->menubar_read->title[at];
        // the titles are fewer than an int counts
        const int lit = ((int)at == open) || ((int)at == args->menubar_read->pointed);
        if (lit)
        {
            // a title lit is a button of glass in the hover's tint
            EMBED_CALL(
                gui_glass_button.draw, GuiGlassButtonCfg, .raster = raster,
                .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = title->rect, .other = pane),
                .radius = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                   .pixels = GUI_TITLE_RADIUS, .scale = args->frame->scale),
                .tint = args->palette->top_menu_title_hover, .grain = args->palette->grain,
                .lip = args->palette->button_line,
                .lip_width =
                    EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = args->frame->scale));
        }
        unsigned long long length = 0ULL;
        const char *const text = EMBED_CALL(menubar_title_text, MenubarCtx, .menubar = args->menubar_read,
                                            .title = title, .length = &length);
        const int baseline =
            EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = glyphs, .face = GUI_FACE_HEAD,
                       .size = size, .top = title->rect.y, .pixel_height = title->rect.height);
        (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                         .face = GUI_FACE_HEAD, .size = size,
                         .x_f32 =
                             (float)(title->rect.x + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                                .pixels = GUI_TITLE_PAD, .scale = args->frame->scale)),
                         .y = baseline, .text = text, .length = length,
                         .color = lit ? args->palette->top_menu_bright : args->palette->top_menu_title, .clip = pane);
    }
}

void gui_menubar_menus_draw(const GuiMenubarGlyphsFrameCfg *args)
{
    GuiRaster *raster = args->raster;
    GuiGlyphs *glyphs = args->glyphs;
    const int scale = args->frame->scale;
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = (int)GUI_HEAD_SIZE, .scale = scale);
    const unsigned int keys_size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                            .pixels = (int)GUI_KEYS_SIZE, .scale = scale);
    const int item_pad =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_ITEM_PAD_X, .scale = scale);
    const int check_x =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_ITEM_CHECK_X, .scale = scale);
    for (unsigned int level = 0u; (level < cli_menus_levels()) && (level < GUI_MENU_LEVELS); level += 1u)
    {
        const int menu_opened = cli_menus_level_opened(&(CliMenusCfg){.level = level});
        const int menu_pointed = cli_menus_level_pointed(&(CliMenusCfg){.level = level});
        const unsigned int menu_rows = cli_menus_level_rows(&(CliMenusCfg){.level = level});
        const GuiRect menu_rect = args->menubar_read->menu_rect[level];
        const int label_x =
            EMBED_CALL(menubar_label_x, MenubarCtx, .menubar = args->menubar_read, .level = level, .scale = scale);
        // the menu's surface, and its line round it, rounded at every corner as the surface is
        const unsigned int radius = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                             .pixels = GUI_MENU_RADIUS, .scale = scale);
        EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster, .rect = menu_rect,
                   .radius = radius, .color = args->palette->surface);
        const int thick = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = scale);
        EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster, .rect = menu_rect,
                   .radius = radius, .stroke = thick, .color = args->palette->widget_line);
        // the rows scroll under the border, each drawn as much of it as shows inside
        const GuiRect inner = {menu_rect.x + thick, menu_rect.y + thick, menu_rect.width - (2 * thick),
                               menu_rect.height - (2 * thick)};
        for (unsigned int at = 0u; at < menu_rows; at += 1u)
        {
            const CliItem item = EMBED_CALL(menubar_row, MenubarCtx, .level = level, .index = at);
            const CliItem *const row = &item;
            const GuiRect rect = EMBED_CALL(menubar_row_rect, MenubarCtx, .menubar = args->menubar_read, .level = level,
                                            .index = at, .scale = scale);
            const GuiRect displayed =
                EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = rect, .other = inner);
            if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = displayed))
            {
                continue;
            }
            if (row->line)
            {
                const int inset = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 6, .scale = scale);
                EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                           .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                              .one = (GuiRect){rect.x + inset, rect.y + (rect.height / 2),
                                                               rect.width - (2 * inset), thick},
                                              .other = inner),
                           .color = args->palette->line);
                continue;
            }
            // the rows are fewer than an int counts
            if ((int)at == menu_pointed)
            {
                EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster, .rect = displayed,
                           .radius = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 4,
                                                              .scale = scale),
                           .color = args->palette->selection);
            }
            else if ((int)at == menu_opened)
            {
                EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster, .rect = displayed,
                           .radius = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 4,
                                                              .scale = scale),
                           .color = args->palette->selection_idle);
            }
            const int baseline =
                EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = glyphs, .face = GUI_FACE_HEAD,
                           .size = size, .top = rect.y, .pixel_height = rect.height);
            // the reader can always choose a row of items, and a state shows on only as the window answers it
            const int disabled = (row->list == 0u) && !cli_menus_selectable(&(CliMenusCfg){.level = level, .at = at});
            const int checked = (row->checks[0] != '\0') && cli_menus_checked(&(CliMenusCfg){.rows = row});
            const GuiColor color = disabled ? args->palette->text_3 : args->palette->text;
            if (checked)
            {
                (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster,
                                 .glyphs = glyphs, .face = GUI_FACE_HEAD, .size = size,
                                 .x_f32 = (float)(rect.x + check_x), .y = baseline, .text = "\xe2\x9c\x93",
                                 .length = 3ULL, .color = args->palette->signal, .clip = displayed);
            }
            (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                             .face = GUI_FACE_HEAD, .size = size, .x_f32 = (float)(rect.x + label_x), .y = baseline,
                             .text = row->label,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = row->label, .cap = CLI_LABEL_MAX_LEN}),
                             .color = color, .clip = displayed);
            const unsigned long long keys_length =
                cellul.len(&(CatenaFinitaCfg){.src = row->keys, .cap = CLI_LABEL_MAX_LEN});
            const int arm = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 3, .scale = scale);
            const int middle = rect.y + (rect.height / 2);
            if ((row->list != 0u) && ((middle - arm) >= displayed.y) &&
                ((middle + arm) < (displayed.y + displayed.height)))
            {
                // a chevron that points to where the items open, drawn where all of it shows
                const int tip_x = rect.x + rect.width - item_pad;
                EMBED_CALL(gui_raster_color_x_0.line, GuiRasterColorX0Cfg, .raster = raster, .x0 = tip_x - arm,
                           .y0 = middle - arm, .x1 = tip_x, .y1 = middle, .color = color);
                EMBED_CALL(gui_raster_color_x_0.line, GuiRasterColorX0Cfg, .raster = raster, .x0 = tip_x - arm,
                           .y0 = middle + arm, .x1 = tip_x, .y1 = middle, .color = color);
            }
            else if ((row->list == 0u) && (keys_length != 0ULL))
            {
                const float keys_width =
                    EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = glyphs,
                               .face = GUI_FACE_CODE, .size = keys_size, .text = row->keys, .length = keys_length);
                (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster,
                                 .glyphs = glyphs, .face = GUI_FACE_CODE, .size = keys_size,
                                 .x_f32 = (float)(rect.x + rect.width - item_pad) - keys_width, .y = baseline,
                                 .text = row->keys, .length = keys_length, .color = args->palette->text_3,
                                 .clip = displayed);
            }
        }
    }
}
