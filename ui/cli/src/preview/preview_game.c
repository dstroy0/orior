// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_game.c: the game of the preview (preview_game.h). One runner runs at a time, on the thread of the view. The
// runner takes its cells from the owner of the preview, and an end of the game gives each one back.
//
// The view composes its dirty tiles, and the texts of the game draw over the part that composed. Thus the view holds
// the whole frame, and the image item reads its rows from the view. The items write once for each start and each new
// whole scale. A step that moves the game marks the items as changed, and the window then draws the rectangle again
#include "preview_game.h"

#include "../../../../includes/reddo/reddo2d/answer.h"
#include "../../../../includes/reddo/reddo2d/runner.h"
#include "../../../../includes/command_line/cli_internal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "preview_markdown.h"

// a scale's whole, in percent, and the milliseconds of a second
#define GAME_SCALE_ONE 100
#define GAME_SECOND_MS 1000.0F

// the bytes of a refusal: its path, its line and its reason
#define GAME_REFUSAL_BYTES (CLI_PATH_MAX_LEN + 256u)

// The game of the preview. It holds the runner, whether the runner runs, and whether the preview has the focus. Then
// it holds the text of the last refusal and its bytes, 0 where none. Then it holds the rectangle and the scale of the
// last layout of the items, and whether the next draw makes the whole view. Last, it holds the time of the next step
typedef struct
{
    Reddo2dRunner runner;
    unsigned int running;
    int focused;
    char refusal[GAME_REFUSAL_BYTES];
    unsigned int refusal_length;
    int width_px;
    int height_px;
    int scale;
    unsigned int whole;
    unsigned long long next_ms;
} PreviewGame;

static PreviewGame s_game;

// the scale `scale` in percent, a whole where it is 0 or less
static int game_scale(int scale)
{
    return (scale > 0) ? scale : GAME_SCALE_ONE;
}

// the `pixels` unscaled pixels of a side at the scale `scale`, in the pixels of the window, 1 at least
static unsigned int game_window_pixels(int pixels, int scale)
{
    // a side of a rectangle times a scale in percent is far inside a long long
    const long long window = ((long long)pixels * game_scale(scale)) / GAME_SCALE_ONE;
    // a side of a window is far inside an unsigned int
    return (window > 0) ? (unsigned int)window : 1u;
}

// the room of the view across and down, in the pixels of the window, inside the pads of the rectangle
static unsigned int game_room_across(void)
{
    return game_window_pixels(s_game.width_px - (2 * CLI_PREVIEW_PAD), s_game.scale);
}

static unsigned int game_room_down(void)
{
    return game_window_pixels(s_game.height_px - CLI_PREVIEW_PAD_TOP - CLI_PREVIEW_PAD_FOOT, s_game.scale);
}

// `pixels` pixels of the window in unscaled pixels, at the nearest whole
static int game_unscaled(unsigned int pixels)
{
    const long long scale = game_scale(s_game.scale);
    // a side of a view times a hundred is far inside a long long, and the result is a side of a rectangle
    return (int)((((long long)pixels * GAME_SCALE_ONE) + (scale / 2)) / scale);
}

// The refusal `answer` of the file `path` at the line `line`, 0 for none, written as a compiler gives a fault
static void game_refused(const char *path, unsigned int line, unsigned int answer)
{
    VerbaLinea text = mmgr_line_over(s_game.refusal, GAME_REFUSAL_BYTES);
    mmgr_line_put(&text, path);
    if (line != 0u)
    {
        mmgr_line_ch(&text, ':');
        mmgr_line_decimal(&text, line, 1u);
    }
    mmgr_line_put(&text, ": ");
    mmgr_line_put(&text, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer, .game = 1u));
    // a refusal that passes its bound shows nothing, and the Problems of the editor still give it
    const size_t length = mmgr_line_finish(&text);
    // a refusal is at most GAME_REFUSAL_BYTES, which an unsigned int holds
    s_game.refusal_length = (unsigned int)length;
}

// the cells of `items` given back, with no items left
static void game_items_released(CliPreviewItems *items)
{
    if (items->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(items->cell, g_cli_preview_owner);
    }
    if (items->text_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(items->text_cell, g_cli_preview_owner);
    }
    *items = (CliPreviewItems){0};
}

// The items set out into `items`: the view on its ground where a game runs, else the refusal, else none. 1, or 0
// where the call cannot take a cell for the items
static int game_items_built(CliPreviewItems *items)
{
    const unsigned int count = (s_game.running != 0u) ? 2u : ((s_game.refusal_length != 0u) ? 1u : 0u);
    if (count == 0u)
    {
        game_items_released(items);
        return 1;
    }
    CliPreviewItem laid[2];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = laid, .val = 0u, .bytes = sizeof(laid));
    const GuiRaster *const view = &s_game.runner.view;
    const CliPreviewImage source = {CLI_PREVIEW_GAME_PAGE, 0u, 0u, view->width, view->height};
    const void *text = &source;
    unsigned int text_bytes = (unsigned int)sizeof(source);
    int height = CLI_PREVIEW_PAD_TOP + CLI_PREVIEW_GAME_LINE + CLI_PREVIEW_PAD_FOOT;
    if (s_game.running != 0u)
    {
        const int width = game_unscaled(view->width);
        const int down = game_unscaled(view->height);
        laid[0] = (CliPreviewItem){.type = CLI_PREVIEW_ITEM_BOX,
                                   .x = CLI_PREVIEW_PAD,
                                   .y = CLI_PREVIEW_PAD_TOP,
                                   .width = width,
                                   .height = down,
                                   .role = CLI_PREVIEW_ROLE_CODE_GROUND,
                                   .stroke = CLI_PREVIEW_ROLE_LINE};
        laid[1] = (CliPreviewItem){.type = CLI_PREVIEW_ITEM_IMAGE,
                                   .x = CLI_PREVIEW_PAD,
                                   .y = CLI_PREVIEW_PAD_TOP,
                                   .width = width,
                                   .height = down,
                                   .text = 0u,
                                   .length = (unsigned int)sizeof(CliPreviewImage),
                                   .role = CLI_PREVIEW_ROLE_NONE,
                                   .stroke = CLI_PREVIEW_ROLE_NONE};
        height = CLI_PREVIEW_PAD_TOP + down + CLI_PREVIEW_PAD_FOOT;
    }
    else
    {
        const int width = s_game.width_px - (2 * CLI_PREVIEW_PAD);
        laid[0] = (CliPreviewItem){.type = CLI_PREVIEW_ITEM_TEXT,
                                   .x = CLI_PREVIEW_PAD,
                                   .y = CLI_PREVIEW_PAD_TOP,
                                   .width = (width > 0) ? width : 1,
                                   .height = CLI_PREVIEW_GAME_LINE,
                                   .text = 0u,
                                   .length = s_game.refusal_length,
                                   .face = CLI_PREVIEW_FACE_SANS,
                                   .size = CLI_PREVIEW_GAME_TEXT,
                                   .role = CLI_PREVIEW_ROLE_SIGNAL,
                                   .stroke = CLI_PREVIEW_ROLE_NONE};
        text = s_game.refusal;
        text_bytes = s_game.refusal_length;
    }
    const unsigned long long item_bytes = CLI_PREVIEW_ITEM_AT(count);
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(item_bytes, g_cli_preview_owner);
    const CarcerMovableEntry *const text_cell = g_platform_guard->movable_buf_alloc(text_bytes, g_cli_preview_owner);
    if ((cell == NULL) || (text_cell == NULL))
    {
        if (cell != NULL)
        {
            (void)g_platform_guard->movable_buf_release(cell, g_cli_preview_owner);
        }
        if (text_cell != NULL)
        {
            (void)g_platform_guard->movable_buf_release(text_cell, g_cli_preview_owner);
        }
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0u, .src = laid, .bytes = item_bytes});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = text_cell, .offset = 0u, .src = text, .bytes = text_bytes});
    game_items_released(items);
    *items = (CliPreviewItems){.cell = cell,
                               .items = count,
                               .block_at = item_bytes,
                               .text_cell = text_cell,
                               .text_bytes = text_bytes,
                               .height = height};
    return 1;
}

void cli_preview_game_ended(const CliPreviewGameCfg *args)
{
    (void)args;
    if (s_game.running != 0u)
    {
        EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_game.runner);
    }
    s_game.running = 0u;
    s_game.focused = 0;
    s_game.refusal_length = 0u;
    s_game.next_ms = 0ULL;
}

int cli_preview_game_layout(const CliPreviewGameCfg *args)
{
    cli_preview_game_ended(args);
    char path[CLI_PATH_MAX_LEN];
    if (args->root != NULL)
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = args->path, .joined = path);
    }
    else
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = path, .src = args->path, .cap = CLI_PATH_MAX_LEN);
    }
    s_game.width_px = args->width_px;
    s_game.height_px = args->height_px;
    s_game.scale = args->scale;
    const char *refused = path;
    unsigned int line = 0u;
    // a text of a game is 64 MiB at most, which an unsigned int holds
    const unsigned int answer =
        (args->length > REDDO2D_FILE_BYTES)
            ? REDDO2D_TOO_LARGE
            : EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_game.runner, .path = path,
                         .text = (args->text != NULL) ? args->text : "", .length = (unsigned int)args->length,
                         .owner = g_cli_preview_owner, .width = game_room_across(), .height = game_room_down(),
                         .width_max = ~0u, .height_max = ~0u, .path_out = &refused, .line_out = &line);
    if (answer == REDDO2D_READ)
    {
        s_game.running = 1u;
        s_game.whole = 1u;
        EMBED_CALL(reddo2d_runner.started, Reddo2dRunnerCfg, .runner = &s_game.runner, .speed = 0u);
    }
    else
    {
        game_refused(refused, line, answer);
    }
    return game_items_built(args->items);
}

// The view made again at the largest whole scale that fits the rectangle, where that scale moved. A refusal ends the
// game and keeps its reason for the items
static void game_rescaled(void)
{
    const unsigned int whole = EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = &s_game.runner,
                                          .width = game_room_across(), .height = game_room_down());
    if (whole == s_game.runner.scale)
    {
        return;
    }
    const unsigned int answer = EMBED_CALL(reddo2d_runner.rescaled, Reddo2dRunnerCfg, .runner = &s_game.runner,
                                           .scale = whole, .width_max = ~0u, .height_max = ~0u);
    s_game.whole = 1u;
    if (answer != REDDO2D_READ)
    {
        // the refused runner gave back its cells, and its play keeps the path and the line of the refusal
        s_game.running = 0u;
        s_game.focused = 0;
        game_refused(s_game.runner.play.game_path, s_game.runner.play.line, answer);
    }
}

// The scene drawn between the last two steps into the view, with the texts of the game over the part that composed.
// 1 where any pixel of the view changed
static int game_drawn(void)
{
    GuiRaster *const view = &s_game.runner.view;
    // the sides of a view are far inside an int
    const GuiCompositorRect clip = {0, 0, (embed_i32)view->width, (embed_i32)view->height};
    const unsigned int whole = s_game.whole;
    GuiCompositorRect texts = {0, 0, 0, 0};
    GuiCompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &s_game.runner, .left = 0, .top = 0, .clip = clip,
               .whole = whole, .box_out = &texts, .made_out = &made);
    s_game.whole = 0u;
    const int composed = (made.width > 0) && (made.height > 0);
    if ((whole == 0u) && !composed)
    {
        return 0;
    }
    (void)EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &s_game.runner.play.scene,
                     .compositor = &s_game.runner.compositor, .raster = view, .clip = (whole != 0u) ? clip : made);
    return 1;
}

int cli_preview_game_step(const CliPreviewGameCfg *args)
{
    int built = 0;
    const int moved = (args->width_px != s_game.width_px) || (args->height_px != s_game.height_px) ||
                      (args->scale != s_game.scale);
    if (moved && ((s_game.running != 0u) || (s_game.refusal_length != 0u)))
    {
        s_game.width_px = args->width_px;
        s_game.height_px = args->height_px;
        s_game.scale = args->scale;
        if (s_game.running != 0u)
        {
            game_rescaled();
        }
        if (!game_items_built(args->items))
        {
            return 0;
        }
        built = 1;
    }
    if (s_game.running == 0u)
    {
        return built;
    }
    const unsigned int steps = EMBED_CALL(reddo2d_runner.due, Reddo2dRunnerCfg, .runner = &s_game.runner);
    unsigned int ended = 0u;
    for (unsigned int step = 0u; (step < steps) && (ended == 0u); step += 1u)
    {
        ended = EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_game.runner);
    }
    if (ended != 0u)
    {
        // a game that ends shows nothing, and the next change of its text begins it again
        cli_preview_game_ended(args);
        game_items_released(args->items);
        return 1;
    }
    const int drawn = ((steps != 0u) || (s_game.whole != 0u)) && game_drawn();
    // the rest of a step is below one step, a second at most, and its milliseconds fit a long long
    const float rest = s_game.runner.clock.step - s_game.runner.clock.remaining;
    s_game.next_ms = args->now_ms + (unsigned long long)(rest * GAME_SECOND_MS) + 1ULL;
    return built || drawn;
}

unsigned long long cli_preview_game_deadline_ms(const CliPreviewGameCfg *args)
{
    (void)args;
    return (s_game.running != 0u) ? s_game.next_ms : 0ULL;
}

int cli_preview_game_input(const CliPreviewGameCfg *args)
{
    const unsigned int type = args->input->type;
    const int played = (type == GUI_INPUT_KEY_PRESSED) || (type == GUI_INPUT_KEY_RELEASED) ||
                       ((type >= GUI_INPUT_PAD_BUTTON) && (type <= GUI_INPUT_PAD_LEFT));
    const int edited = (type == GUI_INPUT_KEY) || (type == GUI_INPUT_TEXT);
    // a blur of the window lets go of the keys of the game, and the editor takes the blur too
    const int blurred = type == GUI_INPUT_BLUR;
    const int taken = (s_game.running != 0u) && s_game.focused;
    if ((taken && played) || ((s_game.running != 0u) && blurred))
    {
        EMBED_CALL(reddo2d_runner.input, Reddo2dRunnerCfg, .runner = &s_game.runner, .input = args->input);
    }
    return taken && (played || edited);
}

void cli_preview_game_focus(const CliPreviewGameCfg *args)
{
    const int focused = (args->focused != 0) && (s_game.running != 0u);
    if (s_game.focused && !focused && (s_game.running != 0u))
    {
        EMBED_CALL(reddo2d_runner.input, Reddo2dRunnerCfg, .runner = &s_game.runner,
                   .input = &(GuiInput){.type = GUI_INPUT_BLUR});
    }
    s_game.focused = focused;
}

int cli_preview_game_focused(const CliPreviewGameCfg *args)
{
    (void)args;
    return (s_game.running != 0u) && s_game.focused;
}

int cli_preview_game_row(const CliPreviewImageCfg *args)
{
    const GuiRaster *const view = &s_game.runner.view;
    const int inside = (s_game.running != 0u) && (args->page == CLI_PREVIEW_GAME_PAGE) && (args->y < view->height) &&
                       (args->x <= view->width) && (args->width <= view->width - args->x);
    if (!inside)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
               .src = view->pixels + ((unsigned long long)args->y * view->width) + args->x,
               .bytes = (unsigned long long)args->width * sizeof(GuiColor));
    return 1;
}
