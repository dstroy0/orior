// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_switches.c: the switches of the View menu that the window reads as it works (gui_switches.h)
#include "gui_switches.h"

static GuiSwitches s_switches;

const GuiSwitches *gui_switches_state(void)
{
    return &s_switches;
}

void gui_switches_type_hints(const GuiSwitchesCfg *args)
{
    s_switches.type_hints = args->on;
}

void gui_switches_parameter_hints(const GuiSwitchesCfg *args)
{
    s_switches.parameter_hints = args->on;
}

void gui_switches_focus_follows(const GuiSwitchesCfg *args)
{
    s_switches.focus_follows = args->on;
}
