// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// side_menu.h: the tool side_menu down the left edge of the window, with one icon for each tool window.
//
// The top group goes down from the head of the side_menu: Explorer, Search, Structure, Commit and the more menu. The
// foot group goes up from its foot: Run, Debug, Terminal, Profile, Containers, Database, Comms, Problems, Tests, Git
// and Runs. Each tool is a bead of water on the glass of the side_menu over its icon. The side_menu draws the icon of
// a window that shows in signal, and the icon under the pointer bright. A press on a tool flattens its bead, and the
// release springs it back (side_menu.c)
#ifndef WINDOW_STRIP_H
#define WINDOW_STRIP_H
#include "button.h"
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "icons.h"
#include "palette.h"

typedef struct SideMenuFrameRasterCfg SideMenuFrameRasterCfg;
typedef struct SideMenuFrameCfg SideMenuFrameCfg;
typedef struct SideMenuFrameXCfg SideMenuFrameXCfg;
typedef struct SideMenuCfg SideMenuCfg;
typedef struct SideMenuInitCfg SideMenuInitCfg;

// no tool. Then the sizes in the pixels of the page: the padding of the side_menu at its head and foot, and the side
// of a button. Then the gap between buttons, the corner radius of a button, and the side of its icon. Last, the line
// width of the icon in the units of the icon
#define SIDE_MENU_NONE (-1)
#define SIDE_MENU_PAD 6
#define SIDE_MENU_BUTTON 31
// the most tools that the side menu holds. The side keeps a pane state for each of them
#define SIDE_MENU_TOOLS_MAX 24u
// each tool has a bit in the window light of the side menu
_Static_assert(SIDE_MENU_TOOLS_MAX <= 32u, "SIDE_MENU_TOOLS_MAX passes the 32 bits of window_lit");
#define SIDE_MENU_BUTTON_GAP 4
#define SIDE_MENU_BUTTON_RADIUS 6
#define SIDE_MENU_ICON 20
#define SIDE_MENU_STROKE 1.1f
// The bead over a button bends what is under it evenly out to two thirds of the bead's side, and more past that. An
// icon wider than two thirds of the button bends at its edges
_Static_assert((3 * SIDE_MENU_ICON) <= (2 * SIDE_MENU_BUTTON),
               "SIDE_MENU_ICON passes two thirds of SIDE_MENU_BUTTON, where the bead bends the icon's edges");

// the mark's side in the page's pixels and how far in from the button's corner it is
#define SIDE_MENU_MARK 6
#define SIDE_MENU_MARK_IN 7

// the groups a tool is in
#define TOOL_TOP 0u
#define TOOL_FOOTER 1u

// A tool of the side_menu: its name, the name of its icon and the catalog ID of its label. Then the ID of the command
// that displays it, empty where no command displays it, and its catalog row holds its keys. Then its group, and
// whether it opens a menu in place of a window of its own. Last, whether its window is the side pane beside the editor
typedef struct
{
    const char *name;
    const char *glyph;
    const char *label;
    const char *command;
    unsigned int group;
    int menu;
    int side;
} Tool;

// Where a tool's pane docks: the side at the left of the work, the panel at its foot, or the side at its right. A tool
// whose window is the side pane docks at the left until a call moves it, and every other tool at the foot. The last
// value gives a tool that dock back
#define TOOL_DOCK_LEFT 0u
#define TOOL_DOCK_BOTTOM 1u
#define TOOL_DOCK_RIGHT 2u
#define TOOL_DOCK_OWN 3u

// The tool whose pane shows in each part of the work, SIDE_MENU_NONE for none. The parts are the side at the left, the
// panel at the foot, and the side at the right. `collapsed` is 1 where the pane of the left side gave its width back to
// the editor
typedef struct
{
    int displayed;
    int foot;
    int right;
    int collapsed;
} SidePanes;

// The side_menu:
//   - the tool that the pointer is on, SIDE_MENU_NONE for none.
//   - the tools whose panes show. The program that holds the side_menu keeps them, and they last as long as the
//     side_menu. The tool of the side is unlit while its pane has no width.
//   - a bit for each tool with a mark in the color of an error, and a bit for each tool with a mark in signal. Bit n
//     is the tool at n among the tools. The program sets them.
//   - a bit for each tool whose window is open apart from the side, as the panel of the terminal is. Bit n lights the
//     tool at n among the tools as a tool whose window shows.
//   - the tools, the top group then the foot group, and how many. The program that holds the side_menu gives them
//     after side_menu_init, and they last as long as the side_menu. The side_menu uses SIDE_MENU_TOOLS_MAX of them at
//     most.
//   - the dock that a call set for each tool, by its place among the tools. It is one more than its TOOL_DOCK_*, and 0
//     where no call set one. Then the tool docks where its window is.
typedef struct
{
    int pointed;
    SidePanes *panes;
    unsigned int marks_error;
    unsigned int marks_signal;
    unsigned int window_lit;
    const Tool *tools;
    unsigned int tools_count;
    unsigned char docks[SIDE_MENU_TOOLS_MAX];
} SideMenu;

// A side_menu that points at no tool and shows no tool, its beads at rest. It has no tools and no dock set. It reads
// and changes the panes of `panes`, which the call sets to none
void side_menu_init(const SideMenuInitCfg *args);
// the rectangle of the button of the tool `at` of `side_menu_read` in the frame's side_menu. A side_menu with no tools
// has an empty button
Rect side_menu_button(const SideMenuCfg *args);
// the dock of the tool `at` of `side_menu_read`, one of TOOL_DOCK_*. A tool past the tools docks at the foot
unsigned int side_menu_dock(const SideMenuCfg *args);
// the tool `at` of `side_menu` docked at `dock`, one of TOOL_DOCK_*. A tool past the tools or a dock past
// TOOL_DOCK_OWN changes nothing
void side_menu_dock_set(const SideMenuCfg *args);
// the beads of the tools, to read. A program has one side_menu, and side_menu.c keeps its beads
const Buttons *side_menu_buttons(const SideMenuCfg *args);
// the tool of `side_menu_read` whose button holds the pixel at x, y: 1 with its place into `at`, else 0
int side_menu_hit(const SideMenuFrameCfg *args);
// the pointer moved to x, y: the tool it is on marked: 1 where that changed
int side_menu_move(const SideMenuFrameXCfg *args);
// the pointer gone from the window: no tool pointed
void side_menu_leave(const SideMenuFrameXCfg *args);
// a press on the tool `at` at `time_ms` flattens its bead; the press let go at `time_ms` springs it back
void side_menu_press(const SideMenuFrameXCfg *args);
void side_menu_release(const SideMenuFrameXCfg *args);
// the side_menu drawn at `time_ms`:
//   - the icon of each tool, in signal where its window shows, and bright under the pointer.
//   - the mark of each tool that has one, in the color of the error or in signal.
//   - the bead of each tool over its icon, as its press is.
void side_menu_draw(const SideMenuFrameRasterCfg *args);
struct SideMenuFrameRasterCfg
{
    const WindowFrame *frame;
    Raster *raster;
    const Palette *palette;
    const SideMenu *side_menu_read;
    unsigned long long time_ms;
};

struct SideMenuFrameCfg
{
    const SideMenu *side_menu_read;
    const WindowFrame *frame;
    int x;
    int y;
    unsigned int *at_pointer;
};

struct SideMenuFrameXCfg
{
    SideMenu *side_menu;
    const WindowFrame *frame;
    int x;
    int y;
    int at;
    unsigned long long time_ms;
};

struct SideMenuCfg
{
    SideMenu *side_menu;
    const SideMenu *side_menu_read;
    unsigned int at;
    const WindowFrame *frame;
    const Rect *strip;
    unsigned int dock;
};

struct SideMenuInitCfg
{
    SideMenu *side_menu;
    SidePanes *panes;
};

typedef struct
{
    void (*init)(const SideMenuInitCfg *args);
} SideMenuInitNs;
EMBED_TABLE_LAYOUT(SideMenuInitNs, init);
EMBED_TABLE_STORAGE SideMenuInitNs side_menu_table EMBED_UNUSED = {
    .init = side_menu_init,
};

typedef struct
{
    Rect (*button)(const SideMenuCfg *args);
    unsigned int (*dock)(const SideMenuCfg *args);
    void (*dock_set)(const SideMenuCfg *args);
    const Buttons *(*buttons)(const SideMenuCfg *args);
} SideMenuNs;
EMBED_TABLE_LAYOUT(SideMenuNs, button, dock, dock_set, buttons);
EMBED_TABLE_STORAGE SideMenuNs window_side_menu EMBED_UNUSED = {
    .button = side_menu_button,
    .dock = side_menu_dock,
    .dock_set = side_menu_dock_set,
    .buttons = side_menu_buttons,
};

typedef struct
{
    int (*hit)(const SideMenuFrameCfg *args);
} SideMenuFrameNs;
EMBED_TABLE_LAYOUT(SideMenuFrameNs, hit);
EMBED_TABLE_STORAGE SideMenuFrameNs side_menu_frame EMBED_UNUSED = {
    .hit = side_menu_hit,
};

typedef struct
{
    int (*move)(const SideMenuFrameXCfg *args);
    void (*leave)(const SideMenuFrameXCfg *args);
    void (*press)(const SideMenuFrameXCfg *args);
    void (*release)(const SideMenuFrameXCfg *args);
} SideMenuFrameXNs;
EMBED_TABLE_LAYOUT(SideMenuFrameXNs, move, leave, press, release);
EMBED_TABLE_STORAGE SideMenuFrameXNs side_menu_frame_x EMBED_UNUSED = {
    .move = side_menu_move,
    .leave = side_menu_leave,
    .press = side_menu_press,
    .release = side_menu_release,
};

typedef struct
{
    void (*draw)(const SideMenuFrameRasterCfg *args);
} SideMenuFrameRasterNs;
EMBED_TABLE_LAYOUT(SideMenuFrameRasterNs, draw);
EMBED_TABLE_STORAGE SideMenuFrameRasterNs side_menu_frame_raster EMBED_UNUSED = {
    .draw = side_menu_draw,
};

#endif
