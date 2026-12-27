// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_caret.c: the blink of the editor's caret (gui_caret.h)
#include "gui_caret.h"
#include "gui_chrome.h"
#include "window_texts.h"

static GuiCaret s_caret;

const GuiCaret *gui_caret_state(void)
{
    return &s_caret;
}

void gui_caret_begin(void)
{
    s_caret = (GuiCaret){0};
}

void gui_caret_rest(void)
{
    s_caret.blink_start_ms = clock_milliseconds() + GUI_CARET_INPUT_REST_MS;
}

void gui_caret_editing_set(const GuiCaretCfg *args)
{
    s_caret.editing = args->on;
}

void gui_caret_blurred_set(const GuiCaretCfg *args)
{
    s_caret.blurred = args->on;
}

// 1 where the caret stands still: no cursor is, the system asks for less motion, or another window has the keys
static int gui_caret_still(void)
{
    return (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame == EMBED_NULL) ||
           gui_chrome_record.state()->motion_still || s_caret.blurred;
}

unsigned int gui_caret_ink(void)
{
    const unsigned long long now_ms = clock_milliseconds();
    if (!s_caret.editing)
    {
        return 0u;
    }
    if (gui_caret_still() || (now_ms < s_caret.blink_start_ms))
    {
        return 255u;
    }
    return (((now_ms - s_caret.blink_start_ms) % GUI_CARET_BLINK_PERIOD_MS) < (GUI_CARET_BLINK_PERIOD_MS / 2ULL)) ? 255u
                                                                                                                  : 0u;
}

void gui_caret_take(void)
{
    s_caret.color = gui_caret_ink();
    EMBED_CALL(gui_editor_set.caret_color, GuiEditorSetCfg, .value = s_caret.color);
}

unsigned long long gui_caret_deadline_ms(void)
{
    const unsigned long long now_ms = clock_milliseconds();
    const unsigned long long half_ms = GUI_CARET_BLINK_PERIOD_MS / 2ULL;
    if (!s_caret.editing || gui_caret_still())
    {
        return 0ULL;
    }
    if (now_ms < s_caret.blink_start_ms)
    {
        return s_caret.blink_start_ms + half_ms;
    }
    return now_ms + half_ms - ((now_ms - s_caret.blink_start_ms) % half_ms);
}
