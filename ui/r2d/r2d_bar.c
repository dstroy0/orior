// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_bar.c: the calls of r2d_bar.h, with the steps that only they take
#include "r2d_bar.h"
#include "../../includes/command_line/command_line_base.h"
#include "../../includes/command_line/commands.h"
#include "../../includes/editor/document.h"
#include "../../includes/editor/view.h"
#include "../../includes/machine/reach.h"
#include "../../includes/machine/report.h"
#include "../../includes/messages/messages.h"
#include "../../includes/pool/pool.h"
#include "../../includes/raster/raster.h"
#include "../../includes/reddo/reddo2d/reddo_icon.h"
#include "../../includes/servers/servers_internal.h"
#include "../../includes/system_calls/query_calls.h"
#include "../../includes/system_calls/system_calls.h"
#include "../../includes/text/text.h"
#include "../../includes/window/block.h"
#include "../../includes/window/chrome.h"
#include "../../includes/window/controls.h"
#include "../../includes/window/faces.h"
#include "../../includes/window/frame.h"
#include "../../includes/window/glyphs.h"
#include "../../includes/window/hits.h"
#include "../../includes/window/icons.h"
#include "../../includes/window/input_event.h"
#include "../../includes/window/lights.h"
#include "../../includes/window/menubar.h"
#include "../../includes/window/pages.h"
#include "../../includes/window/palette.h"
#include "../../includes/window/pointer.h"
#include "../../includes/window/reader_bar.h"
#include "../../includes/window/statusbar.h"
#include "../../includes/window/system.h"
#include "../../includes/window/tip.h"
#include "../../includes/window/window_ground.h"
#include "../../includes/window/work.h"
#include "../cli/src/editor/files.h"
#include "../gui/src/preferences_view.h"
#include "console.h"
#include "game/game_editor.h"
#include "r2d.h"
#include "r2d_pace.h"
#include "r2d_settings.h"
#include "r2d_started.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

// a command that puts a panel on show: its command, whether the panel is one of the middle, and the place of the panel
typedef struct
{
    const char *command;
    int middle;
    unsigned int at;
} ChromePanel;

static const ChromePanel s_panels[] = {
    {R2D_COMMAND_CONSOLE, 0, R2D_FOOT_CONSOLE},
    {R2D_COMMAND_PROJECT, 0, R2D_FOOT_PROJECT},
    {R2D_COMMAND_SCENE, 1, R2D_MIDDLE_SCENE},
    {R2D_COMMAND_GAME, 1, R2D_MIDDLE_GAME},
};

#define CHROME_PANELS ((unsigned int)(sizeof(s_panels) / sizeof(s_panels[0])))

// the buttons of the toolbar, in the order of TOOLBAR_*
static const ToolbarButton s_buttons[TOOLBAR_BUTTONS] = {
    {"r2d-play", "menu.edit.r2d-play", "play"},
    {"r2d-pause", "menu.edit.r2d-pause", "pause"},
    {"r2d-step", "menu.edit.r2d-step", "last"},
};

const ToolbarButton *r2d_toolbar_entry(unsigned int at)
{
    return &s_buttons[at];
}

// the command of each floating pane in the menu Window, in the order of R2D_SKELETON_PANE_*
static const char *const s_pane_commands[R2D_SKELETON_PANES] = {
    "r2d-preview",       "r2d-weights",        "r2d-mesh-tools",       "r2d-animations", "r2d-skins",    "r2d-playback",
    "r2d-slot-color",    "r2d-ghosting",       "r2d-metrics",          "r2d-outline",    "r2d-timeline", "r2d-export",
    "r2d-pack-settings", "r2d-texture-packer", "r2d-texture-unpacker", "r2d-audio"};

// The tools of the strip at their places. Each opens no menu and has no side pane. The label of a tool is the label of
// its command in the menus, and a press runs that command
static const Tool s_skeleton_tools[R2D_TOOLS] = {
    {"r2d.setup", "structure", "menu.window.r2d-setup", "r2d-setup", TOOL_TOP, 0, 0},
    {"r2d.animate", "sim", "menu.window.r2d-animate", "r2d-animate", TOOL_TOP, 0, 0},
    {"r2d.dopesheet", "pipeline", "menu.window.r2d-dopesheet", "r2d-dopesheet", TOOL_TOP, 0, 0},
    {"r2d.graph", "profile", "menu.window.r2d-graph", "r2d-graph", TOOL_TOP, 0, 0},
    {"r2d.play", "play", "menu.edit.r2d-play", "r2d-play", TOOL_TOP, 0, 0},
    {"r2d.preview", "view", "menu.window.r2d-preview", "r2d-preview", TOOL_TOP, 0, 0},
    {"r2d.weights", "transform", "menu.window.r2d-weights", "r2d-weights", TOOL_TOP, 0, 0},
    {"r2d.preferences", "gear", "menu.edit.r2d-preferences", R2D_COMMAND_PREFERENCES, TOOL_FOOTER, 0, 0},
};

static const Tool s_game_tools[R2D_GAME_TOOLS] = {
    {"r2d.batching", "stage", "menu.window.r2d-batching", "r2d-batching", TOOL_TOP, 0, 0},
    {"r2d.profiler", "profile", "menu.window.r2d-profiler", "r2d-profiler", TOOL_TOP, 0, 0},
    {"r2d.preferences", "gear", "menu.edit.r2d-preferences", R2D_COMMAND_PREFERENCES, TOOL_FOOTER, 0, 0},
};

static const R2dToolSet s_skeleton_set = {s_skeleton_tools, R2D_TOOLS};

static const R2dToolSet s_game_set = {s_game_tools, R2D_GAME_TOOLS};

static unsigned int tools_place(const R2dToolSet *set, const char *text);
// 1 where `text` is the command of a tool of the other kind of file alone, and else 0
static int r2d_tool_foreign(const R2dReadCfg *args);

// the panel of the command `name` put on show. 1, or 0 where `name` is no such command
int r2d_chrome_panel_run(const char *name)
{
    unsigned int at = 0u;
    while ((at < CHROME_PANELS) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = s_panels[at].command, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    if (at == CHROME_PANELS)
    {
        return 0;
    }
    if (s_panels[at].middle)
    {
        EMBED_CALL(r2d_view_panels.middled, R2dViewPanelsCfg, .at = s_panels[at].at);
        EMBED_CALL(gameview_play.focused, GameviewPlayCfg, .on = s_panels[at].at == R2D_MIDDLE_GAME);
    }
    else
    {
        EMBED_CALL(r2d_view_panels.footed, R2dViewPanelsCfg, .at = s_panels[at].at);
    }
    return 1;
}

// the pane whose command is `text`, R2D_SKELETON_PANES where no pane has it
unsigned int r2d_panes_place(const char *text)
{
    unsigned int at = 0u;
    while ((at < R2D_SKELETON_PANES) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_pane_commands[at], .other = text, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

// What the place x, y is on, one of CLI_HIT_*. The level of the menu goes into `level`, and the place of the title or
// of the row into `index`
unsigned int r2d_menus_hit(const R2d *r2d, const Input *input, unsigned int *level, unsigned int *index)
{
    return EMBED_CALL(window_menubar_x.hit, WindowMenubarXCfg, .menubar_read = &r2d->menubar, .scale = r2d->frame.scale,
                      .x = input->x, .y = input->y, .level = level, .index = index);
}

void r2d_menus_laid(const R2dReadCfg *args)
{
    const WindowMenubar *const menubar = &args->r2d->menubar;
    const unsigned int titles = menu_titles();
    const int folded = menubar->folded_from < titles;
    menus_bar(&(MenusCfg){.displayed = folded ? menubar->folded_from : titles, .folded = folded});
}

unsigned int r2d_menus_clients(const R2dReadCfg *args)
{
    const WindowMenubar *const menubar = &args->r2d->menubar;
    unsigned int clients = 0u;
    for (unsigned int at = 0u; at < menubar->titles; at += 1u)
    {
        args->rects_out[clients] = menubar->title[at].rect;
        clients += 1u;
    }
    const unsigned int levels = menus_levels();
    for (unsigned int level = 0u; (level < levels) && (level < MENUBAR_MENU_LEVELS); level += 1u)
    {
        args->rects_out[clients] = menubar->menu_rect[level];
        clients += 1u;
    }
    return clients;
}

int r2d_menus_holds(const R2dReadCfg *args)
{
    unsigned int level = 0u;
    unsigned int index = 0u;
    return r2d_menus_hit(args->r2d, args->input, &level, &index) != WINDOW_HIT_NONE;
}

// the place of the button whose command is `command`, TOOLBAR_BUTTONS where none has it
unsigned int r2d_toolbar_place(const char *command)
{
    unsigned int at = 0u;
    while ((at < TOOLBAR_BUTTONS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_buttons[at].command,
                                                 .other = command, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

// the rectangle of the button `at`. The three stand side by side at the middle of the window
Rect r2d_toolbar_button(const WindowFrame *frame, unsigned int at)
{
    const int side = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WINDOW_READER_BAR_BUTTON,
                                .scale = frame->scale);
    const int gap =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WINDOW_READER_BAR_GAP, .scale = frame->scale);
    const int buttons = (int)TOOLBAR_BUTTONS;
    const int start = ((int)frame->width - (buttons * side) - ((buttons - 1) * gap)) / 2;
    // a place among the buttons is far inside what an int represents
    return (Rect){start + ((int)at * (side + gap)), frame->reader_bar.y + ((frame->reader_bar.height - side) / 2), side,
                  side};
}

// 1 where the button `at` is on: the play, or the pause
int r2d_toolbar_lit(const R2d *r2d, unsigned int at)
{
    if (r2d->game)
    {
        return ((at == TOOLBAR_PLAY) && EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL)) ||
               ((at == TOOLBAR_PAUSE) && EMBED_CALL(r2d_game_play.pausing, R2dGameEditorCfg, .key = NULL));
    }
    const int paused = r2d->paused_way != 0;
    return ((at == TOOLBAR_PLAY) && (paused || (r2d->shown.playing != 0))) || ((at == TOOLBAR_PAUSE) && paused);
}

int r2d_toolbar_off(const R2dReadCfg *args)
{
    const R2d *const r2d = args->r2d;
    const unsigned int at = r2d_toolbar_place(args->text);
    if (at == TOOLBAR_BUTTONS)
    {
        const int gamed =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->text, .other = R2D_COMMAND_GAME, .cap = LABEL_MAX_LEN);
        const int repeats = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->text, .other = R2D_COMMAND_EXPORT_AGAIN,
                                       .cap = LABEL_MAX_LEN);
        return (gamed && !r2d->game) || r2d_tool_foreign(args) ||
               (r2d->game && (repeats || (r2d_panes_place(args->text) < R2D_SKELETON_PANES)));
    }
    if (r2d->game)
    {
        // the pause of a game goes on before its play too, and the play then begins with the pause
        return (at == TOOLBAR_STEP) && !r2d_toolbar_lit(r2d, TOOLBAR_PLAY);
    }
    const int animate = r2d->shown.mode == R2D_SKELETON_EDITOR_ANIMATE;
    return ((at == TOOLBAR_PAUSE) && !r2d_toolbar_lit(r2d, TOOLBAR_PLAY)) || ((at == TOOLBAR_STEP) && !animate);
}

// the button at the place of `input`, TOOLBAR_BUTTONS where none is
unsigned int r2d_toolbar_hit(const R2d *r2d, const Input *input)
{
    unsigned int at = 0u;
    while ((at < TOOLBAR_BUTTONS) &&
           !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = r2d_toolbar_button(&r2d->frame, at),
                       .x = input->x, .y = input->y))
    {
        at += 1u;
    }
    return at;
}

int r2d_toolbar_holds(const R2dReadCfg *args)
{
    return r2d_toolbar_hit(args->r2d, args->input) < TOOLBAR_BUTTONS;
}

const char *r2d_toolbar_tip(const R2dReadCfg *args)
{
    const unsigned int at = r2d_toolbar_hit(args->r2d, args->input);
    if (at == TOOLBAR_BUTTONS)
    {
        return NULL;
    }
    *args->rects_out = r2d_toolbar_button(&args->r2d->frame, at);
    *args->command_out = s_buttons[at].command;
    return command_line_message(s_buttons[at].label);
}

const R2dToolSet *r2d_tool_set(const R2dReadCfg *args)
{
    return args->r2d->game ? &s_game_set : &s_skeleton_set;
}

// the place in `set` of the tool whose command is `text`, the count of `set` where no tool has it
static unsigned int tools_place(const R2dToolSet *set, const char *text)
{
    unsigned int at = 0u;
    while ((at < set->count) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = set->tools[at].command, .other = text, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

unsigned int r2d_tool_of(const R2dReadCfg *args)
{
    return tools_place(r2d_tool_set(args), args->text);
}

static int r2d_tool_foreign(const R2dReadCfg *args)
{
    const R2dToolSet *const own = r2d_tool_set(args);
    const R2dToolSet *const other = (own == &s_game_set) ? &s_skeleton_set : &s_game_set;
    return (tools_place(own, args->text) == own->count) && (tools_place(other, args->text) != other->count);
}

// the tool `at` of the strip of a skeleton used. The editor works on the view that it shows
void r2d_tools_skeleton_used(unsigned int at)
{
    if ((at == R2D_TOOL_SETUP) || (at == R2D_TOOL_ANIMATE))
    {
        EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg,
                   .mode = (at == R2D_TOOL_SETUP) ? R2D_SKELETON_EDITOR_SETUP : R2D_SKELETON_EDITOR_ANIMATE);
    }
    else if ((at == R2D_TOOL_DOPESHEET) || (at == R2D_TOOL_GRAPH))
    {
        // the Animation panel shows in animate mode alone
        EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
        EMBED_CALL(r2d_view_panels.footed, R2dViewPanelsCfg, .at = R2D_FOOT_ANIMATION);
        EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg,
                   .at = (at == R2D_TOOL_DOPESHEET) ? R2D_SKELETON_EDITOR_DOPESHEET : R2D_SKELETON_EDITOR_GRAPH);
    }
}

// the place of a window whose side is `size`, in the middle of the side `over` that starts at `from`
int r2d_middle_of(int from, unsigned int over, unsigned int size)
{
    // a window's sides are far inside what an int represents
    return from + (((int)over - (int)size) / 2);
}

R2dTipPlace r2d_tip_place(const R2d *r2d, int x, int y, unsigned long long now_ms)
{
    static const char *const s_control_labels[WINDOW_CONTROLS] = {"window.minimize", "window.maximize", "window.close"};
    const R2dToolSet *const set = EMBED_CALL(r2d_tool_set, R2dReadCfg, .r2d = r2d);
    R2dTipPlace place = {NULL, NULL, {x, y, 1, 1}, 0};
    unsigned int at = 0u;
    const unsigned int control = EMBED_CALL(window_controls.hit, ControlsCfg, .frame = &r2d->frame, .x = x, .y = y);
    if (EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &r2d->chrome.side_menu,
                   .frame = &r2d->frame, .x = x, .y = y, .at_pointer = &at) &&
        (at < set->count))
    {
        CommandLineItem item;
        place.label = command_line_message(set->tools[at].label);
        place.keys = menus_named(&(MenusCfg){.name = set->tools[at].command, .item = &item}) ? item.keys : "";
        place.anchor = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &r2d->chrome.side_menu,
                                  .frame = &r2d->frame, .at = at);
        place.beside = 1;
    }
    else if (control < WINDOW_CONTROLS)
    {
        place.label = command_line_message(s_control_labels[control]);
        place.anchor = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = &r2d->frame, .which = control);
    }
    else if (EMBED_CALL(wordmark_frame.holds, WordmarkFrameCfg,
                        .wordmark_read = EMBED_CALL(window_chrome_wordmark_table.read, WindowChromeCfg),
                        .frame = &r2d->frame, .x = x, .y = y, .now_ms = now_ms))
    {
        place.label = "orior";
        place.anchor = EMBED_CALL(wordmark_frame.logo_square, WordmarkFrameCfg, .frame = &r2d->frame, .now_ms = now_ms);
    }
    else
    {
        const char *command = NULL;
        const Input pointed = {.type = INPUT_MOVED, .x = x, .y = y};
        CommandLineItem item;
        place.label = EMBED_CALL(r2d_toolbar_tip, R2dReadCfg, .r2d = r2d, .input = &pointed, .rects_out = &place.anchor,
                                 .command_out = &command);
        place.keys = ((command != NULL) && menus_named(&(MenusCfg){.name = command, .item = &item})) ? item.keys : NULL;
    }
    return place;
}

R2dToolsLit r2d_tools_lit_of(const R2d *r2d)
{
    const R2dSkeletonEditorShown *const shown = &r2d->shown;
    const int preferring = r2d->preferences_view.preferences.displayed;
    if (r2d->game)
    {
        const int batching = EMBED_CALL(r2d_game_editor.batching, R2dGameEditorCfg, .key = NULL);
        const int profiling = EMBED_CALL(r2d_game_editor.profiling, R2dGameEditorCfg, .key = NULL);
        return (R2dToolsLit){SIDE_MENU_NONE, SIDE_MENU_NONE, SIDE_MENU_NONE,
                             (batching ? (1u << R2D_GAME_TOOL_BATCHING) : 0u) |
                                 (profiling ? (1u << R2D_GAME_TOOL_PROFILER) : 0u) |
                                 (preferring ? (1u << R2D_GAME_TOOL_PREFERENCES) : 0u)};
    }
    const R2dSkeletonPane *const panes = shown->panes.pane;
    return (R2dToolsLit){(shown->mode == R2D_SKELETON_EDITOR_SETUP) ? (int)R2D_TOOL_SETUP : (int)R2D_TOOL_ANIMATE,
                         (shown->mode != R2D_SKELETON_EDITOR_ANIMATE) ? SIDE_MENU_NONE
                         : (shown->tab == R2D_SKELETON_EDITOR_GRAPH)  ? (int)R2D_TOOL_GRAPH
                                                                      : (int)R2D_TOOL_DOPESHEET,
                         (shown->playing != 0) ? (int)R2D_TOOL_PLAY : SIDE_MENU_NONE,
                         ((panes[R2D_SKELETON_PANE_PREVIEW].open != 0) ? (1u << R2D_TOOL_PREVIEW) : 0u) |
                             ((panes[R2D_SKELETON_PANE_WEIGHTS].open != 0) ? (1u << R2D_TOOL_WEIGHTS) : 0u) |
                             (preferring ? (1u << R2D_TOOL_PREFERENCES) : 0u)};
}
