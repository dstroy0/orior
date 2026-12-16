// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// main.c: the entry of the game compositor. Its words are the path of a .game, then `--record <file>` or `--replay
// <file>`. It makes the play and begins the world, then takes the cells of the view and the frame once. The frame cell
// holds the largest monitor. Then it opens the window at the largest whole scale of the view that fits three quarters
// of that monitor, and runs it. As the window closes, it writes the record and gives each cell back
#include "../../../ui/cli/src/command_line/pool.h"
#include "../../../ui/query/src/query_internal.h"
#include "../answer.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_compositor.h"

// the side of a retained tile of the compositor, and the retained layers of the view: the far and the near layers
#define GAME_TILE 64u
#define GAME_RETAINED 2u

// the steps of one wake at most, where the game falls behind its clock
#define GAME_STEPS_CAP 8u

static GameCompositor s_game;

// the text `text` written to the standard output
static void game_said(const char *text)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = text, .length = length);
}

// The refusal `answer` said, at the file `path` and its line `line`, 0 for none. The answer is 1, the exit of a refusal
static int game_refused(const char *path, unsigned int line, unsigned int answer)
{
    char text[REDDO2D_MAP_PATH_BYTES + 256u];
    VerbaLinea said = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&said, path);
    if (line != 0u)
    {
        mmgr_line_ch(&said, ':');
        mmgr_line_decimal(&said, line, 1u);
    }
    mmgr_line_put(&said, ": ");
    mmgr_line_put(&said, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer));
    mmgr_line_ch(&said, '\n');
    (void)mmgr_line_finish(&said);
    game_said(text);
    return 1;
}

// The words of the program read into `game`, with the path of the .game into `path_out`. The answer is 1, or 0 where
// the words do not read
static int game_words_read(GameCompositor *game, int word_count, char **words, const char **path_out)
{
    *path_out = (word_count > 1) ? words[1] : NULL;
    int read = word_count > 1;
    for (int at = 2; read && (at < word_count); at += 2)
    {
        const int record = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[at], .other = "--record", .cap = 16u);
        const int replay = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[at], .other = "--replay", .cap = 16u);
        read = (record || replay) && (at + 1 < word_count) && (game->replay_mode == GAME_REPLAY_NONE);
        game->replay_mode = record ? GAME_REPLAY_RECORD : GAME_REPLAY_PLAY;
        VerbaLinea path = mmgr_line_over(game->replay_path, REDDO2D_MAP_PATH_BYTES);
        mmgr_line_put(&path, read ? words[at + 1] : "");
        read = read && (mmgr_line_finish(&path) > 0u);
    }
    return read;
}

// The compositor of the view begun in a cell of its own, with its surface. Then it takes the images of the play and the
// glyphs of its texts. The answer is REDDO2D_READ, REDDO2D_NO_CELL where the pool has no cell, or a refusal of the
// play's show
static unsigned int game_compositor_begun(GameCompositor *game)
{
    const unsigned int width = game->play.game.view_width;
    const unsigned int height = game->play.game.view_height;
    const unsigned int tiles = ((width + GAME_TILE - 1u) / GAME_TILE) * ((height + GAME_TILE - 1u) / GAME_TILE);
    const GuiCompositorLimitsCfg limits = {.width_max = width,
                                           .height_max = height,
                                           .commands_max = GAME_COMMANDS,
                                           .ring_max = GAME_RING,
                                           .tiles_max = tiles * GAME_RETAINED,
                                           .atlas_side = GAME_ATLAS_SIDE,
                                           .atlas_pages = GAME_ATLAS_PAGES,
                                           .glyphs_max = GAME_GLYPHS,
                                           .items_max = REDDO2D_TEXT_GLYPHS};
    const embed_u64 bytes = gui_compositor.bytes(&limits);
    game->compositor_block = (bytes != 0u) ? g_platform_guard->persistent_buf_alloc(bytes, g_game_owner) : NULL;
    const int begun = (game->compositor_block != NULL) &&
                      EMBED_CALL(gui_compositor.init, GuiCompositorInitCfg, .compositor = &game->compositor,
                                 .limits = limits, .block = game->compositor_block, .bytes = bytes) &&
                      EMBED_CALL(gui_compositor_surface.open, GuiCompositorSurfaceCfg, .compositor = &game->compositor,
                                 .surface = 0u, .width = width, .height = height, .clear = GAME_CLEAR,
                                 .retained = (1u << REDDO2D_LAYER_FAR) | (1u << REDDO2D_LAYER_NEAR));
    return begun ? EMBED_CALL(reddo2d_play.shown, Reddo2dPlayCfg, .play = &game->play, .compositor = &game->compositor,
                              .owner = g_game_owner)
                 : REDDO2D_NO_CELL;
}

// The cells of the view and of the frame taken, the frame at the largest monitor `monitor_width` by `monitor_height`.
// The answer is 1, or 0 where the pool has no cell
static int game_rasters_taken(GameCompositor *game, unsigned int monitor_width, unsigned int monitor_height)
{
    const unsigned int width = game->play.game.view_width;
    const unsigned int height = game->play.game.view_height;
    game->view = (GuiRaster){.width = width, .height = height};
    game->view.pixels = (GuiColor *)g_platform_guard->persistent_buf_alloc(
        (unsigned long long)width * height * sizeof(GuiColor), g_game_owner);
    game->frame_pixels = (unsigned long long)monitor_width * monitor_height;
    game->frame = (GuiRaster){.width = 0u, .height = 0u};
    game->frame.pixels =
        (GuiColor *)g_platform_guard->persistent_buf_alloc(game->frame_pixels * sizeof(GuiColor), g_game_owner);
    return (game->view.pixels != NULL) && (game->frame.pixels != NULL);
}

// The window of the game opened at the largest whole scale of the view that fits three quarters of the monitor
// `monitor_width` by `monitor_height`, at its middle. The answer is 1, or 0 where the system opens no window
static int game_window_opened(GameCompositor *game, unsigned int monitor_width, unsigned int monitor_height)
{
    const unsigned int width = game->play.game.view_width;
    const unsigned int height = game->play.game.view_height;
    const unsigned int across = ((monitor_width * 3u) / 4u) / width;
    const unsigned int down = ((monitor_height * 3u) / 4u) / height;
    const unsigned int factor = (across < down) ? across : down;
    const unsigned int scale = (factor == 0u) ? 1u : factor;
    // a window at three quarters of a monitor at most has sides far below the range of an int
    const CliWindowPosition place = {(int)((monitor_width - (width * scale)) / 2u),
                                     (int)((monitor_height - (height * scale)) / 2u), width * scale, height * scale, 0};
    char reason[256];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    game->system =
        EMBED_CALL(gui_system_position_title.open, GuiSystemPositionTitleCfg, .place = &place,
                   .title = game->play.game.name, .events = &g_game_events, .context = game, .err_msg = &why);
    if (game->system == NULL)
    {
        mmgr_line_ch(&why, '\n');
        (void)mmgr_line_finish(&why);
        game_said(reason);
        return 0;
    }
    EMBED_CALL(gui_system_table.act, GuiSystemCfg, .system = game->system, .act = GUI_ACT_DECORATED);
    (void)EMBED_CALL(gui_system_gamepads.pads, GuiSystemPadsCfg, .system = game->system, .on = 1,
                     .owner = g_game_owner);
    return 1;
}

// The window run until it closes, with the pacer beside it. The record goes to its file after it
static void game_run(GameCompositor *game)
{
    game->clock = (PhysicsClock){.step = 1.0F / (float)game->play.game.speed, .remaining = 0.0F, .cap = GAME_STEPS_CAP};
    game->clock_ns = platform_clock_ns();
    const int paced = platform_worker_started(&game->pacer, game_paced, game);
    EMBED_CALL(gui_system_table.run, GuiSystemCfg, .system = game->system);
    (void)EMBED_ATOMIC_EXCHANGE_32(&game->stopped, 1u);
    if (paced)
    {
        platform_worker_joined(&game->pacer);
    }
    EMBED_CALL(gui_system_table.free, GuiSystemCfg, .system = game->system);
}

// the end of a record or of a play again said, and the record written to its file. The answer is the exit of the
// program
static int game_replay_ended(GameCompositor *game)
{
    if (game->replay_mode == GAME_REPLAY_RECORD)
    {
        const unsigned int answer =
            EMBED_CALL(reddo2d_replay.written, Reddo2dReplayCfg, .replay = &game->replay, .path = game->replay_path);
        return (answer == REDDO2D_READ) ? 0 : game_refused(game->replay_path, 0u, answer);
    }
    if (game->replay_mode == GAME_REPLAY_PLAY)
    {
        char text[128];
        VerbaLinea said = mmgr_line_over(text, sizeof(text));
        mmgr_line_put(&said, (game->differs != 0u) ? "the digest differs at step " : "each digest is the same, steps ");
        mmgr_line_decimal(&said, (game->differs != 0u) ? game->differs_step : game->steps, 1u);
        mmgr_line_ch(&said, '\n');
        (void)mmgr_line_finish(&said);
        game_said(text);
        EMBED_CALL(reddo2d_replay.ended, Reddo2dReplayCfg, .replay = &game->replay, .owner = g_game_owner);
        return (game->differs != 0u) ? 1 : 0;
    }
    return 0;
}

// the cells of the game given back, the cells of the play last
static void game_ended(GameCompositor *game)
{
    g_platform_guard->buf_release(game->frame.pixels, g_game_owner);
    g_platform_guard->buf_release(game->view.pixels, g_game_owner);
    g_platform_guard->buf_release(game->compositor_block, g_game_owner);
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &game->play, .owner = g_game_owner);
}

// the game begun in its window from the play and run: the exit of the program
static int game_played(GameCompositor *game)
{
    unsigned int line = 0u;
    const Reddo2dPlay *const play = &game->play;
    unsigned int answer = EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &game->world, .game = &play->game,
                                     .sprites = play->scene.sprites, .sprites_count = play->scene.sprites_count,
                                     .maps = (play->game.count.maps != 0u) ? play->map_list : NULL, .line_out = &line);
    if (answer != REDDO2D_READ)
    {
        return game_refused(play->game_path, line, answer);
    }
    if (game->replay_mode == GAME_REPLAY_PLAY)
    {
        answer = EMBED_CALL(reddo2d_replay.read, Reddo2dReplayCfg, .replay = &game->replay, .game_read = &play->game,
                            .path = game->replay_path, .owner = g_game_owner, .line_out = &line);
        if (answer != REDDO2D_READ)
        {
            return game_refused(game->replay_path, line, answer);
        }
    }
    if (game->replay_mode == GAME_REPLAY_RECORD)
    {
        EMBED_CALL(reddo2d_replay.begun, Reddo2dReplayCfg, .replay = &game->replay, .game_read = &play->game,
                   .owner = g_game_owner);
    }
    unsigned int monitor_width = 0u;
    unsigned int monitor_height = 0u;
    EMBED_CALL(gui_system_width.display_max, GuiSystemWidthCfg, .width = &monitor_width, .height = &monitor_height);
    const int taken = (monitor_width >= play->game.view_width) && (monitor_height >= play->game.view_height) &&
                      game_rasters_taken(game, monitor_width, monitor_height);
    answer = taken ? game_compositor_begun(game) : REDDO2D_NO_CELL;
    if (answer != REDDO2D_READ)
    {
        // a refusal of the show names its file and its line in the play
        return (play->path[0] != '\0') ? game_refused(play->path, play->line, answer)
                                       : game_refused(play->game_path, 0u, answer);
    }
    if (!game_window_opened(game, monitor_width, monitor_height))
    {
        return 1;
    }
    game_run(game);
    return game_replay_ended(game);
}

int program_main(int word_count, char **words)
{
    GameCompositor *const game = &s_game;
    const char *path = NULL;
    if (!game_words_read(game, word_count, words, &path))
    {
        game_said("reddo2d <game> [--record <replay> | --replay <replay>]\n");
        return 2;
    }
    (void)cli_pool_made(CLI_POOL_BYTES);
    const unsigned int answer =
        EMBED_CALL(reddo2d_play.made, Reddo2dPlayCfg, .play = &game->play, .path = path, .owner = g_game_owner);
    if (answer != REDDO2D_READ)
    {
        return game_refused(game->play.path, game->play.line, answer);
    }
    const int exit = game_played(game);
    game_ended(game);
    return exit;
}
