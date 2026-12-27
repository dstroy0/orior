// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// projectview.c: the rows of the Project (projectview.h). r2d_project.c lists them and file_rows.c draws each one. The
// scroll copies that of the Hierarchy of the game view (gameview_tree.c)
#include "projectview.h"
#include "../../../includes/window/file_rows.h"
#include "../r2d.h"
#include "../r2d_project.h"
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
    const int height = gameview_scaled(args, TREE_ROW_HEIGHT);
    return (height > 0) ? height : 1;
}

// the first row on show in `rect`. The last row stands at its foot at the most, also after a folder closes
static unsigned int project_first(const WorkCfg *args)
{
    const unsigned int count = EMBED_CALL(r2d_project.rows, R2dProjectCfg, .at = 0u);
    // the height of a body is not negative
    const unsigned int held = (unsigned int)(args->rect.height / project_row_height(args));
    const unsigned int most = (count > held) ? (count - held) : 0u;
    return (s_top < most) ? s_top : most;
}

// the row of the selected file, or the count of the rows where the tree has no such row
static unsigned int project_chosen(void)
{
    R2dProjectRow row;
    unsigned int at = 0u;
    while (EMBED_CALL(r2d_project.row, R2dProjectCfg, .at = at, .row_out = &row) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row.path, .other = s_chosen, .cap = PATH_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

void r2d_projectview_begun(const WorkCfg *args)
{
    EMBED_CALL(r2d_project.begun, R2dProjectCfg, .root = args->root);
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_chosen, .src = args->text, .cap = EMBED_SIZEOF(s_chosen));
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
            (void)EMBED_CALL(r2d_project.opened, R2dProjectCfg, .path = s_chosen, .open = 1);
            s_chosen[at] = '/';
            at += 1ULL;
        }
    }
    const unsigned int chosen = project_chosen();
    s_top = ((chosen < EMBED_CALL(r2d_project.rows, R2dProjectCfg, .at = 0u)) && (chosen > R2D_PROJECTVIEW_LEAD))
                ? (chosen - R2D_PROJECTVIEW_LEAD)
                : 0u;
}

void r2d_projectview_draw(const WorkCfg *args)
{
    const int height = project_row_height(args);
    Rect line = {args->rect.x, args->rect.y, args->rect.width, height};
    R2dProjectRow row;
    for (unsigned int at = project_first(args); (line.y < args->rect.y + args->rect.height) &&
                                                EMBED_CALL(r2d_project.row, R2dProjectCfg, .at = at, .row_out = &row);
         at += 1u)
    {
        const Rect shown = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = args->rect);
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row.path, .other = s_chosen, .cap = PATH_MAX_LEN))
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster, .rect = shown,
                       .color = args->palette->selection_idle);
        }
        // the place of a name is inside its path
        const char *const name = row.path + row.name_at;
        EMBED_CALL(window_file_rows.row, FileRowsCfg, .raster = args->raster, .palette = args->palette, .rect = line,
                   .clip = shown, .scale = args->frame->scale, .share = FIXED_ONE, .name = name,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PATH_MAX_LEN),
                   .color = row.dir ? args->palette->text : args->palette->text_2, .depth = row.depth, .dir = row.dir,
                   .open = row.open);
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
    if (at >= EMBED_CALL(r2d_project.rows, R2dProjectCfg, .at = 0u))
    {
        return 0;
    }
    *args->index_out = R2D_PROJECTVIEW_ROWS + at;
    return 1;
}

void r2d_projectview_pressed(const WorkCfg *args)
{
    R2dProjectRow row;
    if (!EMBED_CALL(r2d_project.row, R2dProjectCfg, .at = args->index - R2D_PROJECTVIEW_ROWS, .row_out = &row))
    {
        return;
    }
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_chosen, .src = row.path, .cap = EMBED_SIZEOF(s_chosen));
    if (row.dir)
    {
        if (!EMBED_CALL(r2d_project.opened, R2dProjectCfg, .path = row.path, .open = !row.open))
        {
            EMBED_CALL(notice_post, NoticesCfg, .text = command_line_message("r2d.project-too-many-open"), .failed = 1);
        }
        return;
    }
    if (args->clicks == 2u)
    {
        (void)EMBED_CALL(r2d_file_opened, R2dCfg, .text = s_chosen);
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
    EMBED_CALL(r2d_project.ended, R2dProjectCfg, .root = EMBED_NULL);
    s_chosen[0] = '\0';
    s_top = 0u;
}
