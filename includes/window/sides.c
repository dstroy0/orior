// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sides.c: the side pane's waits. Each begins as the pointer comes onto a place or leaves it, and never as a pane
// shows. A tick runs those it reaches. The pane collapses only where the pointer is on neither it nor the side_menu at
// that moment, and no menu is open. Else the tick looks at it again a rest later. Each change of the pane's collapse
// begins its slide from where it is, on the claim's table of the page's ease
#include "sides.h"

#include "claim.h"

typedef struct
{
    Sides *sides;
    const Sides *sides_read;
    SideMenu *side_menu;
    const SideMenu *side_menu_read;
    const WindowFrame *frame;
    int collapsed;
    int still;
    unsigned long long time_ms;
} SidesCtx;

// the share of its way that the pane went at `time_ms` on its slide
EMBED_INLINE int sides_away_at(const SidesCtx *args)
{
    return EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &args->sides_read->slide,
                      .time_ms = args->time_ms, .lasts_ms = SIDES_SLIDE_MS);
}

// the collapse of the pane set to `collapsed` at `time_ms`. Its slide begins from where it is, toward the way that it
// goes. Where motion is still, the pane goes there at once
EMBED_INLINE void sides_collapsed_set(const SidesCtx *args)
{
    Sides *const sides = args->sides;
    const int to = args->collapsed ? FIXED_ONE : 0;
    if (args->still)
    {
        sides->slide = (Slide){.from = to, .to = to, .curve = CURVE_BEAD};
    }
    else
    {
        // the slide of the pane goes on from where it is, and keeps the speed of a bead
        sides->slide.curve = CURVE_BEAD;
        EMBED_CALL(autohide_target.slide_to, AutohideTargetCfg, .slide_out = &sides->slide, .to = to,
                   .time_ms = args->time_ms, .lasts_ms = SIDES_SLIDE_MS);
    }
    args->side_menu->panes->collapsed = args->collapsed;
    sides->laid_displayed = args->side_menu->panes->displayed;
    sides->laid_collapsed = args->collapsed;
}

void sides_init(const SidesCfg *args)
{
    Sides *const sides = args->sides;
    sides->held = 0;
    sides->over_pane = 0;
    sides->over_strip = 0;
    sides->over_edge = 0;
    sides->collapse_ms = 0ULL;
    sides->edge_ms = 0ULL;
    sides->edge_off_ms = 0ULL;
    sides->icon = SIDE_MENU_NONE;
    sides->icon_ms = 0ULL;
    sides->previewing = 0;
    sides->previewed = SIDE_MENU_NONE;
    sides->before_displayed = SIDE_MENU_NONE;
    sides->before_collapsed = 0;
    sides->laid_displayed = SIDE_MENU_NONE;
    sides->laid_collapsed = 0;
    sides->slide = (Slide){.curve = CURVE_BEAD};
}

void sides_settle(const SidesCfg *args)
{
    args->sides->collapse_ms = args->time_ms + SIDES_REST_MS;
}

// whether the side_menu's tool displayed has a side pane
EMBED_INLINE int sides_has_pane(const SidesCtx *args)
{
    const int at = args->side_menu_read->panes->displayed;
    // the tool displayed is among the tools
    return (at >= 0) && (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = args->side_menu_read,
                                    .at = (unsigned int)at) == TOOL_DOCK_LEFT);
}

// the edge that a collapsed pane comes back from: the left of the view, SIDES_EDGE pixels wide. It goes from the
// head of the inside to the panel of the terminal, or to the foot of the inside where none is open
EMBED_INLINE Rect sides_edge(const SidesCtx *args)
{
    const WindowFrame *const frame = args->frame;
    const int foot = EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->terminal)
                         ? frame->inside.y + frame->inside.height
                         : frame->terminal.y;
    return (Rect){frame->inside.x, frame->inside.y,
                  EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SIDES_EDGE, .scale = frame->scale),
                  foot - frame->inside.y};
}

void sides_toggle(const SidesCfg *args)
{
    SideMenu *const side_menu = args->side_menu;
    // the tools are fewer than an int counts
    const int at = (int)args->at;
    side_menu->panes->collapsed = (side_menu->panes->displayed == at) && !side_menu->panes->collapsed;
    side_menu->panes->displayed = at;
    (void)EMBED_CALL(window_sides.follow, SidesCfg, .sides = args->sides, .side_menu = side_menu, .still = args->still,
                     .time_ms = args->time_ms);
}

int sides_follow(const SidesCfg *args)
{
    Sides *const sides = args->sides;
    SideMenu *const side_menu = args->side_menu;
    const int collapsed = side_menu->panes->collapsed;
    if ((sides->laid_displayed == side_menu->panes->displayed) && (sides->laid_collapsed == collapsed))
    {
        return 0;
    }
    sides->previewing = 0;
    // a pane where none showed comes in from where a collapsed one is. The tool that showed is among the tools
    const int had_pane =
        (sides->laid_displayed >= 0) && (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = side_menu,
                                                    .at = (unsigned int)sides->laid_displayed) == TOOL_DOCK_LEFT);
    if (!collapsed && !had_pane)
    {
        sides->slide = (Slide){.from = FIXED_ONE, .to = FIXED_ONE, .curve = CURVE_BEAD};
    }
    EMBED_CALL(sides_collapsed_set, SidesCtx, .sides = sides, .side_menu = side_menu, .collapsed = collapsed,
               .still = args->still, .time_ms = args->time_ms);
    // the pane is with no wait: its rest begins as the pointer leaves it or the side_menu
    sides->collapse_ms = 0ULL;
    return 1;
}

int sides_move(const SidesCfg *args)
{
    Sides *const sides = args->sides;
    const SideMenu *const side_menu = args->side_menu;
    const WindowFrame *const frame = args->frame;
    const int has_pane = EMBED_CALL(sides_has_pane, SidesCtx, .side_menu_read = side_menu);
    const int over_pane =
        has_pane && !side_menu->panes->collapsed &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = frame->side, .x = args->x, .y = args->y);
    const int over_strip =
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = frame->side_menu, .x = args->x, .y = args->y);
    const int over_edge =
        has_pane && side_menu->panes->collapsed &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(sides_edge, SidesCtx, .frame = frame), .x = args->x, .y = args->y);
    // the pane: no wait while the pointer is on it. While the pane shows, the wait begins as the pointer leaves the
    // pane, or the side_menu, for neither
    if (over_pane && !sides->over_pane)
    {
        sides->collapse_ms = 0ULL;
    }
    else if ((!over_pane && sides->over_pane) ||
             (!over_strip && sides->over_strip && !over_pane && has_pane && !side_menu->panes->collapsed))
    {
        sides->collapse_ms = args->time_ms + SIDES_REST_MS;
    }
    // the edge: a rest begins as the pointer comes onto it. A pointer back within the grace keeps its rest. The grace
    // begins as it leaves
    if (over_edge && !sides->over_edge)
    {
        if ((sides->edge_off_ms == 0ULL) || (args->time_ms >= sides->edge_off_ms))
        {
            sides->edge_ms = args->time_ms + SIDES_EDGE_REST_MS;
        }
        sides->edge_off_ms = 0ULL;
    }
    else if (!over_edge && sides->over_edge)
    {
        sides->edge_off_ms = args->time_ms + SIDES_EDGE_GRACE_MS;
    }
    // the icon of a side tool the pointer is on: its rest begun as the pointer comes onto it and ended as it leaves.
    // The tool pointed is among the tools
    const int icon = (over_strip && (side_menu->pointed >= 0) &&
                      (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = side_menu,
                                  .at = (unsigned int)side_menu->pointed) == TOOL_DOCK_LEFT))
                         ? side_menu->pointed
                         : SIDE_MENU_NONE;
    if (icon != sides->icon)
    {
        sides->icon = icon;
        sides->icon_ms = (icon != SIDE_MENU_NONE) ? args->time_ms + SIDES_ICON_REST_MS : 0ULL;
    }
    // a preview that the pointer leaves for neither the side_menu nor the pane ends through a rest, as a pane that a
    // press showed does. The rest begins as it leaves. Where the pointer is still off both when the rest ends, the
    // wait to collapse takes the preview back
    const int left_preview = sides->previewing && (sides->over_strip || sides->over_pane) && !over_strip && !over_pane;
    sides->over_pane = over_pane;
    sides->over_strip = over_strip;
    sides->over_edge = over_edge;
    if (left_preview)
    {
        sides->collapse_ms = args->time_ms + SIDES_REST_MS;
    }
    return 0;
}

void sides_leave(const SidesCfg *args)
{
    Sides *const sides = args->sides;
    // the pane or the side_menu left: the pane's rest begins
    if (sides->over_pane || sides->over_strip)
    {
        sides->collapse_ms = args->time_ms + SIDES_REST_MS;
    }
    if (sides->over_edge)
    {
        sides->edge_off_ms = args->time_ms + SIDES_EDGE_GRACE_MS;
    }
    sides->over_pane = 0;
    sides->over_strip = 0;
    sides->over_edge = 0;
    sides->icon = SIDE_MENU_NONE;
    sides->icon_ms = 0ULL;
}

int sides_press(const SidesCfg *args)
{
    Sides *const sides = args->sides;
    const SideMenu *const side_menu = args->side_menu;
    if (!sides->previewing)
    {
        return 0;
    }
    const int on_strip = EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->frame->side_menu,
                                    .x = args->x, .y = args->y);
    const int on_pane = !side_menu->panes->collapsed && EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                                            .rect = args->frame->side, .x = args->x, .y = args->y);
    if (on_strip || on_pane)
    {
        sides->previewing = 0;
    }
    return on_strip && (side_menu->pointed == sides->previewed);
}

int sides_tick(const SidesCfg *args)
{
    Sides *const sides = args->sides;
    SideMenu *const side_menu = args->side_menu;
    const unsigned long long now_ms = args->time_ms;
    const int has_pane = EMBED_CALL(sides_has_pane, SidesCtx, .side_menu_read = side_menu);
    int changed = 0;
    // the grace off the edge run out: the rest on it ended
    if ((sides->edge_off_ms != 0ULL) && (now_ms >= sides->edge_off_ms))
    {
        sides->edge_off_ms = 0ULL;
        sides->edge_ms = 0ULL;
    }
    // the rest on the edge reached: the pane displayed, looked at again a rest later
    if ((sides->edge_ms != 0ULL) && (now_ms >= sides->edge_ms))
    {
        sides->edge_ms = 0ULL;
        if (has_pane && side_menu->panes->collapsed)
        {
            // the displayed pane is over the edge, and the edge and the place of the pointer on it go
            EMBED_CALL(sides_collapsed_set, SidesCtx, .sides = sides, .side_menu = side_menu, .collapsed = 0,
                       .still = args->still, .time_ms = now_ms);
            sides->over_edge = 0;
            sides->edge_off_ms = 0ULL;
            sides->over_pane = 1;
            sides->collapse_ms = 0ULL;
            changed = 1;
        }
    }
    // the rest on an icon reached: its tool's pane displayed as a preview, what showed before saved where no preview is
    if ((sides->icon_ms != 0ULL) && (now_ms >= sides->icon_ms))
    {
        sides->icon_ms = 0ULL;
        if (!sides->previewing)
        {
            sides->previewing = 1;
            sides->before_displayed = side_menu->panes->displayed;
            sides->before_collapsed = side_menu->panes->collapsed;
        }
        sides->previewed = sides->icon;
        changed = (side_menu->panes->displayed != sides->icon) || side_menu->panes->collapsed;
        // a pane where none showed comes in from where a collapsed one is
        if (!has_pane)
        {
            sides->slide = (Slide){.from = FIXED_ONE, .to = FIXED_ONE, .curve = CURVE_BEAD};
        }
        side_menu->panes->displayed = sides->icon;
        EMBED_CALL(sides_collapsed_set, SidesCtx, .sides = sides, .side_menu = side_menu, .collapsed = 0,
                   .still = args->still, .time_ms = now_ms);
        sides->collapse_ms = 0ULL;
    }
    // a pane that stays has no wait to collapse
    if (sides->held)
    {
        sides->collapse_ms = 0ULL;
    }
    // the wait to collapse, reached. The pane collapses where the pointer is on neither it nor the side_menu and no
    // menu is open. Else the code looks at it again a rest later
    if ((sides->collapse_ms != 0ULL) && (now_ms >= sides->collapse_ms))
    {
        sides->collapse_ms = 0ULL;
        if (EMBED_CALL(sides_has_pane, SidesCtx, .side_menu_read = side_menu) && !side_menu->panes->collapsed)
        {
            if (sides->over_pane || sides->over_strip || args->menu_open)
            {
                sides->collapse_ms = now_ms + SIDES_REST_MS;
            }
            else if (sides->previewing)
            {
                // a preview the pointer left: what showed before it displayed again
                sides->previewing = 0;
                side_menu->panes->displayed = sides->before_displayed;
                EMBED_CALL(sides_collapsed_set, SidesCtx, .sides = sides, .side_menu = side_menu,
                           .collapsed = sides->before_collapsed, .still = args->still, .time_ms = now_ms);
                sides->collapse_ms = now_ms + SIDES_REST_MS;
                changed = 1;
            }
            else
            {
                EMBED_CALL(sides_collapsed_set, SidesCtx, .sides = sides, .side_menu = side_menu, .collapsed = 1,
                           .still = args->still, .time_ms = now_ms);
                changed = 1;
            }
        }
    }
    return changed;
}

unsigned long long sides_next_deadline_ms(const SidesCfg *args)
{
    const Sides *const sides = args->sides_read;
    const unsigned long long waits[4] = {sides->collapse_ms, sides->edge_ms, sides->edge_off_ms, sides->icon_ms};
    unsigned long long earliest = 0ULL;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if ((waits[at] != 0ULL) && ((earliest == 0ULL) || (waits[at] < earliest)))
        {
            earliest = waits[at];
        }
    }
    return earliest;
}

int sides_away(const SidesCfg *args)
{
    return EMBED_CALL(sides_away_at, SidesCtx, .sides_read = args->sides_read, .time_ms = args->time_ms);
}

unsigned long long sides_slide_end_ms(const SidesCfg *args)
{
    return EMBED_CALL(autohide_slide.slide_end_ms, AutohideSlideCfg, .slide = &args->sides_read->slide,
                      .time_ms = args->time_ms, .lasts_ms = SIDES_SLIDE_MS);
}

int sides_is(const SidesCfg *args)
{
    return EMBED_CALL(sides_has_pane, SidesCtx, .side_menu_read = args->side_menu_read) &&
           (!args->side_menu_read->panes->collapsed ||
            (EMBED_CALL(window_sides.slide_end_ms, SidesCfg, .sides_read = args->sides_read,
                        .time_ms = args->time_ms) != 0ULL));
}
