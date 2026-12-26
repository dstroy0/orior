// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_tab_beads.c: the beads of water under the tabs of the editor (gui_tab_beads.h)
#include "gui_tab_beads.h"
#include "gui_chrome.h"

static Buttons s_tab_beads;

const Buttons *gui_tab_beads_state(void)
{
    return &s_tab_beads;
}

void gui_tab_beads_clear(void)
{
    EMBED_CALL(window_buttons.init, ButtonsCfg, .buttons = &s_tab_beads);
}

int gui_tab_beads_draw(const GuiTabBeadsCfg *args)
{
    // one bead bakes at a frame
    return EMBED_CALL(gui_tabs_glyphs_frame.draw, GuiTabsGlyphsFrameCfg, .raster = args->raster,
                      .palette = args->palette, .frame = args->frame, .buttons = &s_tab_beads,
                      .time_ms = clock_milliseconds()) != 0u;
}

void gui_tab_beads_press(const GuiTabBeadsCfg *args)
{
    EMBED_CALL(buttons_move.press, ButtonsMoveCfg, .buttons = &s_tab_beads, .tool = args->at,
               .time_ms = clock_milliseconds());
}

void gui_tab_beads_release(const GuiTabBeadsCfg *args)
{
    EMBED_CALL(gui_chrome.release, WindowChromeCfg, .frame_read = args->frame, .buttons_more = &s_tab_beads,
               .time_ms = clock_milliseconds());
}
