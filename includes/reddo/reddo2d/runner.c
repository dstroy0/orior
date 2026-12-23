// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner.c: a game that runs (runner.h). The runner takes the cell of its view and the block of its compositor on the
// persistent tier, as the play keeps its cells there. A new scale gives both back and takes them again at the new size.
// The view of an editor takes them a little larger than it is, as its panel can grow by a few pixels at a time.
// The sounds of each step go into the ring of the mixer only where the device is open.
//
// The picture of an open crop or of an upscale is in the cell of the view. The draw stretches the changed box of the
// view into it, where one pixel of the view is a square (raster_stretched.c)
#include "runner.h"

// the nanoseconds of a second
#define RUN_SECOND_NS 1000000000ULL

// the view of an editor takes its cells at a multiple of this count of pixels on each side
#define RUN_SEEN_STEP 256u

// the most times that the cells of a view are larger than its own room before it gives them back
#define RUN_ROOM_MOST 4u

// the most of a way between two views, in pixels of the window
#define RUN_FAR 1000000LL

// The size of a view in pixels, and the size that its cells have the room for. Then the fit of the view, and the
// pixels of its picture, 0 where the view is the picture
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int width_room;
    unsigned int height_room;
    Reddo2dFit fit;
    unsigned long long pictured;
} RunSize;

// The set `rendering` put last in the `count` sets at `found`, where they do not hold it and have room for it. The
// answer is the new count, COMPOSITOR_LIGHT_SETS at most
static unsigned int run_light_set_put(embed_u32 found[COMPOSITOR_LIGHT_SETS], unsigned int count, embed_u32 rendering)
{
    unsigned int at = 0u;
    while ((at < count) && (found[at] != rendering))
    {
        at += 1u;
    }
    if ((at < count) || (count == COMPOSITOR_LIGHT_SETS))
    {
        return count;
    }
    found[count] = rendering;
    return count + 1u;
}

// The count of sets of rendering layers that the objects and the tilemaps of `game` name, from 1 to
// COMPOSITOR_LIGHT_SETS. The Default layer is one of them, as a layer with no tilemap is on it. A game of more sets
// gives the same pixels, as the compositor makes the light of a set again
static unsigned int run_light_sets(const Reddo2dGame *game)
{
    embed_u32 found[COMPOSITOR_LIGHT_SETS] = {REDDO2D_RENDERING_DEFAULT};
    unsigned int count = 1u;
    for (unsigned int object = 0u; object < game->count.objects; object += 1u)
    {
        count = run_light_set_put(found, count, game->objects[object].rendering);
    }
    for (unsigned int at = 0u; at < game->count.tilemaps; at += 1u)
    {
        count = run_light_set_put(found, count, game->tilemaps[at].rendering);
    }
    return count;
}

// `pixels` up to a multiple of RUN_SEEN_STEP, or as it is where the multiple passes 32 bits
static unsigned int run_stepped(unsigned int pixels)
{
    const unsigned int above = (RUN_SEEN_STEP - (pixels % RUN_SEEN_STEP)) % RUN_SEEN_STEP;
    return (pixels <= (~0u - above)) ? (pixels + above) : pixels;
}

void reddo2d_runner_fitted(const Reddo2dRunnerCfg *args)
{
    const Reddo2dGame *const game = args->game_read;
    const unsigned int zoom = args->scale;
    const unsigned int across = game->view_width * zoom;
    const unsigned int down = game->view_height * zoom;
    const unsigned int crop = game->crop_frame;
    const int wide = ((crop == REDDO2D_CROP_NONE) || (crop == REDDO2D_CROP_LETTERBOX)) && (args->window_width > across);
    const int tall = ((crop == REDDO2D_CROP_NONE) || (crop == REDDO2D_CROP_PILLARBOX)) && (args->window_height > down);
    const unsigned int width = wide ? args->window_width : across;
    const unsigned int height = tall ? args->window_height : down;
    // The larger half of the bands, up to a whole pixel of the view. Where the bands are odd, the last side has one
    // pixel more than the first, and the drawn view must reach it
    const unsigned int margin_x = (((width - across + 1u) / 2u) + zoom - 1u) / zoom;
    const unsigned int margin_y = (((height - down + 1u) / 2u) + zoom - 1u) / zoom;
    const int upscaled = (game->grid_snapping == REDDO2D_SNAPPING_UPSCALE) && (zoom > 1u);
    *args->fit_out =
        (Reddo2dFit){.drawn = upscaled ? 1u : zoom,
                     .margin_x = margin_x,
                     .margin_y = margin_y,
                     .width = width,
                     .height = height,
                     .left = (margin_x * zoom) - ((width - across) / 2u),
                     .top = (margin_y * zoom) - ((height - down) / 2u),
                     .pictured = (upscaled || wide || tall || (crop == REDDO2D_CROP_STRETCH_FILL)) ? 1u : 0u};
}

Rect reddo2d_runner_filled(const Reddo2dRunnerCfg *args)
{
    const unsigned long long across = (unsigned long long)args->window_height * args->width;
    const unsigned long long down = (unsigned long long)args->window_width * args->height;
    const int tall = down > across;
    // a side of the place is no larger than the side of the window, far inside an int
    const int width = tall ? (int)(across / args->height) : (int)args->window_width;
    const int height = tall ? (int)args->window_height : (int)(down / args->width);
    return (Rect){((int)args->window_width - width) / 2, ((int)args->window_height - height) / 2, width, height};
}

// The part of the place `from`, `size` on one axis that the pixels `first` to `past` of `count` pixels of a picture
// reach, into `start` and `length`. A blend also reads the pixel at each side. The part stays inside the place
static void run_reached(int from, int size, embed_i32 first, embed_i32 past, unsigned int count, int *start,
                        int *length)
{
    // a side of a picture and of a window is below 32768 pixels, and thus each product fits 64 bits
    const embed_i64 low = ((embed_i64)((first > 1) ? (first - 1) : 0) * size) / count;
    const embed_i64 high = ((((embed_i64)past + 1) * size) + count - 1) / count;
    const embed_i64 end = (high < size) ? high : size;
    *start = from + (int)low;
    *length = (int)(end - low);
}

Rect reddo2d_runner_stretched(const Reddo2dRunnerCfg *args)
{
    const Reddo2dRunner *const runner = args->runner_read;
    const Raster *const picture = runner->shown;
    Raster *const window = args->raster;
    const Rect place = EMBED_CALL(reddo2d_runner.filled, Reddo2dRunnerCfg, .window_width = window->width,
                                  .window_height = window->height, .width = picture->width, .height = picture->height);
    // the sides of a window are far inside an int
    const Rect all = {0, 0, (int)window->width, (int)window->height};
    Rect part = place;
    if (args->whole != 0u)
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = window, .rect = all,
                   .color = REDDO2D_RUNNER_CLEAR);
    }
    else
    {
        const CompositorRect made = args->clip;
        run_reached(place.x, place.width, made.x, made.x + made.width, picture->width, &part.x, &part.width);
        run_reached(place.y, place.height, made.y, made.y + made.height, picture->height, &part.y, &part.height);
    }
    // a side of a picture stays inside 32767 pixels, which 16.16 holds
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = window, .source = picture,
                     .from_width = REDDO2D_FIXED((embed_i32)picture->width),
                     .from_height = REDDO2D_FIXED((embed_i32)picture->height), .place = place, .part = &part,
                     .linear = (runner->play.game.filter_mode == REDDO2D_FILTER_RETRO_AA) ? 1u : 0u);
    return (args->whole != 0u) ? all : part;
}

// The size of the view `seen` of `args`, or of the view of the game of `runner` where `seen` is NULL, at `scale`. The
// view of the game takes its margins and its picture for the window of `args`
static RunSize run_sized(const Reddo2dRunner *runner, const Reddo2dRunnerCfg *args, unsigned int scale)
{
    const Reddo2dRunnerSeen *const seen = args->seen;
    if (seen != NULL)
    {
        return (RunSize){seen->width,
                         seen->height,
                         run_stepped(seen->width),
                         run_stepped(seen->height),
                         {.drawn = scale, .width = seen->width, .height = seen->height},
                         0ULL};
    }
    Reddo2dFit fit;
    EMBED_CALL(reddo2d_runner.fitted, Reddo2dRunnerCfg, .game_read = &runner->play.game, .scale = scale,
               .window_width = args->window_width, .window_height = args->window_height, .fit_out = &fit);
    const unsigned int width = (runner->play.game.view_width + (2u * fit.margin_x)) * fit.drawn;
    const unsigned int height = (runner->play.game.view_height + (2u * fit.margin_y)) * fit.drawn;
    return (RunSize){width,  height, width,
                     height, fit,    (fit.pictured != 0u) ? ((unsigned long long)fit.width * fit.height) : 0ULL};
}

// The surface of the view opened on the compositor of `runner` at the size `size`, with nothing on its layers. The view
// of an editor gives it the color under them. 1, or 0 for a size that the compositor refuses
static int run_surface_opened(Reddo2dRunner *runner, const RunSize *size)
{
    const Color clear = (runner->seen.width != 0u) ? runner->seen.clear : REDDO2D_RUNNER_CLEAR;
    return EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &runner->compositor, .surface = 0u,
                      .width = size->width, .height = size->height, .clear = clear,
                      .retained = (1u << REDDO2D_LAYER_FAR) | (1u << REDDO2D_LAYER_NEAR));
}

// The compositor of the view of `runner` begun with its surface at `size`. It stays on the block that it has, or takes
// a block of its own where it has none. Then the play makes its drawn set at the scale that the view draws at. Where
// `made` is 1, it has that set already. The compositor then takes its images, and the glyphs of its texts at the scale
// of the window. No layer of the view records a text.
//
// A game with lights takes room for the lamps, their points and the caster edges of the scene. It takes room for
// the light of each set of rendering layers too. The answer is REDDO2D_READ, REDDO2D_NO_CELL where the pool has no
// cell, or a refusal of the play
static unsigned int run_compositor_begun(Reddo2dRunner *runner, const RunSize *size, int made)
{
    const int lit = runner->play.game.count.lights != 0u;
    const unsigned int width = size->width_room;
    const unsigned int height = size->height_room;
    const unsigned int tiles = ((width + REDDO2D_RUNNER_TILE - 1u) / REDDO2D_RUNNER_TILE) *
                               ((height + REDDO2D_RUNNER_TILE - 1u) / REDDO2D_RUNNER_TILE);
    const unsigned int light_tiles = ((tiles * REDDO2D_RUNNER_LIGHT_TILES) < REDDO2D_RUNNER_LIGHT_TILES_MOST)
                                         ? (tiles * REDDO2D_RUNNER_LIGHT_TILES)
                                         : REDDO2D_RUNNER_LIGHT_TILES_MOST;
    const CompositorLimitsCfg taken = {.width_max = width,
                                       .height_max = height,
                                       .commands_max = REDDO2D_RUNNER_COMMANDS,
                                       .ring_max = REDDO2D_RUNNER_RING,
                                       .tiles_max = tiles * REDDO2D_RUNNER_RETAINED,
                                       .atlas_side = REDDO2D_RUNNER_ATLAS_SIDE,
                                       .atlas_pages = REDDO2D_RUNNER_ATLAS_PAGES,
                                       .glyphs_max = REDDO2D_RUNNER_GLYPHS,
                                       .items_max = 1u,
                                       .lit = lit ? run_light_sets(&runner->play.game) : 0u,
                                       .light_tiles = lit ? light_tiles : 0u,
                                       .workers = lit ? platform_processors() : 0u,
                                       .surfaces = 1u};
    const int kept = runner->compositor_block != NULL;
    const CompositorLimitsCfg limits = kept ? runner->compositor.limits : taken;
    const embed_u64 bytes = compositor_compositor.bytes(&limits);
    if (!kept && (bytes != 0u))
    {
        // The block lasts as long as the runner, through each step: the persistent tier
        runner->compositor_block = g_platform_guard->persistent_buf_alloc(bytes, runner->owner);
    }
    const int begun = (runner->compositor_block != NULL) &&
                      EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &runner->compositor,
                                 .limits = limits, .block = runner->compositor_block, .bytes = bytes) &&
                      run_surface_opened(runner, size);
    unsigned int answer = begun ? REDDO2D_READ : REDDO2D_NO_CELL;
    if (begun && !made)
    {
        answer = EMBED_CALL(reddo2d_play.scaled, Reddo2dPlayCfg, .play = &runner->play, .scale = size->fit.drawn,
                            .owner = runner->owner);
    }
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_play.shown, Reddo2dPlayCfg, .play = &runner->play,
                              .compositor = &runner->compositor, .owner = runner->owner, .scale = runner->scale)
                 : answer;
    return answer;
}

// the cell of the view of `runner` with its picture, and the cell of its compositor given back
static void run_view_given(Reddo2dRunner *runner)
{
    if (runner->view.pixels != NULL)
    {
        g_platform_guard->buf_release(runner->view.pixels, runner->owner);
    }
    if (runner->compositor_block != NULL)
    {
        g_platform_guard->buf_release(runner->compositor_block, runner->owner);
    }
    runner->view.pixels = NULL;
    runner->picture.pixels = NULL;
    runner->shown = &runner->view;
    runner->cell_pixels = 0ULL;
    runner->compositor_block = NULL;
}

// The view of `runner` and its compositor begun at the size `size` of the view of `args`, on the cells that the runner
// still has. Then the play makes its drawn set at the scale of the draw, unless `made` is 1. The scale of the window is
// `scale`. A picture larger than `width_max` by `height_max` of `args` takes no cell. The answer is REDDO2D_READ,
// REDDO2D_NO_CELL, or a refusal of the play
static unsigned int run_view_begun(Reddo2dRunner *runner, const Reddo2dRunnerCfg *args, unsigned int scale,
                                   const RunSize *size, int made)
{
    const Reddo2dFit *const fit = &size->fit;
    runner->seen = (args->seen != NULL) ? *args->seen : (Reddo2dRunnerSeen){0};
    runner->view.width = size->width;
    runner->view.height = size->height;
    runner->fit = *fit;
    runner->scale = scale;
    const int fits = (args->width_max >= fit->width) && (args->height_max >= fit->height);
    if (fits && (runner->view.pixels == NULL))
    {
        // The view and its picture last as long as the scale of the window, through each step, and no other record has
        // that life. Thus one cell of the persistent tier has both, the view first
        runner->cell_pixels = ((unsigned long long)size->width_room * size->height_room) + size->pictured;
        runner->view.pixels =
            (Color *)g_platform_guard->persistent_buf_alloc(runner->cell_pixels * sizeof(Color), runner->owner);
    }
    if (!fits || (runner->view.pixels == NULL))
    {
        return REDDO2D_NO_CELL;
    }
    const int pictured = size->pictured != 0ULL;
    runner->picture =
        (Raster){.width = fit->width,
                 .height = fit->height,
                 .pixels = pictured ? (runner->view.pixels + ((unsigned long long)size->width * size->height)) : NULL};
    runner->shown = pictured ? &runner->picture : &runner->view;
    return run_compositor_begun(runner, size, made);
}

// 1 where the view of `runner` keeps its cells for a view of the size `size`. The cells have the room for it, and at
// most RUN_ROOM_MOST times the room that new cells take
static int run_fits(const Reddo2dRunner *runner, const RunSize *size)
{
    const CompositorLimitsCfg *const limits = &runner->compositor.limits;
    const embed_u64 room = (embed_u64)limits->width_max * limits->height_max;
    const embed_u64 needed = (embed_u64)run_stepped(size->width) * run_stepped(size->height);
    const embed_u64 pixels = ((embed_u64)size->width * size->height) + size->pictured;
    return (size->width <= limits->width_max) && (size->height <= limits->height_max) &&
           (room <= (needed * RUN_ROOM_MOST)) && (pixels <= runner->cell_pixels) &&
           (runner->cell_pixels <= ((needed + size->pictured) * RUN_ROOM_MOST));
}

int reddo2d_runner_moved(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    const Reddo2dRunnerSeen *const seen = args->seen;
    if ((seen == NULL) || (runner->seen.width == 0u) || (args->scale != runner->scale) || (seen->width == 0u) ||
        (seen->height == 0u))
    {
        return 0;
    }
    const RunSize size = run_sized(runner, args, args->scale);
    if (!run_fits(runner, &size))
    {
        return 0;
    }
    const int sized = (seen->width != runner->view.width) || (seen->height != runner->view.height) ||
                      (seen->clear != runner->seen.clear);
    const Reddo2dRunnerSeen before = runner->seen;
    runner->seen = *seen;
    if (sized && !run_surface_opened(runner, &size))
    {
        runner->seen = before;
        return 0;
    }
    runner->view.width = seen->width;
    runner->view.height = seen->height;
    runner->fit = size.fit;
    return 1;
}

unsigned int reddo2d_runner_scale(const Reddo2dRunnerCfg *args)
{
    const Reddo2dRunner *const runner = args->runner_read;
    const unsigned int across = args->width / runner->play.game.view_width;
    const unsigned int down = args->height / runner->play.game.view_height;
    const unsigned int factor = (across < down) ? across : down;
    return (factor == 0u) ? 1u : factor;
}

void reddo2d_runner_ended(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    EMBED_CALL(audio_device.closed, AudioDeviceCfg, .device = &runner->device);
    run_view_given(runner);
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &runner->play, .owner = runner->owner);
}

unsigned int reddo2d_runner_begun(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    Reddo2dPlay *const play = &runner->play;
    runner->owner = args->owner;
    runner->profile = NULL;
    runner->view = (Raster){0};
    runner->picture = (Raster){0};
    runner->shown = &runner->view;
    runner->cell_pixels = 0ULL;
    runner->compositor_block = NULL;
    unsigned int answer =
        EMBED_CALL(reddo2d_play.made, Reddo2dPlayCfg, .play = play, .path = args->path, .text = args->text,
                   .length = args->length, .open_texts = args->open_texts, .owner = args->owner);
    *args->path_out = play->path;
    *args->line_out = play->line;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    *args->path_out = play->game_path;
    answer = EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &runner->world, .game = &play->game,
                        .sprites = play->scene.sprites, .sprites_count = play->scene.sprites_count,
                        .maps = (play->game.count.maps != 0u) ? play->map_list : NULL, .line_out = args->line_out);
    if (answer == REDDO2D_READ)
    {
        *args->line_out = 0u;
        const unsigned int scale = ((args->seen != NULL) && (args->scale != 0u))
                                       ? args->scale
                                       : EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = runner,
                                                    .width = args->width, .height = args->height);
        const RunSize size = run_sized(runner, args, scale);
        answer = run_view_begun(runner, args, scale, &size, 0);
        // a refusal of the show names its file and its line in the play
        *args->path_out = (play->path[0] != '\0') ? play->path : play->game_path;
        *args->line_out = (play->path[0] != '\0') ? play->line : 0u;
    }
    if (answer != REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = runner);
    }
    return answer;
}

unsigned int reddo2d_runner_rescaled(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    if (reddo2d_runner_moved(args))
    {
        return REDDO2D_READ;
    }
    const RunSize size = run_sized(runner, args, args->scale);
    // the drawn set of the play stays at the same scale, as a bake of a skeleton takes long
    const int made = size.fit.drawn == runner->fit.drawn;
    // a view that fits the cells of the last one keeps them, as a free block between two others can be too small
    if (!run_fits(runner, &size))
    {
        run_view_given(runner);
    }
    const unsigned int answer = run_view_begun(runner, args, args->scale, &size, made);
    if (answer != REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = runner);
    }
    return answer;
}

void reddo2d_runner_started(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    const unsigned int speed = (args->speed != 0u) ? args->speed : runner->play.game.speed;
    runner->clock = (PhysicsClock){.step = 1.0F / (float)speed, .remaining = 0.0F, .cap = REDDO2D_RUNNER_STEPS_CAP};
    runner->clock_ns = platform_clock_ns();
    runner->steps = 0u;
    EMBED_CALL(reddo2d_runner.sounded, Reddo2dRunnerCfg, .runner = runner, .sound = AUDIO_SOUNDING);
}

void reddo2d_runner_sounded(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &runner->mixer, .sounds = runner->play.sounds,
               .sounds_count = runner->play.sounds_read);
    EMBED_CALL(audio.stated, AudioCfg, .mixer = &runner->mixer, .state = args->sound);
    if (runner->play.sounds_read != 0u)
    {
        (void)EMBED_CALL(audio_device.opened, AudioDeviceCfg, .device = &runner->device, .mixer = &runner->mixer);
    }
}

void reddo2d_runner_held(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    runner->clock = (PhysicsClock){
        .step = 1.0F / (float)runner->play.game.speed, .remaining = 0.0F, .cap = REDDO2D_RUNNER_STEPS_CAP};
    runner->clock_ns = platform_clock_ns();
    runner->steps = 0u;
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &runner->mixer, .sounds = NULL, .sounds_count = 0u);
}

unsigned int reddo2d_runner_due(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    const unsigned long long now = platform_clock_ns();
    // the time between two reads is far below the range where a float loses a step
    const float elapsed = (float)(now - runner->clock_ns) / (float)RUN_SECOND_NS;
    runner->clock_ns = now;
    return EMBED_CALL(physics_clock.steps, PhysicsCfg, .clock = &runner->clock, .elapsed = elapsed);
}

void reddo2d_runner_input(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    const Input *const input = args->input;
    const int key =
        ((input->type == INPUT_KEY_PRESSED) && (input->repeat == 0u)) || (input->type == INPUT_KEY_RELEASED);
    if (key)
    {
        EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &runner->world, .name = input->name,
                   .down = (input->type == INPUT_KEY_PRESSED) ? 1u : 0u);
    }
    // a blur takes the keys from the game, and thus each key that is down lets go
    const embed_u64 blurred = (input->type == INPUT_BLUR) ? ~(embed_u64)0u : 0u;
    runner->world.key_released |= runner->world.key_down & blurred;
    runner->world.key_down &= ~blurred;
    EMBED_CALL(reddo2d_pad.folded, Reddo2dPadCfg, .pads = &runner->pads, .input = input);
}

unsigned int reddo2d_runner_stepped(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    const unsigned long long from = (runner->profile != NULL) ? platform_clock_ns() : 0ULL;
    const unsigned int ended =
        EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &runner->world, .pads = &runner->pads);
    if (runner->profile != NULL)
    {
        const unsigned long long took = platform_clock_ns() - from;
        runner->profile->ns[REDDO2D_PROFILE_PHYSICS] += took;
        runner->profile->ns[REDDO2D_PROFILE_FRAME] += took;
    }
    EMBED_CALL(reddo2d_pad.ticked, Reddo2dPadCfg, .pads = &runner->pads);
    // a full ring drops a sound, and the step goes on
    const unsigned int count = (runner->device.open != 0u) ? runner->world.sounds_played : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &runner->mixer, .sound = runner->world.sound_played[at],
                         .gain = AUDIO_GAIN_ONE);
    }
    runner->steps += 1u;
    return ended;
}

// the bits that are 1 in the `words` words at `bits`
static unsigned int run_bits_counted(const embed_u32 *bits, unsigned int words)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < words; at += 1u)
    {
        // each turn takes the lowest bit out
        for (embed_u32 left = bits[at]; left != 0u; left &= left - 1u)
        {
            count += 1u;
        }
    }
    return count;
}

// The bits of the layers that start a group. The bit `layer` is 1 where a lamp or an edge acts on `layer` or on the
// layer before it, and not on the other. The light batches of the editor part the layers in the same way
// (ui/r2d/game/game_batch.c)
static embed_u32 run_groups_found(const CompositorSurface *surface)
{
    embed_u32 apart = 0u;
    for (embed_u32 at = 0u; at < surface->lamps; at += 1u)
    {
        apart |= surface->lamp[at].layers ^ (surface->lamp[at].layers >> 1u);
    }
    for (embed_u32 at = 0u; at < surface->edges; at += 1u)
    {
        apart |= surface->edge[at].layers ^ (surface->edge[at].layers >> 1u);
    }
    return (apart << 1u) | 1u;
}

// The textures of the light of the group of layers that `layer` starts, added to `count`. The lamps of the group are
// those of `layer`, as each layer of a group has the same lamps. There is a light texture for each blend style in use.
// A lamp that lights a part of the surface and has shadows adds a shadow texture. One normal texture serves the group
// where such a lamp reads normals. A global lamp has no shadow and reads no normal
static void run_textures_counted(const CompositorSurface *surface, embed_u32 layer, unsigned int *count)
{
    embed_u32 styles = 0u;
    unsigned int normals = 0u;
    for (embed_u32 at = 0u; at < surface->lamps; at += 1u)
    {
        const CompositorLamp *const lamp = &surface->lamp[at];
        if (((lamp->layers >> layer) & 1u) == 0u)
        {
            continue;
        }
        const CompositorRect *const box = &surface->lamp_box[at];
        const int reaches = (lamp->kind != COMPOSITOR_LAMP_GLOBAL) && (box->width > 0) && (box->height > 0);
        const int casts = (lamp->shadow_strength > 0.0f) || ((lamp->volume > 0.0f) && (lamp->volume_shadow > 0.0f));
        styles |= 1u << lamp->style;
        normals |= (reaches && (lamp->normals != COMPOSITOR_NORMALS_OFF)) ? 1u : 0u;
        count[REDDO2D_PROFILE_SHADOW_TEXTURES] += (reaches && casts) ? 1u : 0u;
    }
    count[REDDO2D_PROFILE_NORMAL_TEXTURES] += normals;
    count[REDDO2D_PROFILE_LIGHT_TEXTURES] += run_bits_counted(&styles, 1u);
}

// The counts of the profiler modules of Unity in the profile of `runner`, from its last draw. The textures count for
// each group of layers that draws a command
static void run_modules_counted(const Reddo2dRunner *runner)
{
    const Reddo2dScene *const scene = &runner->play.scene;
    const CompositorSurface *const surface = &runner->compositor.surface[0];
    unsigned int *const count = runner->profile->count;
    count[REDDO2D_PROFILE_SPRITES] = scene->sprites_count;
    count[REDDO2D_PROFILE_ATLASES] = runner->play.game.count.atlases;
    count[REDDO2D_PROFILE_SPRITES_RENDERED] = run_bits_counted(scene->sprites_shown, REDDO2D_SPRITES / 32u);
    count[REDDO2D_PROFILE_ATLASES_RENDERED] = run_bits_counted(scene->atlases_shown, REDDO2D_MAPS / 32u);
    count[REDDO2D_PROFILE_TILEMAPS_RENDERED] = scene->tilemaps_shown;
    count[REDDO2D_PROFILE_NORMAL_TEXTURES] = 0u;
    count[REDDO2D_PROFILE_LIGHT_TEXTURES] = 0u;
    count[REDDO2D_PROFILE_SHADOW_TEXTURES] = 0u;
    const embed_u32 starts = run_groups_found(surface);
    embed_u32 layer = 0u;
    while (layer < REDDO2D_ROOM_LAYERS)
    {
        embed_u32 drawn = surface->layer[layer].shown_count;
        embed_u32 next = layer + 1u;
        while ((next < REDDO2D_ROOM_LAYERS) && (((starts >> next) & 1u) == 0u))
        {
            drawn |= surface->layer[next].shown_count;
            next += 1u;
        }
        if (drawn != 0u)
        {
            run_textures_counted(surface, layer, count);
        }
        layer = next;
    }
}

// The times of the draw that began at `from` and gathered up to `gathered` added to the profile of `runner`, with the
// times of the compositor in `lit`. Then the counts of the surface of the view
static void run_profiled(const Reddo2dRunner *runner, unsigned long long from, unsigned long long gathered,
                         const CompositorProfile *lit)
{
    Reddo2dProfile *const profile = runner->profile;
    const CompositorSurface *const surface = &runner->compositor.surface[0];
    profile->ns[REDDO2D_PROFILE_GATHER] += gathered - from;
    profile->ns[REDDO2D_PROFILE_PLANES] += lit->ns[COMPOSITOR_PROFILE_PLANES];
    profile->ns[REDDO2D_PROFILE_FIELD] += lit->ns[COMPOSITOR_PROFILE_FIELD];
    profile->ns[REDDO2D_PROFILE_COLOR] += lit->ns[COMPOSITOR_PROFILE_COLOR];
    profile->ns[REDDO2D_PROFILE_VOLUME] += lit->ns[COMPOSITOR_PROFILE_VOLUME];
    profile->ns[REDDO2D_PROFILE_FRAME] += platform_clock_ns() - from;
    profile->count[REDDO2D_PROFILE_LAMPS] = surface->lamps;
    profile->count[REDDO2D_PROFILE_EDGES] = surface->edges;
    profile->count[REDDO2D_PROFILE_COMMANDS] = 0u;
    for (embed_u32 layer = 0u; layer < COMPOSITOR_LAYERS; layer += 1u)
    {
        profile->count[REDDO2D_PROFILE_COMMANDS] += surface->layer[layer].shown_count;
    }
    run_modules_counted(runner);
}

// The pixels of the window from the start of the view of an editor at `seen` to the start of the view of the world.
// That view goes from `before` to `after` in the step, and `alpha` is the share of the way
static embed_i32 run_way(const Reddo2dRunner *runner, embed_i32 before, embed_i32 after, embed_i32 seen,
                         embed_i32 alpha)
{
    const embed_i64 own = before + ((((embed_i64)after - before) * alpha) / PHYSICS_ONE);
    // the start of a view of an editor rounds down, and thus the way does too
    const embed_i64 pixels = ((own - seen) * runner->scale) >> REDDO2D_FIXED_SHIFT;
    const embed_i64 raised = (pixels < -RUN_FAR) ? -RUN_FAR : pixels;
    // a way inside RUN_FAR holds in 32 bits
    return (embed_i32)((raised > RUN_FAR) ? RUN_FAR : raised);
}

// the length in 16.16 of the room that `pixels` pixels of the window show at the scale of `runner`, rounded up
static embed_i32 run_length(const Reddo2dRunner *runner, unsigned int pixels)
{
    const embed_i64 length = ((((embed_i64)pixels + runner->scale) - 1) / runner->scale) * PHYSICS_ONE;
    // a length inside 32767 pixels holds in 16.16
    return (embed_i32)((length > (32767LL * PHYSICS_ONE)) ? (32767LL * PHYSICS_ONE) : length);
}

embed_i32 reddo2d_runner_share(const Reddo2dRunnerCfg *args)
{
    const PhysicsClock *const clock = &args->runner_read->clock;
    // the rest of a step is below one step, and thus its share is below 65536
    return (embed_i32)((clock->remaining / clock->step) * (float)PHYSICS_ONE);
}

// `pixels` pixels of the window over the whole scale `times`, as pixels of the drawn view in 16.16
static embed_i32 run_over(unsigned int pixels, embed_i32 times)
{
    // a side of a drawn view stays inside 32767 pixels, and the answer holds in 16.16
    return (embed_i32)(((embed_i64)pixels * PHYSICS_ONE) / times);
}

// The box `made` of the drawn view put into the picture of `runner`, each pixel a square of the upscale. The answer is
// the box in the picture, empty where the picture shows none of it
static CompositorRect run_pictured(Reddo2dRunner *runner, CompositorRect made)
{
    const Reddo2dFit *const fit = &runner->fit;
    // a zoom, a margin and the sides of a view are far inside an int
    const embed_i32 times = (embed_i32)(runner->scale / fit->drawn);
    const embed_i32 left = (made.x * times) - (embed_i32)fit->left;
    const embed_i32 top = (made.y * times) - (embed_i32)fit->top;
    const embed_i32 right = left + (made.width * times);
    const embed_i32 bottom = top + (made.height * times);
    const embed_i32 x = (left < 0) ? 0 : left;
    const embed_i32 y = (top < 0) ? 0 : top;
    const embed_i32 past_x = (right > (embed_i32)fit->width) ? (embed_i32)fit->width : right;
    const embed_i32 past_y = (bottom > (embed_i32)fit->height) ? (embed_i32)fit->height : bottom;
    if ((past_x <= x) || (past_y <= y))
    {
        return (CompositorRect){0, 0, 0, 0};
    }
    const Rect part = {x, y, past_x - x, past_y - y};
    (void)EMBED_CALL(raster_scale.stretched, RasterStretchedCfg, .target = &runner->picture, .source = &runner->view,
                     .from_x = run_over(fit->left, times), .from_y = run_over(fit->top, times),
                     .from_width = run_over(fit->width, times), .from_height = run_over(fit->height, times),
                     .place = (Rect){0, 0, (int)fit->width, (int)fit->height}, .part = &part);
    return (CompositorRect){part.x, part.y, part.width, part.height};
}

// The box `texts` of the window marked dirty in the drawn view of `runner`, whose view of the game is at `left`, `top`
// of the window. Each pixel of the drawn view under the box counts
static void run_texts_damaged(Reddo2dRunner *runner, CompositorRect texts, embed_i32 left, embed_i32 top)
{
    // a zoom and a margin are far inside an int, and a text inside the picture is at or past the edge of the margins
    const embed_i32 times = (embed_i32)(runner->scale / runner->fit.drawn);
    const embed_i32 x = (texts.x - left) + (embed_i32)(runner->fit.margin_x * runner->scale);
    const embed_i32 y = (texts.y - top) + (embed_i32)(runner->fit.margin_y * runner->scale);
    const embed_i32 first_x = x / times;
    const embed_i32 first_y = y / times;
    EMBED_CALL(compositor_compositor.damage, CompositorDamageCfg, .compositor = &runner->compositor, .surface = 0u,
               .rect = {first_x, first_y, ((x + texts.width + times - 1) / times) - first_x,
                        ((y + texts.height + times - 1) / times) - first_y});
}

void reddo2d_runner_drawn(const Reddo2dRunnerCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    CompositorProfile lit = {.clock_ns = platform_clock_ns};
    const int profiled = runner->profile != NULL;
    const unsigned long long from = profiled ? platform_clock_ns() : 0ULL;
    const embed_i32 alpha = reddo2d_runner_share(&(Reddo2dRunnerCfg){.runner_read = runner});
    const Reddo2dWorld *const world = &runner->world;
    const Reddo2dRunnerSeen seen = runner->seen;
    const int edited = seen.width != 0u;
    const Reddo2dSceneView view = {seen.x, seen.y, run_length(runner, seen.width), run_length(runner, seen.height),
                                   args->hidden};
    (void)EMBED_CALL(reddo2d_scene.drawn, Reddo2dSceneCfg, .scene = &runner->play.scene, .owner = runner->owner,
                     .world_read = world, .compositor = &runner->compositor, .surface = 0u, .alpha = alpha,
                     .seen = edited ? &view : NULL, .margin_x = runner->fit.margin_x, .margin_y = runner->fit.margin_y);
    const unsigned long long gathered = profiled ? platform_clock_ns() : 0ULL;
    CompositorRect texts = {0, 0, 0, 0};
    // the texts of the game stand in the view of the world, which a view of an editor shows at its place
    const embed_i32 way_x = edited ? run_way(runner, world->view_xprevious, world->view_x, seen.x, alpha) : 0;
    const embed_i32 way_y = edited ? run_way(runner, world->view_yprevious, world->view_y, seen.y, alpha) : 0;
    (void)EMBED_CALL(reddo2d_scene.laid, Reddo2dSceneCfg, .scene = &runner->play.scene, .owner = runner->owner,
                     .world_read = &runner->world, .compositor = &runner->compositor, .scale = runner->scale,
                     .left = args->left + way_x, .top = args->top + way_y, .clip = args->clip, .box_out = &texts);
    *args->box_out = texts;
    if ((args->whole == 0u) && (texts.width > 0) && (texts.height > 0))
    {
        run_texts_damaged(runner, texts, args->left, args->top);
    }
    runner->compositor.profile = profiled ? &lit : NULL;
    (void)EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &runner->compositor,
                     .surface = 0u, .raster = &runner->view, .made_out = args->made_out);
    runner->compositor.profile = NULL;
    if (runner->fit.pictured != 0u)
    {
        // the sides of a view are far inside an int
        const CompositorRect all = {0, 0, (embed_i32)runner->view.width, (embed_i32)runner->view.height};
        *args->made_out = run_pictured(runner, (args->whole != 0u) ? all : *args->made_out);
    }
    if (profiled)
    {
        run_profiled(runner, from, gathered, &lit);
    }
}
