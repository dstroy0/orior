// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_work.c: the view that shows over the editor (gui_work.h)
#include "gui_work.h"
#include "../../cli/src/command_line/view_panes.h"

// The host of the view, which holds none while its table is EMBED_NULL. Then the host of the main window's editor while
// the view floats, which holds no view
static Work s_view;
static Work s_away;

Work *gui_work_view(void)
{
    return &s_view;
}

Work *gui_work_here(void)
{
    return (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK) ? &s_away : &s_view;
}
