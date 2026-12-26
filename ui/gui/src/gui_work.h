// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_work.h: the view that shows over the editor (work.h). There is one view for each program, static in gui_work.c.
// While that view floats in a window of its own, the main window's editor has a host that holds no view (gui_work.c)
#ifndef GUI_WORK_H
#define GUI_WORK_H
#include "../../../includes/window/work.h"
#include "embed_dispatch_layout.h"

// the host of the one view, wherever the view shows
Work *gui_work_view(void);
// the host of the main window's editor: the one that holds no view while the view floats, else the view's
Work *gui_work_here(void);

typedef struct
{
    Work *(*view)(void);
    Work *(*here)(void);
} GuiWorkNs;
EMBED_TABLE_LAYOUT(GuiWorkNs, view, here);
EMBED_TABLE_STORAGE GuiWorkNs gui_work EMBED_UNUSED = {
    .view = gui_work_view,
    .here = gui_work_here,
};

#endif
