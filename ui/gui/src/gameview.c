// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview.c: the game editor over the editor from the CLI's model (gameview.h). The draw gives the model the room
// inside the pad, and the model lays its frame at the largest whole scale that fits. The frame then goes over the well
// one pixel of the frame to one pixel of the window. The shape of the draw copies the viewport of the skeleton view
// (skeletonview_draw.c)
#include "gameview.h"

#include "../../cli/src/game_editor/game_editor.h"
#include "preview.h"

// `pixels` of the page at the frame's scale
static int gameview_scaled(const WorkCfg *args, int pixels)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = pixels, .scale = args->frame->scale);
}

// the refusal `text` of `length` bytes drawn at the top left of the view, inside the pad, in the signal color
static void gameview_refusal_draw(const WorkCfg *args, const char *text, unsigned int length)
{
    const Rect rect = args->rect;
    const int pad = gameview_scaled(args, GUI_GAMEVIEW_PAD);
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size = (unsigned int)gameview_scaled(args, (int)GUI_GAMEVIEW_TEXT_SIZE);
    const Rect line = {rect.x + pad, rect.y + pad, rect.width - (2 * pad), (int)size * 2};
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .glyphs = args->glyphs,
                     .face = FACE_HEAD, .size = size, .x_f32 = (float)line.x,
                     .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = args->glyphs,
                                     .face = FACE_HEAD, .size = size, .top = line.y, .pixel_height = line.height),
                     .text = text, .length = length, .color = args->palette->signal,
                     .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = rect));
}

// The frame laid for the room of the view inside the pad, with the editor into `shown`. The answer is the place of the
// frame in the middle of the view, and an empty place where no frame shows
static Rect gameview_laid(const WorkCfg *args, CliGameEditorShown *shown)
{
    const Rect rect = args->rect;
    const int pad = gameview_scaled(args, GUI_GAMEVIEW_PAD);
    const int across = rect.width - (2 * pad);
    const int down = rect.height - (2 * pad);
    // a room of none or less asks the model for the least view
    EMBED_CALL(cli_game_editor.view, CliGameEditorCfg, .width = (across > 0) ? (unsigned int)across : 0u,
               .height = (down > 0) ? (unsigned int)down : 0u, .shown_out = shown);
    if ((shown->framed == 0u) || (shown->refusal_length != 0u))
    {
        return (Rect){rect.x, rect.y, 0, 0};
    }
    // the sides of a frame are a few thousand pixels, far inside an int
    const int width = (int)shown->width;
    const int height = (int)shown->height;
    return (Rect){rect.x + ((rect.width - width) / 2), rect.y + ((rect.height - height) / 2), width, height};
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

// The handles over the frame at `place`. Each instance has a square at its place. The square of the selection takes
// the signal color, and each other square takes the link color. A light has a smaller square at its place
static void gameview_handles_draw(const WorkCfg *args, Rect place, const CliGameEditorShown *shown)
{
    const int side = gameview_scaled(args, CLI_GAME_EDITOR_GRIP);
    CliGameEditorHandle handle;
    for (unsigned int index = 0u;
         EMBED_CALL(cli_game_editor.handle, CliGameEditorCfg, .index = index, .handle_out = &handle) != 0; index += 1u)
    {
        const Color color = (index == shown->selected) ? args->palette->signal : args->palette->link;
        gameview_square_draw(args, place.x + handle.x, place.y + handle.y, side, color);
        if (handle.lit != 0u)
        {
            gameview_square_draw(args, place.x + handle.light_x, place.y + handle.light_y, side / 2, color);
        }
    }
}

// The view drawn: the well, then the frame in the middle of the room with its handles, or the refusal in its place
static void gameview_drawn(const WorkCfg *args)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster, .rect = args->rect,
               .color = args->palette->well);
    CliGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    if (shown.refusal_length != 0u)
    {
        gameview_refusal_draw(args, shown.refusal, shown.refusal_length);
        return;
    }
    if ((place.width == 0) || (place.height == 0))
    {
        return;
    }
    EMBED_CALL(gui_preview_image.draw, GuiPreviewImageCfg, .raster = args->raster, .place = place, .clip = args->rect,
               .source = (CliPreviewImage){0u, 0u, 0u, shown.width, shown.height}, .row = cli_game_editor_row);
    gameview_handles_draw(args, place, &shown);
}

// each point of the frame is on the frame, which takes the press, and each other point is on nothing
static int gameview_hit(const WorkCfg *args)
{
    CliGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    const int inside = (args->x >= place.x) && (args->x < place.x + place.width) && (args->y >= place.y) &&
                       (args->y < place.y + place.height);
    if (inside)
    {
        *args->index_out = 0u;
    }
    return inside;
}

// a press on the frame selects the nearest handle and holds it
static unsigned int gameview_press(const WorkCfg *args)
{
    CliGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    (void)EMBED_CALL(cli_game_editor.pressed, CliGameEditorCfg, .x = args->x - place.x, .y = args->y - place.y);
    return WORK_TAKEN;
}

// a move while a press holds a handle drags its instance, and the text of the view takes the new place
static unsigned int gameview_moved(const WorkCfg *args)
{
    CliGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    const int written = EMBED_CALL(cli_game_editor.moved, CliGameEditorCfg, .key = shown.key, .x = args->x - place.x,
                                   .y = args->y - place.y);
    return (written != 0) ? WORK_EDITED : WORK_TAKEN;
}

// the press let go
static void gameview_released(const WorkCfg *args)
{
    (void)args;
    EMBED_CALL(cli_game_editor.released, CliGameEditorCfg, .key = NULL);
}

// the wheel does nothing over the view
static unsigned int gameview_wheel(const WorkCfg *args)
{
    (void)args;
    return WORK_TAKEN;
}

// each key passes on, and undo and redo go to tab
static unsigned int gameview_key(const WorkCfg *args)
{
    (void)args;
    return WORK_PASSED;
}

// a typed text passes on
static unsigned int gameview_text_typed(const WorkCfg *args)
{
    (void)args;
    return WORK_PASSED;
}

const WorkTable gui_gameview_table = {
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
