// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_pointer.c: the calls of window_pointer.h, with the steps that only they take
#include "window_pointer.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/base/pool/pool.h"
#include "../../../includes/develop/debug/debug_pane.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/runner/job_runs.h"
#include "../../../includes/formats/png/png.h"
#include "../../../includes/graphics/font/font_input.h"
#include "../../../includes/network/comms/comms.h"
#include "../../../includes/program/command_line/command_line.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/reader_menus.h"
#include "../../../includes/program/command_line/saved_setting.h"
#include "../../../includes/program/install/install.h"
#include "../../../includes/program/machine/reach.h"
#include "../../../includes/program/machine/report.h"
#include "../../../includes/program/machine/settings.h"
#include "../../../includes/program/machine/state.h"
#include "../../../includes/program/plugins/plugins.h"
#include "../../../includes/text/json_tree/json_tree.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/reply.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/backdrop.h"
#include "../../../includes/window/controls.h"
#include "../../../includes/window/faces.h"
#include "../../../includes/window/lights.h"
#include "../../../includes/window/pages.h"
#include "../../../includes/window/top_menu.h"
#include "../../../includes/window/window_ground.h"
#include "../../cli/src/builds/builds.h"
#include "../../cli/src/builds/maven.h"
#include "../../cli/src/builds/maven_internal.h"
#include "../../cli/src/code/crumbs.h"
#include "../../cli/src/code/diff_view.h"
#include "../../cli/src/code/forge_comments.h"
#include "../../cli/src/code/git.h"
#include "../../cli/src/code/line_history.h"
#include "../../cli/src/code/merge_view.h"
#include "../../cli/src/code/references.h"
#include "../../cli/src/code/review.h"
#include "../../cli/src/code/review_comments.h"
#include "../../cli/src/command_line/command_job.h"
#include "../../cli/src/command_line/pane_commands.h"
#include "../../cli/src/command_line/view_commands.h"
#include "../../cli/src/command_line/view_opens.h"
#include "../../cli/src/command_line/view_switches.h"
#include "../../cli/src/comms/link.h"
#include "../../cli/src/comms/macro.h"
#include "../../cli/src/comms/sessions.h"
#include "../../cli/src/databases/db_grid.h"
#include "../../cli/src/databases/db_pane.h"
#include "../../cli/src/debug/breakpoints.h"
#include "../../cli/src/debug/profile_pane.h"
#include "../../cli/src/deploy/containers_pane.h"
#include "../../cli/src/editor/bookmarks.h"
#include "../../cli/src/editor/code_page.h"
#include "../../cli/src/editor/definitions.h"
#include "../../cli/src/editor/document_changes.h"
#include "../../cli/src/editor/files.h"
#include "../../cli/src/editor/history.h"
#include "../../cli/src/editor/marks.h"
#include "../../cli/src/editor/view_edits.h"
#include "../../cli/src/editor/view_tidy.h"
#include "../../cli/src/machine/overseer.h"
#include "../../cli/src/machine/settings_sync.h"
#include "../../cli/src/machine/trust.h"
#include "../../cli/src/notebooks/notebook_cells.h"
#include "../../cli/src/notebooks/notebook_edit.h"
#include "../../cli/src/notebooks/notebook_kernel.h"
#include "../../cli/src/plugins/templates.h"
#include "../../cli/src/preview/latex_export.h"
#include "../../cli/src/preview/preview.h"
#include "../../cli/src/remote/remote_views.h"
#include "../../cli/src/runs/qry.h"
#include "../../cli/src/scripts/scripts.h"
#include "../../cli/src/tests/testing.h"
#include "../../cli/src/toolchains/format.h"
#include "change_peek.h"
#include "changes.h"
#include "comms.h"
#include "crumbs.h"
#include "dbgrid.h"
#include "definitions.h"
#include "diffview.h"
#include "explorer.h"
#include "git.h"
#include "gui_chrome.h"
#include "gui_preferences.h"
#include "gutter.h"
#include "mergeview.h"
#include "notebook.h"
#include "plugin_panels.h"
#include "preview.h"
#include "printform.h"
#include "quick.h"
#include "reader_bar.h"
#include "reference_peek.h"
#include "reviewview.h"
#include "run.h"
#include "runs.h"
#include "search.h"
#include "structure.h"
#include "window.h"
#include "window_internal.h"
#include "window_menus.h"
#include "window_texts.h"
#include "wordmark.h"

// The pixels of the autoscroll's distance `distance` past GUI_AUTOSCROLL_REST_PIXELS, its sign kept: 0 inside them
int window_autoscroll_past(const GuiWindowCtx *args)
{
    const int distance = args->x;
    if (distance > GUI_AUTOSCROLL_REST_PIXELS)
    {
        return distance - GUI_AUTOSCROLL_REST_PIXELS;
    }
    return (distance < -GUI_AUTOSCROLL_REST_PIXELS) ? (distance + GUI_AUTOSCROLL_REST_PIXELS) : 0;
}

// a stage from now while the window's own pointer or a hand glides, and 0 while none glides
unsigned long long window_glide_due_ms(const GuiWindowCtx *args)
{
    for (unsigned int hand = 0u; hand <= WINDOW_HANDS; hand += 1u)
    {
        if (args->window_read->glide[hand].active)
        {
            return clock_milliseconds() + WINDOW_STAGE_MS;
        }
    }
    return 0ULL;
}

// The mouse's own motion while the window reads raw input, added up for the door's read. The window's parts take no
// relative motion, and a game's surface reads it
void window_relative(const InputHandlerCfg *args)
{
    cli_door_commands_moved(args->input->x, args->input->y);
}

// The compass of the autoscroll for the pointer at x, y. It is at rest inside the rest pixels each way. Else it is the
// compass with the arrow lit the way the pointer lies from the press point.
//
// A way is one of eight. A distance across less than 0.414 of the distance down is north or south. That figure is the
// tangent of an eighth of a half turn. The same test the other way gives east or west, and any other way is a diagonal
unsigned int window_autoscroll_compass(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const int across = EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->x - window->autoscroll_x);
    const int down = EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->y - window->autoscroll_y);
    if ((across == 0) && (down == 0))
    {
        return POINTER_MOVE;
    }
    // a pointer's distance from the press point is a few thousand pixels at the most, far inside an int
    const long long wide = (across < 0) ? -(long long)across : (long long)across;
    const long long tall = (down < 0) ? -(long long)down : (long long)down;
    if ((wide * 1000LL) <= (tall * 414LL))
    {
        return (down < 0) ? POINTER_GLIDE_N : POINTER_GLIDE_S;
    }
    if ((tall * 1000LL) <= (wide * 414LL))
    {
        return (across < 0) ? POINTER_GLIDE_W : POINTER_GLIDE_E;
    }
    if (down < 0)
    {
        return (across < 0) ? POINTER_GLIDE_NW : POINTER_GLIDE_NE;
    }
    return (across < 0) ? POINTER_GLIDE_SW : POINTER_GLIDE_SE;
}

// Return 1 if the pixel at x, y is on the terminal's top edge, which drags its height. The edge is the panel's top
// line and the grip's reach on each side of it.
int window_terminal_grip(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window_read->frame;
    const int reach =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TERMINAL_GRIP, .scale = frame->scale);
    return !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->terminal) &&
           EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                      .rect = (Rect){frame->terminal.x, frame->terminal.y - reach, frame->terminal.width, 2 * reach},
                      .x = args->x, .y = args->y);
}

// Return 1 if the pixel at x, y is on the left edge of the preview beside the text, which drags its width. The edge is
// the preview's left line and the grip's reach on each side of it.
int window_preview_grip(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window_read->frame;
    const int reach =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = PREVIEW_GRIP, .scale = frame->scale);
    return (frame->preview_mode == FRAME_PREVIEW_BESIDE) &&
           !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->preview) &&
           EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                      .rect = (Rect){frame->preview.x - reach, frame->preview.y, 2 * reach, frame->preview.height},
                      .x = args->x, .y = args->y);
}

int window_pointer_surface_called(const GuiWindowPointerCfg *args)
{
    Pointer *const pointer = args->pointer;
    const Input *const input = args->input;
    if (input->type == INPUT_LEFT)
    {
        return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                          .y = pointer->y, .shape = pointer->shape, .shown = 0);
    }
    const int placed = (input->type == INPUT_MOVED) || (input->type == INPUT_DOWN) || (input->type == INPUT_UP) ||
                       (input->type == INPUT_WHEEL);
    if (!placed)
    {
        return 0;
    }
    const unsigned int border = EMBED_CALL(window_chrome.pointer_shape, WindowChromeCfg, .hit = args->hit);
    return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = input->x, .y = input->y,
                      .shape = (border != POINTER_SHAPES) ? border : POINTER_ARROW, .shown = 1);
}

// whether Shift is down on the input
int window_shift(const GuiWindowCtx *args)
{
    return (args->input->mods & MOD_SHIFT) != 0u;
}

void window_preferences_hits_called(const GuiWindowHitsCfg *args)
{
    EMBED_CALL(gui_preferences.hits, WindowPreferencesViewCfg, .hits = args->hits);
}

unsigned int window_preferences_hit_called(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_table.preferences_hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = args->input->x,
                      .y = args->input->y);
}

void window_hits_called(const GuiWindowHitsCfg *args)
{
    const WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->frame;
    ViewHits *const hits = args->hits;
    // the menu bar's titles and its open menus are the client's, not the caption's
    unsigned int clients = 0u;
    for (unsigned int at = 0u; at < gui_chrome_menubar.state()->titles; at += 1u)
    {
        hits->client[clients] = gui_chrome_menubar.state()->title[at].rect;
        clients += 1u;
    }
    const unsigned int levels = menus_levels();
    for (unsigned int level = 0u; (level < levels) && (level < MENUBAR_MENU_LEVELS); level += 1u)
    {
        hits->client[clients] = gui_chrome_menubar.state()->menu_rect[level];
        clients += 1u;
    }
    hits->clients = clients;
    // the window's sizes, the controls, the eye, the bar's tools and the caption
    const unsigned long long now_ms = clock_milliseconds();
    const Rect mark = EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->home
                          ? EMBED_CALL(wordmark_frame.logo_square, WordmarkFrameCfg, .frame = frame, .now_ms = now_ms)
                          : (Rect){0, 0, 0, 0};
    EMBED_CALL(gui_chrome.hits, WindowChromeCfg, .frame_read = frame, .hits = hits, .mark = mark, .time_ms = now_ms);
    // the reader's toolbar row is the client's, its buttons and the room between them
    hits->client[hits->clients] = frame->tool_row;
    hits->clients += 1u;
}

unsigned int window_hit_called(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_table.hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = args->input->x,
                      .y = args->input->y);
}
