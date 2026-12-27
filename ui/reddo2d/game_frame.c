// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_frame.c: the frames of the game compositor, on the thread of the window. An input of the window goes to the
// world, and a record also puts it into the replay. A wake steps the world for the whole steps of the time since the
// last wake, at most REDDO2D_RUNNER_STEPS_CAP. Then the runner draws the scene between the last two steps and composes
// the view.
//
// The view is at the pixels of the window, and the crop of the game can open it past its sides (runner.h). The box of
// its dirty tiles goes into the frame, and the texts draw over it. The system shows that box. A wake after a save
// begins the game again first, and a wake while the files refuse does nothing
#include "game_compositor.h"

#include "memoria_operor/memoria_operor.h"

// the pause of the pacer where the system has no refresh to wait for
#define GAME_PAUSE_MS 16ULL

void game_input_applied(void *context, const Input *input)
{
    GameCompositor *const game = (GameCompositor *)context;
    EMBED_CALL(reddo2d_runner.input, Reddo2dRunnerCfg, .runner = &game->runner, .input = input);
}

// an input of the window: to the world and to the record, but not in a play again, which takes its inputs from its file
static void game_input(const EachInputCfg *args)
{
    GameCompositor *const game = (GameCompositor *)args->context;
    if (game->replay_mode == GAME_REPLAY_PLAY)
    {
        return;
    }
    if (game->replay_mode == GAME_REPLAY_RECORD)
    {
        EMBED_CALL(reddo2d_replay.input_put, Reddo2dReplayCfg, .replay = &game->replay, .step = game->runner.steps,
                   .input = args->input);
    }
    game_input_applied(game, args->input);
}

// The digest of the step `step` put into the record, or checked against the play again. The answer is 1 where the
// game goes on, or 0 where the digest differs
static unsigned int game_digest_kept(GameCompositor *game, unsigned long long step)
{
    unsigned char digest[REDDO2D_DIGEST_BYTES];
    EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &game->runner.world, .digest_out = digest);
    if (game->replay_mode == GAME_REPLAY_RECORD)
    {
        EMBED_CALL(reddo2d_replay.digest_put, Reddo2dReplayCfg, .replay = &game->replay, .step = step,
                   .digest = digest);
        return 1u;
    }
    const unsigned int same =
        EMBED_CALL(reddo2d_replay.checked, Reddo2dReplayCfg, .replay = &game->replay, .step = step, .digest = digest);
    game->differs = (same == 0u) ? 1u : game->differs;
    game->differs_step = (same == 0u) ? step : game->differs_step;
    return same;
}

// One step of the world, with the inputs of the play again before it and the digest after it. The answer is 1 where
// the game goes on, else 0
static unsigned int game_stepped(GameCompositor *game)
{
    const unsigned long long step = game->runner.steps;
    if (game->replay_mode == GAME_REPLAY_PLAY)
    {
        (void)EMBED_CALL(reddo2d_replay.given, Reddo2dReplayCfg, .replay = &game->replay, .step = step,
                         .input_put = game_input_applied, .context = game);
    }
    const unsigned int ended = EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &game->runner);
    const unsigned int going = (game->replay_mode == GAME_REPLAY_NONE) ? 1u : game_digest_kept(game, step);
    const int past = (game->replay_mode == GAME_REPLAY_PLAY) && (game->runner.steps > game->replay.last);
    return ((ended == 0u) && (going != 0u) && !past) ? 1u : 0u;
}

// 1 where the view of `game` and its texts have the whole scale `scale` and the fit of a window of `width` by `height`
static int game_fitted(const GameCompositor *game, unsigned int scale, unsigned int width, unsigned int height)
{
    Reddo2dFit fit;
    EMBED_CALL(reddo2d_runner.fitted, Reddo2dRunnerCfg, .game_read = &game->runner.play.game, .scale = scale,
               .window_width = width, .window_height = height, .fit_out = &fit);
    return (scale == game->runner.play.scene.text_scale) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &fit, .other = &game->runner.fit, .bytes = EMBED_SIZEOF(fit)) ==
            0);
}

// The texts of `game` drawn over `raster` inside `clip`
static void game_texts_shown(GameCompositor *game, Raster *raster, CompositorRect clip)
{
    (void)EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &game->runner.play.scene,
                     .compositor = &game->runner.compositor, .raster = raster, .clip = clip);
}

// The box `made` of the picture of `game` put into the frame, with the texts over it. The picture stands at `clip` of
// the frame. With Stretch Fill, the texts draw into the picture, and thus they stretch with it. A `whole` that is 1
// puts all of the picture and its bands into the frame. The answer is the rectangle of the frame that changed
static Rect game_framed(GameCompositor *game, CompositorRect clip, CompositorRect made, int whole)
{
    Raster *const frame = &game->frame;
    if (game->runner.play.game.crop_frame == REDDO2D_CROP_STRETCH_FILL)
    {
        game_texts_shown(game, &game->runner.picture, made);
        return EMBED_CALL(reddo2d_runner.stretched, Reddo2dRunnerCfg, .runner_read = &game->runner, .raster = frame,
                          .clip = made, .whole = whole ? 1u : 0u);
    }
    Rect written = {0, 0, 0, 0};
    const Rect part = {made.x, made.y, made.width, made.height};
    (void)EMBED_CALL(raster_scale.scaled, RasterScaledCfg, .target = frame, .source = game->runner.shown,
                     .clear = GAME_CLEAR, .part = whole ? EMBED_NULL : &part, .written_out = &written);
    game_texts_shown(game, frame, whole ? clip : (CompositorRect){written.x, written.y, written.width, written.height});
    return written;
}

// The view composed and shown in the frame, with the texts over it. The texts lay first, and a change of their glyphs
// marks the box of the old and the new texts dirty. Only the dirty tiles of the view compose, and only their box
// goes into the frame. The texts draw inside that box, and the system shows its rows alone. A start, or a change of
// the size of the window, makes and shows the whole frame.
//
// A window smaller than the view shows nothing new, but with Stretch Fill it shows the view at the scale 1 made smaller
static void game_shown(GameCompositor *game)
{
    Raster *const frame = &game->frame;
    const unsigned int width = game->runner.play.game.view_width;
    const unsigned int height = game->runner.play.game.view_height;
    unsigned int across = 0u;
    unsigned int down = 0u;
    game_window(game, &across, &down);
    const int fills = game->runner.play.game.crop_frame == REDDO2D_CROP_STRETCH_FILL;
    if ((across < (fills ? 1u : width)) || (down < (fills ? 1u : height)))
    {
        return;
    }
    const unsigned int scale = EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = &game->runner,
                                          .width = across, .height = down);
    if (!game_fitted(game, scale, across, down))
    {
        game_rescaled(game, scale);
        game->whole = 1u;
    }
    if (game->refused != 0u)
    {
        return;
    }
    const Raster *const view = game->runner.shown;
    // The sides of a frame and a view are far inside an int. The texts of Stretch Fill lay in the picture itself
    const CompositorRect clip = {fills ? 0 : (embed_i32)((frame->width - view->width) / 2u),
                                 fills ? 0 : (embed_i32)((frame->height - view->height) / 2u), (embed_i32)view->width,
                                 (embed_i32)view->height};
    // the texts stand in the view of the game, which is in the middle of the picture
    const embed_i32 left = clip.x + (embed_i32)((view->width - (width * scale)) / 2u);
    const embed_i32 top = clip.y + (embed_i32)((view->height - (height * scale)) / 2u);
    const int whole = game->whole != 0u;
    CompositorRect texts = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &game->runner, .left = left, .top = top, .clip = clip,
               .whole = whole ? 1u : 0u, .box_out = &texts, .made_out = &made);
    if (!whole && ((made.width <= 0) || (made.height <= 0)))
    {
        return;
    }
    const Rect written = game_framed(game, clip, made, whole);
    if (whole)
    {
        EMBED_CALL(system_raster.present, SystemRasterCfg, .system = game->system, .raster = frame);
    }
    else
    {
        EMBED_CALL(system_raster.present_part, SystemRasterCfg, .system = game->system, .raster = frame,
                   .part = written);
    }
    game->whole = 0u;
}

// the steps of the time since the last wake, then the scene drawn between the last two and the frame presented
static void game_woken(void *context)
{
    GameCompositor *const game = (GameCompositor *)context;
    (void)EMBED_ATOMIC_EXCHANGE_32(&game->woken, 0u);
    if ((game->ended == 0u) && (EMBED_ATOMIC_EXCHANGE_32(&game->changed, 0u) != 0u))
    {
        game_restarted(game);
    }
    if ((game->ended != 0u) || (game->refused != 0u))
    {
        return;
    }
    const unsigned int steps = EMBED_CALL(reddo2d_runner.due, Reddo2dRunnerCfg, .runner = &game->runner);
    for (unsigned int step = 0u; (step < steps) && (game->ended == 0u); step += 1u)
    {
        game->ended = (game_stepped(game) == 0u) ? 1u : 0u;
    }
    if (game->ended != 0u)
    {
        EMBED_CALL(system_table.close, SystemCfg, .system = game->system);
        return;
    }
    game_shown(game);
}

// the client sized: the frame takes the size, within the pixels of its cell
static void game_sized(const EachWidthHeightScaleCfg *args)
{
    GameCompositor *const game = (GameCompositor *)args->context;
    const int fits = ((unsigned long long)args->width * args->height) <= game->frame_pixels;
    game->frame.width = fits ? args->width : 0u;
    game->frame.height = fits ? args->height : 0u;
    game->whole = 1u;
}

// the system asks the window to close: the game ends
static void game_closing(void *context)
{
    GameCompositor *const game = (GameCompositor *)context;
    game->ended = 1u;
    EMBED_CALL(system_table.close, SystemCfg, .system = game->system);
}

// the whole client takes the input of the game, and none of it moves or sizes the window
static unsigned int game_hit(const EachInputCfg *args)
{
    (void)args;
    return HIT_CLIENT;
}

// the window off the screen or back on it: the next wake after it comes back shows the whole frame
static void game_displayed(const CallbackCfgEachDisplayedCfg *args)
{
    GameCompositor *const game = (GameCompositor *)args->context;
    game->whole = args->displayed ? 1u : game->whole;
}

// a change of the motion or the scheme of the system: a game has its own motion and its own colors
static void game_motion(void *context)
{
    (void)context;
}

static const SystemEvents s_events = {
    .sized = game_sized,
    .input = game_input,
    .woken = game_woken,
    .closing = game_closing,
    .hit = game_hit,
    .displayed = game_displayed,
    .motion = game_motion,
};

const SystemEvents *game_events(void)
{
    return &s_events;
}

void game_paced(void *context)
{
    GameCompositor *const game = (GameCompositor *)context;
    while (EMBED_ATOMIC_LOAD(&game->stopped) == 0u)
    {
        if (system_refresh_wait() == 0)
        {
            platform_paused(GAME_PAUSE_MS);
        }
        if (EMBED_ATOMIC_EXCHANGE_32(&game->woken, 1u) == 0u)
        {
            EMBED_CALL(system_table.wake, SystemCfg, .system = game->system);
        }
    }
}
