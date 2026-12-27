// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_file_opens.h: the files that the window opens, and the view that comes on display with each. The window comes
// through a const pointer, and a call that changes it goes through window_own.h (window_file_opens.c)
#ifndef GUI_WINDOW_FILE_OPENS_H
#define GUI_WINDOW_FILE_OPENS_H
#include "window_internal.h"

// another view displayed, or none: the panels hidden, its frame built, the editor let go of the keys where none is, the
// session saved
void window_displayed(const GuiWindowCtx *args);

// The view open on the file at `path` closed and the file opened again, its cursor where it was. The view reads the
// file as the disk now has it, and the view on display before stays on display
void window_file_reread(void *context, const char *path);

// The file at `name` opened as a view and on display, its cursor at `place` where it is not EMBED_NULL. Else the cursor
// goes where the path's line and column put it. A file refused goes out as a failure's notice. The open records the
// place it left and the place it came to, for Back and Forward, but where they open it
void window_file_open(const GuiWindowCtx *args);

// The file that ORIOR_FILE names, opened in `window` as it starts. Open in New Window starts the window with it
void window_file_started(const GuiWindowCtx *args);

// A script plugin's open, taken where one waits: the file opened in the editor at the place that the plugin named
void window_plugin_opened(const GuiWindowCtx *args);

// What the row of a pane opens: a file in conflict in the merge view, and any other file in a tab at its place
void window_pane_opened(const GuiWindowCtx *args);

// the name in the rename box given to the symbol, and the box closed
void window_rename_accepted(const GuiWindowCtx *args);

#endif
