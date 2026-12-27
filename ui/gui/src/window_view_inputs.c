// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_view_inputs.c: an input passed to the view on display, the view of a tab displayed, and the panels over the
// editor (window_view_inputs.h)
#include "window_view_inputs.h"
#include "gui_frames.h"
#include "window_file_opens.h"
#include "window_own.h"
#include "window_steps.h"
#include "window_view_frames.h"

// `view_input` passed to the view displayed, its frame built anew; `edited` where it can edit the text
void window_view_input(const GuiWindowCtx *args)
{
    const char *const key = gui_frames.displayed_key();
    if (key == EMBED_NULL)
    {
        return;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!cli_column_input(key, args->view_input))
    {
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = args->view_input,
                         .err_msg = &err_msg);
    }
    EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = args->edited);
    if (args->edited)
    {
        EMBED_CALL(window_frame_telemetry, GuiWindowCtx, .window_read = window_own_read(), .key = "edit");
    }
}

// the view displayed scrolled to put the line `row` of `hit` at its top
void window_view_scroll(const GuiWindowCtx *args)
{
    const ViewInput scrolled = {.type = VIEW_SCROLL, .top = args->hit->row};
    EMBED_CALL(window_view_input, GuiWindowCtx, .window_read = args->window_read, .view_input = &scrolled, .edited = 0);
}

// the view at `at` displayed, the one displayed before it saved
void window_tab_show(const GuiWindowCtx *args)
{
    if (args->at < editor_view_count())
    {
        view_show(&(ViewAtCfg){.at = args->at});
        EMBED_CALL(window_displayed, GuiWindowCtx, .window_read = window_own_read());
    }
}

// The panels read again from the servers' panels: the hover, the completion and the signature. A panel that came or
// went owes a frame. A caller that changed a panel displayed owes the frame itself.
void window_panels_take(const GuiWindowCtx *args)
{
    const int hovered = EMBED_CALL(gui_hover.shown, GuiHoverCfg) != EMBED_NULL;
    const int suggested = EMBED_CALL(gui_suggest.shown, GuiSuggestCfg) != EMBED_NULL;
    const int signature_displayed = EMBED_CALL(gui_signature.shown, GuiSignatureCfg) != EMBED_NULL;
    const int hover_displayed = EMBED_CALL(gui_hover.take, GuiHoverCfg);
    const int suggest_displayed = EMBED_CALL(gui_suggest.take, GuiSuggestCfg);
    const int signature_shown = EMBED_CALL(gui_signature.take, GuiSignatureCfg);
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = (hover_displayed != hovered) || (suggest_displayed != suggested) ||
                     (signature_shown != signature_displayed));
}

// Every panel over the editor hidden. Where no panel shows, nothing changes and the window owes no frame
void window_panels_hide(const GuiWindowCtx *args)
{
    if ((EMBED_CALL(gui_hover.shown, GuiHoverCfg) == EMBED_NULL) &&
        (EMBED_CALL(gui_suggest.shown, GuiSuggestCfg) == EMBED_NULL) &&
        (EMBED_CALL(gui_signature.shown, GuiSignatureCfg) == EMBED_NULL))
    {
        servers_panels_hide();
        return;
    }
    servers_panels_hide();
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window_read = args->window_read);
}

// the tip gone, as a press, a key, the pointer's leave or the focus's loss takes it
void window_tip_cleared(const GuiWindowCtx *args)
{
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = EMBED_CALL(tip_pointer.point, TipPointCfg, .label = EMBED_NULL, .time_ms = clock_milliseconds()));
}
