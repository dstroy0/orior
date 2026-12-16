// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_frame.c: the frames of the game compositor, on the thread of the window. An input of the window goes to the
// world, and a record also puts it into the replay. A wake steps the world for the whole steps of the time since the
// last wake, at most PHYSICS_STEPS. Then it draws the scene between the last two steps, composes the view and presents
// the frame. A wake after a save begins the game again first, and a wake while the files refuse does nothing
#include "game_compositor.h"

// the nanoseconds of a second, and the pause of the pacer where the system has no refresh to wait for
#define GAME_SECOND_NS 1000000000ULL
#define GAME_PAUSE_MS 16ULL

void game_input_applied(void *context, const GuiInput *input)
{
    GameCompositor *const game = (GameCompositor *)context;
    const int key =
        ((input->type == GUI_INPUT_KEY_PRESSED) && (input->repeat == 0u)) || (input->type == GUI_INPUT_KEY_RELEASED);
    if (key)
    {
        EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &game->world, .name = input->name,
                   .down = (input->type == GUI_INPUT_KEY_PRESSED) ? 1u : 0u);
    }
    EMBED_CALL(reddo2d_pad.folded, Reddo2dPadCfg, .pads = &game->pads, .input = input);
}

// an input of the window: to the world and to the record, but not in a play again, which takes its inputs from its file
static void game_input(const GuiEachInputCfg *args)
{
    GameCompositor *const game = (GameCompositor *)args->context;
    if (game->replay_mode == GAME_REPLAY_PLAY)
    {
        return;
    }
    if (game->replay_mode == GAME_REPLAY_RECORD)
    {
        EMBED_CALL(reddo2d_replay.input_put, Reddo2dReplayCfg, .replay = &game->replay, .step = game->steps,
                   .input = args->input);
    }
    game_input_applied(game, args->input);
}

// The digest of the step `game->steps` put into the record, or checked against the play again. The answer is 1 where
// the game goes on, or 0 where the digest differs
static unsigned int game_digest_kept(GameCompositor *game)
{
    unsigned char digest[REDDO2D_DIGEST_BYTES];
    EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &game->world, .digest_out = digest);
    if (game->replay_mode == GAME_REPLAY_RECORD)
    {
        EMBED_CALL(reddo2d_replay.digest_put, Reddo2dReplayCfg, .replay = &game->replay, .step = game->steps,
                   .digest = digest);
        return 1u;
    }
    const unsigned int same = EMBED_CALL(reddo2d_replay.checked, Reddo2dReplayCfg, .replay = &game->replay,
                                         .step = game->steps, .digest = digest);
    game->differs = (same == 0u) ? 1u : game->differs;
    game->differs_step = (same == 0u) ? game->steps : game->differs_step;
    return same;
}

// One step of the world, with the inputs of the play again before it and the digest after it. The answer is 1 where
// the game goes on, else 0
static unsigned int game_stepped(GameCompositor *game)
{
    if (game->replay_mode == GAME_REPLAY_PLAY)
    {
        (void)EMBED_CALL(reddo2d_replay.given, Reddo2dReplayCfg, .replay = &game->replay, .step = game->steps,
                         .input_put = game_input_applied, .context = game);
    }
    const unsigned int ended =
        EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &game->world, .pads = &game->pads);
    EMBED_CALL(reddo2d_pad.ticked, Reddo2dPadCfg, .pads = &game->pads);
    const unsigned int going = (game->replay_mode == GAME_REPLAY_NONE) ? 1u : game_digest_kept(game);
    game->steps += 1u;
    const int past = (game->replay_mode == GAME_REPLAY_PLAY) && (game->steps > game->replay.last);
    return ((ended == 0u) && (going != 0u) && !past) ? 1u : 0u;
}

// the steps of the time since the last wake, then the scene drawn between the last two and the frame presented
static void game_woken(void *context)
{
    GameCompositor *const game = (GameCompositor *)context;
    if ((game->ended == 0u) && (EMBED_ATOMIC_EXCHANGE_32(&game->changed, 0u) != 0u))
    {
        game_restarted(game);
    }
    if ((game->ended != 0u) || (game->refused != 0u))
    {
        return;
    }
    const unsigned long long now = platform_clock_ns();
    // the time between two wakes is far below the range where a float loses a step
    const float elapsed = (float)(now - game->clock_ns) / (float)GAME_SECOND_NS;
    game->clock_ns = now;
    const unsigned int steps = EMBED_CALL(physics_clock.steps, PhysicsCfg, .clock = &game->clock, .elapsed = elapsed);
    for (unsigned int step = 0u; (step < steps) && (game->ended == 0u); step += 1u)
    {
        game->ended = (game_stepped(game) == 0u) ? 1u : 0u;
    }
    if (game->ended != 0u)
    {
        EMBED_CALL(gui_system_table.close, GuiSystemCfg, .system = game->system);
        return;
    }
    // the rest of a step is below one step, and thus its share is below 65536
    const embed_i32 alpha = (embed_i32)((game->clock.remaining / game->clock.step) * (float)PHYSICS_ONE);
    (void)EMBED_CALL(reddo2d_scene.drawn, Reddo2dSceneCfg, .scene = &game->play.scene, .world_read = &game->world,
                     .compositor = &game->compositor, .surface = 0u, .alpha = alpha);
    (void)EMBED_CALL(gui_compositor.compose, GuiCompositorComposeCfg, .compositor = &game->compositor, .surface = 0u,
                     .raster = &game->view);
    (void)EMBED_CALL(gui_raster_scale.scaled, GuiRasterScaledCfg, .target = &game->frame, .source = &game->view,
                     .clear = GAME_CLEAR);
    EMBED_CALL(gui_system_raster.present, GuiSystemRasterCfg, .system = game->system, .raster = &game->frame);
}

// the client sized: the frame takes the size, within the pixels of its cell
static void game_sized(const GuiEachWidthHeightScaleCfg *args)
{
    GameCompositor *const game = (GameCompositor *)args->context;
    const int fits = ((unsigned long long)args->width * args->height) <= game->frame_pixels;
    game->frame.width = fits ? args->width : 0u;
    game->frame.height = fits ? args->height : 0u;
}

// the system asks the window to close: the game ends
static void game_closing(void *context)
{
    GameCompositor *const game = (GameCompositor *)context;
    game->ended = 1u;
    EMBED_CALL(gui_system_table.close, GuiSystemCfg, .system = game->system);
}

// the whole client takes the input of the game, and none of it moves or sizes the window
static unsigned int game_hit(const GuiEachInputCfg *args)
{
    (void)args;
    return GUI_HIT_CLIENT;
}

const GuiSystemEvents g_game_events = {
    .sized = game_sized,
    .input = game_input,
    .woken = game_woken,
    .closing = game_closing,
    .hit = game_hit,
};

void game_paced(void *context)
{
    GameCompositor *const game = (GameCompositor *)context;
    while (EMBED_ATOMIC_LOAD(&game->stopped) == 0u)
    {
        if (gui_system_refresh_wait() == 0)
        {
            platform_paused(GAME_PAUSE_MS);
        }
        EMBED_CALL(gui_system_table.wake, GuiSystemCfg, .system = game->system);
    }
}
