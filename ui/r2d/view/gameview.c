// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview.c: the game view over the model of the game editor of r2d (gameview.h). The draw gives the model the room
// inside the pad, and the model lays its frame at the largest whole scale that fits. The frame then goes over the well
// one pixel of the frame to one pixel of the window. The shape of the draw copies the viewport of the skeleton view
// (skeletonview_draw.c). The rows of the inspector copy the fields of the print form (printform.c)
#include "gameview.h"
#include "gameview_batch.h"
#include "gameview_profile.h"
#include "gameview_tree.h"
#include "viewpanels.h"

#include "../../../includes/window/image.h"
#include "../game/game_editor.h"
#include "cellularum_laboro/cellularum_laboro.h"

// the first row of the inspector that shows, as the wheel moved it
static unsigned int s_top;

// `pixels` of the page at the frame's scale
static int gameview_scaled(const WorkCfg *args, int pixels)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = pixels, .scale = args->frame->scale);
}

// the text size at the frame's scale
static unsigned int gameview_size(const WorkCfg *args)
{
    // a text size is far inside an int and stays positive at any scale
    return (unsigned int)gameview_scaled(args, (int)R2D_GAMEVIEW_TEXT_SIZE);
}

// the height of a row of the inspector
static int gameview_row_height(const WorkCfg *args)
{
    // a text size is far inside an int
    return (int)gameview_size(args) * 2;
}

// the `length` bytes of `text` drawn in `color` on the line `line`, from its left, no further than `clip`
static void gameview_text_draw(const WorkCfg *args, Rect line, const char *text, unsigned long long length, Color color,
                               Rect clip)
{
    const unsigned int size = gameview_size(args);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .glyphs = args->glyphs,
                     .face = FACE_HEAD, .size = size, .x_f32 = (float)line.x,
                     .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = args->glyphs,
                                     .face = FACE_HEAD, .size = size, .top = line.y, .pixel_height = line.height),
                     .text = text, .length = length, .color = color,
                     .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = clip));
}

// the refusal `text` of `length` bytes drawn at the top left of the view, inside the pad, in the signal color
static void gameview_refusal_draw(const WorkCfg *args, const char *text, unsigned int length)
{
    const Rect rect = args->rect;
    const int pad = gameview_scaled(args, R2D_GAMEVIEW_PAD);
    const Rect line = {rect.x + pad, rect.y + pad, rect.width - (2 * pad), gameview_row_height(args)};
    gameview_text_draw(args, line, text, length, args->palette->signal, rect);
}

// the panels of the view: the Hierarchy, the Scene and the Inspector
static R2dViewPanels gameview_panels(const WorkCfg *args)
{
    R2dViewPanels panels;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = args, .laid_out = &panels, .shows = R2D_GAMEVIEW_PANELS);
    return panels;
}

// the rows of the inspector in its panel, inside the pad
static Rect gameview_inspector(const WorkCfg *args)
{
    const Rect rect = gameview_panels(args).body[R2D_PANEL_INSPECTOR];
    const int pad = gameview_scaled(args, R2D_GAMEVIEW_PAD);
    return (Rect){rect.x + pad, rect.y + pad, rect.width - (2 * pad), rect.height - (2 * pad)};
}

// The frame laid for the room of the Scene, inside the pad, with the editor into `shown`. The
// answer is the place of the frame in the middle of that room, and an empty place where no frame shows
static Rect gameview_laid(const WorkCfg *args, R2dGameEditorShown *shown)
{
    const Rect rect = gameview_panels(args).body[R2D_PANEL_SCENE];
    const int pad = gameview_scaled(args, R2D_GAMEVIEW_PAD);
    const int across = rect.width - (2 * pad);
    const int down = rect.height - (2 * pad);
    // a room of none or less asks the model for the least view
    EMBED_CALL(r2d_game_editor.view, R2dGameEditorCfg, .width = (across > 0) ? (unsigned int)across : 0u,
               .height = (down > 0) ? (unsigned int)down : 0u, .shown_out = shown);
    if ((shown->framed == 0u) || (shown->refusal_length != 0u))
    {
        return (Rect){rect.x, rect.y, 0, 0};
    }
    // the sides of a frame are a few thousand pixels, far inside an int
    const int width = (int)shown->width;
    const int height = (int)shown->height;
    return (Rect){rect.x + pad + ((across - width) / 2), rect.y + pad + ((down - height) / 2), width, height};
}

// the rows of the inspector that its height holds, with a row kept at its foot for the refusal of the field
static unsigned int gameview_rows_held(const WorkCfg *args)
{
    const int rows = (gameview_inspector(args).height / gameview_row_height(args)) - 1;
    // a count of rows is far inside an unsigned int
    return (rows > 0) ? (unsigned int)rows : 0u;
}

// the outline of a square of the side `side` round `x`, `y` in `color`, no further than the view
static void gameview_square_draw(const WorkCfg *args, int x, int y, int side, Color color)
{
    const int half = side / 2;
    const Rect edges[4] = {{x - half, y - half, side, 1},
                           {x - half, y + half, side, 1},
                           {x - half, y - half, 1, side},
                           {x + half, y - half, 1, side + 1}};
    for (unsigned int edge = 0u; edge < 4u; edge += 1u)
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = edges[edge], .other = args->rect),
                   .color = color);
    }
}

// The bodies of the physics of the room over the frame at `place`. A box is an outline in the note color. A bone is a
// line in the link color, with a small square at its joint. A limit is a line in the warning color
static void gameview_bodies_draw(const WorkCfg *args, Rect place, const R2dGameEditorShown *shown)
{
    const Palette *const palette = args->palette;
    const int side = gameview_scaled(args, R2D_GAME_EDITOR_GRIP) / 4;
    for (unsigned int index = 0u; index < shown->bodies; index += 1u)
    {
        R2dGameEditorBody body;
        if (EMBED_CALL(r2d_game_editor.body, R2dGameEditorCfg, .index = index, .body_out = &body) == 0)
        {
            continue;
        }
        const int x0 = place.x + body.x0;
        const int y0 = place.y + body.y0;
        const int x1 = place.x + body.x1;
        const int y1 = place.y + body.y1;
        if (body.kind == R2D_GAME_EDITOR_BOX)
        {
            const int edges[4][4] = {{x0, y0, x1, y0}, {x1, y0, x1, y1}, {x1, y1, x0, y1}, {x0, y1, x0, y0}};
            for (unsigned int edge = 0u; edge < 4u; edge += 1u)
            {
                EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .color = palette->note,
                           .x0 = edges[edge][0], .y0 = edges[edge][1], .x1 = edges[edge][2], .y1 = edges[edge][3],
                           .clip = args->rect);
            }
            continue;
        }
        const Color color = (body.kind == R2D_GAME_EDITOR_BONE) ? palette->link : palette->warning;
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .color = color, .x0 = x0, .y0 = y0,
                   .x1 = x1, .y1 = y1, .clip = args->rect);
        if (body.kind == R2D_GAME_EDITOR_BONE)
        {
            gameview_square_draw(args, x0, y0, side, color);
        }
    }
}

// The handles over the frame at `place`. Each instance has a square at its place. The square of the selection takes
// the signal color, and each other square takes the link color. A light has a smaller square at its place
static void gameview_handles_draw(const WorkCfg *args, Rect place, const R2dGameEditorShown *shown)
{
    const int side = gameview_scaled(args, R2D_GAME_EDITOR_GRIP);
    R2dGameEditorHandle handle;
    for (unsigned int index = 0u;
         EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = index, .handle_out = &handle) != 0; index += 1u)
    {
        const Color color = (index == shown->selected) ? args->palette->signal : args->palette->link;
        gameview_square_draw(args, place.x + handle.x, place.y + handle.y, side, color);
        if (handle.lit != 0u)
        {
            gameview_square_draw(args, place.x + handle.light_x, place.y + handle.light_y, side / 2, color);
        }
    }
}

// The shapes of the selection over the frame at `place`. Each edge is a line in the guide color, and each point is a
// small square. The square of the selected point takes the signal color, and each other square takes the link color
static void gameview_points_draw(const WorkCfg *args, Rect place, const R2dGameEditorShown *shown)
{
    const int side = gameview_scaled(args, R2D_GAME_EDITOR_GRIP) / 2;
    for (unsigned int index = 0u; index < shown->points; index += 1u)
    {
        R2dGameEditorPoint point;
        R2dGameEditorPoint next;
        const int edged = EMBED_CALL(r2d_game_editor.point, R2dGameEditorCfg, .index = index, .point_out = &point) &&
                          (point.next != R2D_GAME_EDITOR_NONE) &&
                          EMBED_CALL(r2d_game_editor.point, R2dGameEditorCfg, .index = point.next, .point_out = &next);
        if (edged)
        {
            EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .color = args->palette->guide,
                       .x0 = place.x + point.x, .y0 = place.y + point.y, .x1 = place.x + next.x, .y1 = place.y + next.y,
                       .clip = args->rect);
        }
    }
    for (unsigned int index = 0u; index < shown->points; index += 1u)
    {
        R2dGameEditorPoint point;
        if (EMBED_CALL(r2d_game_editor.point, R2dGameEditorCfg, .index = index, .point_out = &point))
        {
            const Color color = (index == shown->point) ? args->palette->signal : args->palette->link;
            gameview_square_draw(args, place.x + point.x, place.y + point.y, side, color);
        }
    }
}

// One row of the inspector at `line`. The key stands at the left in the quiet color. The value stands at the right,
// in the signal color where it is a refusal. The row of the edit shows the field on the ground of a selection, with
// the caret after its last character.
//
// The name of a light batch takes the signal color. A lamp that a batch beside its batch lacks takes the link color.
// The row of the selected lamp, or of the chart of the 2D profiler, stands on the ground of a selection
static void gameview_row_draw(const WorkCfg *args, Rect line, unsigned int index, const R2dGameEditorShown *shown)
{
    R2dGameEditorRow row;
    if (EMBED_CALL(r2d_game_editor.inspected, R2dGameEditorCfg, .index = index, .row_out = &row) == 0)
    {
        return;
    }
    const Palette *const palette = args->palette;
    if (row.kind != R2D_GAME_EDITOR_ROW_KEY)
    {
        const int apart = (line.width * 2) / 5;
        const Rect name = {line.x, line.y, apart, line.height};
        const Rect counts = {line.x + apart, line.y, line.width - apart, line.height};
        if ((index == shown->batch_row) || (index == shown->profile_row))
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                       .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = args->rect),
                       .color = palette->selection);
        }
        const Color color = (row.kind == R2D_GAME_EDITOR_ROW_PARTS) ? palette->link : palette->text;
        gameview_text_draw(args, name, row.key,
                           EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row.key, .cap = R2D_GAME_EDITOR_VALUE_BYTES),
                           (row.kind == R2D_GAME_EDITOR_ROW_BATCH) ? palette->signal : color, name);
        gameview_text_draw(args, counts, row.value, row.length, color, counts);
        return;
    }
    const int half = line.width / 2;
    const Rect key = {line.x, line.y, half, line.height};
    const Rect value = {line.x + half, line.y, line.width - half, line.height};
    const unsigned long long key_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row.key, .cap = R2D_GAME_EDITOR_VALUE_BYTES);
    gameview_text_draw(args, key, row.key, key_length, palette->status_quiet, key);
    if (index != shown->editing)
    {
        gameview_text_draw(args, value, row.value, row.length, (row.refused != 0u) ? palette->signal : palette->text,
                           value);
        return;
    }
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = value, .other = args->rect),
               .color = palette->selection);
    gameview_text_draw(args, value, shown->field, shown->field_length, palette->editor_text, value);
    const float width =
        EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = args->glyphs, .face = FACE_HEAD,
                   .size = gameview_size(args), .text = shown->field, .length = shown->field_length);
    // the width of a field is far inside the view, and so inside an int
    const Rect caret = {value.x + (int)width, value.y + (value.height / 6), 1, (value.height * 2) / 3};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = caret, .other = value),
               .color = palette->caret);
}

// The inspector: each row that its height holds from the first that shows. The reason that the field
// refused its last text stands at its foot
static void gameview_inspector_draw(const WorkCfg *args, const R2dGameEditorShown *shown)
{
    const Rect inspector = gameview_inspector(args);
    const int height = gameview_row_height(args);
    const unsigned int held = gameview_rows_held(args);
    for (unsigned int shown_row = 0u; (shown_row < held) && ((s_top + shown_row) < shown->rows); shown_row += 1u)
    {
        // a row of the inspector is far inside an int
        const Rect line = {inspector.x, inspector.y + ((int)shown_row * height), inspector.width, height};
        gameview_row_draw(args, line, s_top + shown_row, shown);
    }
    if (shown->field_refusal != NULL)
    {
        const Rect foot = {inspector.x, inspector.y + inspector.height - height, inspector.width, height};
        gameview_text_draw(args, foot, shown->field_refusal,
                           EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = shown->field_refusal, .cap = 256u),
                           args->palette->signal, foot);
    }
}

// The view drawn: the panels, then the frame in the middle of the Scene with its handles, or the refusal in its place.
// While the light batches are open, the tiles and the edges of the selected lamp stand in place of the handles. While
// the 2D profiler is open, its chart stands there. While the game plays, no handle shows. No part of them goes past the
// Scene
static void gameview_drawn(const WorkCfg *args)
{
    const R2dViewPanels panels = gameview_panels(args);
    EMBED_CALL(r2d_view_panels.draw, R2dViewPanelsCfg, .work = args, .laid = &panels);
    WorkCfg scene = *args;
    scene.rect = panels.body[R2D_PANEL_SCENE];
    R2dGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    s_top = (s_top < shown.rows) ? s_top : 0u;
    gameview_tree_draw(args, panels.body[R2D_PANEL_HIERARCHY]);
    gameview_inspector_draw(args, &shown);
    if (shown.refusal_length != 0u)
    {
        gameview_refusal_draw(&scene, shown.refusal, shown.refusal_length);
        return;
    }
    if ((place.width == 0) || (place.height == 0))
    {
        return;
    }
    EMBED_CALL(window_image.draw, WindowImageCfg, .raster = args->raster, .place = place, .clip = scene.rect,
               .source = (WindowImage){0u, 0u, 0u, shown.width, shown.height}, .row = r2d_game_editor_row);
    if (shown.profiling != 0u)
    {
        gameview_profile_draw(&scene, place, &shown);
        return;
    }
    if (shown.batching != 0u)
    {
        gameview_batch_draw(&scene, place, &shown);
        return;
    }
    // the instances of a game that plays leave the places of their handles
    if (shown.playing != 0u)
    {
        return;
    }
    gameview_bodies_draw(&scene, place, &shown);
    gameview_handles_draw(&scene, place, &shown);
    gameview_points_draw(&scene, place, &shown);
}

// Each point of a space between two panels is on that space. Each point of the frame is on the frame, which is 0. Each
// row of the inspector that shows is 1 past its place among the rows. A row of the Hierarchy and its arrow have the
// numbers of gameview_tree.h. Each other point is on nothing
static int gameview_hit(const WorkCfg *args)
{
    const R2dViewPanels panels = gameview_panels(args);
    unsigned int space = 0u;
    if (EMBED_CALL(r2d_view_panels.hit, R2dViewPanelsCfg, .work = args, .laid = &panels, .at_out = &space))
    {
        *args->index_out = R2D_PANEL_SPACES + space;
        return 1;
    }
    if (gameview_tree_hit(args, panels.body[R2D_PANEL_HIERARCHY]))
    {
        return 1;
    }
    R2dGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    const int framed = (args->x >= place.x) && (args->x < place.x + place.width) && (args->y >= place.y) &&
                       (args->y < place.y + place.height);
    if (framed)
    {
        *args->index_out = 0u;
        return 1;
    }
    const Rect inspector = gameview_inspector(args);
    const int inside = (args->x >= inspector.x) && (args->x < inspector.x + inspector.width) &&
                       (args->y >= inspector.y) && (args->y < inspector.y + inspector.height);
    // a point inside the inspector is at or below its top
    const unsigned int shown_row = inside ? (unsigned int)((args->y - inspector.y) / gameview_row_height(args)) : 0u;
    const unsigned int row = s_top + shown_row;
    if (!inside || (shown_row >= gameview_rows_held(args)) || (row >= shown.rows))
    {
        return 0;
    }
    *args->index_out = 1u + row;
    return 1;
}

// A press on the frame selects the nearest handle and holds it, and the row of the selection comes into the Hierarchy.
// A press on a row of the Hierarchy selects it, and a press on a row of the inspector opens its field
static unsigned int gameview_press(const WorkCfg *args)
{
    if (args->index >= R2D_PANEL_SPACES)
    {
        const R2dViewPanels panels = gameview_panels(args);
        EMBED_CALL(r2d_view_panels.held, R2dViewPanelsCfg, .work = args, .laid = &panels,
                   .at = args->index - R2D_PANEL_SPACES);
        return WORK_TAKEN;
    }
    if (gameview_tree_pressed(args))
    {
        return WORK_TAKEN;
    }
    R2dGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    if (args->index != 0u)
    {
        (void)EMBED_CALL(r2d_game_editor.row_pressed, R2dGameEditorCfg, .index = args->index - 1u);
        return WORK_TAKEN;
    }
    (void)EMBED_CALL(r2d_game_editor.pressed, R2dGameEditorCfg, .x = args->x - place.x, .y = args->y - place.y);
    gameview_tree_followed(args, gameview_panels(args).body[R2D_PANEL_HIERARCHY]);
    return WORK_TAKEN;
}

// a move while a press holds a handle drags its instance, and the text of the view takes the new place
static unsigned int gameview_moved(const WorkCfg *args)
{
    const R2dViewPanels panels = gameview_panels(args);
    if (EMBED_CALL(r2d_view_panels.moved, R2dViewPanelsCfg, .work = args, .laid = &panels))
    {
        return WORK_TAKEN;
    }
    R2dGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    const int written = EMBED_CALL(r2d_game_editor.moved, R2dGameEditorCfg, .key = shown.key, .x = args->x - place.x,
                                   .y = args->y - place.y);
    return (written != 0) ? WORK_EDITED : WORK_TAKEN;
}

// the press let go
static void gameview_released(const WorkCfg *args)
{
    if (EMBED_CALL(r2d_view_panels.released, R2dViewPanelsCfg, .work = args))
    {
        return;
    }
    EMBED_CALL(r2d_game_editor.released, R2dGameEditorCfg, .key = NULL);
}

// The wheel over the Hierarchy moves its rows. Elsewhere it moves the rows of the inspector, from the first row to the
// last
static unsigned int gameview_wheel(const WorkCfg *args)
{
    if (gameview_tree_wheel(args, gameview_panels(args).body[R2D_PANEL_HIERARCHY]))
    {
        return WORK_TAKEN;
    }
    R2dGameEditorShown shown;
    (void)gameview_laid(args, &shown);
    const long long top = (long long)s_top + (long long)args->rows;
    const long long last = (shown.rows > 0u) ? ((long long)shown.rows - 1LL) : 0LL;
    // the top lies from 0 to the last row, inside an unsigned int
    s_top = (unsigned int)((top < 0LL) ? 0LL : ((top > last) ? last : top));
    return WORK_TAKEN;
}

// A key goes to the field while one is open, and Enter writes the field into the text. Each key passes on while no
// field is open. Thus undo and redo go to the keys of r2d
static unsigned int gameview_key(const WorkCfg *args)
{
    R2dGameEditorShown shown;
    (void)gameview_laid(args, &shown);
    const int answer = EMBED_CALL(r2d_game_editor.keyed, R2dGameEditorCfg, .key = shown.key, .name = args->name);
    return (answer == R2D_GAME_EDITOR_WRITTEN) ? WORK_EDITED
                                               : ((answer == R2D_GAME_EDITOR_TAKEN) ? WORK_TAKEN : WORK_PASSED);
}

// a typed text goes to the field while one is open, and passes on while none is open
static unsigned int gameview_text_typed(const WorkCfg *args)
{
    R2dGameEditorShown shown;
    (void)gameview_laid(args, &shown);
    if (shown.editing == R2D_GAME_EDITOR_NONE)
    {
        return WORK_PASSED;
    }
    (void)EMBED_CALL(r2d_game_editor.typed, R2dGameEditorCfg, .text = args->text, .length = args->length);
    return WORK_TAKEN;
}

const WorkTable r2d_gameview_table = {
    .name = "game",
    .draw = gameview_drawn,
    .hit = gameview_hit,
    .press = gameview_press,
    .wheel = gameview_wheel,
    .key = gameview_key,
    .text = gameview_text_typed,
    .moved = gameview_moved,
    .released = gameview_released,
};
