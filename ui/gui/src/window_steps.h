// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_steps.h: the steps of a pass that write nothing to the window. The window comes through a const pointer, and a
// call that changes it goes through window_own.h (window_steps.c)
#ifndef GUI_WINDOW_STEPS_H
#define GUI_WINDOW_STEPS_H
#include "window_internal.h"

void window_comments_step(const GuiWindowCtx *args);

// The formatter's line width of the editor's file read again where the file is not the one it is for. The file's
// language comes from its extension, and the width from the project's settings for that language's formatter. A file
// with no formatter, or no file, has no width
void window_margin_step(const GuiWindowCtx *args);

// The plugins' panels taken where one changed, and the window draws again. Where a panel came that did not show
// before, the Plugins tool opens in the panel at the work's foot
void window_plugin_panels(const GuiWindowCtx *args);

// The frame's telemetry line to the error stream: `frame <key> <view> line <cursor line> runs <count>`. Then up to
// eight of the cursor's row's runs as column:name, where `key` names what moved the frame. The harness reads it as it
// drives the window
void window_frame_telemetry(const GuiWindowCtx *args);

// What the command line, the scripts, the servers and the terminal brought since the last pass, each shown where it is
// new. A menu that rests under the pointer opens its own rows
void window_answers_step(const GuiWindowCtx *args);

// The panes of the tests and of the query runs and the explorer, each drawn anew where its list changed. `time_ms` is
// the time of the pass
void window_lists_step(const GuiWindowCtx *args);

// The steps of the search, the quick open, the Database tool and the Git tools, and the lines that the editor shows
// from them. `time_ms` is the time of the pass
void window_tools_step(const GuiWindowCtx *args);

// What the servers, the jobs, the containers, the debug sessions and the comms layer report on their
// threads. The views and the panes take it. `time_ms` is the time of the pass
void window_reports_step(const GuiWindowCtx *args);

// The caret and the busy circle at a tick. Each draws alone where its ink or its stage changed and no other part owes a
// frame. With `on` 1 a part of the chrome moves, and the frame draws whole
void window_ink_step(const GuiWindowCtx *args);

#endif
