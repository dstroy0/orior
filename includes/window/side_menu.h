// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// side_menu.h: the tool side_menu down the left edge of the window, with one icon for each tool window.
//
// The top group goes down from the head of the side_menu: Explorer, Search, Structure, Commit and the more menu. The
// foot group goes up from its foot: Run, Debug, Terminal, Profile, Containers, Database, Comms, Problems, Tests, Git
// and Runs. Each tool is a bead of water on the glass of the side_menu over its icon. The side_menu draws the icon of
// a window that shows in signal, and the icon under the pointer bright. A press on a tool flattens its bead, and the
// release springs it back (side_menu.c)
#ifndef GUI_WINDOW_STRIP_H
#define GUI_WINDOW_STRIP_H
#include "frame.h"
#include "icons.h"
#include "palette.h"
#include "button.h"
#include "embed_dispatch_layout.h"

typedef struct GuiSideMenuFrameRasterCfg GuiSideMenuFrameRasterCfg;
typedef struct GuiSideMenuFrameCfg GuiSideMenuFrameCfg;
typedef struct GuiSideMenuFrameXCfg GuiSideMenuFrameXCfg;
typedef struct GuiSideMenuCfg GuiSideMenuCfg;
typedef struct GuiSideMenuInitCfg GuiSideMenuInitCfg;

// no tool. Then the sizes in the pixels of the page: the padding of the side_menu at its head and foot, and the side
// of a button. Then the gap between buttons, the corner radius of a button, and the side of its icon. Last, the line
// width of the icon in the units of the icon
#define GUI_SIDE_MENU_NONE (-1)
#define GUI_SIDE_MENU_PAD 6
#define GUI_SIDE_MENU_BUTTON 31
// the most tools that the side menu holds. The side keeps a pane state for each of them
#define GUI_SIDE_MENU_TOOLS_MAX 24u
#define GUI_SIDE_MENU_BUTTON_GAP 4
#define GUI_SIDE_MENU_BUTTON_RADIUS 6
#define GUI_SIDE_MENU_ICON 20
#define GUI_SIDE_MENU_STROKE 1.1f
// The bead over a button bends what is under it evenly out to two thirds of the bead's side, and more past that. An
// icon wider than two thirds of the button bends at its edges
_Static_assert((3 * GUI_SIDE_MENU_ICON) <= (2 * GUI_SIDE_MENU_BUTTON),
               "GUI_SIDE_MENU_ICON passes two thirds of GUI_SIDE_MENU_BUTTON, where the bead bends the icon's edges");

// the mark's side in the page's pixels and how far in from the button's corner it is
#define GUI_SIDE_MENU_MARK 6
#define GUI_SIDE_MENU_MARK_IN 7

// the groups a tool is in
#define GUI_TOOL_TOP 0u
#define GUI_TOOL_FOOTER 1u

// A tool of the side_menu: its name, the name of its icon, the catalog ID of its label, and the ID of the command that
// displays it. That ID is empty where no command displays it, and its catalog row holds its keys. Then its group, and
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
} GuiTool;

// the tools, the top group then the foot group, and how many (side_menu.c)
extern const GuiTool g_gui_tools[];
extern const unsigned int g_gui_tools_count;

// Where a tool's pane docks: the side at the left of the work, the panel at its foot, or the side at its right. A tool
// whose window is the side pane docks at the left until a call moves it, and every other tool at the foot. The last
// value gives a tool that dock back
#define GUI_TOOL_DOCK_LEFT 0u
#define GUI_TOOL_DOCK_BOTTOM 1u
#define GUI_TOOL_DOCK_RIGHT 2u
#define GUI_TOOL_DOCK_OWN 3u

// The side_menu:
//   - the tool that the pointer is on, and the tool whose side window shows. Then the footer tool whose pane is in
//     the panel at the foot of the work. Then the tool whose pane is in the side at the right of the work. Each is
//     GUI_SIDE_MENU_NONE for none.
//   - whether the pane of the side tool collapsed, its width back to the editor. The tool is unlit while it is so.
//   - whether the Problems tool has its mark, as it does while errors exist.
//   - how many query runs are live, and how many of those panicked. These mark the Runs tool.
//   - whether the panel of the terminal is open. That shows the Terminal tool, at `terminal_at` among the tools, as
//     the tool whose window shows.
//   - the beads of the tools.
typedef struct
{
    int pointed;
    int displayed;
    int foot;
    int right;
    int collapsed;
    int problems_marked;
    unsigned int runs_live;
    unsigned int runs_panicked;
    int terminal_open;
    unsigned int terminal_at;
    GuiButtons buttons;
} GuiSideMenu;

// a side_menu that points at no tool and shows no tool, its beads at rest
void gui_side_menu_init(const GuiSideMenuInitCfg *args);
// the rectangle of the tool `at`'s button in the frame's side_menu
GuiRect gui_side_menu_button(const GuiSideMenuCfg *args);
// the dock of the tool `at`, one of GUI_TOOL_DOCK_*
unsigned int gui_side_menu_dock(const GuiSideMenuCfg *args);
// the tool `at` docked at `dock`, one of GUI_TOOL_DOCK_*. A tool past the tools or a dock past GUI_TOOL_DOCK_OWN
// changes nothing
void gui_side_menu_dock_set(const GuiSideMenuCfg *args);
// the tool whose button holds the pixel at x, y: 1 with its place into `at`, else 0
int gui_side_menu_hit(const GuiSideMenuFrameCfg *args);
// the pointer moved to x, y: the tool it is on marked: 1 where that changed
int gui_side_menu_move(const GuiSideMenuFrameXCfg *args);
// the pointer gone from the window: no tool pointed
void gui_side_menu_leave(const GuiSideMenuFrameXCfg *args);
// a press on the tool `at` at `time_ms` flattens its bead; the press let go at `time_ms` springs it back
void gui_side_menu_press(const GuiSideMenuFrameXCfg *args);
void gui_side_menu_release(const GuiSideMenuFrameXCfg *args);
// the side_menu drawn at `time_ms`:
//   - the icon of each tool, in signal where its window shows, and bright under the pointer.
//   - the mark of the Problems tool, in the color of the error while it has its mark.
//   - the mark of the Runs tool, in signal while a run is live, and in the color of the error while a live run
//     panicked.
//   - the bead of each tool over its icon, as its press is.
void gui_side_menu_draw(const GuiSideMenuFrameRasterCfg *args);
struct GuiSideMenuFrameRasterCfg
{
    const GuiFrame *frame;
    GuiRaster *raster;
    GuiIcons *icons;
    const GuiPalette *palette;
    const GuiSideMenu *side_menu_read;
    GuiButtons *buttons;
    unsigned long long time_ms;
};

struct GuiSideMenuFrameCfg
{
    const GuiFrame *frame;
    int x;
    int y;
    unsigned int *at_pointer;
};

struct GuiSideMenuFrameXCfg
{
    GuiSideMenu *side_menu;
    const GuiFrame *frame;
    int x;
    int y;
    int at;
    unsigned long long time_ms;
};

struct GuiSideMenuCfg
{
    unsigned int at;
    const GuiFrame *frame;
    const GuiRect *strip;
    unsigned int dock;
};

struct GuiSideMenuInitCfg
{
    GuiSideMenu *side_menu;
};

typedef struct
{
    void (*init)(const GuiSideMenuInitCfg *args);
} GuiSideMenuInitNs;
EMBED_TABLE_LAYOUT(GuiSideMenuInitNs, init);
EMBED_TABLE_STORAGE GuiSideMenuInitNs gui_side_menu_table EMBED_UNUSED = {
    .init = gui_side_menu_init,
};

typedef struct
{
    GuiRect (*button)(const GuiSideMenuCfg *args);
    unsigned int (*dock)(const GuiSideMenuCfg *args);
    void (*dock_set)(const GuiSideMenuCfg *args);
} GuiSideMenuNs;
EMBED_TABLE_LAYOUT(GuiSideMenuNs, button, dock, dock_set);
EMBED_TABLE_STORAGE GuiSideMenuNs gui_side_menu EMBED_UNUSED = {
    .button = gui_side_menu_button,
    .dock = gui_side_menu_dock,
    .dock_set = gui_side_menu_dock_set,
};

typedef struct
{
    int (*hit)(const GuiSideMenuFrameCfg *args);
} GuiSideMenuFrameNs;
EMBED_TABLE_LAYOUT(GuiSideMenuFrameNs, hit);
EMBED_TABLE_STORAGE GuiSideMenuFrameNs gui_side_menu_frame EMBED_UNUSED = {
    .hit = gui_side_menu_hit,
};

typedef struct
{
    int (*move)(const GuiSideMenuFrameXCfg *args);
    void (*leave)(const GuiSideMenuFrameXCfg *args);
    void (*press)(const GuiSideMenuFrameXCfg *args);
    void (*release)(const GuiSideMenuFrameXCfg *args);
} GuiSideMenuFrameXNs;
EMBED_TABLE_LAYOUT(GuiSideMenuFrameXNs, move, leave, press, release);
EMBED_TABLE_STORAGE GuiSideMenuFrameXNs gui_side_menu_frame_x EMBED_UNUSED = {
    .move = gui_side_menu_move,
    .leave = gui_side_menu_leave,
    .press = gui_side_menu_press,
    .release = gui_side_menu_release,
};

typedef struct
{
    void (*draw)(const GuiSideMenuFrameRasterCfg *args);
} GuiSideMenuFrameRasterNs;
EMBED_TABLE_LAYOUT(GuiSideMenuFrameRasterNs, draw);
EMBED_TABLE_STORAGE GuiSideMenuFrameRasterNs gui_side_menu_frame_raster EMBED_UNUSED = {
    .draw = gui_side_menu_draw,
};

#endif
