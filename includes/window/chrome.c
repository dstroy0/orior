// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chrome.c: the parts of a window round its view, for each program that draws such a window. The calls take the
// program's frame, glyphs and palette, and they keep the rest in the program's WindowChrome (chrome.h)
#include "chrome.h"
#include "block.h"
#include "controls.h"
#include "pointer.h"
#include "window_calls.h"
#include "window_ground.h"

// The lattice's ground under the base. Then the base that the last whole frame put down, and whether it holds that
// base. A frame of changes alone copies its part of the base from there, because the lattice and the grounds change
// only with a whole frame.
//
// Then the wordmark and the raster under its name. Last, the beads of the tools of the bar and of the controls. A
// program has one chrome. Each call of this file reads and writes them
typedef struct
{
    Background ground;
    Raster base_kept;
    int base_whole;
    Wordmark wordmark;
    Buttons top_menu_buttons;
    Buttons controls_buttons;
} ChromeState;

static ChromeState s_chrome;

// The chrome of a call, the raster that it draws on and the part of the raster that the call copies
typedef struct
{
    WindowChrome *chrome;
    const WindowChrome *chrome_read;
    Raster *raster;
    Rect part;
} ChromeCtx;

// The ground's raster where it has the size of `raster`, else NULL. The base then takes the deep color
EMBED_INLINE const Raster *chrome_ground_read(const ChromeCtx *args)
{
    const Raster *const ground = &s_chrome.ground.raster;
    if ((ground->pixels == NULL) || (ground->width != args->raster->width) || (ground->height != args->raster->height))
    {
        return NULL;
    }
    return ground;
}

// whether the chrome keeps a whole base at the size of `raster`
EMBED_INLINE int chrome_retained_fits(const ChromeCtx *args)
{
    const Raster *const retained = &s_chrome.base_kept;
    return s_chrome.base_whole && (retained->pixels != NULL) && (retained->width == args->raster->width) &&
           (retained->height == args->raster->height);
}

// The part `part` of the kept base copied onto `raster`, row by row. The part lies on both rasters, both of the same
// size, and its sides are not negative
EMBED_INLINE void chrome_base_copy(const ChromeCtx *args)
{
    const Raster *const retained = &s_chrome.base_kept;
    Raster *const raster = args->raster;
    const Rect part = args->part;
    for (int y = part.y; y < part.y + part.height; y += 1)
    {
        const embed_word at = ((embed_word)y * raster->width) + (embed_word)part.x;
        memor.cpy(&(MemoriaCfg){
            .dst = raster->pixels + at, .src = retained->pixels + at, .bytes = (embed_word)part.width * sizeof(Color)});
    }
}

// The base that the frame put on `raster`, kept whole. The kept raster comes again at the raster's size where the size
// changed. Where the block has no place for it, no base stays, and each frame of changes lays its own base
EMBED_INLINE void chrome_base_retain(const ChromeCtx *args)
{
    const Raster *const raster = args->raster;
    Raster *const retained = &s_chrome.base_kept;
    s_chrome.base_whole = 0;
    if ((retained->pixels == NULL) || (retained->width != raster->width) || (retained->height != raster->height))
    {
        retained->pixels = NULL;
        if (!EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = retained, .width = raster->width,
                        .height = raster->height, .part = BLOCK_BASE_RETAINED))
        {
            retained->pixels = NULL;
            return;
        }
    }
    memor.cpy(&(MemoriaCfg){.dst = retained->pixels,
                            .src = raster->pixels,
                            .bytes = (embed_word)raster->width * raster->height * sizeof(Color)});
    s_chrome.base_whole = 1;
}

// whether a bead of the strip, the bar, the controls or `buttons_more_read` moves at `time_ms`
EMBED_INLINE int chrome_beads_moving(const WindowChromeCfg *args)
{
    return (EMBED_CALL(window_buttons.end_ms, ButtonsCfg,
                       .buttons_read = EMBED_CALL(window_side_menu.buttons, SideMenuCfg),
                       .time_ms = args->time_ms) != 0ULL) ||
           (EMBED_CALL(window_buttons.end_ms, ButtonsCfg, .buttons_read = &s_chrome.top_menu_buttons,
                       .time_ms = args->time_ms) != 0ULL) ||
           (EMBED_CALL(window_buttons.end_ms, ButtonsCfg, .buttons_read = &s_chrome.controls_buttons,
                       .time_ms = args->time_ms) != 0ULL) ||
           ((args->buttons_more_read != NULL) &&
            (EMBED_CALL(window_buttons.end_ms, ButtonsCfg, .buttons_read = args->buttons_more_read,
                        .time_ms = args->time_ms) != 0ULL));
}

// whether the claim, the side's slide or the panel's arrival moves at `time_ms`
EMBED_INLINE int chrome_moving(const WindowChromeCfg *args)
{
    const WindowChrome *const chrome = args->chrome_read;
    return EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &chrome->claim, .time_ms = args->time_ms) ||
           (EMBED_CALL(window_sides.slide_end_ms, SidesCfg, .sides_read = &chrome->sides, .time_ms = args->time_ms) !=
            0ULL) ||
           (EMBED_CALL(window_docks.arrive_end_ms, DocksCfg, .docks_read = &chrome->docks, .time_ms = args->time_ms) !=
            0ULL);
}

int window_chrome_begin(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    EMBED_CALL(side_menu_table.init, SideMenuInitCfg, .side_menu = &chrome->side_menu, .panes = args->panes);
    chrome->side_menu.tools = args->tools;
    chrome->side_menu.tools_count = args->tools_count;
    chrome->top_menu_tool_pointed = TOP_MENU_TOOL_NONE;
    EMBED_CALL(window_buttons.init, ButtonsCfg, .buttons = &s_chrome.top_menu_buttons);
    EMBED_CALL(window_buttons.init, ButtonsCfg, .buttons = &s_chrome.controls_buttons);
    EMBED_CALL(window_sides.init, SidesCfg, .sides = &chrome->sides);
    EMBED_CALL(window_docks.init, DocksCfg, .docks = &chrome->docks);
    EMBED_CALL(autohide_still_table.init, AutohideStillCfg, .claim = &chrome->claim, .now_ms = args->time_ms);
    EMBED_CALL(wordmark_still_table.init, WordmarkStillCfg, .wordmark = &s_chrome.wordmark);
    chrome->pressed = HIT_CLIENT;
    return EMBED_CALL(window_background.init, BackgroundCfg, .background_fill = &s_chrome.ground,
                      .now_ms = args->time_ms);
}

void window_chrome_end(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    // no paint draws into the ground as the chrome lets its rasters go
    EMBED_CALL(window_ground.settled, WindowGroundCfg, .ground = &s_chrome.ground);
    s_chrome.wordmark.flight_first = NULL;
    s_chrome.wordmark.flight_span = NULL;
    s_chrome.wordmark.flight_cover = NULL;
    s_chrome.wordmark.row_sum = NULL;
    s_chrome.wordmark.text_color = NULL;
    s_chrome.wordmark.row = NULL;
    s_chrome.wordmark.name.cover = NULL;
    s_chrome.wordmark.under.pixels = NULL;
    s_chrome.wordmark.under.width = 0u;
    s_chrome.wordmark.under.height = 0u;
    s_chrome.wordmark.created_em = 0u;
    s_chrome.wordmark.positioned_width = 0u;
    EMBED_CALL(window_buttons.init, ButtonsCfg, .buttons = &s_chrome.top_menu_buttons);
    EMBED_CALL(window_buttons.init, ButtonsCfg, .buttons = &s_chrome.controls_buttons);
    EMBED_CALL(window_background.free, BackgroundCfg, .background_fill = &s_chrome.ground, .now_ms = args->time_ms);
    chrome->stages.stage = NULL;
    chrome->stages.count = 0u;
    chrome->stage = NULL;
    s_chrome.base_kept = (Raster){0};
    s_chrome.base_whole = 0;
    chrome->base.tile_red_blue = NULL;
    chrome->base.tile_green = NULL;
    chrome->base.tile_remainder = NULL;
    chrome->base.width = 0u;
    chrome->base.height = 0u;
    chrome->base.positioned = 0;
}

int window_chrome_taken(const WindowChromeCfg *args)
{
    if (args->chrome->base.tile_red_blue != NULL)
    {
        return 1;
    }
    return EMBED_CALL(base_width.init, BaseWidthCfg, .base = &args->chrome->base,
                      .width = EMBED_CALL(frame_buffer_raster_width.pitch, RasterWidthCfg, .width = args->width),
                      .height = args->height);
}

int window_chrome_resized(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    EMBED_CALL(base_width.resize, BaseWidthCfg, .base = &chrome->base,
               .width = EMBED_CALL(frame_buffer_raster_width.pitch, RasterWidthCfg, .width = args->width),
               .height = args->height);
    EMBED_CALL(window_ground.settled, WindowGroundCfg, .ground = &s_chrome.ground);
    const int positioned =
        EMBED_CALL(window_background_raster.layout, BackgroundRasterCfg, .now_ms = args->time_ms,
                   .background_fill = &s_chrome.ground, .raster = args->ground, .raster_next = args->ground_next,
                   .width = args->width, .height = args->height, .scale = args->scale, .palette = args->palette);
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = args->frame, .width = args->width, .height = args->height,
               .scale = args->scale);
    EMBED_CALL(frame_displayed.side, FrameDisplayedCfg, .frame = args->frame,
               .displayed = EMBED_CALL(window_sides.is, SidesCfg, .sides_read = &chrome->sides,
                                       .side_menu_read = &chrome->side_menu, .time_ms = args->time_ms),
               .away = EMBED_CALL(window_sides.away, SidesCfg, .sides_read = &chrome->sides, .time_ms = args->time_ms));
    chrome->stages_stale = 1;
    window_chrome_layout(args);
    return positioned;
}

void window_chrome_layout(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    WindowFrame *const frame = args->frame;
    // The claim's slides, the side pane's slide and the panel's arrival go through the stages. The frame of each stage
    // takes its place with all of them at the moment of the stage
    if (EMBED_CALL(chrome_moving, WindowChromeCfg, .chrome_read = chrome, .time_ms = args->time_ms))
    {
        if ((chrome->stages.stage == NULL) || (chrome->stages.created_for != chrome->claim.sent) ||
            chrome->stages_stale)
        {
            if (chrome->stage != NULL)
            {
                EMBED_CALL(window_stages_table.stage_autohide_alloc, WindowStagesCfg, .stage = chrome->stage,
                           .claim = &chrome->claim);
            }
            chrome->stage = NULL;
            chrome->stages_stale = 0;
            (void)EMBED_CALL(window_stages_autohide.init, WindowStagesAutohideCfg, .stages = &chrome->stages,
                             .claim = &chrome->claim, .sides_read = &chrome->sides,
                             .side_menu_read = &chrome->side_menu, .docks_read = &chrome->docks, .frame = frame,
                             .base = &chrome->base, .palette = args->palette, .menubar = args->menubar,
                             .time_ms = args->time_ms);
        }
        const WindowStage *const stage = EMBED_CALL(window_stages_read.at, WindowStagesReadCfg,
                                                    .stages_read = &chrome->stages, .time_ms = args->time_ms);
        if (stage != NULL)
        {
            chrome->stage = stage;
            *frame = stage->frame;
            if (args->menubar != NULL)
            {
                EMBED_CALL(window_menubar_frame.titles_alloc, WindowMenubarFrameCfg, .menubar = args->menubar,
                           .title = stage->title, .count = stage->titles, .folded_from = stage->folded_from,
                           .frame = frame);
            }
            return;
        }
    }
    // At rest, or with no place for the stages, the frame takes the place that the numbers give now. The side's slide
    // and the panel's arrival do the same, and no stage stays
    chrome->stage = NULL;
    chrome->stages_stale = 0;
    chrome->stages.stage = NULL;
    chrome->stages.count = 0u;
    frame->side_displayed = EMBED_CALL(window_sides.is, SidesCfg, .sides_read = &chrome->sides,
                                       .side_menu_read = &chrome->side_menu, .time_ms = args->time_ms);
    frame->side_away = EMBED_CALL(window_sides.away, SidesCfg, .sides_read = &chrome->sides, .time_ms = args->time_ms);
    frame->terminal_away =
        EMBED_CALL(window_docks.away, DocksCfg, .docks_read = &chrome->docks, .time_ms = args->time_ms);
    AutohideNumbers numbers;
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &chrome->claim, .time_ms = args->time_ms,
               .numbers = &numbers);
    EMBED_CALL(window_frame.claim, FrameCfg, .frame = frame, .numbers = &numbers);
    if (args->menubar != NULL)
    {
        EMBED_CALL(window_menubar_bar.titles_layout, WindowMenubarBarCfg, .menubar = args->menubar, .frame = frame);
    }
}

int window_chrome_claim(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    const int whole = args->on && chrome->autohide_wanted;
    const int on = whole || chrome->strip_edge;
    const int left_alone = !whole && chrome->strip_edge;
    if ((on == chrome->claim.autohidden) && (left_alone == chrome->claim.left_alone))
    {
        return 0;
    }
    EMBED_CALL(autohide_on.set, AutohideOnCfg, .claim = &chrome->claim, .on = on, .left_alone = left_alone,
               .now_ms = args->time_ms);
    chrome->autohide_moving = 1;
    window_chrome_layout(args);
    return 1;
}

int window_chrome_over(const WindowChromeCfg *args)
{
    const WindowFrame *const frame = args->frame_read;
    const int x = args->x;
    const int y = args->y;
    const unsigned int displayed = args->chrome_read->claim.displayed;
    // the wordmark's eye shows with the bar and with the strip: the pointer on it works on either
    const int on_wordmark = EMBED_CALL(
        glass_raster_rect.rect_holds, RasterRectCfg,
        .rect = EMBED_CALL(wordmark_frame.logo_square, WordmarkFrameCfg, .frame = frame, .now_ms = args->time_ms),
        .x = x, .y = y);
    if (displayed == AUTOHIDE_TOP)
    {
        return on_wordmark ||
               EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                          .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = frame->top_menu_band,
                                             .other = frame->top_menu),
                          .x = x, .y = y) ||
               EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = frame->controls_pane, .x = x, .y = y);
    }
    if (displayed == AUTOHIDE_TABS)
    {
        // the tabs row is a claim of its own: the pointer on the row keeps it
        return EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = frame->tabs, .x = x, .y = y);
    }
    if (displayed == AUTOHIDE_BOTTOM)
    {
        return EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                          .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = frame->status_band,
                                             .other = frame->status),
                          .x = x, .y = y);
    }
    if (displayed == AUTOHIDE_LEFT)
    {
        // the strip, and the side pane where it shows: the pointer works in the pane as it works on the strip
        return on_wordmark ||
               EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                          .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = frame->side_menu_band,
                                             .other = frame->side_menu),
                          .x = x, .y = y) ||
               (frame->side_displayed &&
                EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = frame->side, .x = x, .y = y));
    }
    if (displayed == AUTOHIDE_RIGHT)
    {
        return EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = frame->map, .x = x, .y = y);
    }
    if (displayed == AUTOHIDE_CONTROLS)
    {
        return EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = frame->controls_pane, .x = x, .y = y);
    }
    return 0;
}

void window_chrome_motion(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    chrome->motion_still = chrome->motion_system || chrome->motion_saved;
    EMBED_CALL(autohide_still_table.still, AutohideStillCfg, .claim = &chrome->claim, .still = chrome->motion_still,
               .now_ms = args->time_ms);
    EMBED_CALL(wordmark_still_table.still, WordmarkStillCfg, .wordmark = &s_chrome.wordmark,
               .still = chrome->motion_still);
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &s_chrome.ground,
               .paused = chrome->motion_still || chrome->off_screen || chrome->lattice_frozen, .now_ms = args->time_ms);
    if (chrome->stage != NULL)
    {
        window_chrome_layout(args);
    }
}

void window_chrome_shown(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    chrome->off_screen = !args->on;
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &s_chrome.ground,
               .paused = !args->on || chrome->motion_still || chrome->lattice_frozen, .now_ms = args->time_ms);
}

int window_chrome_ground_shown(const WindowChromeCfg *args)
{
    (void)args;
    return EMBED_CALL(window_ground.shown, WindowGroundCfg, .ground = &s_chrome.ground);
}

unsigned int window_chrome_tick(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    unsigned int bits = 0u;
    (void)EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &chrome->claim, .menu_open = args->menu_open,
                     .time_ms = args->time_ms);
    const int moving = EMBED_CALL(chrome_moving, WindowChromeCfg, .chrome_read = chrome, .time_ms = args->time_ms);
    // The frame takes its place for the claim's numbers, the side's slide and the panel's arrival. It does so while any
    // of them moves, and as they come to rest. A tick with all at rest owes nothing for them
    if (moving || chrome->autohide_moving)
    {
        window_chrome_layout(args);
        bits |= WINDOW_CHROME_OWED;
    }
    if (chrome->autohide_moving && !moving)
    {
        bits |= WINDOW_CHROME_RESTED;
    }
    if (moving)
    {
        bits |= WINDOW_CHROME_MOVING;
    }
    chrome->autohide_moving = moving;
    // the side pane's waits end: the pane collapses or shows again, or a tool's pane shows as a preview
    if (EMBED_CALL(window_sides.tick, SidesCfg, .sides = &chrome->sides, .side_menu = &chrome->side_menu,
                   .still = chrome->motion_still, .menu_open = args->menu_open, .time_ms = args->time_ms))
    {
        bits |= WINDOW_CHROME_SIDES;
    }
    if (EMBED_CALL(wordmark_frame.tick, WordmarkFrameCfg, .wordmark = &s_chrome.wordmark, .palette = args->palette,
                   .frame = args->frame, .now_ms = args->time_ms))
    {
        bits |= WINDOW_CHROME_OWED;
    }
    // the ground where its loop shows a change
    if (EMBED_CALL(window_ground.tick, WindowGroundCfg, .ground = &s_chrome.ground, .palette = args->palette))
    {
        bits |= WINDOW_CHROME_OWED;
    }
    // the beads draw each frame while a press or a release runs, and one time more as they come to rest
    const int beads_moving = EMBED_CALL(chrome_beads_moving, WindowChromeCfg, .chrome_read = chrome,
                                        .buttons_more_read = args->buttons_more_read, .time_ms = args->time_ms);
    if (beads_moving || chrome->buttons_moving)
    {
        bits |= WINDOW_CHROME_OWED;
    }
    chrome->buttons_moving = beads_moving;
    return bits;
}

void window_chrome_deadlines(const WindowChromeCfg *args)
{
    const WindowChrome *const chrome = args->chrome_read;
    unsigned long long *const deadline = args->deadlines_out;
    deadline[WINDOW_CHROME_WAKE_CLAIM] =
        EMBED_CALL(autohide.next_deadline_ms, AutohideCfg, .autohide_read = &chrome->claim, .time_ms = args->time_ms);
    // the side pane's slide and the panel's arrival read their next stage a stage on
    deadline[WINDOW_CHROME_WAKE_SLIDE] = ((EMBED_CALL(window_sides.slide_end_ms, SidesCfg, .sides_read = &chrome->sides,
                                                      .time_ms = args->time_ms) != 0ULL) ||
                                          (EMBED_CALL(window_docks.arrive_end_ms, DocksCfg,
                                                      .docks_read = &chrome->docks, .time_ms = args->time_ms) != 0ULL))
                                             ? args->time_ms + WINDOW_STAGE_MS
                                             : 0ULL;
    deadline[WINDOW_CHROME_WAKE_GROUND] = EMBED_CALL(background_clock.next_deadline_ms, BackgroundClockCfg,
                                                     .background_fill = &s_chrome.ground, .now_ms = args->time_ms);
    deadline[WINDOW_CHROME_WAKE_WORDMARK] = EMBED_CALL(wordmark_reads.next_deadline_ms, WordmarkReadCfg,
                                                       .wordmark_read = &s_chrome.wordmark, .now_ms = args->time_ms);
    deadline[WINDOW_CHROME_WAKE_SIDES] =
        EMBED_CALL(window_sides.next_deadline_ms, SidesCfg, .sides_read = &chrome->sides);
    // the beads read their next stage a stage on while a press or a release runs
    deadline[WINDOW_CHROME_WAKE_BEAD] =
        EMBED_CALL(chrome_beads_moving, WindowChromeCfg, .chrome_read = chrome,
                   .buttons_more_read = args->buttons_more_read, .time_ms = args->time_ms)
            ? args->time_ms + WINDOW_STAGE_MS
            : 0ULL;
}

int window_chrome_ground(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    const WindowFrame *const frame = args->frame_read;
    const Palette *const palette = args->palette;
    Raster *const raster = args->raster;
    const Rect clip = raster->clip;
    const int clipped = (clip.width > 0) && (clip.height > 0);
    // The base: the lattice where its raster has the window's size, else the deep color. One pass through the map lays
    // the glass sheet about the work over it. The grounds of the work's parts and the panes that slid in go over it in
    // the same pass. The controls' pane is part of the base when it is there. While the large name is there, the view
    // does not draw and the lattice shows through the work
    const Raster *const background_fill =
        EMBED_CALL(chrome_ground_read, ChromeCtx, .chrome_read = chrome, .raster = raster);
    const int view_displayed = !s_chrome.wordmark.exists;
    // a stage of the movement brings its map; only a frame at rest lays its base out
    const WindowStage *const stage = view_displayed ? chrome->stage : NULL;
    if (clipped && EMBED_CALL(chrome_retained_fits, ChromeCtx, .chrome_read = chrome, .raster = raster))
    {
        // a frame of changes alone copies its part of the base that the last whole frame laid out
        EMBED_CALL(chrome_base_copy, ChromeCtx, .chrome_read = chrome, .raster = raster, .part = clip);
        return 0;
    }
    if (stage != NULL)
    {
        EMBED_CALL(base_frame.paint, BaseFrameCfg, .base = &chrome->base, .palette = palette);
        EMBED_CALL(base_raster.map_draw, BaseRasterCfg, .base_read = &chrome->base, .map = &stage->map,
                   .raster = raster, .background_fill = background_fill, .color = palette->deep);
        return 1;
    }
    const WindowFrame *based = frame;
    WindowFrame bare;
    if (!view_displayed)
    {
        bare = *frame;
        bare.side = (Rect){0, 0, 0, 0};
        bare.tabs = (Rect){0, 0, 0, 0};
        bare.editor = (Rect){0, 0, 0, 0};
        bare.map = (Rect){0, 0, 0, 0};
        based = &bare;
    }
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &chrome->base, .frame = based, .palette = palette,
                     .controls_steady = frame->controls_pane_share >= FIXED_ONE);
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &chrome->base, .raster = raster,
               .background_fill = background_fill, .color = palette->deep);
    return 1;
}

void window_chrome_panes(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    const WindowFrame *const frame = args->frame_read;
    const Palette *const palette = args->palette;
    Raster *const raster = args->raster;
    const Rect clip = raster->clip;
    if ((clip.width <= 0) || (clip.height <= 0))
    {
        // the base of a whole frame stays for the frames of changes alone after it
        EMBED_CALL(chrome_base_retain, ChromeCtx, .raster = raster);
    }
    // the table that the panes lie on: the lattice with the sheet's tint and grain. Each pane gets round corners on it
    const Under table = EMBED_CALL(
        glass_glass.table, GlassCfg,
        .background_fill = EMBED_CALL(chrome_ground_read, ChromeCtx, .chrome_read = chrome, .raster = raster),
        .color = palette->deep, .glass = palette->glass, .grain = palette->grain);
    const Color pane = EMBED_CALL(glass_glass.pane_tint, GlassCfg, .glass = palette->glass);
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = table, .rect = frame->top_menu_pane, .radius = frame->pane_radius, .inner = pane,
               .corners_only = 1);
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = table, .rect = frame->side_menu_pane, .radius = frame->pane_radius, .inner = pane,
               .corners_only = 1);
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = table, .rect = frame->status_pane, .radius = frame->pane_radius, .inner = pane,
               .corners_only = 1);
}

void window_chrome_parts(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    const WindowFrame *const frame = args->frame_read;
    const Palette *const palette = args->palette;
    Raster *const raster = args->raster;
    const Rect clip = raster->clip;
    const int clipped = (clip.width > 0) && (clip.height > 0);
    const Raster *const background_fill =
        EMBED_CALL(chrome_ground_read, ChromeCtx, .chrome_read = chrome, .raster = raster);
    const int view_displayed = !s_chrome.wordmark.exists;
    const WindowStage *const stage = view_displayed ? chrome->stage : NULL;
    const Under table = EMBED_CALL(glass_glass.table, GlassCfg, .background_fill = background_fill,
                                   .color = palette->deep, .glass = palette->glass, .grain = palette->grain);
    // The work's outline is a layer over the work's inside. First the holes that the parts make take the base again,
    // and a pane that comes down is over the rows under it. Then the outline goes over the rows and the holes. The
    // signal goes along its head, with a thin line of it down its left. The link goes darker down its right and along
    // its foot, bent round its corners and round the holes. Where the work does not have the focus, its head and left
    // take the right's line
    const Color right_line = palette->work_line;
    const RasterOutline lines = {
        args->focused ? palette->signal : right_line,
        right_line,
        right_line,
        args->focused ? palette->work_left : right_line,
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WORK_PAD_TOP, .scale = frame->scale),
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WORK_PAD_RIGHT, .scale = frame->scale),
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WORK_PAD_BOTTOM, .scale = frame->scale),
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WORK_PAD_LEFT, .scale = frame->scale)};
    const Under clear = {background_fill, 0u, NULL, 0u, palette->deep};
    Rect holes_positioned[4];
    const unsigned int count = (stage != NULL) ? stage->hole_count
                                               : EMBED_CALL(frame_holes_table.holes, FrameHolesCfg, .frame_read = frame,
                                                            .holes = holes_positioned);
    const Rect *const holes = (stage != NULL) ? stage->holes : holes_positioned;
    const int base_fits = EMBED_CALL(chrome_retained_fits, ChromeCtx, .chrome_read = chrome, .raster = raster);
    // a raster's sides are far inside what an int holds
    const Rect bounds = {0, 0, (int)raster->width, (int)raster->height};
    const Rect whole = clipped ? clip : bounds;
    for (unsigned int hole = 0u; base_fits && view_displayed && (hole < count); hole += 1u)
    {
        const Rect part =
            EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = holes[hole],
                       .other = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = whole, .other = bounds));
        if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = part))
        {
            EMBED_CALL(chrome_base_copy, ChromeCtx, .chrome_read = chrome, .raster = raster, .part = part);
        }
    }
    EMBED_CALL(raster_radius_work.outline, RasterRadiusWorkCfg, .raster = raster, .work = frame->work,
               .inside = frame->inside, .radius = frame->radius, .lines = &lines, .holes = holes, .count = count,
               .table = table, .clear = clear);
    // the parts about the work, each on its pane: the strip, the bar with its title, its tools and the controls, and
    // the status bar
    EMBED_CALL(side_menu_frame_raster.draw, SideMenuFrameRasterCfg, .raster = raster, .palette = palette,
               .frame = frame, .side_menu_read = &chrome->side_menu, .time_ms = args->time_ms);
    EMBED_CALL(top_menu_raster.draw, TopMenuRasterCfg, .raster = raster, .palette = palette, .frame = frame,
               .title = (args->title != NULL) ? args->title : "", .tool_list = args->top_tools,
               .buttons = &s_chrome.top_menu_buttons, .time_ms = args->time_ms,
               .pointed = chrome->top_menu_tool_pointed, .marked = args->marked);
    EMBED_CALL(controls_raster.draw, ControlsRasterCfg, .raster = raster, .palette = palette, .frame = frame,
               .buttons = &s_chrome.controls_buttons, .time_ms = args->time_ms);
    if (args->status != NULL)
    {
        EMBED_CALL(window_statusbar_status.draw, WindowStatusbarStatusCfg, .raster = raster, .palette = palette,
                   .frame = frame, .status = args->status);
    }
}

void window_chrome_wordmark(const WindowChromeCfg *args)
{
    EMBED_CALL(wordmark_frame.draw, WordmarkFrameCfg, .wordmark = &s_chrome.wordmark, .raster = args->raster,
               .palette = args->palette, .frame = args->frame_read, .now_ms = args->time_ms);
    EMBED_CALL(wordmark_frame.logo_draw, WordmarkFrameCfg, .wordmark_read = &s_chrome.wordmark, .raster = args->raster,
               .palette = args->palette, .frame = args->frame_read, .now_ms = args->time_ms);
}

void window_chrome_hits(const WindowChromeCfg *args)
{
    const WindowChrome *const chrome = args->chrome_read;
    const WindowFrame *const frame = args->frame_read;
    ViewHits *const hits = args->hits;
    hits->width = frame->width;
    hits->height = frame->height;
    hits->border = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BORDER, .scale = frame->scale);
    hits->minimize = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = CONTROL_MINIMIZE);
    hits->maximize = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = CONTROL_MAXIMIZE);
    hits->close = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = CONTROL_CLOSE);
    // the eye in the bar is the client's, not the caption's
    unsigned int clients = hits->clients;
    if (s_chrome.wordmark.home)
    {
        hits->client[clients] =
            EMBED_CALL(wordmark_frame.logo_square, WordmarkFrameCfg, .frame = frame, .now_ms = args->time_ms);
        clients += 1u;
    }
    // the bar's tools are the client's, each a button, not the caption's
    for (unsigned int at = 0u; at < frame->top_menu_tools_count; at += 1u)
    {
        hits->client[clients] = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = frame, .which = at);
        clients += 1u;
    }
    hits->clients = clients;
    hits->caption = frame->top_menu;
    // The system's title bar moves the window, and the system's frame sizes it. The window's own row and edges are
    // then the client's, and a tiling manager's edges show no resize pointer
    if (chrome->system_title)
    {
        hits->border = 0;
        hits->caption = (Rect){0, 0, 0, 0};
    }
}

unsigned int window_chrome_hit_of(const WindowChromeCfg *args)
{
    const ViewHits *const hits = args->hits_read;
    if (hits->width == 0u)
    {
        return HIT_CLIENT;
    }
    // a client's sides are far inside what an int represents
    const int left = args->x < hits->border;
    const int right = args->x >= (int)hits->width - hits->border;
    const int top = args->y < hits->border;
    const int bottom = args->y >= (int)hits->height - hits->border;
    if (top)
    {
        if (left)
        {
            return HIT_TOP_LEFT;
        }
        if (right)
        {
            return HIT_TOP_RIGHT;
        }
        return HIT_TOP;
    }
    if (bottom)
    {
        if (left)
        {
            return HIT_BOTTOM_LEFT;
        }
        if (right)
        {
            return HIT_BOTTOM_RIGHT;
        }
        return HIT_BOTTOM;
    }
    if (left || right)
    {
        return left ? HIT_LEFT : HIT_RIGHT;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = hits->minimize, .x = args->x, .y = args->y))
    {
        return HIT_MINIMIZE;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = hits->maximize, .x = args->x, .y = args->y))
    {
        return HIT_MAXIMIZE;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = hits->close, .x = args->x, .y = args->y))
    {
        return HIT_CLOSE;
    }
    for (unsigned int at = 0u; at < hits->clients; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = hits->client[at], .x = args->x,
                       .y = args->y))
        {
            return HIT_CLIENT;
        }
    }
    return EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = hits->caption, .x = args->x, .y = args->y)
               ? HIT_CAPTION
               : HIT_CLIENT;
}

unsigned int window_chrome_pointer_shape(const WindowChromeCfg *args)
{
    static const unsigned char s_shapes[HIT_CLOSE + 1u] = {
        [HIT_CLIENT] = POINTER_SHAPES,
        [HIT_CAPTION] = POINTER_SHAPES,
        [HIT_LEFT] = POINTER_RESIZE_EW,
        [HIT_RIGHT] = POINTER_RESIZE_EW,
        [HIT_TOP] = POINTER_RESIZE_NS,
        [HIT_BOTTOM] = POINTER_RESIZE_NS,
        [HIT_TOP_LEFT] = POINTER_RESIZE_NWSE,
        [HIT_BOTTOM_RIGHT] = POINTER_RESIZE_NWSE,
        [HIT_TOP_RIGHT] = POINTER_RESIZE_NESW,
        [HIT_BOTTOM_LEFT] = POINTER_RESIZE_NESW,
        [HIT_MINIMIZE] = POINTER_HAND,
        [HIT_MAXIMIZE] = POINTER_HAND,
        [HIT_CLOSE] = POINTER_HAND,
    };
    return (args->hit <= HIT_CLOSE) ? s_shapes[args->hit] : POINTER_SHAPES;
}

int window_chrome_top_band(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    const WindowFrame *const frame = args->frame;
    if (!chrome->claim.autohidden || chrome->claim.left_alone || (chrome->claim.displayed == AUTOHIDE_TOP) ||
        (EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = frame->width, .height = frame->height,
                    .scale = frame->scale, .controls_width = frame->controls.width, .x = args->x, .y = args->y,
                    .work_top = frame->inside.y, .single_view = frame->single_view) != AUTOHIDE_TOP))
    {
        return 0;
    }
    EMBED_CALL(autohide_pointer.show_now, AutohidePointerCfg, .claim = &chrome->claim, .x = args->x, .y = args->y,
               .zone = AUTOHIDE_TOP, .now_ms = args->time_ms);
    chrome->autohide_moving = 1;
    window_chrome_layout(args);
    return 1;
}

unsigned int window_chrome_press(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    const unsigned int hit = args->hit;
    chrome->pressed = ((hit == HIT_MINIMIZE) || (hit == HIT_MAXIMIZE) || (hit == HIT_CLOSE)) ? hit : HIT_CLIENT;
    if (chrome->pressed != HIT_CLIENT)
    {
        // the control's bead flattens with the press, and the system acts on it at the release
        const unsigned int control =
            EMBED_CALL(window_controls.hit, ControlsCfg, .frame = args->frame_read, .x = args->x, .y = args->y);
        if (control < WINDOW_CONTROLS)
        {
            EMBED_CALL(buttons_move.press, ButtonsMoveCfg, .buttons = &s_chrome.controls_buttons, .tool = control,
                       .time_ms = args->time_ms);
            chrome->buttons_moving = 1;
        }
    }
    return chrome->pressed;
}

void window_chrome_tool_press(const WindowChromeCfg *args)
{
    EMBED_CALL(side_menu_frame_x.press, SideMenuFrameXCfg, .side_menu = &args->chrome->side_menu,
               .frame = args->frame_read, .at = args->at, .time_ms = args->time_ms);
    args->chrome->buttons_moving = 1;
}

void window_chrome_top_tool_press(const WindowChromeCfg *args)
{
    // the place of a tool of the bar is not negative
    EMBED_CALL(buttons_move.press, ButtonsMoveCfg, .buttons = &s_chrome.top_menu_buttons,
               .tool = (unsigned int)args->at, .time_ms = args->time_ms);
    args->chrome->buttons_moving = 1;
}

unsigned int window_chrome_move(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    const WindowFrame *const frame = args->frame;
    unsigned int bits = 0u;
    if (chrome->claim.autohidden)
    {
        EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &chrome->claim, .x = args->x, .y = args->y,
                   .zone =
                       EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = frame->width, .height = frame->height,
                                  .scale = frame->scale, .controls_width = frame->controls.width, .x = args->x,
                                  .y = args->y, .work_top = frame->inside.y, .single_view = frame->single_view),
                   .over_parts = EMBED_CALL(window_chrome_over, WindowChromeCfg, .chrome_read = chrome,
                                            .frame_read = frame, .x = args->x, .y = args->y, .time_ms = args->time_ms),
                   .menu_open = args->menu_open, .now_ms = args->time_ms);
        if (EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &chrome->claim, .time_ms = args->time_ms))
        {
            chrome->autohide_moving = 1;
            window_chrome_layout(args);
            bits |= WINDOW_CHROME_OWED;
        }
    }
    if (EMBED_CALL(side_menu_frame_x.move, SideMenuFrameXCfg, .side_menu = &chrome->side_menu, .frame = frame,
                   .x = args->x, .y = args->y, .time_ms = args->time_ms))
    {
        bits |= WINDOW_CHROME_OWED;
    }
    // the side pane's waits begin and end by where the pointer is, and a preview that the pointer left goes back
    if (EMBED_CALL(window_sides.move, SidesCfg, .sides = &chrome->sides, .side_menu = &chrome->side_menu,
                   .still = chrome->motion_still, .frame = frame, .x = args->x, .y = args->y, .time_ms = args->time_ms))
    {
        bits |= WINDOW_CHROME_SIDES;
    }
    return bits;
}

void window_chrome_leave(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    EMBED_CALL(autohide_still_table.leave, AutohideStillCfg, .claim = &chrome->claim, .now_ms = args->time_ms);
    EMBED_CALL(window_sides.leave, SidesCfg, .sides = &chrome->sides, .time_ms = args->time_ms);
    EMBED_CALL(side_menu_frame_x.leave, SideMenuFrameXCfg, .side_menu = &chrome->side_menu, .frame = args->frame_read);
}

void window_chrome_release(const WindowChromeCfg *args)
{
    WindowChrome *const chrome = args->chrome;
    // a bead let go springs back where a press flattened it
    EMBED_CALL(side_menu_frame_x.release, SideMenuFrameXCfg, .side_menu = &chrome->side_menu, .frame = args->frame_read,
               .time_ms = args->time_ms);
    EMBED_CALL(buttons_move.release, ButtonsMoveCfg, .buttons = &s_chrome.top_menu_buttons, .time_ms = args->time_ms);
    EMBED_CALL(buttons_move.release, ButtonsMoveCfg, .buttons = &s_chrome.controls_buttons, .time_ms = args->time_ms);
    if (args->buttons_more != NULL)
    {
        EMBED_CALL(buttons_move.release, ButtonsMoveCfg, .buttons = args->buttons_more, .time_ms = args->time_ms);
    }
    chrome->buttons_moving = 1;
}

const Wordmark *window_chrome_wordmark_read(const WindowChromeCfg *args)
{
    (void)args;
    return &s_chrome.wordmark;
}

void window_chrome_wordmark_land(const WindowChromeCfg *args)
{
    (void)args;
    EMBED_CALL(wordmark_still_table.land, WordmarkStillCfg, .wordmark = &s_chrome.wordmark);
}

void window_chrome_wordmark_are(const WindowChromeCfg *args)
{
    EMBED_CALL(wordmark_frame.are, WordmarkFrameCfg, .wordmark = &s_chrome.wordmark, .now_ms = args->time_ms);
}

void window_chrome_wordmark_tree_read(const WindowChromeCfg *args)
{
    (void)args;
    EMBED_CALL(wordmark_still_table.tree_read, WordmarkStillCfg, .wordmark = &s_chrome.wordmark);
}
