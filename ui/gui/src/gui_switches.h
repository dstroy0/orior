// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_switches.h: the switches of the View menu that the window reads as it works. Each has its setting. It is static
// state of gui_switches.c, one for each program (gui_switches.c)
#ifndef GUI_SWITCHES_H
#define GUI_SWITCHES_H
#include "embed_dispatch_layout.h"

typedef struct
{
    // whether the editor shows the types that a server infers, and the names of the parameters of the arguments
    int type_hints;
    int parameter_hints;
    // whether the keys go to the editor, a pane or a terminal's screen as the pointer moves onto it
    int focus_follows;
} GuiSwitches;

typedef struct GuiSwitchesCfg GuiSwitchesCfg;

struct GuiSwitchesCfg
{
    int on;
};

// the switches as they are now
const GuiSwitches *gui_switches_state(void);
// the hints of the types, the hints of the parameters and the focus, each switched as `on` says
void gui_switches_type_hints(const GuiSwitchesCfg *args);
void gui_switches_parameter_hints(const GuiSwitchesCfg *args);
void gui_switches_focus_follows(const GuiSwitchesCfg *args);

typedef struct
{
    const GuiSwitches *(*state)(void);
    void (*type_hints)(const GuiSwitchesCfg *args);
    void (*parameter_hints)(const GuiSwitchesCfg *args);
    void (*focus_follows)(const GuiSwitchesCfg *args);
} GuiSwitchesNs;
EMBED_TABLE_LAYOUT(GuiSwitchesNs, state, type_hints, parameter_hints, focus_follows);
EMBED_TABLE_STORAGE GuiSwitchesNs gui_switches EMBED_UNUSED = {
    .state = gui_switches_state,
    .type_hints = gui_switches_type_hints,
    .parameter_hints = gui_switches_parameter_hints,
    .focus_follows = gui_switches_focus_follows,
};

#endif
