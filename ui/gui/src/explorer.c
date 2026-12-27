// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// explorer.c: the explorer's rows as the listing is. A file's mark is its type's as the page's icons draw them,
// else the first two characters of its type quieter
#include "explorer.h"

#include "../../../includes/develop/editor/view.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/text/text.h"

typedef struct
{
    const char *name;
    unsigned long long length;
    char *text;
    unsigned int at;
} ExplorerCtx;

// the theme whose icons the marks consult first, EMBED_NULL for none
static const CliTheme *s_theme;

// the color an icon's text names: one of `palette` by name, else a hex value, else none: 1 with the color into
// `color_out`, or 0
EMBED_INLINE int explorer_icon_color(const FileMarkCfg *args)
{
    if ((args->name[0] == '\0') || (args->palette == EMBED_NULL))
    {
        return 0;
    }
    const unsigned int count = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = args->palette);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char named[FILE_MARK_MAX];
        EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = args->palette, .at = at, .name = named,
                   .size = EMBED_SIZEOF(named));
        if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->name, .cap = EMBED_SIZEOF(named)}))
        {
            *args->color_out =
                EMBED_CALL(window_palette_at.name_color, PaletteAtCfg, .palette = args->palette, .at = at);
            return 1;
        }
    }
    return EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = args->name,
                      .length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_THEME_COLOR_TEXT}),
                      .current = 0xff000000u, .color_pointer = args->color_out);
}

// the mark of the icon that the theme has for the name, or FILE_MARK_NONE where the theme has none (file_rows.h)
static unsigned int explorer_theme_mark(const FileMarkCfg *args)
{
    const CliThemeIcon *const icon = EMBED_CALL(cli_theme_name.icon_match, CliThemeNameCfg, .theme_read = s_theme,
                                                .name = args->name, .length = args->length);
    if (icon == EMBED_NULL)
    {
        return FILE_MARK_NONE;
    }
    VerbaLinea line = mmgr_line_over(args->text, FILE_MARK_MAX);
    mmgr_line_put(&line, icon->mark);
    (void)mmgr_line_finish(&line);
    return ((args->color_out != EMBED_NULL) && EMBED_CALL(explorer_icon_color, FileMarkCfg, .name = icon->color,
                                                          .palette = args->palette, .color_out = args->color_out))
               ? FILE_MARK_OWN
               : 0u;
}

void gui_explorer_theme_set(const GuiExplorerThemeCfg *args)
{
    s_theme = args->theme_read;
    window_file_rows_marks_from((s_theme != EMBED_NULL) ? explorer_theme_mark : EMBED_NULL);
}

// the pane's head: the tree's name
static const char *explorer_title(const GuiPaneCfg *args)
{
    return (args->tree != EMBED_NULL) ? args->tree : "";
}

static unsigned int explorer_rows(const GuiPaneCfg *args)
{
    (void)args;
    return cli_files_explorer_rows();
}

// the row of the file the editor shows, its path the displayed view's; a view's place is far inside an int
static int explorer_current(const GuiPaneCfg *args)
{
    (void)args;
    const int displayed = editor_view_displayed();
    char displayed_path[PATH_MAX_LEN];
    const int named =
        (displayed >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path});
    CliExplorerRow listed;
    for (unsigned int at = 0u; named && cli_files_explorer_row(&(CliFilesExplorerCfg){.at = at, .row = &listed});
         at += 1u)
    {
        if (!listed.dir &&
            cellul.eq(&(CatenaFinitaCfg){.src = listed.path, .other = displayed_path, .cap = PATH_MAX_LEN}))
        {
            // the rows are far fewer than an int counts
            return (int)at;
        }
    }
    return GUI_PANE_NONE;
}

// one row drawn: its guides, its arrow, its icon or mark, and its name
static void explorer_row_draw(const GuiPaneCfg *args)
{
    CliExplorerRow listed;
    if (!cli_files_explorer_row(&(CliFilesExplorerCfg){.at = args->row, .row = &listed}))
    {
        return;
    }
    // a folder takes the text color, a file the second color, and a file that git ignores the quieter one
    const Color file = listed.ignored ? args->palette->text_3 : args->palette->text_2;
    EMBED_CALL(window_file_rows.row, FileRowsCfg, .raster = args->raster, .palette = args->palette, .rect = args->rect,
               .clip = args->clip, .scale = args->frame->scale, .share = args->frame->side_share, .name = listed.name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = listed.name, .cap = PATH_MAX_LEN}),
               .color = listed.dir ? args->palette->text : file, .depth = listed.depth, .dir = listed.dir,
               .open = listed.open);
}

float gui_explorer_file_draw(const GuiExplorerFileCfg *args)
{
    const GuiPaneCfg *const pane = args->pane;
    return EMBED_CALL(window_file_rows.file, FileRowsCfg, .raster = pane->raster, .palette = pane->palette,
                      .rect = pane->rect, .clip = args->clip, .scale = pane->frame->scale,
                      .share = pane->frame->side_share, .x = args->x, .name = args->name, .length = args->length,
                      .folder = args->folder, .folder_length = args->folder_length, .color = args->color);
}

// a folder's row pressed opens or closes it; a file's opens the file
static int explorer_press(const GuiPaneCfg *args)
{
    CliExplorerRow row;
    const int listed = cli_files_explorer_row(&(CliFilesExplorerCfg){.at = args->row, .row = &row});
    if (cli_files_explorer_press(&(CliFilesExplorerCfg){.at = args->row}) || !listed || row.dir)
    {
        return 0;
    }
    *args->open_out = (GuiPaneOpen){row.path, {0ULL, 0ULL}, 0};
    return 1;
}

// the tree listed as the pane shows
static void explorer_read(const GuiPaneCfg *args)
{
    if (args->event == GUI_PANE_DISPLAYED)
    {
        cli_files_explorer_show(&(CliFilesExplorerCfg){.root = args->root});
    }
}

// the menu of a row, or the pane's own off its rows
static int explorer_menu(const GuiPaneCfg *args)
{
    return cli_files_explorer_menu(&(CliFilesExplorerCfg){.at = args->row});
}

// Return the text of the row `row` and put its byte count into `length_out`. Return EMBED_NULL if there is no such row.
static const char *explorer_row_text(const GuiPaneCfg *args)
{
    static CliExplorerRow s_row_read;
    if (!cli_files_explorer_row(&(CliFilesExplorerCfg){.at = args->row, .row = &s_row_read}))
    {
        *args->length_out = 0ULL;
        return EMBED_NULL;
    }
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = s_row_read.name, .cap = PATH_MAX_LEN});
    return s_row_read.name;
}

static const GuiPaneTable s_pane_table = {
    .row_text = explorer_row_text,
    .tool = "explorer",
    .title = explorer_title,
    .rows = explorer_rows,
    .row_draw = explorer_row_draw,
    .current = explorer_current,
    .press = explorer_press,
    .read = explorer_read,
    .menu = explorer_menu,
};

const GuiPaneTable *gui_explorer_pane_table(void)
{
    return &s_pane_table;
}
