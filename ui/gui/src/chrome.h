// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chrome.h: the parts of a window round its view. First come the lattice's ground and the base of each frame, and the
// claim that takes the edges away. Then come the strip down the left and the side pane. Last come the beads of the bar
// and of the controls, and the wordmark. Each program that draws such a window holds one record of them. The frame, the
// glyphs and the palette stay the program's own, and each call takes them from it (chrome.c)
#ifndef GUI_CHROME_H
#define GUI_CHROME_H
#include "../../../includes/window/base.h"
#include "../../../includes/window/button.h"
#include "../../../includes/window/claim.h"
#include "../../../includes/window/docks.h"
#include "../../../includes/window/ground.h"
#include "../../../includes/window/side_menu.h"
#include "../../../includes/window/sides.h"
#include "../../../includes/window/top_menu.h"
#include "../../../includes/window/wordmark.h"
#include "../../../includes/window_thread/window_thread_calls.h"
#include "embed_dispatch_layout.h"
#include "menubar.h"
#include "stages.h"
#include "statusbar.h"

typedef struct GuiChromeCfg GuiChromeCfg;

// The chrome. It holds the base every frame starts from. chrome.c keeps the lattice's ground under it and the wordmark.
// It also keeps the base that the last whole frame put down.
//
// Then the claim, and whether its slides or the beads ran at the last tick. Then the stages of the movement, the stage
// on show, NULL at rest, and whether the next layout sets out the stages again. Then the strip, the side pane and the
// terminal panel's arrival. Then the bar's beads, the bar's tool under the pointer, and the controls' beads.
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
    GuiStages stages;
    const GuiStage *stage;
    int stages_stale;
    SideMenu side_menu;
    Sides sides;
    Docks docks;
    Buttons top_menu_buttons;
    unsigned int top_menu_tool_pointed;
    Buttons controls_buttons;
    int motion_system;
    int motion_saved;
    int motion_still;
    int off_screen;
    int lattice_frozen;
    int autohide_wanted;
    int strip_edge;
    int system_title;
    unsigned int pressed;
} GuiChrome;

// What a tick or a move of the pointer gives back, as bits. The window owes a frame. The claim, the side or the panel
// moves. The slides came to rest at this tick, and the view takes its size again. The side pane's waits ended, and the
// window lays the side out again
#define GUI_CHROME_OWED 1u
#define GUI_CHROME_MOVING 2u
#define GUI_CHROME_RESTED 4u
#define GUI_CHROME_SIDES 8u

// The places of the chrome's deadlines. They are the claim's, the next stage of the slides and the next draw of the
// ground. Then the wordmark's, the waits of the side pane, and the next stage of the beads. 0 is no deadline
#define GUI_CHROME_WAKE_CLAIM 0u
#define GUI_CHROME_WAKE_SLIDE 1u
#define GUI_CHROME_WAKE_GROUND 2u
#define GUI_CHROME_WAKE_WORDMARK 3u
#define GUI_CHROME_WAKE_SIDES 4u
#define GUI_CHROME_WAKE_BEAD 5u
#define GUI_CHROME_WAKES 6u

// The chrome begun: the strip with the tools `tools`, `tools_count` of them, the side, the panel, the claim at
// `time_ms`, the wordmark, the ground and the beads. The strip shows the panes of `panes`, which last as long as the
// chrome. The chrome is all zero before the call. 1, or 0 where the ground has no place
int gui_chrome_begin(const GuiChromeCfg *args);
// The chrome let go: the ground's paint settled, and each of its parts let go. The block's parts stay the program's
void gui_chrome_end(const GuiChromeCfg *args);
// The base's tile tables taken at `width` by `height` where the base has none. Nothing else of the chrome changes. 1,
// or 0 where the block refuses the take
int gui_chrome_taken(const GuiChromeCfg *args);
// The chrome at `width` by `height` and `scale`: the base, the ground on `ground` and `ground_next`, the frame and the
// side, then the claim's layout. 1 where the ground took its place at the size
int gui_chrome_resized(const GuiChromeCfg *args);
// The frame laid out for the claim, the side's slide and the panel's arrival at `time_ms`. A movement reads its stage,
// and a rest takes the place the numbers give. The titles of `menubar` go with the frame, and NULL is no titles
void gui_chrome_layout(const GuiChromeCfg *args);
// The claim made where `on` and its switch ask, or let go. The strip's switch makes a claim of the strip alone. 1 where
// the claim changed and the frame took its layout again
int gui_chrome_claim(const GuiChromeCfg *args);
// whether the pointer at `x`, `y` is over the part that the claim shows
int gui_chrome_over(const GuiChromeCfg *args);
// Less motion as the system and the settings ask. The claim's slides go to where they end, the name goes home with no
// flight, and the lattice stays still. A movement on show takes its layout again
void gui_chrome_motion(const GuiChromeCfg *args);
// the window on the screen where `on` is 1, and off it where 0: the lattice's clock stands still while it is off
void gui_chrome_shown(const GuiChromeCfg *args);
// The wordmark of the chrome, to read
const Wordmark *gui_chrome_wordmark_read(const GuiChromeCfg *args);
// The eye home at once
void gui_chrome_wordmark_land(const GuiChromeCfg *args);
// The pane displayed, with the name on it from `time_ms`
void gui_chrome_wordmark_are(const GuiChromeCfg *args);
// The tree read: the pane leaves once its least time is past
void gui_chrome_wordmark_tree_read(const GuiChromeCfg *args);
// The paint of the lattice's ground shown where it ended. 1 where it showed, and the window then owes a frame
int gui_chrome_ground_shown(const GuiChromeCfg *args);
// One tick at the menu's state `menu_open`: the claim, the side's waits, the wordmark, the ground and the beads. The
// beads of `buttons_more_read` move with those of the chrome. The bits of GUI_CHROME_OWED and the rest
unsigned int gui_chrome_tick(const GuiChromeCfg *args);
// the chrome's deadlines into `deadlines_out`, GUI_CHROME_WAKES of them, with the beads of `buttons_more_read`
void gui_chrome_deadlines(const GuiChromeCfg *args);
// The base of a frame on `raster`. A frame of changes alone copies its part of the kept base. A stage maps its own
// base, and a frame at rest lays the base out. 1 where the base drew anew, and the program's ground image goes over it
int gui_chrome_ground(const GuiChromeCfg *args);
// the base of a whole frame kept, and the corners of the bar's, the strip's and the status bar's panes rounded
void gui_chrome_panes(const GuiChromeCfg *args);
// The parts about the view: the holes that they make, the work's outline and the strip. Then the bar with the title
// `title` and the tools `top_tools`, the controls, and the status bar of `status`. The outline takes the signal where
// `focused`
void gui_chrome_parts(const GuiChromeCfg *args);
// the large name as it is or goes, and the eye over the bar and the strip
void gui_chrome_wordmark(const GuiChromeCfg *args);
// The chrome's part of `hits`: the sizes, the border, the controls, the eye, the bar's tools and the caption. The
// clients go after those that `hits` holds
void gui_chrome_hits(const GuiChromeCfg *args);
// where the pixel `x`, `y` is on `hits_read`, one of the places HIT_*, on any thread
unsigned int gui_chrome_hit_of(const GuiChromeCfg *args);
// The shape of the pointer for the place `hit`. It is a resize arrow on a side or a corner, and the hand on a control.
// POINTER_SHAPES is for the client and the caption, where the program gives the shape
unsigned int gui_chrome_pointer_shape(const GuiChromeCfg *args);
// A press at `x`, `y` in the top band while the claim keeps the bar away. The bar shows at once with no rest and no
// slide. 1 where it showed
int gui_chrome_top_band(const GuiChromeCfg *args);
// A press that the program's hit test read as `hit`. A press on a control flattens its bead, and the system acts on it
// at the release. The control pressed, HIT_CLIENT for none
unsigned int gui_chrome_press(const GuiChromeCfg *args);
// a press on the strip's tool `at` flattens its bead
void gui_chrome_tool_press(const GuiChromeCfg *args);
// A move of the pointer to `x`, `y` at the menu's state `menu_open`: the claim, the strip and the side pane follow it.
// The bits of GUI_CHROME_OWED and GUI_CHROME_SIDES
unsigned int gui_chrome_move(const GuiChromeCfg *args);
// the pointer left the window: the claim, the side pane and the strip let it go
void gui_chrome_leave(const GuiChromeCfg *args);
// a release: each bead that a press flattened springs back, with those of `buttons_more`
void gui_chrome_release(const GuiChromeCfg *args);
struct GuiChromeCfg
{
    GuiChrome *chrome;
    const GuiChrome *chrome_read;
    WindowFrame *frame;
    const WindowFrame *frame_read;
    Raster *raster;
    Raster *ground;
    Raster *ground_next;
    Icons *icons;
    const Palette *palette;
    GuiMenubar *menubar;
    Buttons *buttons_more;
    const Buttons *buttons_more_read;
    const Tool *tools;
    unsigned int tools_count;
    SidePanes *panes;
    const TopMenuTool *top_tools;
    const char *title;
    unsigned int marked;
    int focused;
    const GuiStatus *status;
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
    int (*begin)(const GuiChromeCfg *args);
    void (*end)(const GuiChromeCfg *args);
    int (*taken)(const GuiChromeCfg *args);
    int (*resized)(const GuiChromeCfg *args);
    void (*layout)(const GuiChromeCfg *args);
    int (*claim)(const GuiChromeCfg *args);
    int (*over)(const GuiChromeCfg *args);
    void (*motion)(const GuiChromeCfg *args);
    void (*shown)(const GuiChromeCfg *args);
    unsigned int (*tick)(const GuiChromeCfg *args);
    void (*deadlines)(const GuiChromeCfg *args);
    int (*ground)(const GuiChromeCfg *args);
    void (*panes)(const GuiChromeCfg *args);
    void (*parts)(const GuiChromeCfg *args);
    void (*wordmark)(const GuiChromeCfg *args);
    void (*hits)(const GuiChromeCfg *args);
    unsigned int (*hit_of)(const GuiChromeCfg *args);
    unsigned int (*pointer_shape)(const GuiChromeCfg *args);
    int (*top_band)(const GuiChromeCfg *args);
    unsigned int (*press)(const GuiChromeCfg *args);
    void (*tool_press)(const GuiChromeCfg *args);
    unsigned int (*move)(const GuiChromeCfg *args);
    void (*leave)(const GuiChromeCfg *args);
    void (*release)(const GuiChromeCfg *args);
} GuiChromeNs;
EMBED_TABLE_LAYOUT(GuiChromeNs, begin, end, taken, resized, layout, claim, over, motion, shown, tick, deadlines, ground,
                   panes, parts, wordmark, hits, hit_of, pointer_shape, top_band, press, tool_press, move, leave,
                   release);
EMBED_TABLE_STORAGE GuiChromeNs gui_chrome EMBED_UNUSED = {
    .begin = gui_chrome_begin,
    .end = gui_chrome_end,
    .taken = gui_chrome_taken,
    .resized = gui_chrome_resized,
    .layout = gui_chrome_layout,
    .claim = gui_chrome_claim,
    .over = gui_chrome_over,
    .motion = gui_chrome_motion,
    .shown = gui_chrome_shown,
    .tick = gui_chrome_tick,
    .deadlines = gui_chrome_deadlines,
    .ground = gui_chrome_ground,
    .panes = gui_chrome_panes,
    .parts = gui_chrome_parts,
    .wordmark = gui_chrome_wordmark,
    .hits = gui_chrome_hits,
    .hit_of = gui_chrome_hit_of,
    .pointer_shape = gui_chrome_pointer_shape,
    .top_band = gui_chrome_top_band,
    .press = gui_chrome_press,
    .tool_press = gui_chrome_tool_press,
    .move = gui_chrome_move,
    .leave = gui_chrome_leave,
    .release = gui_chrome_release,
};

typedef struct
{
    int (*shown)(const GuiChromeCfg *args);
} GuiChromeGroundNs;
EMBED_TABLE_LAYOUT(GuiChromeGroundNs, shown);
EMBED_TABLE_STORAGE GuiChromeGroundNs gui_chrome_ground_table EMBED_UNUSED = {
    .shown = gui_chrome_ground_shown,
};

typedef struct
{
    const Wordmark *(*read)(const GuiChromeCfg *args);
    void (*land)(const GuiChromeCfg *args);
    void (*are)(const GuiChromeCfg *args);
    void (*tree_read)(const GuiChromeCfg *args);
} GuiChromeWordmarkNs;
EMBED_TABLE_LAYOUT(GuiChromeWordmarkNs, read, land, are, tree_read);
EMBED_TABLE_STORAGE GuiChromeWordmarkNs gui_chrome_wordmark_table EMBED_UNUSED = {
    .read = gui_chrome_wordmark_read,
    .land = gui_chrome_wordmark_land,
    .are = gui_chrome_wordmark_are,
    .tree_read = gui_chrome_wordmark_tree_read,
};

#endif
