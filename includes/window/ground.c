// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ground.c: the lattice drawn into a raster of its own. Doubles appear only where this file calls the lattice, whose
// interface takes seconds and page pixels.
#include "ground.h"

#include "../arith/arith.h"
#include "memoria_operor/memoria_operor.h"

// which lattice instances the grounds took, a bit each
static embed_u32 s_lattice_allocated;

typedef struct
{
    const GuiPalette *palette;
    double loose;
    GuiBackground *background_fill;
} GroundCtx;

// The color at `loose`, 0 for ordered to 1 for the least ordered: the two lattice colors either side, blended.
EMBED_INLINE GuiColor background_pen_color(const GroundCtx *args)
{
    const double along = args->loose * 2.0;
    const unsigned int low = (along < 1.0) ? 0u : 1u;
    const double part = along - (double)low;
    const GuiColor from = args->palette->lattice[low];
    const GuiColor to = args->palette->lattice[low + 1u];
    // a channel blended between two bytes, rounded, is a byte
    const unsigned int red =
        (unsigned int)((double)GUI_RED_OF(from) + ((double)GUI_RED_OF(to) - (double)GUI_RED_OF(from)) * part + 0.5);
    const unsigned int green = (unsigned int)((double)GUI_GREEN_OF(from) +
                                              ((double)GUI_GREEN_OF(to) - (double)GUI_GREEN_OF(from)) * part + 0.5);
    const unsigned int blue =
        (unsigned int)((double)GUI_BLUE_OF(from) + ((double)GUI_BLUE_OF(to) - (double)GUI_BLUE_OF(from)) * part + 0.5);
    return GUI_RGB(red, green, blue);
}

EMBED_INLINE void background_shade(const GroundCtx *args)
{
    LatticePens pens;
    for (unsigned int level = 0u; level < LATTICE_LEVELS; level += 1u)
    {
        const double loose = (double)level / (LATTICE_LEVELS - 1);
        const double order = 1.0 - loose;
        const GuiColor color = EMBED_CALL(background_pen_color, GroundCtx, .palette = args->palette, .loose = loose);
        // a byte over 255, and the ink between its two bounds, each fit a float
        pens.color[level * 4u] = (float)GUI_RED_OF(color) / 255.0f;
        pens.color[level * 4u + 1u] = (float)GUI_GREEN_OF(color) / 255.0f;
        pens.color[level * 4u + 2u] = (float)GUI_BLUE_OF(color) / 255.0f;
        pens.color[level * 4u + 3u] =
            (float)(GUI_BACKGROUND_FAINTEST * (1.0 - order) + GUI_BACKGROUND_BRIGHTEST * order);
        pens.radius[level] = (float)(GUI_BACKGROUND_RADIUS + GUI_BACKGROUND_RADIUS_SPREAD * order);
    }
    lattice_shaded(&pens, &args->background_fill->shades);
}

int gui_background_init(const GuiBackgroundCfg *args)
{
    const unsigned long long now_ms = args->now_ms;
    memor.set(&(MemoriaCfg){.dst = args->background_fill, .val = 0, .bytes = sizeof(*args->background_fill)});
    for (embed_u32 index = 0u; index < LATTICE_SLOTS; index += 1u)
    {
        if ((s_lattice_allocated & (1u << index)) == 0u)
        {
            s_lattice_allocated |= 1u << index;
            args->background_fill->lattice_index = index;
            args->background_fill->start_ms = now_ms;
            return 1;
        }
    }
    return 0;
}

void gui_background_free(const GuiBackgroundCfg *args)
{
    memor.set(
        &(MemoriaCfg){.dst = &args->background_fill->raster, .val = 0, .bytes = sizeof(args->background_fill->raster)});
    memor.set(
        &(MemoriaCfg){.dst = &args->background_fill->next, .val = 0, .bytes = sizeof(args->background_fill->next)});
    lattice_given(args->background_fill->lattice_index);
    s_lattice_allocated &= ~(1u << args->background_fill->lattice_index);
    args->background_fill->positioned = 0;
}

void gui_background_given(const GuiBackgroundCfg *args)
{
    memor.set(
        &(MemoriaCfg){.dst = &args->background_fill->raster, .val = 0, .bytes = sizeof(args->background_fill->raster)});
    memor.set(
        &(MemoriaCfg){.dst = &args->background_fill->next, .val = 0, .bytes = sizeof(args->background_fill->next)});
    lattice_given(args->background_fill->lattice_index);
    args->background_fill->positioned = 0;
}

void gui_background_pause(const GuiBackgroundCfg *args)
{
    const unsigned long long now_ms = args->now_ms;
    if (args->paused && (args->background_fill->paused_ms == 0ULL))
    {
        args->background_fill->paused_ms = now_ms;
    }
    else if (!args->paused && (args->background_fill->paused_ms != 0ULL))
    {
        args->background_fill->start_ms += now_ms - args->background_fill->paused_ms;
        args->background_fill->paused_ms = 0ULL;
    }
}

unsigned long long gui_background_elapsed_ms(const GuiBackgroundClockCfg *args)
{
    const unsigned long long now_ms = args->now_ms;
    const unsigned long long stopped =
        (args->background_fill->paused_ms != 0ULL) ? args->background_fill->paused_ms : now_ms;
    return stopped - args->background_fill->start_ms;
}

unsigned long long gui_background_next_deadline_ms(const GuiBackgroundClockCfg *args)
{
    // the end of a paint wakes the window. Thus a paint out sets no deadline
    if (!args->background_fill->positioned || (args->background_fill->paused_ms != 0ULL) ||
        args->background_fill->painting)
    {
        return 0ULL;
    }
    return args->background_fill->start_ms + args->background_fill->next_draw_ms;
}

// The stamps made for the largest shade of the layout at its scale, a stamp at each place of a dot's center. `stamped`
// stays 0 where a stamp passes GUI_BACKGROUND_STAMP_PIXELS
static void background_stamped(GuiBackground *background_fill)
{
    const float scale = (float)background_fill->scale / (float)GUI_SCALE_ONE;
    float most = background_fill->shades.radius[0] * scale;
    for (unsigned int shade = 1u; shade < LATTICE_SHADES; shade += 1u)
    {
        const float radius = background_fill->shades.radius[shade] * scale;
        most = (radius > most) ? radius : most;
    }
    background_fill->stamped = 0;
    for (unsigned int place = 0u; place < GUI_BACKGROUND_STAMP_PLACES; place += 1u)
    {
        // the steps are small whole numbers, which a float holds
        const unsigned int count = EMBED_CALL(
            gui_raster_stamp_table.made, GuiRasterStampCfg,
            .x_f32 = (float)(place % GUI_BACKGROUND_STAMP_STEPS) / (float)GUI_BACKGROUND_STAMP_STEPS,
            .y_f32 = (float)(place / GUI_BACKGROUND_STAMP_STEPS) / (float)GUI_BACKGROUND_STAMP_STEPS,
            .radius_f32 = most, .pixels_out = background_fill->stamps[place], .capacity = GUI_BACKGROUND_STAMP_PIXELS);
        if (count > GUI_BACKGROUND_STAMP_PIXELS)
        {
            return;
        }
        // the count is at most GUI_BACKGROUND_STAMP_PIXELS, which a byte holds
        background_fill->stamp_counts[place] = (unsigned char)count;
    }
    background_fill->stamped = 1;
}

// A place of a dot's center `at` in pixels: the pixel that holds it into `pixel`, and the step of its place in the
// pixel, rounded. A center that rounds to the next pixel's edge takes that pixel at its first step. A place on the
// raster is far inside an int
static unsigned int background_step(float at, int *pixel)
{
    const float whole = arith_floor_f32(at);
    unsigned int step = (unsigned int)(((at - whole) * (float)GUI_BACKGROUND_STAMP_STEPS) + 0.5f);
    *pixel = (int)whole;
    if (step == GUI_BACKGROUND_STAMP_STEPS)
    {
        step = 0u;
        *pixel += 1;
    }
    return step;
}

int gui_background_layout(const GuiBackgroundRasterCfg *args)
{
    // the raster is as wide as the framebuffers' pitch; the lattice lies over the window's own width
    args->background_fill->raster = *args->raster;
    args->background_fill->width = args->width;
    args->background_fill->height = args->height;
    args->background_fill->scale = args->scale;
    EMBED_CALL(background_shade, GroundCtx, .background_fill = args->background_fill, .palette = args->palette);
    background_stamped(args->background_fill);
    if (args->raster_next != NULL)
    {
        args->background_fill->next = *args->raster_next;
    }
    else
    {
        memor.set(
            &(MemoriaCfg){.dst = &args->background_fill->next, .val = 0, .bytes = sizeof(args->background_fill->next)});
    }
    args->background_fill->positioned =
        lattice_position(args->background_fill->lattice_index,
                         ((double)args->width * GUI_SCALE_ONE) / (double)args->scale,
                         ((double)args->height * GUI_SCALE_ONE) / (double)args->scale) != 0u;
    gui_background_raster.draw(args);
    return args->background_fill->positioned;
}

// The deep color `deep` and every dot at `elapsed_ms` of the ground's clock, drawn into `raster`. The result is the
// moment on the clock at which the lattice next shows a change. The call reads only what the layout set, and writes
// only the raster and the lattice's dots
static unsigned long long background_painted(const GuiBackground *background_fill, GuiRaster *raster,
                                             unsigned long long elapsed_ms, GuiColor deep)
{
    // the lattice's own time, the window's clock divided by GUI_LATTICE_SLOWING
    const double seconds = (double)elapsed_ms / (1000.0 * GUI_LATTICE_SLOWING);
    // A deep color with some transparency blends over what the raster holds, and a raster reused across sizes holds an
    // old drawing. An opaque deep color writes every pixel. The clear before it then has no effect and does not occur
    if (GUI_ALPHA_OF(deep) < 255u)
    {
        memor.set(&(MemoriaCfg){.dst = raster->pixels,
                                .val = 0,
                                .bytes = (unsigned long long)raster->width * raster->height * sizeof(GuiColor)});
    }
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
               .rect = (GuiRect){0, 0, (int)raster->width, (int)raster->height}, .color = deep);
    // a moment within one loop of the lattice, in whole milliseconds of the window's clock, fits
    const unsigned long long next_draw_ms =
        (unsigned long long)(lattice_displayed_after(seconds, seconds) * 1000.0 * GUI_LATTICE_SLOWING);
    if (!background_fill->positioned)
    {
        return next_draw_ms;
    }
    LatticeSlot *const lattice = lattice_slot(background_fill->lattice_index);
    if (!lattice_dots_moved(lattice, ((double)background_fill->width * GUI_SCALE_ONE) / (double)background_fill->scale,
                            ((double)background_fill->height * GUI_SCALE_ONE) / (double)background_fill->scale, seconds,
                            &background_fill->shades))
    {
        return next_draw_ms;
    }
    const float scale = (float)background_fill->scale / (float)GUI_SCALE_ONE;
    for (embed_u32 point = 0u; point < lattice->count; point += 1u)
    {
        const LatticeDot *const dot = &lattice->dots[point];
        // a dot's color bytes run red, green, blue, ink
        const GuiColor color = GUI_RGBA(dot->color & 0xffu, (dot->color >> 8u) & 0xffu, (dot->color >> 16u) & 0xffu,
                                        (dot->color >> 24u) & 0xffu);
        int column = 0;
        int row = 0;
        const unsigned int across = background_step(dot->across * scale, &column);
        const unsigned int down = background_step(dot->down * scale, &row);
        const float radius = dot->radius * scale;
        if (!background_fill->stamped)
        {
            // the dot at its place, the same pixels that its stamp gives. A step and a pixel on the raster are whole
            // numbers that a float holds
            EMBED_CALL(gui_raster_color.dot, GuiRasterColorCfg, .raster = raster,
                       .x_f32 = (float)column + ((float)across / (float)GUI_BACKGROUND_STAMP_STEPS),
                       .y_f32 = (float)row + ((float)down / (float)GUI_BACKGROUND_STAMP_STEPS), .radius_f32 = radius,
                       .color = color);
            continue;
        }
        const unsigned int place = across + (down * GUI_BACKGROUND_STAMP_STEPS);
        EMBED_CALL(gui_raster_stamp_table.draw, GuiRasterStampCfg, .raster = raster, .color = color, .column = column,
                   .row = row, .radius_f32 = radius, .pixels = background_fill->stamps[place],
                   .count = background_fill->stamp_counts[place]);
    }
    return next_draw_ms;
}

void gui_background_draw(const GuiBackgroundRasterCfg *args)
{
    GuiBackground *const background_fill = args->background_fill;
    background_fill->next_draw_ms =
        background_painted(background_fill, &background_fill->raster,
                           EMBED_CALL(gui_background_clock.elapsed_ms, GuiBackgroundClockCfg,
                                      .background_fill = background_fill, .now_ms = args->now_ms),
                           args->palette->deep);
    background_fill->frames += 1u;
}

int gui_background_due(const GuiBackgroundClockCfg *args)
{
    const GuiBackground *const background_fill = args->background_fill;
    return background_fill->positioned && (background_fill->paused_ms == 0ULL) && !background_fill->painting &&
           (EMBED_CALL(gui_background_clock.elapsed_ms, GuiBackgroundClockCfg, .background_fill = background_fill,
                       .now_ms = args->now_ms) >= background_fill->next_draw_ms);
}

int gui_background_tick(const GuiBackgroundRasterCfg *args)
{
    if (!EMBED_CALL(gui_background_clock.due, GuiBackgroundClockCfg, .background_fill = args->background_fill,
                    .now_ms = args->now_ms))
    {
        return 0;
    }
    gui_background_raster.draw(args);
    return 1;
}

unsigned long long gui_background_paint(const GuiBackgroundPaintCfg *args)
{
    return background_painted(args->background_fill, &args->background_fill->next, args->elapsed_ms, args->deep);
}

void gui_background_shown(const GuiBackgroundPaintCfg *args)
{
    GuiBackground *const background_fill = args->background_fill;
    const GuiRaster shown = background_fill->next;
    background_fill->next = background_fill->raster;
    background_fill->raster = shown;
    background_fill->next_draw_ms = args->next_draw_ms;
    background_fill->frames += 1u;
    background_fill->painting = 0;
}
