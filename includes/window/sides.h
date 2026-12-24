// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sides.h: the side pane comes and goes as the page's panes do. It is with no wait while the pointer is on it or on the
// side_menu beside it. It collapses SIDES_REST_MS after the pointer leaves both, and its width goes back to the
// editor. Where the pointer is back on one of them then, or a menu is open, the code looks at it again a rest later.
//
// A collapsed pane comes back where the pointer rests SIDES_EDGE_REST_MS on the view's left edge. The edge is
// SIDES_EDGE pixels wide, and the pointer can be off it no longer than SIDES_EDGE_GRACE_MS at a time. A press
// on a side tool's icon shows its pane, or collapses it where it shows.
//
// The pointer at rest SIDES_ICON_REST_MS on a side tool's icon shows that tool's pane as a preview. A press on the
// icon or in the pane ends the preview, and the pane stays. Where the pointer leaves the side_menu and the pane with no
// press, the tool and the pane that showed before it come back. The tool displayed and whether its pane collapses are
// the side_menu's (sides.c)
#ifndef SIDES_H
#define SIDES_H
#include "claim.h"
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "side_menu.h"

typedef struct SidesCfg SidesCfg;

// the times in milliseconds:
//   - the pointer away before the pane collapses.
//   - its rest on the edge before the pane shows.
//   - how long it can be off the edge and still rest on it.
//   - its rest on an icon before the pane of the icon shows.
//   - the slide of the pane, up and toward the left on the ease of the page, as style.css sets it.
//
// Then the width of the edge in the pixels of the page
#define SIDES_REST_MS 700ULL
#define SIDES_EDGE_REST_MS 250ULL
#define SIDES_EDGE_GRACE_MS 120ULL
#define SIDES_ICON_REST_MS 350ULL
#define SIDES_SLIDE_MS 220ULL
#define SIDES_EDGE 12

// The waits of the pane:
//   - whether the pointer is on the pane, on the side_menu and on the edge.
//   - when the code next looks at the pane for a collapse, 0 for no wait.
//   - when the rest of the pointer on the edge shows the pane, 0 for none.
//   - when its rest on the edge ends while it is off the edge, 0 for none.
//   - the icon that the pointer rests on, SIDE_MENU_NONE for none, and when its pane shows, 0 for none.
//   - whether a preview exists, the icon that it shows, and the tool and the collapse of the pane before it.
//   - its slide: the share of its way gone, from and to, FIXED_ONE gone, over SIDES_SLIDE_MS on the ease of
//     the page. It is at rest where its two ends are the same.
//   - whether the pane stays: while it stays, no wait collapses it.
typedef struct
{
    int held;
    int over_pane;
    int over_strip;
    int over_edge;
    unsigned long long collapse_ms;
    unsigned long long edge_ms;
    unsigned long long edge_off_ms;
    int icon;
    unsigned long long icon_ms;
    int previewing;
    int previewed;
    int before_displayed;
    int before_collapsed;
    int laid_displayed;
    int laid_collapsed;
    Slide slide;
} Sides;

// the sides with no wait, rest or preview
void sides_init(const SidesCfg *args);
// the pane looked at to collapse SIDES_REST_MS after `time_ms`, as the window begins
void sides_settle(const SidesCfg *args);
// a press on the icon of the side tool `at`, or its keys. Where its pane shows, the pane collapses, and else it shows.
// The tool `at` becomes the tool of the side_menu, at rest with no wait until the pointer leaves it or the side_menu. A
// preview ends, with its pane at rest
void sides_toggle(const SidesCfg *args);
// The slide begun toward the tool and the collapse of the panes of the side_menu, where another module changed them.
// The pane is then at rest with no wait, and a preview ends. The result is 1 where they changed
int sides_follow(const SidesCfg *args);
// the pointer moved to x, y at `time_ms`. Where it is begins and ends the waits and rests of the pane. A preview that
// it leaves goes back. The result is 1 where the displayed pane changed
int sides_move(const SidesCfg *args);
// the pointer gone from the window at `time_ms`, as it leaves the pane, the side_menu and the edge
void sides_leave(const SidesCfg *args);
// a press at x, y. Where the press is on an icon or in the pane, a preview ends with its pane at rest. The result is 1
// where the press is on the icon that the preview shows, and the press then does no more
int sides_press(const SidesCfg *args);
// the waits that `time_ms` reaches, run:
//   - the pane collapses where the pointer is on neither it nor the side_menu, and no menu is open.
//   - a rest on the edge shows the pane.
//   - a rest on the icon of a tool shows its pane as a preview.
//
// The result is 1 where the displayed pane changed
int sides_tick(const SidesCfg *args);
// when the next wait ends, 0 for none
unsigned long long sides_next_deadline_ms(const SidesCfg *args);
// the share of its way that the pane went at `time_ms`, FIXED_ONE gone, 0 at rest. Then whether the side is in the
// work at `time_ms` for the tool `side_menu_read` of the side_menu, 1 or 0. A pane in its collapse keeps its width
// until its slide ends. Then when the slide ends, 0 where none runs at `time_ms`
int sides_away(const SidesCfg *args);
int sides_is(const SidesCfg *args);
unsigned long long sides_slide_end_ms(const SidesCfg *args);
struct SidesCfg
{
    Sides *sides;
    const Sides *sides_read;
    SideMenu *side_menu;
    const SideMenu *side_menu_read;
    const WindowFrame *frame;
    unsigned int at;
    int x;
    int y;
    int menu_open;
    int still;
    unsigned long long time_ms;
};

typedef struct
{
    void (*init)(const SidesCfg *args);
    void (*settle)(const SidesCfg *args);
    void (*toggle)(const SidesCfg *args);
    int (*follow)(const SidesCfg *args);
    int (*move)(const SidesCfg *args);
    void (*leave)(const SidesCfg *args);
    int (*press)(const SidesCfg *args);
    int (*tick)(const SidesCfg *args);
    unsigned long long (*next_deadline_ms)(const SidesCfg *args);
    int (*away)(const SidesCfg *args);
    int (*is)(const SidesCfg *args);
    unsigned long long (*slide_end_ms)(const SidesCfg *args);
} SidesNs;
EMBED_TABLE_LAYOUT(SidesNs, init, settle, toggle, follow, move, leave, press, tick, next_deadline_ms, away, is,
                   slide_end_ms);
EMBED_TABLE_STORAGE SidesNs window_sides EMBED_UNUSED = {
    .init = sides_init,
    .settle = sides_settle,
    .toggle = sides_toggle,
    .follow = sides_follow,
    .move = sides_move,
    .leave = sides_leave,
    .press = sides_press,
    .tick = sides_tick,
    .next_deadline_ms = sides_next_deadline_ms,
    .away = sides_away,
    .is = sides_is,
    .slide_end_ms = sides_slide_end_ms,
};

#endif
