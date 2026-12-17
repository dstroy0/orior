// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// docks.h: a tool window that comes in from the edge of its dock as it shows, as the pages do. The panel of the
// terminal starts GUI_TERMINAL_ARRIVES pixels of the page below its place at the foot of the work. It comes up to its
// place over GUI_DOCKS_ARRIVING_MS on the ease-out of the page, and its opacity goes from none to whole with it. A
// panel on show as the window starts is there at once, and also a panel that shows while the user asks for less motion.
// The frame puts the panel where it is for the share of its way that remains. The stages put each moment of it with the
// slides of the claim (docks.c)
#ifndef GUI_DOCKS_H
#define GUI_DOCKS_H
#include "claim.h"
#include "embed_dispatch_layout.h"
#include "frame.h"

typedef struct GuiDocksCfg GuiDocksCfg;

// how long a panel's arrival takes, in milliseconds
#define GUI_DOCKS_ARRIVING_MS 140ULL

// The docks: the panel's arrival, a slide of the way it left, from all of it to none
typedef struct
{
    GuiSlide arrive;
} GuiDocks;

// no arrival
void gui_docks_init(const GuiDocksCfg *args);
// the panel displayed at `time_ms`: its arrival begun, or none where motion is `still`
void gui_docks_show(const GuiDocksCfg *args);
// the share of its way the panel left at `time_ms`, GUI_FIXED_ONE as it begins and 0 arrived; and when the arrival
// ends, 0 where none runs at `time_ms`
int gui_docks_away(const GuiDocksCfg *args);
unsigned long long gui_docks_arrive_end_ms(const GuiDocksCfg *args);
struct GuiDocksCfg
{
    GuiDocks *docks;
    const GuiDocks *docks_read;
    int still;
    unsigned long long time_ms;
};

typedef struct
{
    void (*init)(const GuiDocksCfg *args);
    void (*show)(const GuiDocksCfg *args);
    int (*away)(const GuiDocksCfg *args);
    unsigned long long (*arrive_end_ms)(const GuiDocksCfg *args);
} GuiDocksNs;
EMBED_TABLE_LAYOUT(GuiDocksNs, init, show, away, arrive_end_ms);
EMBED_TABLE_STORAGE GuiDocksNs gui_docks EMBED_UNUSED = {
    .init = gui_docks_init,
    .show = gui_docks_show,
    .away = gui_docks_away,
    .arrive_end_ms = gui_docks_arrive_end_ms,
};

#endif
