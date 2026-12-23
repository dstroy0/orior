// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// projectview.c: the rows of the Project (projectview.h). The explorer of tabvla lists the tree and draws each row, and
// the scroll copies that of the Hierarchy of the game view (gameview_tree.c)
#include "projectview.h"
#include "../../gui/src/explorer.h"
#include "../r2d.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "gameview_inspector.h"
#include "viewpanels.h"

// the path of the selected file from the top of the tree, empty for none
static char s_chosen[PATH_MAX_LEN];

// the rows that show over the open file where the Project begins
#define R2D_PROJECTVIEW_LEAD 2u

// the first row on show, as the wheel moved it
static unsigned int s_top;

// the height of a row, 1 at least
static int project_row_height(const WorkCfg *args)
{
    const int height = gameview_scaled(args, GUI_PANE_ROW);
    return (height > 0) ? height : 1;
}

// the first row on show in `rect`. The last row stands at its foot at the most, also after a folder closes
static unsigned int project_first(const WorkCfg *args)
{
    const unsigned int count = cli_files_explorer_rows();
    // the height of a body is not negative
    const unsigned int held = (unsigned int)(args->rect.height / project_row_height(args));
    const unsigned int most = (count > held) ? (count - held) : 0u;
    return (s_top < most) ? s_top : most;
}

// the row of the selected file, or the count of the rows where the tree has no such row
static unsigned int project_chosen(void)
{
    CliExplorerRow row;
    unsigned int at = 0u;
    while (cli_files_explorer_row(&(CliFilesExplorerCfg){.at = at, .row = &row}) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row.path, .other = s_chosen, .cap = PATH_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

void r2d_projectview_begun(const WorkCfg *args)
{
    cli_files_explorer_show(&(CliFilesExplorerCfg){.root = args->root});
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_chosen, .src = args->text, .cap = sizeof(s_chosen));
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_chosen, .cap = PATH_MAX_LEN);
    // each folder over the file opened in turn, from the top. The path ends at the slash of the folder for one call
    unsigned long long at = 0ULL;
    while (at < length)
    {
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = s_chosen + at, .other = "/", .cap = length - at,
                         .other_cap = 2u, .other_len = 1u);
        if (at < length)
        {
            s_chosen[at] = '\0';
            (void)cli_files_explorer_open(&(CliFilesExplorerCfg){.path = s_chosen});
            s_chosen[at] = '/';
            at += 1ULL;
        }
    }
    const unsigned int chosen = project_chosen();
    s_top = ((chosen < cli_files_explorer_rows()) && (chosen > R2D_PROJECTVIEW_LEAD)) ? (chosen - R2D_PROJECTVIEW_LEAD)
                                                                                      : 0u;
}

void r2d_projectview_draw(const WorkCfg *args)
{
    // the rows show whole, with no slide of the side of tabvla
    WindowFrame frame = *args->frame;
    frame.side_share = FIXED_ONE;
    const int height = project_row_height(args);
    Rect line = {args->rect.x, args->rect.y, args->rect.width, height};
    CliExplorerRow row;
    for (unsigned int at = project_first(args); (line.y < args->rect.y + args->rect.height) &&
                                                cli_files_explorer_row(&(CliFilesExplorerCfg){.at = at, .row = &row});
         at += 1u)
    {
        const Rect shown = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = args->rect);
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row.path, .other = s_chosen, .cap = PATH_MAX_LEN))
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster, .rect = shown,
                       .color = args->palette->selection_idle);
        }
        EMBED_CALL(gui_explorer_table.row_draw, GuiPaneCfg, .table = &gui_explorer_table, .frame = &frame, .row = at,
                   .raster = args->raster, .glyphs = args->glyphs, .icons = args->icons, .palette = args->palette,
                   .rect = line, .clip = shown);
        line.y += height;
    }
}

int r2d_projectview_hit(const WorkCfg *args)
{
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->rect, .x = args->x, .y = args->y))
    {
        return 0;
    }
    // a place in the rectangle is at or below its top
    const unsigned int down = (unsigned int)((args->y - args->rect.y) / project_row_height(args));
    const unsigned int at = project_first(args) + down;
    if (at >= cli_files_explorer_rows())
    {
        return 0;
    }
    *args->index_out = R2D_PROJECTVIEW_ROWS + at;
    return 1;
}

void r2d_projectview_pressed(const WorkCfg *args)
{
    CliExplorerRow row;
    const CliFilesExplorerCfg place = {.at = args->index - R2D_PROJECTVIEW_ROWS, .row = &row};
    if (!cli_files_explorer_row(&place))
    {
        return;
    }
    // the path of a row lasts as long as its listing, and a press on a folder can change that
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_chosen, .src = row.path, .cap = sizeof(s_chosen));
    if (!cli_files_explorer_press(&place) && (args->clicks == 2u))
    {
        (void)EMBED_CALL(r2d_file_opened, R2dCfg, .r2d = &g_r2d, .text = s_chosen);
    }
}

void r2d_projectview_wheel(const WorkCfg *args)
{
    const long long asked = (long long)project_first(args) + (long long)args->rows;
    // the first row takes its own bound at each read, and so only a place below 0 stops here
    s_top = (unsigned int)((asked < 0LL) ? 0LL : asked);
}

void r2d_projectview_ended(void)
{
    cli_files_explorer_end();
    s_chosen[0] = '\0';
    s_top = 0u;
}
