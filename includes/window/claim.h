// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// claim.h: the claim. While the reader edits, the work takes the bar's row, the side_menu's column and the status
// bar's row. It also saves the frame's gap on every side. Inside the work, the editor's text takes the tabs row's
// inset and the minimap's. A pointer at rest within three gaps of an edge brings that edge's part back. The parts are
// the status bar at the foot, the bar at the head, the side_menu at the left and the minimap at the right.
//
// In the controls' corner, the three controls come alone as a tab. A ghost of them shows as soon as the pointer slows
// in the corner. A part goes back a linger after the pointer leaves it. One edge's part comes only once another's
// goes. The tabs row is a claim of its own inside the work. A rest in the band under the head's brings it, and the
// head's rest leaves it away.
//
// A pointer that crosses a gap faster than the criterion only passes through, and it does not rest. Every number that
// the parts move on runs from 0 to 1 and back on one curve over one slide, as the page's claim does. The claim saves
// the numbers and the timers, and says when it next wants the clock. The frame positions the parts for the numbers
// (claim.c)
#ifndef AUTOHIDE_H
#define AUTOHIDE_H
#include "embed_dispatch_layout.h"
#include "frame.h"

typedef struct AutohidePointerCfg AutohidePointerCfg;
typedef struct AutohideWidthCfg AutohideWidthCfg;
typedef struct AutohideTableCfg AutohideTableCfg;
typedef struct AutohideTargetCfg AutohideTargetCfg;
typedef struct AutohideStateCfg AutohideStateCfg;
typedef struct AutohideOnCfg AutohideOnCfg;
typedef struct AutohideCfg AutohideCfg;
typedef struct AutohideStillCfg AutohideStillCfg;
typedef struct AutohideShareCfg AutohideShareCfg;
typedef struct AutohideSlideCfg AutohideSlideCfg;

// the edges whose parts a rest brings back, and none. The tabs row is a claim of its own inside the work, brought
// back by a rest in the band under the head's
#define AUTOHIDE_NONE 0u
#define AUTOHIDE_TOP 1u
#define AUTOHIDE_BOTTOM 2u
#define AUTOHIDE_LEFT 3u
#define AUTOHIDE_RIGHT 4u
#define AUTOHIDE_CONTROLS 5u
#define AUTOHIDE_TABS 6u
// the delay before a part shows, the delay before it hides after the pointer leaves it, and the duration of a slide.
// Then the window of the path of the pointer that the speed uses. Then the speed, in pixels a millisecond, past which
// the pointer only passes through. Then how many gaps in from an edge its band reaches. Then the points of the path
// of the pointer that the claim keeps
#define AUTOHIDE_SHOW_DELAY_MS 300ULL
#define AUTOHIDE_HIDE_DELAY_MS 450ULL
#define AUTOHIDE_ANIMATION_MS 300ULL
#define AUTOHIDE_TRAIL_WINDOW_MS 50ULL
#define AUTOHIDE_SPEED_THRESHOLD 0.5f
// the pixels that a hand at rest moves the pointer. The pace does not count them as travel
#define AUTOHIDE_TREMOR_PX 4
#define AUTOHIDE_ADJACENT 3
#define AUTOHIDE_TRAIL 16u
// The lag a pane's far edge trails its front edge by. The frame reads a bead's slide a second time this many
// milliseconds behind the clock, at its start where the lag reaches before it. The pane stretches between the two
// readings. A bead's slide runs the lag past its end: the far edge catches up before the slides rest
#define AUTOHIDE_LAG_MS 40ULL

// A slide: a number of FIXED_ONE that runs from `from` to `to` from `start_ms`, over its length on its curve. The
// length is AUTOHIDE_ANIMATION_MS of the claim, on the ease of the page. A slide whose ends are one is at them.
//
// The slide of a bead also keeps the speed that it starts with, in FIXED_ONE a length of the slide. A slide that
// the claim sends on from mid-way then keeps its speed. `curve` is the curve of the slide, and a caller can replace
// the ease with another curve
typedef struct
{
    int from;
    int to;
    unsigned long long start_ms;
    int velocity;
    unsigned int curve;
} Slide;

// The curves of a slide. The ease of the page is cubic-bezier(0.25, 0.1, 0.25, 1), and its ease-out is
// cubic-bezier(0, 0, 0.58, 1). The bead is a damped spring that moves as a bead of water on glass moves. The bead
// starts from rest, goes past its end by about 5 percent, and settles at its end as the slide ends. The number of a
// bead can pass FIXED_ONE. For that reason, a slide that sets an opacity does not use the bead
#define CURVE_EASE 0u
#define CURVE_EASE_OUT 1u
#define CURVE_BEAD 2u

// A sample of the pointer's path: its position and time
typedef struct
{
    int x;
    int y;
    unsigned long long time_ms;
} TrailPoint;

// The claim. It holds whether it holds, the edge whose part shows, the edge that waits for that part to hide, and the
// deadline that shows it. It holds the edge of the pointer and the edge of the armed show deadline, with that
// deadline. It holds the hide deadline and the preview deadline of the controls. Each deadline is 0 while disarmed.
//
// It holds whether the ghost of the controls shows, and whether the pointer is over the shown part after its last
// move. It holds where the pointer is, and its path over the last span. It holds the slides: the claim, the reveal of
// each edge and the way down of the controls. The inset of each edge and the opacity of the controls are slides too.
//
// It holds the grown share of each slat and its last read reveal. It holds the point of each edge that its slat
// pulls from, -1 where there is none. It holds whether the user asks for less motion. It holds how many times the
// claim sent a slide to a new place, which tells when the stages from them are out of date.
//
// A claim of the strip alone takes only the side_menu's column. Only a rest at the left edge brings a part, the strip.
// Its own slide runs while any claim holds, and the other slide only while the whole claim holds
typedef struct
{
    int still;
    unsigned int sent;
    int autohidden;
    int left_alone;
    Slide claim_left;
    unsigned int displayed;
    unsigned int waiting;
    unsigned long long pending_show_deadline_ms;
    unsigned int zone_now;
    unsigned int show_zone;
    unsigned long long show_deadline_ms;
    unsigned long long hide_deadline_ms;
    unsigned long long preview_deadline_ms;
    int over_parts;
    int pointer_x;
    int pointer_y;
    TrailPoint trail[AUTOHIDE_TRAIL];
    unsigned int trail_count;
    Slide claim;
    Slide reveal_top;
    Slide reveal_bottom;
    Slide reveal_left;
    Slide reveal_right;
    Slide reveal_tabs;
    Slide reveal_down;
    Slide inset_top;
    Slide inset_left;
    Slide inset_bottom;
    Slide controls_alpha;
    int grown_top;
    int grown_left;
    int grown_bottom;
    int last_top;
    int last_left;
    int last_bottom;
    int pulled_top;
    int pulled_left;
    int pulled_bottom;
} Autohide;

// the ease curve of the page, cubic-bezier(0.25, 0.1, 0.25, 1), and its ease-out, cubic-bezier(0, 0, 0.58, 1), at
// `share` of the way, 0 to FIXED_ONE. The result is its number, 0 to FIXED_ONE, from a table of the curve at
// sixty-four steps. A step between two entries is a straight line
int window_ease(const AutohideShareCfg *args);
int window_ease_out(const AutohideShareCfg *args);
// a CSS cubic-bezier(x1, y1, x2, y2) made into a table of its number at each of EASE_STEPS steps of the way. Its
// ends are 0 and FIXED_ONE. The second call reads such a table at `share` of the way, 0 to FIXED_ONE. A step
// between two entries is a straight line
#define EASE_STEPS 64u
void window_ease_table_init(const AutohideTableCfg *args);
int window_ease_table_read(const AutohideShareCfg *args);
// the number of a slide at `time_ms`. The slide is `lasts_ms` long, AUTOHIDE_ANIMATION_MS where 0, on `curve`, the
// ease of the page where 0. The second call sends the slide of the claim to `to` from where it is now. It starts after
// `delay_ms`. A slide that already goes to `to` keeps on
int window_slide_at(const AutohideSlideCfg *args);
void window_slide_to(const AutohideTargetCfg *args);
// whether a slide still runs at `time_ms`, and when it ends where it runs, 0 where it does not. The slide of a bead
// runs AUTOHIDE_LAG_MS past its length. That is the lag of its far edge
int window_slide_running(const AutohideSlideCfg *args);
unsigned long long window_slide_end_ms(const AutohideSlideCfg *args);
// a slide's number AUTOHIDE_LAG_MS before `time_ms`, its start's where the lag reaches before the slide
int slide_lag_at(const AutohideSlideCfg *args);

// a claim that does not hold, each number at 0 and the controls whole
void autohide_init(const AutohideStillCfg *args);
// less motion, on or off. With less motion on, each slide is at its end, and a slide that runs ends there. A part that
// waits for the shown part to go then comes as soon as a caller asks for it
void autohide_still(const AutohideStillCfg *args);
// The claim made or let go: let go, every part goes back. A claim of the strip alone takes back a part of another
// edge that shows
void autohide_set(const AutohideOnCfg *args);
// the edge whose band holds the pointer at x, y, for a window `width` by `height` at `scale`. Its controls are
// `controls_width` wide. The edge is the corner of the controls, the head, the foot, the left, the right, or none
unsigned int autohide_zone(const AutohideWidthCfg *args);
// the pointer moved to x, y in `zone`, with `over_parts` 1 where it is over the shown part. The call arms the show
// deadline or arms it again, shows or hides the preview, and arms or disarms the hide deadline. With `menu_open` the
// claim holds, and no part comes. The shown part then stays for a linger that starts again at each move
void autohide_move(const AutohidePointerCfg *args);
// `zone`'s part displayed at once for a press at x, y: no rest and no slide, every slide located at its target
void autohide_show_now(const AutohidePointerCfg *args);
// the pointer gone out of the window: the show and preview deadlines disarmed
void autohide_leave(const AutohideStillCfg *args);
// each expired deadline runs. The show deadline reveals its edge. The hide deadline hides the shown part, except where
// the pointer is over it or `menu_open`. The pending deadline shows the edge that waits, and the preview shows. The
// call gives 1 where anything changed
int autohide_step(const AutohideStateCfg *args);
// the claim's earliest deadline, 0 for none; the next frame's while a slide runs
unsigned long long autohide_next_deadline_ms(const AutohideCfg *args);
// whether any slide runs at `time_ms`; and when the last of them ends, `time_ms` where none runs
int window_autohide_moving(const AutohideCfg *args);
unsigned long long autohide_animation_end_ms(const AutohideCfg *args);
// the numbers at `time_ms` for the frame. They are the number of each slide and the lagged number of each reveal.
// They are the grown share of each slat, which comes in as its reveal and goes as it grew, whole outside the claim.
// They are the points that the slats pull from. With less motion on, each lagged number is the number of its reveal
void autohide_numbers(const AutohideStateCfg *args);
struct AutohidePointerCfg
{
    unsigned long long now_ms;
    Autohide *claim;
    int x;
    int y;
    unsigned int zone;
    int over_parts;
    int menu_open;
};

// the window's sides, the scale, the controls' width, the pixel asked about, and the work's inside top, under which
// the tabs row's band begins. A work of one view has no tabs row, and `single_view` 1 then gives no band to the row
struct AutohideWidthCfg
{
    unsigned int width;
    unsigned int height;
    int scale;
    int controls_width;
    int x;
    int y;
    int work_top;
    int single_view;
};

struct AutohideTableCfg
{
    int *table;
    double x1;
    double y1;
    double x2;
    double y2;
};

// A slide sent to `to`: after `delay_ms`, at `time_ms` or the clock's now where 0, over `lasts_ms` or the claim's own
// AUTOHIDE_ANIMATION_MS where 0
struct AutohideTargetCfg
{
    Slide *slide_out;
    int to;
    unsigned long long delay_ms;
    unsigned long long time_ms;
    unsigned long long lasts_ms;
};

struct AutohideStateCfg
{
    unsigned long long time_ms;
    Autohide *claim;
    AutohideNumbers *numbers;
    int menu_open;
};

// the claim made or let go, and with `left_alone` a claim of the strip alone
struct AutohideOnCfg
{
    unsigned long long now_ms;
    Autohide *claim;
    int on;
    int left_alone;
};

struct AutohideCfg
{
    unsigned long long time_ms;
    const Autohide *autohide_read;
};

struct AutohideStillCfg
{
    unsigned long long now_ms;
    Autohide *claim;
    int still;
};

struct AutohideShareCfg
{
    int share;
    const int *table_read;
};

struct AutohideSlideCfg
{
    const Slide *slide;
    unsigned long long time_ms;
    unsigned long long lasts_ms;
    unsigned int curve;
};

typedef struct
{
    int (*ease)(const AutohideShareCfg *args);
    int (*ease_out)(const AutohideShareCfg *args);
    int (*ease_table_read)(const AutohideShareCfg *args);
} AutohideShareNs;
EMBED_TABLE_LAYOUT(AutohideShareNs, ease, ease_out, ease_table_read);
EMBED_TABLE_STORAGE AutohideShareNs autohide_share EMBED_UNUSED = {
    .ease = window_ease,
    .ease_out = window_ease_out,
    .ease_table_read = window_ease_table_read,
};

typedef struct
{
    void (*ease_table_init)(const AutohideTableCfg *args);
} AutohideTableNs;
EMBED_TABLE_LAYOUT(AutohideTableNs, ease_table_init);
EMBED_TABLE_STORAGE AutohideTableNs autohide_table EMBED_UNUSED = {
    .ease_table_init = window_ease_table_init,
};

typedef struct
{
    int (*slide_at)(const AutohideSlideCfg *args);
    int (*slide_running)(const AutohideSlideCfg *args);
    unsigned long long (*slide_end_ms)(const AutohideSlideCfg *args);
    int (*lag_at)(const AutohideSlideCfg *args);
} AutohideSlideNs;
EMBED_TABLE_LAYOUT(AutohideSlideNs, slide_at, slide_running, slide_end_ms, lag_at);
EMBED_TABLE_STORAGE AutohideSlideNs autohide_slide EMBED_UNUSED = {
    .slide_at = window_slide_at,
    .slide_running = window_slide_running,
    .slide_end_ms = window_slide_end_ms,
    .lag_at = slide_lag_at,
};

typedef struct
{
    void (*slide_to)(const AutohideTargetCfg *args);
} AutohideTargetNs;
EMBED_TABLE_LAYOUT(AutohideTargetNs, slide_to);
EMBED_TABLE_STORAGE AutohideTargetNs autohide_target EMBED_UNUSED = {
    .slide_to = window_slide_to,
};

typedef struct
{
    void (*init)(const AutohideStillCfg *args);
    void (*still)(const AutohideStillCfg *args);
    void (*leave)(const AutohideStillCfg *args);
} AutohideStillNs;
EMBED_TABLE_LAYOUT(AutohideStillNs, init, still, leave);
EMBED_TABLE_STORAGE AutohideStillNs autohide_still_table EMBED_UNUSED = {
    .init = autohide_init,
    .still = autohide_still,
    .leave = autohide_leave,
};

typedef struct
{
    void (*set)(const AutohideOnCfg *args);
} AutohideOnNs;
EMBED_TABLE_LAYOUT(AutohideOnNs, set);
EMBED_TABLE_STORAGE AutohideOnNs autohide_on EMBED_UNUSED = {
    .set = autohide_set,
};

typedef struct
{
    unsigned int (*zone)(const AutohideWidthCfg *args);
} AutohideWidthNs;
EMBED_TABLE_LAYOUT(AutohideWidthNs, zone);
EMBED_TABLE_STORAGE AutohideWidthNs autohide_width EMBED_UNUSED = {
    .zone = autohide_zone,
};

typedef struct
{
    void (*move)(const AutohidePointerCfg *args);
    void (*show_now)(const AutohidePointerCfg *args);
} AutohidePointerNs;
EMBED_TABLE_LAYOUT(AutohidePointerNs, move, show_now);
EMBED_TABLE_STORAGE AutohidePointerNs autohide_pointer EMBED_UNUSED = {
    .move = autohide_move,
    .show_now = autohide_show_now,
};

typedef struct
{
    int (*step)(const AutohideStateCfg *args);
    void (*numbers)(const AutohideStateCfg *args);
} AutohideStateNs;
EMBED_TABLE_LAYOUT(AutohideStateNs, step, numbers);
EMBED_TABLE_STORAGE AutohideStateNs autohide_state EMBED_UNUSED = {
    .step = autohide_step,
    .numbers = autohide_numbers,
};

typedef struct
{
    unsigned long long (*next_deadline_ms)(const AutohideCfg *args);
    int (*moving)(const AutohideCfg *args);
    unsigned long long (*animation_end_ms)(const AutohideCfg *args);
} AutohideNs;
EMBED_TABLE_LAYOUT(AutohideNs, next_deadline_ms, moving, animation_end_ms);
EMBED_TABLE_STORAGE AutohideNs autohide EMBED_UNUSED = {
    .next_deadline_ms = autohide_next_deadline_ms,
    .moving = window_autohide_moving,
    .animation_end_ms = autohide_animation_end_ms,
};

#endif
