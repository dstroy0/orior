// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// main.c: the entry of the game compositor. Its words are the path of a .game, then `--record <file>` or `--replay
// <file>`, and `--speed <steps>` for the steps of each second. It makes the play and begins the world, then takes the
// cells of the view and its compositor. It takes the cell of the frame once, at the size of the largest monitor. Then
// it opens the window at the largest whole scale of the view that fits three quarters of that monitor, and runs it. A
// save under the folder of the game gives back the cells of the play and takes them again. The frame and the window
// stay. As the window closes, it writes the record and gives each cell back
#include "../../../ui/cli/src/command_line/cli_internal_calls.h"
#include "../../../ui/cli/src/command_line/pool.h"
#include "../../../ui/query/src/query_internal.h"
#include "../../arith/arith.h"
#include "../answer.h"
#include "../game_internal.h"
#include "../play_internal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_compositor.h"

// the side of a retained tile of the compositor, and the retained layers of the view: the far and the near layers
#define GAME_TILE 64u
#define GAME_RETAINED 2u

// the steps of one wake at most, where the game falls behind its clock
#define GAME_STEPS_CAP 8u

// The pool of the game compositor, the regions of the temporary tier among them. The frames of a skeleton bake at the
// scale of the window, and thus they take the square of the scale times their pixels. A game on a large monitor needs
// more than the pool of the command line. The system gives a page only where the game writes it
#define GAME_POOL_BYTES (1ULL << 30u)

static GameCompositor s_game;

// the pool at GAME_POOL_BYTES, or at the budget of the setting of the window where that budget is larger
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    const unsigned long long least = GAME_POOL_BYTES - (unsigned long long)MMGR_CARCER_REGION_AREA;
    const unsigned long long budget = cli_pool_budget_bytes();
    return (budget > least) ? budget : least;
}

// the text `text` written to the standard output
static void game_said(const char *text)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = text, .length = length);
}

// The refusal `answer` said, at the file `path` and its line `line`, 0 for none. A refusal of a `.game` file takes the
// reason of a game. The answer is 1, the exit of a refusal
static int game_refused(const char *path, unsigned int line, unsigned int answer)
{
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = REDDO2D_MAP_PATH_BYTES, .byte = '.');
    const unsigned int game =
        ((dot != NULL) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = dot, .other = ".game", .cap = 6u)) ? 1u : 0u;
    char text[REDDO2D_MAP_PATH_BYTES + 256u];
    VerbaLinea said = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&said, path);
    if (line != 0u)
    {
        mmgr_line_ch(&said, ':');
        mmgr_line_decimal(&said, line, 1u);
    }
    mmgr_line_put(&said, ": ");
    mmgr_line_put(&said, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer, .game = game));
    mmgr_line_ch(&said, '\n');
    (void)mmgr_line_finish(&said);
    game_said(text);
    return 1;
}

// The steps of each second of `game` read from the word `word`, a whole number from 1 to 240 as the `speed` of a game.
// The answer is 1, or 0 where the word does not read
static int game_speed_read(GameCompositor *game, const char *word)
{
    double number = 0.0;
    const int read = (statement_number(game_word(word), &number) == REDDO2D_READ) && (number >= 1.0) &&
                     (number <= 240.0) && (number == arith_floor(number));
    // a whole number from 1 to 240 lies inside 32 bits
    game->speed = read ? (unsigned int)number : 0u;
    return read;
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
        const int speed = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[at], .other = "--speed", .cap = 16u);
        if (speed)
        {
            read = (at + 1 < word_count) && (game->speed == 0u) && game_speed_read(game, words[at + 1]);
            continue;
        }
        read = (record || replay) && (at + 1 < word_count) && (game->replay_mode == GAME_REPLAY_NONE);
        game->replay_mode = record ? GAME_REPLAY_RECORD : GAME_REPLAY_PLAY;
        VerbaLinea path = mmgr_line_over(game->replay_path, REDDO2D_MAP_PATH_BYTES);
        mmgr_line_put(&path, read ? words[at + 1] : "");
        read = read && (mmgr_line_finish(&path) > 0u);
    }
    return read;
}

// The largest whole scale of the view of `game` in its window, 1 at least. Before the window has a size, it is the
// scale that fits three quarters of the largest monitor, which the window opens at
static unsigned int game_scale(const GameCompositor *game)
{
    const unsigned int width = game->play.game.view_width;
    const unsigned int height = game->play.game.view_height;
    const int sized = game->frame.width != 0u;
    const unsigned int across = (sized ? game->frame.width : ((game->monitor_width * 3u) / 4u)) / width;
    const unsigned int down = (sized ? game->frame.height : ((game->monitor_height * 3u) / 4u)) / height;
    const unsigned int factor = (across < down) ? across : down;
    return (factor == 0u) ? 1u : factor;
}

// The compositor of the view begun in a cell of its own, with its surface at the view times the whole scale `scale`.
// Then the play makes its drawn set at the scale, and the compositor takes its images and the glyphs of its texts. No
// layer of the view records a text, as the texts draw over the window. The answer is REDDO2D_READ, REDDO2D_NO_CELL
// where the pool has no cell, or a refusal of the play
static unsigned int game_compositor_begun(GameCompositor *game, unsigned int scale)
{
    const unsigned int width = game->play.game.view_width * scale;
    const unsigned int height = game->play.game.view_height * scale;
    const unsigned int tiles = ((width + GAME_TILE - 1u) / GAME_TILE) * ((height + GAME_TILE - 1u) / GAME_TILE);
    const GuiCompositorLimitsCfg limits = {.width_max = width,
                                           .height_max = height,
                                           .commands_max = GAME_COMMANDS,
                                           .ring_max = GAME_RING,
                                           .tiles_max = tiles * GAME_RETAINED,
                                           .atlas_side = GAME_ATLAS_SIDE,
                                           .atlas_pages = GAME_ATLAS_PAGES,
                                           .glyphs_max = GAME_GLYPHS,
                                           .items_max = 1u};
    const embed_u64 bytes = gui_compositor.bytes(&limits);
    game->compositor_block = (bytes != 0u) ? g_platform_guard->persistent_buf_alloc(bytes, g_game_owner) : NULL;
    const int begun = (game->compositor_block != NULL) &&
                      EMBED_CALL(gui_compositor.init, GuiCompositorInitCfg, .compositor = &game->compositor,
                                 .limits = limits, .block = game->compositor_block, .bytes = bytes) &&
                      EMBED_CALL(gui_compositor_surface.open, GuiCompositorSurfaceCfg, .compositor = &game->compositor,
                                 .surface = 0u, .width = width, .height = height, .clear = GAME_CLEAR,
                                 .retained = (1u << REDDO2D_LAYER_FAR) | (1u << REDDO2D_LAYER_NEAR));
    unsigned int answer = begun ? EMBED_CALL(reddo2d_play.scaled, Reddo2dPlayCfg, .play = &game->play, .scale = scale,
                                             .owner = g_game_owner)
                                : REDDO2D_NO_CELL;
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_play.shown, Reddo2dPlayCfg, .play = &game->play, .compositor = &game->compositor,
                              .owner = g_game_owner, .scale = scale)
                 : answer;
    return answer;
}

// The cell of the view taken at the size of the view of the game times the whole scale `scale`. The answer is 1, or 0
// where the view is larger than the largest monitor or the pool has no cell
static int game_view_taken(GameCompositor *game, unsigned int scale)
{
    const unsigned int width = game->play.game.view_width * scale;
    const unsigned int height = game->play.game.view_height * scale;
    game->view = (GuiRaster){.width = width, .height = height};
    const int fits = (game->monitor_width >= width) && (game->monitor_height >= height);
    game->view.pixels = fits ? (GuiColor *)g_platform_guard->persistent_buf_alloc(
                                   (unsigned long long)width * height * sizeof(GuiColor), g_game_owner)
                             : NULL;
    return game->view.pixels != NULL;
}

// the cells of the view of `game` and of its compositor given back
static void game_view_given(GameCompositor *game)
{
    if (game->view.pixels != NULL)
    {
        g_platform_guard->buf_release(game->view.pixels, g_game_owner);
    }
    if (game->compositor_block != NULL)
    {
        g_platform_guard->buf_release(game->compositor_block, g_game_owner);
    }
    game->view.pixels = NULL;
    game->compositor_block = NULL;
}

// The view of `game`, its compositor and the drawn set of its play made at the whole scale `scale`. The answer is
// REDDO2D_READ, REDDO2D_NO_CELL, or a refusal of the play
static unsigned int game_view_begun(GameCompositor *game, unsigned int scale)
{
    return game_view_taken(game, scale) ? game_compositor_begun(game, scale) : REDDO2D_NO_CELL;
}

// The cells of the play of `game` given back: the view, the compositor, then the play. The device of the sounds closes
// first, as its thread reads the sounds of the play
static void game_play_given(GameCompositor *game)
{
    EMBED_CALL(audio_device.closed, AudioDeviceCfg, .device = &game->device);
    game_view_given(game);
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &game->play, .owner = g_game_owner);
}

// The play of `game` made from its files, the world begun, the view and its compositor taken, and the replay read or
// begun. The answer is REDDO2D_READ, or a refusal with its file in `path_out` and its line in `line_out`, 0 for none.
// A refusal gives back each cell that the call took
static unsigned int game_begun(GameCompositor *game, const char **path_out, unsigned int *line_out)
{
    Reddo2dPlay *const play = &game->play;
    unsigned int answer =
        EMBED_CALL(reddo2d_play.made, Reddo2dPlayCfg, .play = play, .path = game->game_file, .owner = g_game_owner);
    *path_out = play->path;
    *line_out = play->line;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    *path_out = play->game_path;
    answer = EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &game->world, .game = &play->game,
                        .sprites = play->scene.sprites, .sprites_count = play->scene.sprites_count,
                        .maps = (play->game.count.maps != 0u) ? play->map_list : NULL, .line_out = line_out);
    if (answer == REDDO2D_READ)
    {
        *line_out = 0u;
        answer = game_view_begun(game, game_scale(game));
        // a refusal of the show names its file and its line in the play
        *path_out = (play->path[0] != '\0') ? play->path : play->game_path;
        *line_out = (play->path[0] != '\0') ? play->line : 0u;
    }
    if ((answer == REDDO2D_READ) && (game->replay_mode == GAME_REPLAY_PLAY))
    {
        *path_out = game->replay_path;
        answer = EMBED_CALL(reddo2d_replay.read, Reddo2dReplayCfg, .replay = &game->replay, .game_read = &play->game,
                            .path = game->replay_path, .owner = g_game_owner, .line_out = line_out);
    }
    if ((answer == REDDO2D_READ) && (game->replay_mode == GAME_REPLAY_RECORD))
    {
        EMBED_CALL(reddo2d_replay.begun, Reddo2dReplayCfg, .replay = &game->replay, .game_read = &play->game,
                   .owner = g_game_owner);
    }
    if (answer != REDDO2D_READ)
    {
        game_play_given(game);
    }
    game->whole = 1u;
    return answer;
}

// The window of the game opened at the largest whole scale of the view that fits three quarters of the largest
// monitor, at its middle. The answer is 1, or 0 where the system opens no window
static int game_window_opened(GameCompositor *game)
{
    const unsigned int monitor_width = game->monitor_width;
    const unsigned int monitor_height = game->monitor_height;
    const unsigned int width = game->play.game.view_width;
    const unsigned int height = game->play.game.view_height;
    const unsigned int scale = game_scale(game);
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

// The clock of the steps of `game` begun at the speed of `--speed`, else at the speed of its game, with no step yet. A
// step does the same work at each speed. A slow clock shows the same steps
static void game_clock_begun(GameCompositor *game)
{
    const unsigned int speed = (game->speed != 0u) ? game->speed : game->play.game.speed;
    game->clock = (PhysicsClock){.step = 1.0F / (float)speed, .remaining = 0.0F, .cap = GAME_STEPS_CAP};
    game->clock_ns = platform_clock_ns();
    game->steps = 0u;
}

// The mixer of `game` begun on the sounds of its play, and its device opened. A system with no device leaves the game
// with no sound
static void game_sound_begun(GameCompositor *game)
{
    EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &game->mixer, .sounds = game->play.sounds,
               .sounds_count = game->play.sounds_read);
    (void)EMBED_CALL(audio_device.opened, AudioDeviceCfg, .device = &game->device, .mixer = &game->mixer);
}

// the call of the watch of the folder of the game at a save, on the thread of the watch
static void game_files_changed(void)
{
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_game.changed, 1u);
}

// The window run until it closes, with the pacer beside it. A watch of the folder of the game runs beside it too,
// except in a play again
static void game_run(GameCompositor *game)
{
    game_clock_begun(game);
    game_sound_begun(game);
    char folder[REDDO2D_MAP_PATH_BYTES];
    const int watched =
        (game->replay_mode != GAME_REPLAY_PLAY) && (play_beside(folder, game->play.game_path, ".") == REDDO2D_READ) &&
        EMBED_CALL(cli_folder_watch_internal.start, CliFolderWatchCtx, .folder = folder, .changed = game_files_changed);
    const int paced = platform_worker_started(&game->pacer, game_paced, game);
    EMBED_CALL(gui_system_table.run, GuiSystemCfg, .system = game->system);
    (void)EMBED_ATOMIC_EXCHANGE_32(&game->stopped, 1u);
    if (paced)
    {
        platform_worker_joined(&game->pacer);
    }
    if (watched)
    {
        cli_folder_watch_stop();
    }
    EMBED_CALL(gui_system_table.free, GuiSystemCfg, .system = game->system);
}

// the run of `game` given back: the text of its record, then the cells of its play
static void game_run_given(GameCompositor *game)
{
    if (game->replay_mode == GAME_REPLAY_RECORD)
    {
        platform_text_ended(&game->replay.text);
    }
    game_play_given(game);
}

void game_restarted(GameCompositor *game)
{
    if (game->refused == 0u)
    {
        game_run_given(game);
    }
    const char *path = NULL;
    unsigned int line = 0u;
    const unsigned int answer = game_begun(game, &path, &line);
    game->refused = (answer != REDDO2D_READ) ? (unsigned int)game_refused(path, line, answer) : 0u;
    game_clock_begun(game);
    if (game->refused == 0u)
    {
        game_sound_begun(game);
    }
}

void game_rescaled(GameCompositor *game, unsigned int scale)
{
    Reddo2dPlay *const play = &game->play;
    game_view_given(game);
    const unsigned int answer = game_view_begun(game, scale);
    game->refused = (answer != REDDO2D_READ) ? (unsigned int)game_refused(play->path, play->line, answer) : 0u;
    if (game->refused != 0u)
    {
        game_run_given(game);
    }
}

// the end of a record or of a play again said, and the record written to its file. The answer is the exit of the
// program
static int game_replay_ended(GameCompositor *game)
{
    if ((game->replay_mode == GAME_REPLAY_RECORD) && (game->refused != 0u))
    {
        // the files of the game refuse, and the record of their run holds nothing to write
        return 1;
    }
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

// The game begun from its files and run in its window, with the frame at the largest monitor. The answer is the exit
// of the program. The cells of the game go back before it
static int game_played(GameCompositor *game)
{
    EMBED_CALL(gui_system_width.display_max, GuiSystemWidthCfg, .width = &game->monitor_width,
               .height = &game->monitor_height);
    const char *path = NULL;
    unsigned int line = 0u;
    const unsigned int answer = game_begun(game, &path, &line);
    if (answer != REDDO2D_READ)
    {
        return game_refused(path, line, answer);
    }
    game->frame_pixels = (unsigned long long)game->monitor_width * game->monitor_height;
    game->frame = (GuiRaster){.width = 0u, .height = 0u};
    game->frame.pixels =
        (GuiColor *)g_platform_guard->persistent_buf_alloc(game->frame_pixels * sizeof(GuiColor), g_game_owner);
    int exit = 1;
    if (game->frame.pixels == NULL)
    {
        exit = game_refused(game->play.game_path, 0u, REDDO2D_NO_CELL);
    }
    else if (game_window_opened(game))
    {
        game_run(game);
        exit = game_replay_ended(game);
    }
    if (game->frame.pixels != NULL)
    {
        g_platform_guard->buf_release(game->frame.pixels, g_game_owner);
    }
    if (game->refused == 0u)
    {
        game_play_given(game);
    }
    return exit;
}

int program_main(int word_count, char **words)
{
    GameCompositor *const game = &s_game;
    if (!game_words_read(game, word_count, words, &game->game_file))
    {
        game_said("reddo2d <game> [--record <replay> | --replay <replay>]\n");
        return 2;
    }
    (void)cli_pool_made(CLI_POOL_BYTES);
    return game_played(game);
}
