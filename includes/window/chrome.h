// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chrome.h: the parts of a window round its view. First come the lattice's ground and the base of each frame, and the
// claim that takes the edges away. Then come the strip down the left and the side pane. Last come the beads of the bar
// and of the controls, and the wordmark. Each program that draws such a window holds one record of them. The frame, the
// glyphs and the palette stay the program's own, and each call takes them from it (chrome.c)
#ifndef WINDOW_CHROME_H
#define WINDOW_CHROME_H
#include "../window_thread/window_thread_calls.h"
#include "base.h"
#include "button.h"
#include "claim.h"
#include "docks.h"
#include "embed_dispatch_layout.h"
#include "ground.h"
#include "menubar.h"
#include "side_menu.h"
#include "sides.h"
#include "stages.h"
#include "statusbar.h"
#include "top_menu.h"
#include "wordmark.h"

typedef struct WindowChromeCfg WindowChromeCfg;

// The chrome. It holds the base every frame starts from. chrome.c keeps the lattice's ground under it and the wordmark.
// It also keeps the base that the last whole frame put down.
//
// Then the claim, and whether its slides or the beads ran at the last tick. Then the stages of the movement, the stage
// on show, NULL at rest, and whether the next layout sets out the stages again. Then the strip, the side pane and the
// terminal panel's arrival. Then the bar's tool under the pointer. chrome.c keeps the beads of the bar and the
// controls.
//
// Then less motion as the system and the settings ask it, with the two together. Then whether the window is off the
// screen, and whether the lattice stands still at the reader's wish. Then whether the claim takes the edges while the
// reader works in the view. Then whether the strip stays away until the pointer rests at the left edge. Each is a
// switch of the View menu and its setting.
//
// Then whether the system draws the title bar, its controls and the border.
// Last, the control pressed for the system to act on, HIT_CLIENT for none
typedef struct
{
    Base base;
    Autohide claim;
    int autohide_moving;
    int buttons_moving;
    WindowStages stages;
    const WindowStage *stage;
    int stages_stale;
    SideMenu side_menu;
    Sides sides;
    Docks docks;
    unsigned int top_menu_tool_pointed;
    int motion_system;
    int motion_saved;
    int motion_still;
    int off_screen;
    int lattice_frozen;
    int autohide_wanted;
    int strip_edge;
    int system_title;
    unsigned int pressed;
} WindowChrome;

// What a tick or a move of the pointer gives back, as bits. The window owes a frame. The claim, the side or the panel
// moves. The slides came to rest at this tick, and the view takes its size again. The side pane's waits ended, and the
// window lays the side out again
#define WINDOW_CHROME_OWED 1u
#define WINDOW_CHROME_MOVING 2u
#define WINDOW_CHROME_RESTED 4u
#define WINDOW_CHROME_SIDES 8u

// The places of the chrome's deadlines. They are the claim's, the next stage of the slides and the next draw of the
// ground. Then the wordmark's, the waits of the side pane, and the next stage of the beads. 0 is no deadline
#define WINDOW_CHROME_WAKE_CLAIM 0u
#define WINDOW_CHROME_WAKE_SLIDE 1u
#define WINDOW_CHROME_WAKE_GROUND 2u
#define WINDOW_CHROME_WAKE_WORDMARK 3u
#define WINDOW_CHROME_WAKE_SIDES 4u
#define WINDOW_CHROME_WAKE_BEAD 5u
#define WINDOW_CHROME_WAKES 6u

// The chrome begun: the strip with the tools `tools`, `tools_count` of them, the side, the panel, the claim at
// `time_ms`, the wordmark, the ground and the beads. The strip shows the panes of `panes`, which last as long as the
// chrome. The chrome is all zero before the call. 1, or 0 where the ground has no place
int window_chrome_begin(const WindowChromeCfg *args);
// The chrome let go: the ground's paint settled, and each of its parts let go. The block's parts stay the program's
void window_chrome_end(const WindowChromeCfg *args);
// The base's tile tables taken at `width` by `height` where the base has none. Nothing else of the chrome changes. 1,
// or 0 where the block refuses the take
int window_chrome_taken(const WindowChromeCfg *args);
// The chrome at `width` by `height` and `scale`: the base, the ground on `ground` and `ground_next`, the frame and the
// side, then the claim's layout. 1 where the ground took its place at the size
int window_chrome_resized(const WindowChromeCfg *args);
// The frame laid out for the claim, the side's slide and the panel's arrival at `time_ms`. A movement reads its stage,
// and a rest takes the place the numbers give. The titles of `menubar` go with the frame, and NULL is no titles
void window_chrome_layout(const WindowChromeCfg *args);
// The claim made where `on` and its switch ask, or let go. The strip's switch makes a claim of the strip alone. 1 where
// the claim changed and the frame took its layout again
int window_chrome_claim(const WindowChromeCfg *args);
// whether the pointer at `x`, `y` is over the part that the claim shows
int window_chrome_over(const WindowChromeCfg *args);
// Less motion as the system and the settings ask. The claim's slides go to where they end, the name goes home with no
// flight, and the lattice stays still. A movement on show takes its layout again
void window_chrome_motion(const WindowChromeCfg *args);
// the window on the screen where `on` is 1, and off it where 0: the lattice's clock stands still while it is off
void window_chrome_shown(const WindowChromeCfg *args);
// The wordmark of the chrome, to read
const Wordmark *window_chrome_wordmark_read(const WindowChromeCfg *args);
// The eye home at once
void window_chrome_wordmark_land(const WindowChromeCfg *args);
// The pane displayed, with the name on it from `time_ms`
void window_chrome_wordmark_are(const WindowChromeCfg *args);
// The tree read: the pane leaves once its least time is past
void window_chrome_wordmark_tree_read(const WindowChromeCfg *args);
// The paint of the lattice's ground shown where it ended. 1 where it showed, and the window then owes a frame
int window_chrome_ground_shown(const WindowChromeCfg *args);
// One tick at the menu's state `menu_open`: the claim, the side's waits, the wordmark, the ground and the beads. The
// beads of `buttons_more_read` move with those of the chrome. The bits of WINDOW_CHROME_OWED and the rest
unsigned int window_chrome_tick(const WindowChromeCfg *args);
// the chrome's deadlines into `deadlines_out`, WINDOW_CHROME_WAKES of them, with the beads of `buttons_more_read`
void window_chrome_deadlines(const WindowChromeCfg *args);
// The base of a frame on `raster`. A frame of changes alone copies its part of the kept base. A stage maps its own
// base, and a frame at rest lays the base out. 1 where the base drew anew, and the program's ground image goes over it
int window_chrome_ground(const WindowChromeCfg *args);
// the base of a whole frame kept, and the corners of the bar's, the strip's and the status bar's panes rounded
void window_chrome_panes(const WindowChromeCfg *args);
// The parts about the view: the holes that they make, the work's outline and the strip. Then the bar with the title
// `title` and the tools `top_tools`, the controls, and the status bar of `status`. The outline takes the signal where
// `focused`
void window_chrome_parts(const WindowChromeCfg *args);
// the large name as it is or goes, and the eye over the bar and the strip
void window_chrome_wordmark(const WindowChromeCfg *args);
// The chrome's part of `hits`: the sizes, the border, the controls, the eye, the bar's tools and the caption. The
// clients go after those that `hits` holds
void window_chrome_hits(const WindowChromeCfg *args);
// where the pixel `x`, `y` is on `hits_read`, one of the places HIT_*, on any thread
unsigned int window_chrome_hit_of(const WindowChromeCfg *args);
// The shape of the pointer for the place `hit`. It is a resize arrow on a side or a corner, and the hand on a control.
// POINTER_SHAPES is for the client and the caption, where the program gives the shape
unsigned int window_chrome_pointer_shape(const WindowChromeCfg *args);
// A press at `x`, `y` in the top band while the claim keeps the bar away. The bar shows at once with no rest and no
// slide. 1 where it showed
int window_chrome_top_band(const WindowChromeCfg *args);
// A press that the program's hit test read as `hit`. A press on a control flattens its bead, and the system acts on it
// at the release. The control pressed, HIT_CLIENT for none
unsigned int window_chrome_press(const WindowChromeCfg *args);
// a press on the strip's tool `at` flattens its bead
void window_chrome_tool_press(const WindowChromeCfg *args);
// a press on the bar's tool `at` flattens its bead
void window_chrome_top_tool_press(const WindowChromeCfg *args);
// A move of the pointer to `x`, `y` at the menu's state `menu_open`: the claim, the strip and the side pane follow it.
// The bits of WINDOW_CHROME_OWED and WINDOW_CHROME_SIDES
unsigned int window_chrome_move(const WindowChromeCfg *args);
// the pointer left the window: the claim, the side pane and the strip let it go
void window_chrome_leave(const WindowChromeCfg *args);
// a release: each bead that a press flattened springs back, with those of `buttons_more`
void window_chrome_release(const WindowChromeCfg *args);
struct WindowChromeCfg
{
    WindowChrome *chrome;
    const WindowChrome *chrome_read;
    WindowFrame *frame;
    const WindowFrame *frame_read;
    Raster *raster;
    Raster *ground;
    Raster *ground_next;
    const Palette *palette;
    WindowMenubar *menubar;
    Buttons *buttons_more;
    const Buttons *buttons_more_read;
    const Tool *tools;
    unsigned int tools_count;
    SidePanes *panes;
    const TopMenuTool *top_tools;
    const char *title;
    unsigned int marked;
    int focused;
    const WindowStatus *status;
    ViewHits *hits;
    const ViewHits *hits_read;
    unsigned long long *deadlines_out;
    unsigned int width;
    unsigned int height;
    int scale;
    int on;
    int menu_open;
    int x;
    int y;
    int at;
    unsigned int hit;
    unsigned long long time_ms;
};

typedef struct
{
    int (*begin)(const WindowChromeCfg *args);
    void (*end)(const WindowChromeCfg *args);
    int (*taken)(const WindowChromeCfg *args);
    int (*resized)(const WindowChromeCfg *args);
    void (*layout)(const WindowChromeCfg *args);
    int (*claim)(const WindowChromeCfg *args);
    int (*over)(const WindowChromeCfg *args);
    void (*motion)(const WindowChromeCfg *args);
    void (*shown)(const WindowChromeCfg *args);
    unsigned int (*tick)(const WindowChromeCfg *args);
    void (*deadlines)(const WindowChromeCfg *args);
    int (*ground)(const WindowChromeCfg *args);
    void (*panes)(const WindowChromeCfg *args);
    void (*parts)(const WindowChromeCfg *args);
    void (*wordmark)(const WindowChromeCfg *args);
    void (*hits)(const WindowChromeCfg *args);
    unsigned int (*hit_of)(const WindowChromeCfg *args);
    unsigned int (*pointer_shape)(const WindowChromeCfg *args);
    int (*top_band)(const WindowChromeCfg *args);
    unsigned int (*press)(const WindowChromeCfg *args);
    void (*tool_press)(const WindowChromeCfg *args);
    unsigned int (*move)(const WindowChromeCfg *args);
    void (*leave)(const WindowChromeCfg *args);
    void (*release)(const WindowChromeCfg *args);
} WindowChromeNs;
EMBED_TABLE_LAYOUT(WindowChromeNs, begin, end, taken, resized, layout, claim, over, motion, shown, tick, deadlines,
                   ground, panes, parts, wordmark, hits, hit_of, pointer_shape, top_band, press, tool_press, move,
                   leave, release);
EMBED_TABLE_STORAGE WindowChromeNs window_chrome EMBED_UNUSED = {
    .begin = window_chrome_begin,
    .end = window_chrome_end,
    .taken = window_chrome_taken,
    .resized = window_chrome_resized,
    .layout = window_chrome_layout,
    .claim = window_chrome_claim,
    .over = window_chrome_over,
    .motion = window_chrome_motion,
    .shown = window_chrome_shown,
    .tick = window_chrome_tick,
    .deadlines = window_chrome_deadlines,
    .ground = window_chrome_ground,
    .panes = window_chrome_panes,
    .parts = window_chrome_parts,
    .wordmark = window_chrome_wordmark,
    .hits = window_chrome_hits,
    .hit_of = window_chrome_hit_of,
    .pointer_shape = window_chrome_pointer_shape,
    .top_band = window_chrome_top_band,
    .press = window_chrome_press,
    .tool_press = window_chrome_tool_press,
    .move = window_chrome_move,
    .leave = window_chrome_leave,
    .release = window_chrome_release,
};

typedef struct
{
    void (*tool_press)(const WindowChromeCfg *args);
} WindowChromeTopMenuNs;
EMBED_TABLE_LAYOUT(WindowChromeTopMenuNs, tool_press);
EMBED_TABLE_STORAGE WindowChromeTopMenuNs window_chrome_top_menu EMBED_UNUSED = {
    .tool_press = window_chrome_top_tool_press,
};

typedef struct
{
    int (*shown)(const WindowChromeCfg *args);
} WindowChromeGroundNs;
EMBED_TABLE_LAYOUT(WindowChromeGroundNs, shown);
EMBED_TABLE_STORAGE WindowChromeGroundNs window_chrome_ground_table EMBED_UNUSED = {
    .shown = window_chrome_ground_shown,
};

typedef struct
{
    const Wordmark *(*read)(const WindowChromeCfg *args);
    void (*land)(const WindowChromeCfg *args);
    void (*are)(const WindowChromeCfg *args);
    void (*tree_read)(const WindowChromeCfg *args);
} WindowChromeWordmarkNs;
EMBED_TABLE_LAYOUT(WindowChromeWordmarkNs, read, land, are, tree_read);
EMBED_TABLE_STORAGE WindowChromeWordmarkNs window_chrome_wordmark_table EMBED_UNUSED = {
    .read = window_chrome_wordmark_read,
    .land = window_chrome_wordmark_land,
    .are = window_chrome_wordmark_are,
    .tree_read = window_chrome_wordmark_tree_read,
};

#endif
