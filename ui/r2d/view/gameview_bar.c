// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_bar.c: the bar of the Game tab (gameview_bar.h). The layout and the look of a control copy the words of the
// strip of the skeleton view (skeletonview_buttons.c). A lit control has the colors of the toolbar (r2d.c). The
// state is one static record, as that of the play is (gameview_play.c). The Stats are the rows of the 2D profiler
// (ui/r2d/game/game_editor.c)
#include "gameview_bar.h"
#include "gameview.h"
#include "gameview_inspector.h"
#include "gameview_play.h"

#include "../../../includes/text/messages/messages.h"
#include "../../../includes/window/input_event.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_scribo.h"

// the bytes of the word of a control, with the 0 at the end
#define BAR_WORD_BYTES 32u

// the bytes of a scale as text, with the 0 at the end
#define BAR_NUMBER_BYTES 12u

// the width of the Stats in unscaled pixels
#define BAR_STATS_WIDTH 260

// The bar. First the scale, 0 for the largest that fits. Then how far the drags moved the frame from the middle, and
// whether a press on the frame holds, with the place of the pointer. Last, whether the Stats and the Gizmos are on
typedef struct
{
    unsigned int scale;
    int across;
    int down;
    int held;
    int from_x;
    int from_y;
    int stats;
    int gizmos;
} GameviewBar;

static GameviewBar s_bar;

// The message of the word of each control after the mode of Play, EMBED_NULL for a control before them. Then the
// message of each mode of Play. The words are those of the Unity editor
static const char *const s_words[R2D_GAMEVIEW_BAR_CONTROLS] = {
    EMBED_NULL, EMBED_NULL, EMBED_NULL, "r2d.game-mute", "r2d.game-shortcuts", "r2d.game-stats", "r2d.game-gizmos"};
static const char *const s_plays[R2D_GAMEVIEW_PLAYS] = {"r2d.game-play-focused", "r2d.game-play-maximized",
                                                        "r2d.game-play-unfocused"};

// the size of the view of the game of `shown` in its own pixels, 0 by 0 where no frame shows
static void bar_view(const R2dGameEditorShown *shown, unsigned int *width, unsigned int *height)
{
    const int framed = (shown->framed != 0u) && (shown->scale != 0u);
    *width = framed ? (shown->width / shown->scale) : 0u;
    *height = framed ? (shown->height / shown->scale) : 0u;
}

// the word of the control `at` into the BAR_WORD_BYTES of `word`. The answer is its bytes
static unsigned long long bar_word(const R2dGameEditorShown *shown, unsigned int at, char *word)
{
    VerbaLinea line = mmgr_line_over(word, BAR_WORD_BYTES);
    unsigned int width = 0u;
    unsigned int height = 0u;
    bar_view(shown, &width, &height);
    if (at == R2D_GAMEVIEW_BAR_SIZE)
    {
        mmgr_line_decimal(&line, width, 1u);
        mmgr_line_ch(&line, 'x');
        mmgr_line_decimal(&line, height, 1u);
    }
    else if (at == R2D_GAMEVIEW_BAR_SCALE)
    {
        char number[BAR_NUMBER_BYTES];
        VerbaLinea digits = mmgr_line_over(number, BAR_NUMBER_BYTES);
        mmgr_line_decimal(&digits, shown->scale, 1u);
        (void)mmgr_line_finish(&digits);
        command_line_message_put(&(MessageCfg){.id = "r2d.game-scale",
                                               .out = &line,
                                               .names = (const char *const[]){"scale"},
                                               .values = (const char *const[]){number},
                                               .count = 1u});
    }
    else
    {
        const unsigned int mode = EMBED_CALL(gameview_play.mode, GameviewPlayCfg, .name = EMBED_NULL);
        mmgr_line_put(&line, command_line_message((at == R2D_GAMEVIEW_BAR_PLAY) ? s_plays[mode] : s_words[at]));
    }
    return mmgr_line_finish(&line);
}

// 1 where the control `at` is on
static int bar_lit(unsigned int at)
{
    switch (at)
    {
    case R2D_GAMEVIEW_BAR_MUTE:
        return EMBED_CALL(r2d_game_play.muting, R2dGameEditorCfg, .key = EMBED_NULL);
    case R2D_GAMEVIEW_BAR_SHORTCUTS:
        return EMBED_CALL(gameview_play.shortcut, GameviewPlayCfg, .name = EMBED_NULL);
    case R2D_GAMEVIEW_BAR_STATS:
        return s_bar.stats;
    case R2D_GAMEVIEW_BAR_GIZMOS:
        return s_bar.gizmos;
    default:
        return 0;
    }
}

Rect gameview_bar_room(const GameviewBarCfg *args)
{
    const Rect panel = args->panel;
    const int bar = gameview_scaled(args->work, R2D_GAMEVIEW_BAR);
    const int high = (bar < panel.height) ? bar : panel.height;
    return (Rect){panel.x, panel.y + high, panel.width, panel.height - high};
}

void gameview_bar_laid(const GameviewBarCfg *args)
{
    const WorkCfg *const work = args->work;
    const Rect panel = args->panel;
    const int high = gameview_scaled(work, R2D_GAMEVIEW_BAR);
    const int pads = 2 * gameview_scaled(work, R2D_GAMEVIEW_PAD);
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size = (unsigned int)gameview_scaled(work, (int)R2D_GAMEVIEW_TEXT_SIZE);
    int width[R2D_GAMEVIEW_BAR_CONTROLS];
    int right = 0;
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_BAR_CONTROLS; at += 1u)
    {
        char word[BAR_WORD_BYTES];
        const unsigned long long length = bar_word(args->shown, at, word);
        const float wide = EMBED_CALL(window_glyphs.ready, GlyphsCfg)
                               ? EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD,
                                            .size = size, .text = word, .length = length)
                               : 0.0f;
        // a word is a few dozen pixels wide, far inside an int
        width[at] = (int)wide + 1 + pads;
        right += (at >= R2D_GAMEVIEW_BAR_PLAY) ? width[at] : 0;
    }
    const int left = width[R2D_GAMEVIEW_BAR_SIZE] + width[R2D_GAMEVIEW_BAR_SCALE];
    const int spare = panel.width - left - right;
    int x = panel.x;
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_BAR_CONTROLS; at += 1u)
    {
        x += ((at == R2D_GAMEVIEW_BAR_PLAY) && (spare > 0)) ? spare : 0;
        const int fits = (x + width[at] <= panel.x + panel.width) && (high <= panel.height);
        args->rects_out[at] = fits ? (Rect){x, panel.y, width[at], high} : (Rect){x, panel.y, 0, 0};
        x += width[at];
    }
}

// `rect` filled with `color`, no further than the view
static void bar_fill(const WorkCfg *work, Rect rect, Color color)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = work->rect),
               .color = color);
}

// The Stats at the top right of the room: a row for each time and each count of the last frame that the game drew
static void bar_stats_draw(const GameviewBarCfg *args)
{
    const WorkCfg *const work = args->work;
    const Rect room = gameview_bar_room(args);
    const int pad = gameview_scaled(work, R2D_GAMEVIEW_PAD);
    const int line = gameview_row_height(work);
    const int width = gameview_scaled(work, BAR_STATS_WIDTH);
    R2dGameEditorRow row;
    unsigned int rows = 0u;
    while (EMBED_CALL(r2d_game_play.counted, R2dGameEditorCfg, .index = rows, .row_out = &row))
    {
        const Rect ground = {room.x + room.width - pad - width, room.y + pad + ((int)rows * line), width, line};
        const Rect clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = ground, .other = room);
        bar_fill(work, clip, work->palette->surface);
        const Rect key = {ground.x + pad, ground.y, (width / 2) - pad, line};
        const Rect value = {ground.x + (width / 2), ground.y, (width / 2) - pad, line};
        gameview_text_draw(work, key, row.key,
                           EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row.key, .cap = R2D_GAME_EDITOR_VALUE_BYTES),
                           work->palette->text_2, clip);
        gameview_text_draw(work, value, row.value, row.length, work->palette->text, clip);
        rows += 1u;
    }
}

void gameview_bar_draw(const GameviewBarCfg *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    Rect rects[R2D_GAMEVIEW_BAR_CONTROLS];
    GameviewBarCfg laid = *args;
    laid.rects_out = rects;
    gameview_bar_laid(&laid);
    const int pad = gameview_scaled(work, R2D_GAMEVIEW_PAD);
    const int high = args->panel.height - gameview_bar_room(args).height;
    bar_fill(work, (Rect){args->panel.x, args->panel.y, args->panel.width, high}, palette->surface);
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_BAR_CONTROLS; at += 1u)
    {
        const Rect rect = rects[at];
        if (rect.width == 0)
        {
            continue;
        }
        char word[BAR_WORD_BYTES];
        const unsigned long long length = bar_word(args->shown, at, word);
        const int lit = bar_lit(at);
        if (lit)
        {
            bar_fill(work, rect, palette->signal);
        }
        gameview_text_draw(work, (Rect){rect.x + pad, rect.y, rect.width - pad, rect.height}, word, length,
                           lit ? palette->well : palette->text_2, work->rect);
    }
    if (s_bar.stats)
    {
        bar_stats_draw(args);
    }
}

int gameview_bar_hit(const GameviewBarCfg *args)
{
    Rect rects[R2D_GAMEVIEW_BAR_CONTROLS];
    GameviewBarCfg laid = *args;
    laid.rects_out = rects;
    gameview_bar_laid(&laid);
    for (unsigned int at = R2D_GAMEVIEW_BAR_SCALE; at < R2D_GAMEVIEW_BAR_CONTROLS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = rects[at], .x = args->work->x,
                       .y = args->work->y))
        {
            *args->work->index_out = R2D_GAMEVIEW_BARS + at;
            return 1;
        }
    }
    return 0;
}

// The largest whole scale of a view of `width` by `height` that fits `across` by `down`, 1 at least
static unsigned int bar_fit(unsigned int width, unsigned int height, unsigned int across, unsigned int down)
{
    const unsigned int wide = across / width;
    const unsigned int tall = down / height;
    const unsigned int fit = (wide < tall) ? wide : tall;
    return (fit == 0u) ? 1u : fit;
}

// The scale one up where `up` is 1, or one down. `around` takes it from the last one to the first and back. The largest
// that fits is the scale 0, and thus the frame then follows the size of the panel
static void bar_stepped(const GameviewBarCfg *args, int up, int around)
{
    unsigned int width = 0u;
    unsigned int height = 0u;
    bar_view(args->shown, &width, &height);
    if ((width == 0u) || (height == 0u))
    {
        return;
    }
    const Rect room = gameview_bar_room(args);
    const int pads = 2 * gameview_scaled(args->work, R2D_GAMEVIEW_PAD);
    // a room of none or less asks for the least view
    const unsigned int across = (room.width > pads) ? (unsigned int)(room.width - pads) : 0u;
    const unsigned int down = (room.height > pads) ? (unsigned int)(room.height - pads) : 0u;
    const unsigned int fit = bar_fit(width, height, across, down);
    const unsigned int bound = bar_fit(width, height, R2D_GAMEVIEW_BAR_SIDE, R2D_GAMEVIEW_BAR_SIDE);
    const unsigned int most = (bound > fit) ? bound : fit;
    const unsigned int now = args->shown->scale;
    const unsigned int next =
        up ? ((now < most) ? (now + 1u) : (around ? 1u : most)) : ((now > 1u) ? (now - 1u) : (around ? most : 1u));
    s_bar.scale = (next == fit) ? 0u : next;
}

int gameview_bar_pressed(const GameviewBarCfg *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int at = work->index - R2D_GAMEVIEW_BARS;
    const int back = (work->mods & MOD_SHIFT) != 0u;
    switch (at)
    {
    case R2D_GAMEVIEW_BAR_SCALE:
        bar_stepped(args, !back, 1);
        return 1;
    case R2D_GAMEVIEW_BAR_PLAY:
        EMBED_CALL(gameview_play.moded, GameviewPlayCfg,
                   .at = (EMBED_CALL(gameview_play.mode, GameviewPlayCfg, .name = EMBED_NULL) +
                          (back ? (R2D_GAMEVIEW_PLAYS - 1u) : 1u)) %
                         R2D_GAMEVIEW_PLAYS);
        return 1;
    case R2D_GAMEVIEW_BAR_MUTE:
        EMBED_CALL(r2d_game_play.muted, R2dGameEditorCfg, .on = !bar_lit(at));
        return 1;
    case R2D_GAMEVIEW_BAR_SHORTCUTS:
        EMBED_CALL(gameview_play.shortcuts, GameviewPlayCfg, .on = !bar_lit(at));
        return 1;
    case R2D_GAMEVIEW_BAR_STATS:
        s_bar.stats = !s_bar.stats;
        EMBED_CALL(r2d_game_play.counting, R2dGameEditorCfg, .on = s_bar.stats);
        return 1;
    case R2D_GAMEVIEW_BAR_GIZMOS:
        s_bar.gizmos = !s_bar.gizmos;
        return 1;
    default:
        break;
    }
    if (work->index == 0u)
    {
        s_bar.held = 1;
        s_bar.from_x = work->x;
        s_bar.from_y = work->y;
    }
    return 0;
}

int gameview_bar_moved(const GameviewBarCfg *args)
{
    if (!s_bar.held)
    {
        return 0;
    }
    s_bar.across += args->work->x - s_bar.from_x;
    s_bar.down += args->work->y - s_bar.from_y;
    s_bar.from_x = args->work->x;
    s_bar.from_y = args->work->y;
    return 1;
}

void gameview_bar_released(const GameviewBarCfg *args)
{
    (void)args;
    s_bar.held = 0;
}

void gameview_bar_wheel(const GameviewBarCfg *args)
{
    if (args->work->rows != 0)
    {
        bar_stepped(args, args->work->rows < 0, 0);
    }
}

unsigned int gameview_bar_scale(const GameviewBarCfg *args)
{
    (void)args;
    return s_bar.scale;
}

// `moved` kept so that a frame of `side` pixels covers a room of `room` pixels, 0 where the frame fits the room
static int bar_bounded(int moved, int side, int room)
{
    const int most = (side > room) ? ((side - room + 1) / 2) : 0;
    return (moved > most) ? most : ((moved < -most) ? -most : moved);
}

Rect gameview_bar_placed(const GameviewBarCfg *args)
{
    const Rect room = gameview_bar_room(args);
    const Rect place = args->place;
    // a drag past the edge of the frame does not count, and the next drag then moves the frame at once
    s_bar.across = bar_bounded(s_bar.across, place.width, room.width);
    s_bar.down = bar_bounded(s_bar.down, place.height, room.height);
    return (Rect){place.x + s_bar.across, place.y + s_bar.down, place.width, place.height};
}

int gameview_bar_gizmos(const GameviewBarCfg *args)
{
    (void)args;
    return s_bar.gizmos;
}
