// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// consoleview.c: the tabs of the foot, and the rows of the Project and of the Console (consoleview.h). The rows copy
// those of the inspector of the game view (gameview_inspector.c)
#include "consoleview.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "gameview.h"
#include "gameview_inspector.h"
#include "projectview.h"

// the width of the count of a row and of Clear, in unscaled pixels
#define CONSOLEVIEW_COUNT 48
#define CONSOLEVIEW_CLEAR 56

static const char s_clear[] = "Clear";

// The rows under the last row on show, as the wheel moved them. At 0 a new row comes on show
static unsigned int s_under;

// 1 where the Console is on show in the foot of `laid`
static int consoleview_shown(const R2dViewPanels *laid)
{
    return (laid->foot_on == R2D_FOOT_CONSOLE) && (laid->body[R2D_PANEL_FOOT].height > 0);
}

// The work in the body of the foot, with 1 into `shown` where the Project is on show there
static WorkCfg consoleview_inside(const WorkCfg *args, const R2dViewPanels *laid, int *shown)
{
    WorkCfg inside = *args;
    inside.rect = laid->body[R2D_PANEL_FOOT];
    *shown = (laid->foot_on == R2D_FOOT_PROJECT) && (inside.rect.height > 0);
    return inside;
}

// the whole rows that the foot holds
static unsigned int consoleview_held(const WorkCfg *args, const R2dViewPanels *laid)
{
    // the height of a body is not negative, and the height of a row is 2 at least
    return (unsigned int)(laid->body[R2D_PANEL_FOOT].height / gameview_row_height(args));
}

// the most rows that can stand under the last row on show
static unsigned int consoleview_most(const WorkCfg *args, const R2dViewPanels *laid)
{
    const unsigned int rows = EMBED_CALL(r2d_console.rows, R2dConsoleCfg, .at = 0u);
    const unsigned int held = consoleview_held(args, laid);
    return (rows > held) ? (rows - held) : 0u;
}

// the first row on show
static unsigned int consoleview_first(const WorkCfg *args, const R2dViewPanels *laid)
{
    const unsigned int most = consoleview_most(args, laid);
    return most - ((s_under < most) ? s_under : most);
}

// the place of Clear, at the right of the row of the tabs
static Rect consoleview_clear(const WorkCfg *args, const R2dViewPanels *laid)
{
    const Rect head = laid->head[R2D_PANEL_FOOT];
    const int wide = gameview_scaled(args, CONSOLEVIEW_CLEAR);
    return (Rect){head.x + head.width - wide, head.y, wide, head.height};
}

// The row at `line`: its text at the left. The count stands at the right where the text came more than one time
static void consoleview_row_draw(const WorkCfg *args, Rect line, const R2dConsoleRow *row)
{
    const int pad = gameview_scaled(args, R2D_GAMEVIEW_PAD);
    const int wide = gameview_scaled(args, CONSOLEVIEW_COUNT);
    const Rect text = {line.x + pad, line.y, line.width - (2 * pad) - wide, line.height};
    gameview_text_draw(args, text, row->text, row->length, args->palette->text, args->rect);
    if (row->times < 2u)
    {
        return;
    }
    char count[16];
    VerbaLinea times = mmgr_line_over(count, EMBED_SIZEOF(count));
    mmgr_line_decimal(&times, row->times, 1u);
    const embed_word length = mmgr_line_finish(&times);
    gameview_text_draw(args, (Rect){text.x + text.width + pad, line.y, wide, line.height}, count, length,
                       args->palette->status_quiet, args->rect);
}

void r2d_consoleview_draw(const WorkCfg *args, const R2dViewPanels *laid)
{
    int project = 0;
    WorkCfg inside = consoleview_inside(args, laid, &project);
    if (project)
    {
        r2d_projectview_draw(&inside);
        return;
    }
    if (!consoleview_shown(laid))
    {
        return;
    }
    gameview_text_draw(args, consoleview_clear(args, laid), s_clear, EMBED_SIZEOF(s_clear) - 1u, args->palette->text_2,
                       laid->head[R2D_PANEL_FOOT]);
    const int height = gameview_row_height(args);
    Rect line = {inside.rect.x, inside.rect.y, inside.rect.width, height};
    const R2dConsoleRow *row = EMBED_NULL;
    for (unsigned int at = consoleview_first(args, laid);
         (line.y < inside.rect.y + inside.rect.height) &&
         EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = at, .row_out = &row);
         at += 1u)
    {
        consoleview_row_draw(&inside, line, row);
        line.y += height;
    }
}

int r2d_consoleview_hit(const WorkCfg *args, const R2dViewPanels *laid)
{
    for (unsigned int tab = 0u; tab < R2D_FOOTS; tab += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->foot[tab], .x = args->x,
                       .y = args->y))
        {
            *args->index_out = R2D_CONSOLEVIEW_TABS + tab;
            return 1;
        }
    }
    int project = 0;
    const WorkCfg inside = consoleview_inside(args, laid, &project);
    if (project)
    {
        return r2d_projectview_hit(&inside);
    }
    if (!consoleview_shown(laid))
    {
        return 0;
    }
    const int cleared = EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = consoleview_clear(args, laid),
                                   .x = args->x, .y = args->y);
    const int rowed = EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->body[R2D_PANEL_FOOT],
                                 .x = args->x, .y = args->y);
    if (!cleared && !rowed)
    {
        return 0;
    }
    *args->index_out = cleared ? R2D_CONSOLEVIEW_CLEAR : R2D_CONSOLEVIEW_ROWS;
    return 1;
}

int r2d_consoleview_pressed(const WorkCfg *args)
{
    if ((args->index >= R2D_PROJECTVIEW_ROWS) && (args->index < R2D_PANEL_SPACES))
    {
        r2d_projectview_pressed(args);
        return 1;
    }
    if ((args->index < R2D_CONSOLEVIEW_TABS) || (args->index > R2D_CONSOLEVIEW_ROWS))
    {
        return 0;
    }
    if (args->index < R2D_CONSOLEVIEW_CLEAR)
    {
        EMBED_CALL(r2d_view_panels.footed, R2dViewPanelsCfg, .at = args->index - R2D_CONSOLEVIEW_TABS);
    }
    else if (args->index == R2D_CONSOLEVIEW_CLEAR)
    {
        EMBED_CALL(r2d_console.cleared, R2dConsoleCfg, .at = 0u);
        s_under = 0u;
    }
    return 1;
}

int r2d_consoleview_wheel(const WorkCfg *args, const R2dViewPanels *laid)
{
    int project = 0;
    const WorkCfg inside = consoleview_inside(args, laid, &project);
    if ((!project && !consoleview_shown(laid)) ||
        !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->body[R2D_PANEL_FOOT], .x = args->x,
                    .y = args->y))
    {
        return 0;
    }
    if (project)
    {
        r2d_projectview_wheel(&inside);
        return 1;
    }
    const long long most = (long long)consoleview_most(args, laid);
    const long long had = most - (long long)consoleview_first(args, laid);
    const long long asked = had - (long long)args->rows;
    // the rows under lie from 0 to `most`, inside an unsigned int
    s_under = (unsigned int)((asked < 0LL) ? 0LL : ((asked > most) ? most : asked));
    return 1;
}
