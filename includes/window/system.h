// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// system.h: the face of the system that the window is on, the only part of the program written twice, once a system.
// That is the monitors' areas, and a window opened undecorated at a place. The window passes its events on as they
// come, and presents its pixels from a raster that it gets. Its thread wakes from another, and the code reads its
// place, changes its state, and closes it. Also the scale that the system draws it at. Nothing here takes memory: each
// window's record is the body's own (windows_window.c, x11_window.c, in the folders of the platform)
#ifndef SYSTEM_H
#define SYSTEM_H
#include "../base/callback_cfg/callback_cfg.h"
#include "embed_dispatch_layout.h"
#include "gamepad.h"
#include "input_event.h"
#include "pointer.h"
#include "window_thread/window_thread_calls.h"

typedef struct SystemPositionTitleCfg SystemPositionTitleCfg;
typedef struct SystemTitleIconCfg SystemTitleIconCfg;
typedef struct SystemRasterCfg SystemRasterCfg;
typedef struct SystemCfg SystemCfg;
typedef struct SystemAreasCfg SystemAreasCfg;
typedef struct SystemWidthCfg SystemWidthCfg;
typedef struct SystemPositionCfg SystemPositionCfg;
typedef struct SystemPointerCfg SystemPointerCfg;
typedef struct SystemPadsCfg SystemPadsCfg;

// A system window, as its body defines it
typedef struct System System;

typedef struct
{
    void *context;
    const Input *input;
} EachInputCfg;

// Where the system passes its events, each with the context given at the opening. That is the client sized, with the
// scale that the system draws at and the milliseconds of one refresh of its monitor. Also an input, the thread woken by
// another, and the system's request to close. Also where the pointer on the input is, as thread.h names the places, for
// the system's own drag and resize. Also the window gone off the screen, minimized or unmapped, `displayed` 0, or back
// on it, 1. Also a change in the system's wish for less motion, or in its light or dark scheme.
//
// The system calls each of them with no test. A window that does nothing for an event gives a call that does nothing
typedef struct
{
    void (*sized)(const EachWidthHeightScaleCfg *args);
    void (*input)(const EachInputCfg *args);
    void (*woken)(void *context);
    void (*closing)(void *context);
    unsigned int (*hit)(const EachInputCfg *args);
    void (*displayed)(const CallbackCfgEachDisplayedCfg *args);
    void (*motion)(void *context);
} SystemEvents;

// the monitors that the system's calls read, at most
#define MONITORS 16u

// the monitors' areas into `areas`, sized for `max`, the system's main one first: their count
unsigned int platform_system_areas(const SystemAreasCfg *args);
// the whole size of the monitor with the max pixels, and the part that a taskbar covers with the rest. That is where a
// window that fills it is. It is 0 by 0 where there is no display
void system_display_max(const SystemWidthCfg *args);
// a window opened undecorated at `place`, titled `title`, its events passed as `events` says with `context`: the
// window, or EMBED_NULL with why given
System *system_open(const SystemPositionTitleCfg *args);
// the loop run until the window closes
void system_run(const SystemCfg *args);
// the window closed, which the loop can do from inside an event it passes on. The system's record stays for the loop to
// read
void system_close(const SystemCfg *args);
// the record given back once the loop returned
void system_free(const SystemCfg *args);
// a second window opened undecorated at `place`, which goes anywhere on any monitor and is in front of `owner`: the
// window, or EMBED_NULL with why given. It passes its events as `events` says with `context`, on the owner's loop and
// the owner's thread. It writes its pixels through the system's drawing calls. The code closes it and gives it back as
// any other, before its owner. Its close leaves the owner and its loop running
System *system_owner_open(const SystemPositionTitleCfg *args);
// every event that waits, taken and passed on, with the loop not run, for a check that posts events to the window
void system_pumped(const SystemCfg *args);
// the system's own handle of the window, for a check to post events to
void *system_native(const SystemPositionCfg *args);
// the raster `raster` displayed in the client, with its description copied, and displayed again as the system asks for
// a paint of the client. Its pixels can lie in pages that the system gave, where the system can read them. Then its
// graphics device copies them into its own surface and flips it onto the screen. Else the code writes them through the
// system's drawing calls
void system_present(const SystemRasterCfg *args);
// the rows of `raster` that `part` spans displayed again in the client, the rest located as last displayed
void system_present_part(const SystemRasterCfg *args);
// The window's thread woken, from any thread. The wakes that come before the thread runs are one wake
void system_wake(const SystemCfg *args);
// The thread that calls waits until the display's next refresh, from any thread: 1, or 0 where the system has no
// refresh to wait for. Then the caller paces itself
int system_refresh_wait(void);
// The window minimized, maximized or restored, or asked to close. Also its decorations given or taken off, as
// ACT_* of thread.h names each act
void system_act(const SystemCfg *args);
// the window's icon given to the system as `title_icon` and `taskbar_icon`, each a raster of the icon's pixels with
// their own alpha, straight. The system copies them. On Windows they are the title's and the taskbar's icon, and on X11
// _NET_WM_ICON
void system_icon(const SystemTitleIconCfg *args);
// where the window is, in the system's own pixels, and whether it fills its monitor
void system_on_position(const SystemPositionCfg *args);
// the scale that the system draws the window at, 1 at 96 dots an inch
int platform_system_scale(const SystemPositionCfg *args);
// whether the system asks for less motion: 1 where it does; a change of it comes as the `motion` event
int system_motion_reduce(const SystemPositionCfg *args);
// Whether the system's scheme for programs is light: 1 where it is. It is 0 where the system says dark or says
// nothing. A change of it comes as the `motion` event. Windows reads AppsUseLightTheme, X11 the name of the desktop's
// theme, and macOS the appearance of the program
int system_scheme_light(const SystemPositionCfg *args);
// The pointers' own surfaces, SYSTEM_POINTERS of them for the program, one for each pointer that the window shows
// at once. The hand's is 0. Each is a window of the system's over every window, which takes no input and shows its
// pointer's picture with its own alpha.
//
// A put moves the surface `at`: the picture's top left goes to x, y of the client of `system_read`. Where `picture` is
// not EMBED_NULL, the code copies it first: `width` by `height` pixels, each its color multiplied by its alpha. A
// `shown` of 0 takes the surface off the screen. The first put of a surface opens it, and a surface that the system
// refuses shows nothing. The close lets every part of every surface go
#define SYSTEM_POINTERS 16u
void system_pointer_put(const SystemPointerCfg *args);
void system_pointer_close(const SystemPointerCfg *args);
struct SystemPositionTitleCfg
{
    const WindowPosition *place;
    const char *title;
    const SystemEvents *events;
    void *context;
    VerbaLinea *err_msg;
    System *owner;
    // 1 where the window is modal: its owner takes no input while it is
    int modal;
};

struct SystemTitleIconCfg
{
    System *system;
    const Raster *title_icon;
    const Raster *taskbar_icon;
};

// A raster to show on the window, or the part `part` of it. The theme's colors of the window's border while it has the
// focus and while it has not come with it, 0 for no border. A system whose compositor draws the border reads neither
struct SystemRasterCfg
{
    System *system;
    const Raster *raster;
    Rect part;
    Color border_active;
    Color border_inactive;
};

struct SystemCfg
{
    System *system;
    unsigned int act;
};

struct SystemAreasCfg
{
    WindowArea *areas;
    unsigned int max;
    unsigned int *count_out;
};

struct SystemWidthCfg
{
    unsigned int *width;
    unsigned int *height;
};

struct SystemPositionCfg
{
    const System *system_read;
    WindowPosition *position_out;
};

struct SystemPointerCfg
{
    unsigned int at;
    const System *system_read;
    const Color *picture;
    unsigned int width;
    unsigned int height;
    int x;
    int y;
    int shown;
};

typedef struct
{
    void (*put)(const SystemPointerCfg *args);
    void (*close)(const SystemPointerCfg *args);
} SystemPointerNs;
EMBED_TABLE_LAYOUT(SystemPointerNs, put, close);
EMBED_TABLE_STORAGE SystemPointerNs window_system_pointer EMBED_UNUSED = {
    .put = system_pointer_put,
    .close = system_pointer_close,
};

typedef struct
{
    unsigned int (*areas)(const SystemAreasCfg *args);
} SystemAreasNs;
EMBED_TABLE_LAYOUT(SystemAreasNs, areas);
EMBED_TABLE_STORAGE SystemAreasNs system_areas EMBED_UNUSED = {
    .areas = platform_system_areas,
};

typedef struct
{
    void (*display_max)(const SystemWidthCfg *args);
} SystemWidthNs;
EMBED_TABLE_LAYOUT(SystemWidthNs, display_max);
EMBED_TABLE_STORAGE SystemWidthNs system_width EMBED_UNUSED = {
    .display_max = system_display_max,
};

typedef struct
{
    System *(*open)(const SystemPositionTitleCfg *args);
    System *(*owner_open)(const SystemPositionTitleCfg *args);
} SystemPositionTitleNs;
EMBED_TABLE_LAYOUT(SystemPositionTitleNs, open, owner_open);
EMBED_TABLE_STORAGE SystemPositionTitleNs system_position_title EMBED_UNUSED = {
    .open = system_open,
    .owner_open = system_owner_open,
};

typedef struct
{
    void (*run)(const SystemCfg *args);
    void (*close)(const SystemCfg *args);
    void (*free)(const SystemCfg *args);
    void (*pumped)(const SystemCfg *args);
    void (*wake)(const SystemCfg *args);
    void (*act)(const SystemCfg *args);
} SystemNs;
EMBED_TABLE_LAYOUT(SystemNs, run, close, free, pumped, wake, act);
EMBED_TABLE_STORAGE SystemNs system_table EMBED_UNUSED = {
    .run = system_run,
    .close = system_close,
    .free = system_free,
    .pumped = system_pumped,
    .wake = system_wake,
    .act = system_act,
};

typedef struct
{
    void *(*native)(const SystemPositionCfg *args);
    void (*place)(const SystemPositionCfg *args);
    int (*scale)(const SystemPositionCfg *args);
    int (*motion_reduce)(const SystemPositionCfg *args);
    int (*scheme_light)(const SystemPositionCfg *args);
} SystemPositionNs;
EMBED_TABLE_LAYOUT(SystemPositionNs, native, place, scale, motion_reduce, scheme_light);
EMBED_TABLE_STORAGE SystemPositionNs window_system_position EMBED_UNUSED = {
    .native = system_native,
    .place = system_on_position,
    .scale = platform_system_scale,
    .motion_reduce = system_motion_reduce,
    .scheme_light = system_scheme_light,
};

typedef struct
{
    void (*present)(const SystemRasterCfg *args);
    void (*present_part)(const SystemRasterCfg *args);
} SystemRasterNs;
EMBED_TABLE_LAYOUT(SystemRasterNs, present, present_part);
EMBED_TABLE_STORAGE SystemRasterNs system_raster EMBED_UNUSED = {
    .present = system_present,
    .present_part = system_present_part,
};

typedef struct
{
    void (*icon)(const SystemTitleIconCfg *args);
} SystemTitleIconNs;
EMBED_TABLE_LAYOUT(SystemTitleIconNs, icon);
EMBED_TABLE_STORAGE SystemTitleIconNs system_title_icon EMBED_UNUSED = {
    .icon = system_icon,
};

// The pads read for the window `system`, or not read where `on` is 0. Each pad goes on as the window's inputs, a
// pad joined and gone, and its buttons and axes. A device takes the first of the `mappings_count` sorted
// `mappings` of the program that names it, then a line of the system's own. The system sorts its own lines through a
// cell from `owner`. Call it on the thread of the window. The answer is 1 where the system reads pads, else 0
int system_pads(const SystemPadsCfg *args);
struct SystemPadsCfg
{
    System *system;
    int on;
    const GamepadMapping *mappings;
    unsigned int mappings_count;
    const CellOwner *owner;
};

typedef struct
{
    int (*pads)(const SystemPadsCfg *args);
} SystemPadsNs;
EMBED_TABLE_LAYOUT(SystemPadsNs, pads);
EMBED_TABLE_STORAGE SystemPadsNs system_gamepads EMBED_UNUSED = {
    .pads = system_pads,
};
#endif
