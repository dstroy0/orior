// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_tree.c: the Hierarchy of the game view (gameview_tree.h). The rows, the lines and the arrows copy those of
// the skeleton view (skeletonview_draw.c), with the sizes of the panes of tabvla (ui/gui/src/pane.h). The scroll of the
// host moves the rows, as it moves those of the skeleton view
#include "gameview_tree.h"
#include "../../gui/src/pane.h"
#include "../game/game_editor.h"
#include "../game/game_tree.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "gameview.h"

// the width of the box of an arrow, in unscaled pixels
#define GAMEVIEW_TREE_TWISTY 16

// `pixels` of the page at the scale of the frame
static int tree_scaled(const WorkCfg *args, int pixels)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = pixels, .scale = args->frame->scale);
}

// the height of a row, 1 at least
static int tree_row_height(const WorkCfg *args)
{
    const int height = tree_scaled(args, GUI_PANE_ROW);
    return (height > 0) ? height : 1;
}

// the count of the rows of the tree
static unsigned int tree_count(void)
{
    return EMBED_CALL(r2d_game_tree.seen, R2dGameTreeCfg, .at = 0u);
}

// the whole rows that `body` holds
static unsigned int tree_held(const WorkCfg *args, Rect body)
{
    // the height of a body is not negative
    return (unsigned int)(body.height / tree_row_height(args));
}

// The first row on show in `body`. The last row stands at its foot at the most, also after an arrow closes rows
static unsigned int tree_first(const WorkCfg *args, Rect body)
{
    const unsigned int count = tree_count();
    const unsigned int held = tree_held(args, body);
    const unsigned int most = (count > held) ? (count - held) : 0u;
    const unsigned int scroll = (args->work != NULL) ? args->work->scroll : args->work_read->scroll;
    return (scroll < most) ? scroll : most;
}

// the box of the arrow of a row at `line`, stepped in by its depth
static Rect tree_arrow(const WorkCfg *args, Rect line, unsigned int depth)
{
    // the depth of a row is 2 at most
    return (Rect){line.x + tree_scaled(args, GUI_PANE_PAD_LEFT) + ((int)depth * tree_scaled(args, GUI_PANE_GUIDE)),
                  line.y, tree_scaled(args, GAMEVIEW_TREE_TWISTY), line.height};
}

// the part of `rect` inside the body filled with `color`
static void tree_fill(const WorkCfg *args, Rect rect, Color color)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = args->rect),
               .color = color);
}

// One row at `line`: the line of each row over it, then its arrow where rows stand under it, then its name
static void tree_row_draw(const WorkCfg *args, Rect line, const R2dGameTreeRow *row)
{
    const int one = tree_scaled(args, 1);
    const int side = tree_scaled(args, GUI_PANE_ARROW);
    if (row->lit != 0u)
    {
        tree_fill(args, line, args->palette->selection_idle);
    }
    for (unsigned int level = 0u; level < row->depth; level += 1u)
    {
        const Rect over = tree_arrow(args, line, level);
        tree_fill(args, (Rect){over.x + ((over.width - one) / 2), line.y, one, line.height}, args->palette->line);
    }
    const Rect box = tree_arrow(args, line, row->depth);
    if (row->parent != 0u)
    {
        EMBED_CALL(gui_pane.arrow_draw, GuiPaneCfg, .raster = args->raster, .x = box.x + ((box.width - side) / 2),
                   .y = box.y + ((box.height - side) / 2), .side = side, .open = row->closed == 0u,
                   .color = args->palette->text_2, .clip = args->rect);
    }
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size = (unsigned int)tree_scaled(args, (int)R2D_GAMEVIEW_TEXT_SIZE);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .glyphs = args->glyphs,
                     .face = FACE_HEAD, .size = size, .x_f32 = (float)(box.x + box.width),
                     .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = args->glyphs,
                                     .face = FACE_HEAD, .size = size, .top = line.y, .pixel_height = line.height),
                     .text = row->name,
                     .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->name, .cap = sizeof(row->name)),
                     .color = args->palette->text,
                     .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = args->rect));
}

void gameview_tree_draw(const WorkCfg *args, Rect body)
{
    WorkCfg inside = *args;
    inside.rect = body;
    const int height = tree_row_height(args);
    R2dGameTreeRow row;
    Rect line = {body.x, body.y, body.width, height};
    for (unsigned int at = tree_first(args, body);
         (line.y < body.y + body.height) && EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row);
         at += 1u)
    {
        tree_row_draw(&inside, line, &row);
        line.y += height;
    }
}

int gameview_tree_hit(const WorkCfg *args, Rect body)
{
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = body, .x = args->x, .y = args->y))
    {
        return 0;
    }
    const int height = tree_row_height(args);
    // a place in the body is at or below its top
    const unsigned int down = (unsigned int)((args->y - body.y) / height);
    const unsigned int at = tree_first(args, body) + down;
    R2dGameTreeRow row;
    if (!EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row))
    {
        return 0;
    }
    // a row on show is far inside an int
    const Rect line = {body.x, body.y + ((int)down * height), body.width, height};
    const int turns =
        (row.parent != 0u) && EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                         .rect = tree_arrow(args, line, row.depth), .x = args->x, .y = args->y);
    *args->index_out = (turns ? R2D_GAMEVIEW_TREE_ARROWS : R2D_GAMEVIEW_TREE_ROWS) + at;
    return 1;
}

int gameview_tree_pressed(const WorkCfg *args)
{
    if ((args->index < R2D_GAMEVIEW_TREE_ROWS) || (args->index >= R2D_PANEL_SPACES))
    {
        return 0;
    }
    if (args->index >= R2D_GAMEVIEW_TREE_ARROWS)
    {
        EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = args->index - R2D_GAMEVIEW_TREE_ARROWS,
                   .every = (args->mods & MOD_ALT) != 0u);
        return 1;
    }
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = args->index - R2D_GAMEVIEW_TREE_ROWS);
    return 1;
}

int gameview_tree_wheel(const WorkCfg *args, Rect body)
{
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = body, .x = args->x, .y = args->y))
    {
        return 0;
    }
    const long long asked = (long long)tree_first(args, body) + (long long)args->rows;
    const unsigned int count = tree_count();
    const unsigned int held = tree_held(args, body);
    const long long most = (count > held) ? (long long)(count - held) : 0LL;
    // the scroll lies from 0 to `most`, inside an unsigned int
    args->work->scroll = (unsigned int)((asked < 0LL) ? 0LL : ((asked > most) ? most : asked));
    return 1;
}

void gameview_tree_followed(const WorkCfg *args, Rect body)
{
    const unsigned int count = tree_count();
    const unsigned int first = tree_first(args, body);
    const unsigned int held = tree_held(args, body);
    unsigned int at = 0u;
    R2dGameTreeRow row = {.lit = 0u};
    while (EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) && (row.lit == 0u))
    {
        at += 1u;
    }
    if ((at == count) || (held == 0u))
    {
        return;
    }
    const unsigned int last = first + held - 1u;
    args->work->scroll = (at < first) ? at : ((at > last) ? (at - (held - 1u)) : first);
}
