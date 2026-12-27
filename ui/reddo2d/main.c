// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// main.c: the entry of the game compositor. Its words are the path of a .game, then `--record <file>` or `--replay
// <file>`, and `--speed <steps>` for the steps of each second. It makes the play and begins the world, then takes the
// cells of the view and its compositor. It takes the cell of the frame once, at the size of the largest monitor. Then
// it opens the window at the largest whole scale of the view that fits three quarters of that monitor, and runs it. A
// save under the folder of the game gives back the cells of the play and takes them again. The frame and the window
// stay. As the window closes, it writes the record and gives each cell back
#include "../../includes/base/arith/arith.h"
#include "../../includes/base/pool/pool.h"
#include "../../includes/base/system_calls/query_calls.h"
#include "../../includes/base/system_calls/system_calls.h"
#include "../../includes/reddo/icon/reddo_icon.h"
#include "../../includes/reddo/reddo2d/answer.h"
#include "../../includes/reddo/reddo2d/game_internal.h"
#include "../../includes/reddo/reddo2d/play_internal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_compositor.h"

// The pool of the game compositor, the regions of the temporary tier among them. The frames of a skeleton bake at the
// scale of the window, and thus they take the square of the scale times their pixels. A game on a large monitor needs
// more than the pool of the command line. The bake of a large skeleton of Spine gives 2 GiB of pages. The system
// gives a page only where the game writes it
#define GAME_POOL_BYTES (3ULL << 30u)

static GameCompositor s_game;

// the pool at GAME_POOL_BYTES, or at the budget of the setting of the window where that budget is larger
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    const unsigned long long budget = pool_budget_bytes();
    return ((budget > GAME_POOL_BYTES) ? budget : GAME_POOL_BYTES) - (unsigned long long)MMGR_CARCER_REGION_AREA;
}

// the text `text` written to the standard output
static void game_said(const char *text)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = text, .length = length);
}

// The refusal `answer` said, at the file `path` and its line `line`, 0 for none. A refusal of a `.game` file takes the
// reason of a game. The answer is 1, the exit of a refusal
static int game_refused(const char *path, unsigned int line, unsigned int answer)
{
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = REDDO2D_MAP_PATH_BYTES, .byte = '.');
    const unsigned int game =
        ((dot != EMBED_NULL) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = dot, .other = ".game", .cap = 6u)) ? 1u
                                                                                                                 : 0u;
    char text[REDDO2D_MAP_PATH_BYTES + 256u];
    VerbaLinea said = mmgr_line_over(text, EMBED_SIZEOF(text));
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
    *path_out = (word_count > 1) ? words[1] : EMBED_NULL;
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

void game_window(const GameCompositor *game, unsigned int *width, unsigned int *height)
{
    *width = (game->frame.width < game->monitor_width) ? game->frame.width : game->monitor_width;
    *height = (game->frame.height < game->monitor_height) ? game->frame.height : game->monitor_height;
}

// The room of the view of `game` into `width` and `height`. It is the size of its window. Before the window has a
// size, it is three quarters of the largest monitor, which the window opens at
static void game_room(const GameCompositor *game, unsigned int *width, unsigned int *height)
{
    game_window(game, width, height);
    const int sized = game->frame.width != 0u;
    *width = sized ? *width : ((game->monitor_width * 3u) / 4u);
    *height = sized ? *height : ((game->monitor_height * 3u) / 4u);
}

// The largest whole scale of the view of `game` in its room, 1 at least
static unsigned int game_scale(const GameCompositor *game)
{
    unsigned int width = 0u;
    unsigned int height = 0u;
    game_room(game, &width, &height);
    return EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = &game->runner, .width = width,
                      .height = height);
}

// The runner of `game` begun from its files, and the replay read or begun. The answer is REDDO2D_READ, or a refusal
// with its file in `path_out` and its line in `line_out`, 0 for none. A refusal gives back each cell that the call took
static unsigned int game_begun(GameCompositor *game, const char **path_out, unsigned int *line_out)
{
    unsigned int width = 0u;
    unsigned int height = 0u;
    game_room(game, &width, &height);
    unsigned int window_width = 0u;
    unsigned int window_height = 0u;
    game_window(game, &window_width, &window_height);
    unsigned int answer =
        EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &game->runner, .path = game->game_file,
                   .owner = g_game_owner, .width = width, .height = height, .window_width = window_width,
                   .window_height = window_height, .width_max = game->monitor_width, .height_max = game->monitor_height,
                   .path_out = path_out, .line_out = line_out);
    const Reddo2dGame *const read = &game->runner.play.game;
    if ((answer == REDDO2D_READ) && (game->replay_mode == GAME_REPLAY_PLAY))
    {
        *path_out = game->replay_path;
        answer = EMBED_CALL(reddo2d_replay.read, Reddo2dReplayCfg, .replay = &game->replay, .game_read = read,
                            .path = game->replay_path, .owner = g_game_owner, .line_out = line_out);
        if (answer != REDDO2D_READ)
        {
            EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &game->runner);
        }
    }
    if ((answer == REDDO2D_READ) && (game->replay_mode == GAME_REPLAY_RECORD))
    {
        EMBED_CALL(reddo2d_replay.begun, Reddo2dReplayCfg, .replay = &game->replay, .game_read = read,
                   .owner = g_game_owner);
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
    const unsigned int width = game->runner.play.game.view_width;
    const unsigned int height = game->runner.play.game.view_height;
    const unsigned int scale = game_scale(game);
    // a window at three quarters of a monitor at most has sides far below the range of an int
    const WindowPosition place = {(int)((monitor_width - (width * scale)) / 2u),
                                  (int)((monitor_height - (height * scale)) / 2u), width * scale, height * scale, 0};
    char reason[256];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    game->system =
        EMBED_CALL(system_position_title.open, SystemPositionTitleCfg, .place = &place,
                   .title = game->runner.play.game.name, .events = game_events(), .context = game, .err_msg = &why);
    if (game->system == EMBED_NULL)
    {
        mmgr_line_ch(&why, '\n');
        (void)mmgr_line_finish(&why);
        game_said(reason);
        return 0;
    }
    // the system copies both icons, and the window opens without them where the pool has no cell
    Raster title;
    Raster taskbar;
    if (EMBED_CALL(path_icon.window, PathIconCfg, .icon = &s_reddo_icon, .title = &title, .taskbar = &taskbar,
                   .owner = g_game_owner))
    {
        EMBED_CALL(system_title_icon.icon, SystemTitleIconCfg, .system = game->system, .title_icon = &title,
                   .taskbar_icon = &taskbar);
        g_platform_guard->buf_release(title.pixels, g_game_owner);
    }
    EMBED_CALL(system_table.act, SystemCfg, .system = game->system, .act = ACT_DECORATED);
    (void)EMBED_CALL(system_gamepads.pads, SystemPadsCfg, .system = game->system, .on = 1, .owner = g_game_owner);
    return 1;
}

// The clock of the steps of `game` begun at the speed of `--speed`, else at the speed of its game, with no step yet.
// Its sound begins too. A step does the same work at each speed. A slow clock shows the same steps
static void game_started(GameCompositor *game)
{
    EMBED_CALL(reddo2d_runner.started, Reddo2dRunnerCfg, .runner = &game->runner, .speed = game->speed);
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
    game_started(game);
    char folder[REDDO2D_MAP_PATH_BYTES];
    const int watched =
        (game->replay_mode != GAME_REPLAY_PLAY) &&
        (play_beside(folder, game->runner.play.game_path, ".") == REDDO2D_READ) &&
        EMBED_CALL(folder_watch_internal.start, FolderWatchCtx, .folder = folder, .changed = game_files_changed);
    const int paced = platform_worker_started(&game->pacer, game_paced, game);
    EMBED_CALL(system_table.run, SystemCfg, .system = game->system);
    (void)EMBED_ATOMIC_EXCHANGE_32(&game->stopped, 1u);
    if (paced)
    {
        platform_worker_joined(&game->pacer);
    }
    if (watched)
    {
        folder_watch_stop();
    }
    EMBED_CALL(system_table.free, SystemCfg, .system = game->system);
}

// the run of `game` given back: the text of its record, then the cells of its play
static void game_run_given(GameCompositor *game)
{
    if (game->replay_mode == GAME_REPLAY_RECORD)
    {
        platform_text_ended(&game->replay.text);
    }
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &game->runner);
}

void game_restarted(GameCompositor *game)
{
    if (game->refused == 0u)
    {
        game_run_given(game);
    }
    const char *path = EMBED_NULL;
    unsigned int line = 0u;
    const unsigned int answer = game_begun(game, &path, &line);
    game->refused = (answer != REDDO2D_READ) ? (unsigned int)game_refused(path, line, answer) : 0u;
    if (game->refused == 0u)
    {
        game_started(game);
    }
}

void game_rescaled(GameCompositor *game, unsigned int scale)
{
    const Reddo2dPlay *const play = &game->runner.play;
    unsigned int width = 0u;
    unsigned int height = 0u;
    game_window(game, &width, &height);
    const unsigned int answer = EMBED_CALL(reddo2d_runner.rescaled, Reddo2dRunnerCfg, .runner = &game->runner,
                                           .scale = scale, .window_width = width, .window_height = height,
                                           .width_max = game->monitor_width, .height_max = game->monitor_height);
    game->refused = (answer != REDDO2D_READ) ? (unsigned int)game_refused(play->path, play->line, answer) : 0u;
    if ((game->refused != 0u) && (game->replay_mode == GAME_REPLAY_RECORD))
    {
        platform_text_ended(&game->replay.text);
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
        VerbaLinea said = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&said, (game->differs != 0u)          ? "the digest differs at step "
                             : (game->replay.digests == 0u) ? "the record has no digest, steps "
                                                            : "each digest is the same, steps ");
        mmgr_line_decimal(&said, (game->differs != 0u) ? game->differs_step : game->runner.steps, 1u);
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
    EMBED_CALL(system_width.display_max, SystemWidthCfg, .width = &game->monitor_width,
               .height = &game->monitor_height);
    const char *path = EMBED_NULL;
    unsigned int line = 0u;
    const unsigned int answer = game_begun(game, &path, &line);
    if (answer != REDDO2D_READ)
    {
        return game_refused(path, line, answer);
    }
    game->frame_pixels = (unsigned long long)game->monitor_width * game->monitor_height;
    game->frame = (Raster){.width = 0u, .height = 0u};
    // The frame lasts as long as the game, through each step: the persistent tier
    game->frame.pixels =
        (Color *)g_platform_guard->persistent_buf_alloc(game->frame_pixels * EMBED_SIZEOF(Color), g_game_owner);
    int exit = 1;
    if (game->frame.pixels == EMBED_NULL)
    {
        exit = game_refused(game->runner.play.game_path, 0u, REDDO2D_NO_CELL);
    }
    else if (game_window_opened(game))
    {
        game_run(game);
        exit = game_replay_ended(game);
    }
    if (game->frame.pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(game->frame.pixels, g_game_owner);
    }
    if (game->refused == 0u)
    {
        EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &game->runner);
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
    (void)pool_made(POOL_BYTES);
    return game_played(game);
}
