// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_zoom.c: the draw of a view whose size a rule changes (runner.h). A rule can give the view of the world another
// size than that of its game. The compositor then draws that view at the same scale, and no sprite bakes again. The
// stretch puts it into the picture through the filter mode of the game (raster_stretched.c).
//
// A larger view takes larger cells on the persistent tier, as the cells of the runner stay there
#include "runner_internal.h"

// The most pixels of a side of a drawn view, as a command past them does not draw (DRAW_REACH of scene_draw.c). Then
// the most whole pixels of the room past a side of a view
#define RUN_SIDE_MOST 30000LL
#define RUN_MARGIN_MOST 8192LL

// the times that a side of the cells of a view grows, where the view needs a larger one
#define RUN_GROWTH 2u

// the number at the share `alpha` of the way from `before` a step to `after` it, each in 16.16
embed_i64 runner_between(embed_i32 before, embed_i32 after, embed_i32 alpha)
{
    return before + ((((embed_i64)after - before) * alpha) / PHYSICS_ONE);
}

// the axis of a view that is the picture itself, `pixels` pixels long
static RunAxis run_axis_plain(unsigned int pixels)
{
    return (RunAxis){.pixels = pixels, .length = (embed_i64)pixels * PHYSICS_ONE};
}

// The axis of the draw of a view of the world that is `size` long in 16.16. The view of the game is `view` pixels long
// and has the margin `margin` in the fit of `runner`. It starts at `start` of a picture of `picture` pixels. The view
// of the world fills the same place of the picture
static RunAxis run_axis(const Reddo2dRunner *runner, embed_i64 size, embed_i64 view, embed_i64 margin, embed_i64 start,
                        embed_i64 picture)
{
    const embed_i64 drawn = runner->fit.drawn;
    // the pixels of the picture that the view of the world fills
    const embed_i64 filled = view * runner->scale;
    // A margin is a part of a window and a size is 2^28 at most. Thus each product below stays inside 60 bits
    const embed_i64 needed = ((margin * size) + (view * PHYSICS_ONE) - 1) / (view * PHYSICS_ONE);
    const embed_i64 past = (needed < RUN_MARGIN_MOST) ? needed : RUN_MARGIN_MOST;
    const embed_i64 whole = (size + PHYSICS_ONE - 1) / PHYSICS_ONE;
    return (RunAxis){.margin = (unsigned int)past,
                     .pixels = (whole + (2 * past)) * drawn,
                     .from = ((past * drawn * PHYSICS_ONE * filled) - (start * size * drawn)) / filled,
                     .length = (picture * size * drawn) / filled};
}

// the first pixel of the picture that the view of the game covers across, and the first one down
static void run_started(const Reddo2dRunner *runner, embed_i32 *x, embed_i32 *y)
{
    const Reddo2dFit *const fit = &runner->fit;
    // a margin and a picture are inside a window, far inside an int
    *x = (embed_i32)((fit->margin_x * runner->scale) - fit->left);
    *y = (embed_i32)((fit->margin_y * runner->scale) - fit->top);
}

// The draw of the view of the world at the share `alpha` of the way between its two steps. The view of an editor and a
// view that is the picture itself draw at their own size
RunZoom runner_zoomed(const Reddo2dRunner *runner, embed_i32 alpha)
{
    const Reddo2dFit *const fit = &runner->fit;
    const Reddo2dGame *const game = &runner->play.game;
    const Reddo2dWorld *const world = &runner->world;
    if (fit->pictured == 0u)
    {
        return (RunZoom){.across = run_axis_plain(runner->view.width), .down = run_axis_plain(runner->view.height)};
    }
    // a size is from 1 pixel to REDDO2D_VIEW_MOST, and thus it holds in 16.16
    const embed_i32 width = (embed_i32)runner_between(world->view_wprevious, world->view_width, alpha);
    const embed_i32 height = (embed_i32)runner_between(world->view_hprevious, world->view_height, alpha);
    embed_i32 x = 0;
    embed_i32 y = 0;
    run_started(runner, &x, &y);
    return (RunZoom){.width = width,
                     .height = height,
                     .across = run_axis(runner, width, game->view_width, fit->margin_x, x, fit->width),
                     .down = run_axis(runner, height, game->view_height, fit->margin_y, y, fit->height),
                     .zoomed =
                         (width != REDDO2D_FIXED(game->view_width)) || (height != REDDO2D_FIXED(game->view_height))};
}

// The texts of the game of `runner` baked into its compositor, with the images of its play. A pool with no cell for the
// bake leaves the texts open. The view then shows no text, and the next draw bakes them
void runner_texts_baked(Reddo2dRunner *runner)
{
    const unsigned int answer =
        EMBED_CALL(reddo2d_play.shown, Reddo2dPlayCfg, .play = &runner->play, .compositor = &runner->compositor,
                   .owner = runner->owner, .scale = runner->scale);
    runner->texts_open = (answer != REDDO2D_READ) ? 1u : 0u;
}

// the pixels of the picture in the cell of the view of `runner`
static unsigned long long run_picture_pixels(const Reddo2dRunner *runner)
{
    return (unsigned long long)runner->picture.width * runner->picture.height;
}

// The side of the new cells for a drawn side of `pixels`, where the old cells hold `room`. A side that grows takes
// `times` times the old one, and no less than it needs
static unsigned int run_side_grown(unsigned int pixels, unsigned int room, unsigned int times)
{
    const embed_i64 grown = (embed_i64)room * times;
    const embed_i64 most = (grown < RUN_SIDE_MOST) ? grown : RUN_SIDE_MOST;
    const unsigned int side = (pixels > most) ? pixels : (unsigned int)most;
    return (pixels > room) ? side : room;
}

// The cells of the view of `runner` and of its compositor grown for a drawn view of `width` by `height` pixels. The new
// cells come first, and thus a pool with no cell for them leaves the old ones in place. The answer is 1, or 0 for such
// a pool.
//
// The begin of the compositor puts its record in order again with no lamp room. The next draw of the scene then takes
// the cell of its lamps anew (scene_light.c)
static int run_view_grown(Reddo2dRunner *runner, unsigned int width, unsigned int height)
{
    const CompositorLimitsCfg held = runner->compositor.limits;
    const unsigned long long pictured = run_picture_pixels(runner);
    CompositorLimitsCfg limits = held;
    embed_u64 bytes = 0u;
    Color *cell = EMBED_NULL;
    void *block = EMBED_NULL;
    // where the pool has no cells of the grown sides, those of the needed sides can still fit
    for (unsigned int times = RUN_GROWTH; (block == EMBED_NULL) && (times > 0u); times -= 1u)
    {
        limits = runner_limits(runner, run_side_grown(width, held.width_max, times),
                               run_side_grown(height, held.height_max, times));
        bytes = compositor_compositor.bytes(&limits);
        const unsigned long long pixels = ((unsigned long long)limits.width_max * limits.height_max) + pictured;
        // The cells last as long as those that they replace, through each step: the persistent tier
        cell = (bytes != 0u)
                   ? (Color *)g_platform_guard->persistent_buf_alloc(pixels * EMBED_SIZEOF(Color), runner->owner)
                   : EMBED_NULL;
        block = (cell != EMBED_NULL) ? g_platform_guard->persistent_buf_alloc(bytes, runner->owner) : EMBED_NULL;
        if ((block == EMBED_NULL) && (cell != EMBED_NULL))
        {
            g_platform_guard->buf_release(cell, runner->owner);
        }
    }
    if (block == EMBED_NULL)
    {
        return 0;
    }
    runner_view_given(runner);
    runner->cell_pixels = ((unsigned long long)limits.width_max * limits.height_max) + pictured;
    runner->view.pixels = cell;
    runner->picture.pixels = cell + (runner->cell_pixels - pictured);
    runner->shown = &runner->picture;
    runner->compositor_block = block;
    // the block has the bytes that the limits ask, and thus the begin takes it
    (void)EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &runner->compositor, .limits = limits,
                     .block = block, .bytes = bytes);
    runner_texts_baked(runner);
    return 1;
}

// `pixels` pixels of a drawn side, kept inside RUN_SIDE_MOST
static unsigned int run_side_kept(embed_i64 pixels)
{
    // a side of a view is above 0
    return (unsigned int)((pixels < RUN_SIDE_MOST) ? pixels : RUN_SIDE_MOST);
}

// The drawn view of `runner` at the size of the draw `zoom`. Its cells grow where they have no room for it. Where they
// cannot grow, the view takes the part of that size that they hold. A new size opens the surface again, and each of its
// tiles is then dirty. The answer is 1 for a new size, else 0
int runner_view_resized(Reddo2dRunner *runner, const RunZoom *zoom)
{
    unsigned int width = run_side_kept(zoom->across.pixels);
    unsigned int height = run_side_kept(zoom->down.pixels);
    if ((width == runner->view.width) && (height == runner->view.height))
    {
        return 0;
    }
    const CompositorLimitsCfg *const limits = &runner->compositor.limits;
    const unsigned long long room = runner->cell_pixels - run_picture_pixels(runner);
    const int fits = (width <= limits->width_max) && (height <= limits->height_max) &&
                     (((unsigned long long)width * height) <= room);
    if (!fits && !run_view_grown(runner, width, height))
    {
        width = (width < limits->width_max) ? width : limits->width_max;
        // the room holds the view that the runner began with, and thus a row of it at least
        const unsigned long long rows = room / width;
        height = (height < limits->height_max) ? height : limits->height_max;
        height = (height < rows) ? height : (unsigned int)rows;
        if ((width == runner->view.width) && (height == runner->view.height))
        {
            return 0;
        }
    }
    runner->view.width = width;
    runner->view.height = height;
    // the limits hold the size, and thus the surface opens
    (void)runner_surface_opened(runner, width, height);
    return 1;
}

// A run of pixels of the picture on one axis: its first pixel and the one after its last
typedef struct
{
    embed_i64 first;
    embed_i64 past;
} RunSpan;

// The pixels of a picture of `picture` pixels that the drawn view reaches from its pixel `first` to `past`, on the axis
// `axis`. The span keeps inside the picture
static RunSpan run_reached_span(const RunAxis *axis, embed_i64 picture, embed_i64 first, embed_i64 past)
{
    // a side of a drawn view and of a picture is below 32768 pixels, and thus each product fits 64 bits
    const embed_i64 low = (((first * PHYSICS_ONE) - axis->from) * picture) / axis->length;
    const embed_i64 high = ((((past * PHYSICS_ONE) - axis->from) * picture) + axis->length - 1) / axis->length;
    return (RunSpan){(low > 0) ? low : 0, (high < picture) ? high : picture};
}

// The pixels of a picture of `picture` pixels whose places are inside the first `side` pixels of the drawn view. It is
// the whole picture, but where the cells of the view hold a part of it alone
static RunSpan run_covered_span(const RunAxis *axis, embed_i64 picture, embed_i64 side)
{
    const embed_i64 before = (axis->from < 0) ? (((-axis->from * picture) + axis->length - 1) / axis->length) : 0;
    const embed_i64 inside = (((side * PHYSICS_ONE) - axis->from) * picture) / axis->length;
    return (RunSpan){before, (inside < picture) ? inside : picture};
}

// the span that both `one` and `other` have, which is empty where its end is not past its start
static RunSpan run_shared(RunSpan one, RunSpan other)
{
    return (RunSpan){(one.first > other.first) ? one.first : other.first,
                     (one.past < other.past) ? one.past : other.past};
}

// the rectangle of the picture that `across` and `down` give, with sides of 0 where a span is empty
static Rect run_rect(RunSpan across, RunSpan down)
{
    const int some = (across.past > across.first) && (down.past > down.first);
    // a span is inside a picture, far inside an int
    return some ? (Rect){(int)across.first, (int)down.first, (int)(across.past - across.first),
                         (int)(down.past - down.first)}
                : (Rect){0, 0, 0, 0};
}

// The start and the length in 16.16 of the pixels `first` to `past` of a picture of `picture` pixels in the drawn view.
// The whole picture has the length of its axis
static void run_source(const RunAxis *axis, embed_i64 picture, int first, int size, embed_i32 *from, embed_i32 *length)
{
    // the part of the view that the picture covers is inside its raster, whose places hold in 16.16
    *from = (embed_i32)(axis->from + ((first * axis->length) / picture));
    *length = (embed_i32)((size * axis->length) / picture);
}

// The box `made` of the drawn view put into the picture of `runner`, as the draw `zoom` lays the two. At the size of
// the game, each pixel of the drawn view is one square. At another size the filter mode of the game applies, and a
// blend also reads the pixel at each side. Where `whole` is 1, the whole picture changes. The answer is the box in the
// picture, empty where the picture shows none of it
CompositorRect runner_pictured(Reddo2dRunner *runner, const RunZoom *zoom, CompositorRect made, int whole)
{
    const embed_i64 width = runner->picture.width;
    const embed_i64 height = runner->picture.height;
    const RunSpan across = run_covered_span(&zoom->across, width, runner->view.width);
    const RunSpan down = run_covered_span(&zoom->down, height, runner->view.height);
    const Rect place = run_rect(across, down);
    // the sides of a picture are far inside an int
    const Rect all = {0, 0, (int)width, (int)height};
    const int reach = zoom->zoomed ? 1 : 0;
    const embed_i64 right = (embed_i64)made.x + made.width;
    const embed_i64 bottom = (embed_i64)made.y + made.height;
    Rect part = place;
    if (!whole)
    {
        const int some = (made.width > 0) && (made.height > 0);
        part = some ? run_rect(run_shared(across, run_reached_span(&zoom->across, width, (embed_i64)made.x - reach,
                                                                   right + reach)),
                               run_shared(down, run_reached_span(&zoom->down, height, (embed_i64)made.y - reach,
                                                                 bottom + reach)))
                    : (Rect){0, 0, 0, 0};
    }
    else if ((place.width < all.width) || (place.height < all.height))
    {
        // the cells of the view hold a part of it alone, and no pixel of an earlier picture stays past that part
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &runner->picture, .rect = all,
                   .color = REDDO2D_RUNNER_CLEAR);
    }
    if ((part.width > 0) && (part.height > 0))
    {
        const Reddo2dGame *const game = &runner->play.game;
        // the upscale shows each pixel of the view as a square, and thus no filter softens it
        const int soft = zoom->zoomed && (game->filter_mode == REDDO2D_FILTER_RETRO_AA) &&
                         (game->grid_snapping != REDDO2D_SNAPPING_UPSCALE);
        RasterStretchedCfg stretched = {.target = &runner->picture,
                                        .source = &runner->view,
                                        .place = place,
                                        .part = &part,
                                        .linear = soft ? 1u : 0u};
        run_source(&zoom->across, width, place.x, place.width, &stretched.from_x, &stretched.from_width);
        run_source(&zoom->down, height, place.y, place.height, &stretched.from_y, &stretched.from_height);
        (void)raster_scale.stretched(&stretched);
    }
    part = whole ? all : part;
    return (CompositorRect){part.x, part.y, part.width, part.height};
}

// The pixels of the drawn view under the pixels `first` to `past` of a picture of `picture` pixels, on the axis `axis`
static RunSpan run_under(const RunAxis *axis, embed_i64 picture, embed_i64 first, embed_i64 past, int reach)
{
    const embed_i64 low = ((axis->from + ((first * axis->length) / picture)) / PHYSICS_ONE) - reach;
    const embed_i64 high =
        ((axis->from + (((past * axis->length) + picture - 1) / picture) + PHYSICS_ONE - 1) / PHYSICS_ONE) + reach;
    return (RunSpan){(low > 0) ? low : 0, high};
}

// The box `texts` of the window marked dirty in the drawn view of `runner`, as the draw `zoom` lays it. The view of the
// game is at `left`, `top` of the window. Each pixel of the drawn view under the box counts
void runner_texts_damaged(Reddo2dRunner *runner, const RunZoom *zoom, CompositorRect texts, embed_i32 left,
                          embed_i32 top)
{
    embed_i32 x = 0;
    embed_i32 y = 0;
    run_started(runner, &x, &y);
    // a text inside the picture is at or past its first pixel
    x += texts.x - left;
    y += texts.y - top;
    const int reach = zoom->zoomed ? 1 : 0;
    const unsigned int width = runner->shown->width;
    const unsigned int height = runner->shown->height;
    const Rect box = run_rect(run_under(&zoom->across, width, x, (embed_i64)x + texts.width, reach),
                              run_under(&zoom->down, height, y, (embed_i64)y + texts.height, reach));
    EMBED_CALL(compositor_compositor.damage, CompositorDamageCfg, .compositor = &runner->compositor, .surface = 0u,
               .rect = {box.x, box.y, box.width, box.height});
}
