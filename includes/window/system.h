// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// system.h: the face of the system that the window is on, the only part of the program written twice, once a system.
// That is the monitors' areas, and a window opened undecorated at a place. The window passes its events on as they
// come, and presents its pixels from a raster that it gets. Its thread wakes from another, and the code reads its
// place, changes its state, and closes it. Also the scale that the system draws it at. Nothing here takes memory: each
// window's record is the body's own (windows_window.c, x11_window.c, in the folders of the platform)
#ifndef GUI_SYSTEM_H
#define GUI_SYSTEM_H
#include "../../ui/cli/src/command_line/callback_cfg.h"
#include "../../ui/gui/src/thread.h"
#include "embed_dispatch_layout.h"
#include "gamepad.h"
#include "input_event.h"
#include "pointer.h"

typedef struct GuiSystemPositionTitleCfg GuiSystemPositionTitleCfg;
typedef struct GuiSystemTitleIconCfg GuiSystemTitleIconCfg;
typedef struct GuiSystemRasterCfg GuiSystemRasterCfg;
typedef struct GuiSystemCfg GuiSystemCfg;
typedef struct GuiSystemAreasCfg GuiSystemAreasCfg;
typedef struct GuiSystemWidthCfg GuiSystemWidthCfg;
typedef struct GuiSystemPositionCfg GuiSystemPositionCfg;
typedef struct GuiSystemPointerCfg GuiSystemPointerCfg;
typedef struct GuiSystemPadsCfg GuiSystemPadsCfg;

// A system window, as its body defines it
typedef struct GuiSystem GuiSystem;

typedef struct
{
    void *context;
    const GuiInput *input;
} GuiEachInputCfg;

// Where the system passes its events, each with the context given at the opening. That is the client sized, with the
// scale that the system draws at and the milliseconds of one refresh of its monitor. Also an input, the thread woken by
// another, and the system's request to close. Also where the pointer on the input is, as thread.h names the places, for
// the system's own drag and resize. Also the window gone off the screen, minimized or unmapped, `displayed` 0, or back
// on it, 1. Also a change in the system's wish for less motion, or in its light or dark scheme
typedef struct
{
    void (*sized)(const GuiEachWidthHeightScaleCfg *args);
    void (*input)(const GuiEachInputCfg *args);
    void (*woken)(void *context);
    void (*closing)(void *context);
    unsigned int (*hit)(const GuiEachInputCfg *args);
    void (*displayed)(const GuiEachDisplayedCfg *args);
    void (*motion)(void *context);
} GuiSystemEvents;

// the monitors that the system's calls read, at most
#define GUI_MONITORS 16u

// the monitors' areas into `areas`, sized for `max`, the system's main one first: their count
unsigned int gui_system_areas(const GuiSystemAreasCfg *args);
// the whole size of the monitor with the max pixels, and the part that a taskbar covers with the rest. That is where a
// window that fills it is. It is 0 by 0 where there is no display
void gui_system_display_max(const GuiSystemWidthCfg *args);
// a window opened undecorated at `place`, titled `title`, its events passed as `events` says with `context`: the
// window, or NULL with why given
GuiSystem *gui_system_open(const GuiSystemPositionTitleCfg *args);
// the loop run until the window closes
void gui_system_run(const GuiSystemCfg *args);
// the window closed, which the loop can do from inside an event it passes on. The system's record stays for the loop to
// read
void gui_system_close(const GuiSystemCfg *args);
// the record given back once the loop returned
void gui_system_free(const GuiSystemCfg *args);
// a second window opened undecorated at `place`, which goes anywhere on any monitor and is in front of `owner`: the
// window, or NULL with why given. It passes its events as `events` says with `context`, on the owner's loop and the
// owner's thread. It writes its pixels through the system's drawing calls. The code closes it and gives it back as any
// other, before its owner. Its close leaves the owner and its loop running
GuiSystem *gui_system_owner_open(const GuiSystemPositionTitleCfg *args);
// every event that waits, taken and passed on, with the loop not run, for a check that posts events to the window
void gui_system_pumped(const GuiSystemCfg *args);
// the system's own handle of the window, for a check to post events to
void *gui_system_native(const GuiSystemPositionCfg *args);
// the raster `raster` displayed in the client, with its description copied, and displayed again as the system asks for
// a paint of the client. Its pixels can lie in pages that the system gave, where the system can read them. Then its
// graphics device copies them into its own surface and flips it onto the screen. Else the code writes them through the
// system's drawing calls
void gui_system_present(const GuiSystemRasterCfg *args);
// the rows of `raster` that `part` spans displayed again in the client, the rest located as last displayed
void gui_system_present_part(const GuiSystemRasterCfg *args);
// the window's thread woken, from any thread
void gui_system_wake(const GuiSystemCfg *args);
// The thread that calls waits until the display's next refresh, from any thread: 1, or 0 where the system has no
// refresh to wait for. Then the caller paces itself
int gui_system_refresh_wait(void);
// The window minimized, maximized or restored, or asked to close. Also its decorations given or taken off, as
// GUI_ACT_* of thread.h names each act
void gui_system_act(const GuiSystemCfg *args);
// the window's icon given to the system as `title_icon` and `taskbar_icon`, each a raster of the icon's pixels with
// their own alpha, straight. The system copies them. On Windows they are the title's and the taskbar's icon, and on X11
// _NET_WM_ICON
void gui_system_icon(const GuiSystemTitleIconCfg *args);
// where the window is, in the system's own pixels, and whether it fills its monitor
void gui_system_on_position(const GuiSystemPositionCfg *args);
// the scale that the system draws the window at, 1 at 96 dots an inch
int gui_system_scale(const GuiSystemPositionCfg *args);
// whether the system asks for less motion: 1 where it does; a change of it comes as the `motion` event
int gui_system_motion_reduce(const GuiSystemPositionCfg *args);
// Whether the system's scheme for programs is light: 1 where it is. It is 0 where the system says dark or says
// nothing. A change of it comes as the `motion` event. Windows reads AppsUseLightTheme, X11 the name of the desktop's
// theme, and macOS the appearance of the program
int gui_system_scheme_light(const GuiSystemPositionCfg *args);
// The pointers' own surfaces, GUI_SYSTEM_POINTERS of them for the program, one for each pointer that the window shows
// at once. The hand's is 0. Each is a window of the system's over every window, which takes no input and shows its
// pointer's picture with its own alpha.
//
// A put moves the surface `at`: the picture's top left goes to x, y of the client of `system_read`. Where `picture` is
// not NULL, the code copies it first: `width` by `height` pixels, each its color multiplied by its alpha. A `shown` of
// 0 takes the surface off the screen. The first put of a surface opens it, and a surface that the system refuses shows
// nothing. The close lets every part of every surface go
#define GUI_SYSTEM_POINTERS 16u
void gui_system_pointer_put(const GuiSystemPointerCfg *args);
void gui_system_pointer_close(const GuiSystemPointerCfg *args);
struct GuiSystemPositionTitleCfg
{
    const CliWindowPosition *place;
    const char *title;
    const GuiSystemEvents *events;
    void *context;
    VerbaLinea *err_msg;
    GuiSystem *owner;
    // 1 where the window is modal: its owner takes no input while it is
    int modal;
};

struct GuiSystemTitleIconCfg
{
    GuiSystem *system;
    const GuiRaster *title_icon;
    const GuiRaster *taskbar_icon;
};

// A raster to show on the window, or the part `part` of it. The theme's colors of the window's border while it has the
// focus and while it has not come with it, 0 for no border. A system whose compositor draws the border reads neither
struct GuiSystemRasterCfg
{
    GuiSystem *system;
    const GuiRaster *raster;
    GuiRect part;
    GuiColor border_active;
    GuiColor border_inactive;
};

struct GuiSystemCfg
{
    GuiSystem *system;
    unsigned int act;
};

struct GuiSystemAreasCfg
{
    CliWindowArea *areas;
    unsigned int max;
    unsigned int *count_out;
};

struct GuiSystemWidthCfg
{
    unsigned int *width;
    unsigned int *height;
};

struct GuiSystemPositionCfg
{
    const GuiSystem *system_read;
    CliWindowPosition *position_out;
};

struct GuiSystemPointerCfg
{
    unsigned int at;
    const GuiSystem *system_read;
    const GuiColor *picture;
    unsigned int width;
    unsigned int height;
    int x;
    int y;
    int shown;
};

typedef struct
{
    void (*put)(const GuiSystemPointerCfg *args);
    void (*close)(const GuiSystemPointerCfg *args);
} GuiSystemPointerNs;
EMBED_TABLE_LAYOUT(GuiSystemPointerNs, put, close);
EMBED_TABLE_STORAGE GuiSystemPointerNs gui_system_pointer EMBED_UNUSED = {
    .put = gui_system_pointer_put,
    .close = gui_system_pointer_close,
};

typedef struct
{
    unsigned int (*areas)(const GuiSystemAreasCfg *args);
} CliSystemAreasNs;
EMBED_TABLE_LAYOUT(CliSystemAreasNs, areas);
EMBED_TABLE_STORAGE CliSystemAreasNs cli_system_areas EMBED_UNUSED = {
    .areas = gui_system_areas,
};

typedef struct
{
    void (*display_max)(const GuiSystemWidthCfg *args);
} GuiSystemWidthNs;
EMBED_TABLE_LAYOUT(GuiSystemWidthNs, display_max);
EMBED_TABLE_STORAGE GuiSystemWidthNs gui_system_width EMBED_UNUSED = {
    .display_max = gui_system_display_max,
};

typedef struct
{
    GuiSystem *(*open)(const GuiSystemPositionTitleCfg *args);
    GuiSystem *(*owner_open)(const GuiSystemPositionTitleCfg *args);
} GuiSystemPositionTitleNs;
EMBED_TABLE_LAYOUT(GuiSystemPositionTitleNs, open, owner_open);
EMBED_TABLE_STORAGE GuiSystemPositionTitleNs gui_system_position_title EMBED_UNUSED = {
    .open = gui_system_open,
    .owner_open = gui_system_owner_open,
};

typedef struct
{
    void (*run)(const GuiSystemCfg *args);
    void (*close)(const GuiSystemCfg *args);
    void (*free)(const GuiSystemCfg *args);
    void (*pumped)(const GuiSystemCfg *args);
    void (*wake)(const GuiSystemCfg *args);
    void (*act)(const GuiSystemCfg *args);
} GuiSystemNs;
EMBED_TABLE_LAYOUT(GuiSystemNs, run, close, free, pumped, wake, act);
EMBED_TABLE_STORAGE GuiSystemNs gui_system_table EMBED_UNUSED = {
    .run = gui_system_run,
    .close = gui_system_close,
    .free = gui_system_free,
    .pumped = gui_system_pumped,
    .wake = gui_system_wake,
    .act = gui_system_act,
};

typedef struct
{
    void *(*native)(const GuiSystemPositionCfg *args);
    void (*place)(const GuiSystemPositionCfg *args);
    int (*scale)(const GuiSystemPositionCfg *args);
    int (*motion_reduce)(const GuiSystemPositionCfg *args);
    int (*scheme_light)(const GuiSystemPositionCfg *args);
} GuiSystemPositionNs;
EMBED_TABLE_LAYOUT(GuiSystemPositionNs, native, place, scale, motion_reduce, scheme_light);
EMBED_TABLE_STORAGE GuiSystemPositionNs gui_system_position EMBED_UNUSED = {
    .native = gui_system_native,
    .place = gui_system_on_position,
    .scale = gui_system_scale,
    .motion_reduce = gui_system_motion_reduce,
    .scheme_light = gui_system_scheme_light,
};

typedef struct
{
    void (*present)(const GuiSystemRasterCfg *args);
    void (*present_part)(const GuiSystemRasterCfg *args);
} GuiSystemRasterNs;
EMBED_TABLE_LAYOUT(GuiSystemRasterNs, present, present_part);
EMBED_TABLE_STORAGE GuiSystemRasterNs gui_system_raster EMBED_UNUSED = {
    .present = gui_system_present,
    .present_part = gui_system_present_part,
};

typedef struct
{
    void (*icon)(const GuiSystemTitleIconCfg *args);
} GuiSystemTitleIconNs;
EMBED_TABLE_LAYOUT(GuiSystemTitleIconNs, icon);
EMBED_TABLE_STORAGE GuiSystemTitleIconNs gui_system_title_icon EMBED_UNUSED = {
    .icon = gui_system_icon,
};

// The pads read for the window `system`, or not read where `on` is 0. Each pad goes on as the window's inputs, a
// pad joined and gone, and its buttons and axes. A device takes the first of the `mappings_count` sorted
// `mappings` of the program that names it, then a line of the system's own. The system sorts its own lines through a
// cell from `owner`. Call it on the thread of the window. The answer is 1 where the system reads pads, else 0
int gui_system_pads(const GuiSystemPadsCfg *args);
struct GuiSystemPadsCfg
{
    GuiSystem *system;
    int on;
    const GuiGamepadMapping *mappings;
    unsigned int mappings_count;
    const CellOwner *owner;
};

typedef struct
{
    int (*pads)(const GuiSystemPadsCfg *args);
} GuiSystemPadsNs;
EMBED_TABLE_LAYOUT(GuiSystemPadsNs, pads);
EMBED_TABLE_STORAGE GuiSystemPadsNs gui_system_gamepads EMBED_UNUSED = {
    .pads = gui_system_pads,
};
#endif
