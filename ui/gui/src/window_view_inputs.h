// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_view_inputs.h: an input passed to the view on display, the view of a tab displayed, and the panels over the
// editor. The window comes through a const pointer, and a call that changes it goes through window_own.h
// (window_view_inputs.c)
#ifndef GUI_WINDOW_VIEW_INPUTS_H
#define GUI_WINDOW_VIEW_INPUTS_H
#include "window_internal.h"

// `view_input` passed to the view displayed, its frame built anew; `edited` where it can edit the text
void window_view_input(const GuiWindowCtx *args);

// the view displayed scrolled to put the line `row` of `hit` at its top
void window_view_scroll(const GuiWindowCtx *args);

// the view at `at` displayed, the one displayed before it saved
void window_tab_show(const GuiWindowCtx *args);

// The panels read again from the servers' panels: the hover, the completion and the signature. A panel that came or
// went owes a frame. A caller that changed a panel displayed owes the frame itself.
void window_panels_take(const GuiWindowCtx *args);

// Every panel over the editor hidden. Where no panel shows, nothing changes and the window owes no frame
void window_panels_hide(const GuiWindowCtx *args);

// the tip gone, as a press, a key, the pointer's leave or the focus's loss takes it
void window_tip_cleared(const GuiWindowCtx *args);

#endif
