// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_frame.c: the frames of the game compositor, on the thread of the window. An input of the window goes to the
// world, and a record also puts it into the replay. A wake steps the world for the whole steps of the time since the
// last wake, at most PHYSICS_STEPS. The sounds of each step go to the mixer. Then it draws the scene between the last
// two steps and composes the view.
//
// The view is at the pixels of the window. The box of its dirty tiles goes into the frame, and the texts draw over it.
// The system shows that box. A wake after a save begins the game again first, and a wake while the files refuse does
// nothing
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

// Each sound that the last step of the world of `game` played, put in the ring of the mixer at full gain. A game with
// no device puts no order. A full ring drops the sound, and the step goes on
static void game_sounds_put(GameCompositor *game)
{
    const unsigned int count = (game->device.open != 0u) ? game->world.sounds_played : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        (void)EMBED_CALL(audio.played, AudioCfg, .mixer = &game->mixer, .sound = game->world.sound_played[at],
                         .gain = AUDIO_GAIN_ONE);
    }
}

// One step of the world, with the inputs of the play again before it and the digest after it. The sounds of the step
// go to the mixer. The answer is 1 where the game goes on, else 0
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
    game_sounds_put(game);
    const unsigned int going = (game->replay_mode == GAME_REPLAY_NONE) ? 1u : game_digest_kept(game);
    game->steps += 1u;
    const int past = (game->replay_mode == GAME_REPLAY_PLAY) && (game->steps > game->replay.last);
    return ((ended == 0u) && (going != 0u) && !past) ? 1u : 0u;
}

// The box `box` of the window marked dirty on the view, which shows at the pixels of the window with its top left at
// `left`, `top`
static void game_damaged(GameCompositor *game, GuiCompositorRect box, embed_i32 left, embed_i32 top)
{
    if ((box.width <= 0) || (box.height <= 0))
    {
        return;
    }
    EMBED_CALL(gui_compositor.damage, GuiCompositorDamageCfg, .compositor = &game->compositor, .surface = 0u,
               .rect = {box.x - left, box.y - top, box.width, box.height});
}

// The view composed and shown in the frame, with the texts over it. The texts lay first, and a change of their glyphs
// marks the box of the old and the new texts dirty. Only the dirty tiles of the view compose, and only their box
// goes into the frame. The texts draw inside that box, and the system shows its rows alone. A start, or a change of
// the size of the window, makes and shows the whole frame
static void game_shown(GameCompositor *game)
{
    GuiRaster *const frame = &game->frame;
    const unsigned int width = game->play.game.view_width;
    const unsigned int height = game->play.game.view_height;
    const unsigned int across = (frame->width >= width) ? (frame->width / width) : 0u;
    const unsigned int down = (frame->height >= height) ? (frame->height / height) : 0u;
    const unsigned int scale = (across < down) ? across : down;
    if (scale == 0u)
    {
        return;
    }
    if ((scale != game->play.scene.drawn_scale) || (scale != game->play.scene.text_scale))
    {
        game_rescaled(game, scale);
        game->whole = 1u;
    }
    if (game->refused != 0u)
    {
        return;
    }
    const GuiRaster *const view = &game->view;
    // the sides of a frame and a view are far inside an int
    const embed_i32 left = (embed_i32)((frame->width - view->width) / 2u);
    const embed_i32 top = (embed_i32)((frame->height - view->height) / 2u);
    const GuiCompositorRect clip = {left, top, (embed_i32)view->width, (embed_i32)view->height};
    GuiCompositorRect texts = {0, 0, 0, 0};
    (void)EMBED_CALL(reddo2d_scene.laid, Reddo2dSceneCfg, .scene = &game->play.scene, .world_read = &game->world,
                     .compositor = &game->compositor, .scale = scale, .left = left, .top = top, .clip = clip,
                     .box_out = &texts);
    const int whole = game->whole != 0u;
    game_damaged(game, whole ? (GuiCompositorRect){0, 0, 0, 0} : texts, left, top);
    GuiCompositorRect made = {0, 0, 0, 0};
    (void)EMBED_CALL(gui_compositor.compose, GuiCompositorComposeCfg, .compositor = &game->compositor, .surface = 0u,
                     .raster = &game->view, .made_out = &made);
    if (!whole && ((made.width <= 0) || (made.height <= 0)))
    {
        return;
    }
    GuiRect written = {0, 0, 0, 0};
    const GuiRect part = {made.x, made.y, made.width, made.height};
    (void)EMBED_CALL(gui_raster_scale.scaled, GuiRasterScaledCfg, .target = frame, .source = view, .clear = GAME_CLEAR,
                     .part = whole ? NULL : &part, .written_out = &written);
    (void)EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &game->play.scene, .compositor = &game->compositor,
                     .raster = frame,
                     .clip = whole ? clip : (GuiCompositorRect){written.x, written.y, written.width, written.height});
    if (whole)
    {
        EMBED_CALL(gui_system_raster.present, GuiSystemRasterCfg, .system = game->system, .raster = frame);
    }
    else
    {
        EMBED_CALL(gui_system_raster.present_part, GuiSystemRasterCfg, .system = game->system, .raster = frame,
                   .part = written);
    }
    game->whole = 0u;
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
    game_shown(game);
}

// the client sized: the frame takes the size, within the pixels of its cell
static void game_sized(const GuiEachWidthHeightScaleCfg *args)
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
