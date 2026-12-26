// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_pane_events.h: an event of the view or of a pane, passed to each pane on display. The window comes through a
// const pointer, and a call that changes it goes through window_own.h (window_pane_events.c)
#ifndef GUI_WINDOW_PANE_EVENTS_H
#define GUI_WINDOW_PANE_EVENTS_H
#include "window_internal.h"

// The data of each pane in sight read anew on `event`, one of the pane's events, for the tree and the view displayed.
// The floated tool's pane is in sight in its own window. A pane's table reads on the events that change its data and
// no other. With `on` 1 only the tokens changed and the text did not. Then the changes against the last commit stay as
// the last read left them
void window_pane_read_event(const GuiWindowCtx *args);

#endif
