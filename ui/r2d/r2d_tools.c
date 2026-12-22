// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_tools.c: the tools of the strip of r2d (r2d_chrome.c draws the strip). Each tool runs its command of the
// menus, as a key or the door runs it. The strip holds the tools of the editor that takes the file.
//
// For a skeleton, Setup and Animate set the mode of the editor, and the tool of the mode is lit. Dopesheet and Graph
// set the view at the foot, and the tool of that view is lit. Play starts and stops the play, and its tool is lit while
// the animation plays. Preview opens and closes the floating Preview of the editor. Preferences, at the foot of the
// strip, opens and closes the window of Preferences. The tool of each is lit while it is open.
//
// For a game, one tool opens and closes the light batches of the frame, and one the 2D profiler. Preferences is at the
// foot of the strip there too. Each is lit while its own is open
#include "r2d.h"

// The tools of the strip at their places. Each opens no menu and has no side pane. The label of a tool is the label of
// its command in the menus, and a press runs that command
static const Tool s_skeleton_tools[R2D_TOOLS] = {
    {"r2d.setup", "structure", "menu.window.r2d-setup", "r2d-setup", TOOL_TOP, 0, 0},
    {"r2d.animate", "sim", "menu.window.r2d-animate", "r2d-animate", TOOL_TOP, 0, 0},
    {"r2d.dopesheet", "pipeline", "menu.window.r2d-dopesheet", "r2d-dopesheet", TOOL_TOP, 0, 0},
    {"r2d.graph", "profile", "menu.window.r2d-graph", "r2d-graph", TOOL_TOP, 0, 0},
    {"r2d.play", "play", "menu.edit.r2d-play", "r2d-play", TOOL_TOP, 0, 0},
    {"r2d.preview", "view", "menu.window.r2d-preview", "r2d-preview", TOOL_TOP, 0, 0},
    {"r2d.preferences", "gear", "menu.edit.r2d-preferences", R2D_COMMAND_PREFERENCES, TOOL_FOOTER, 0, 0},
};
static const Tool s_game_tools[R2D_GAME_TOOLS] = {
    {"r2d.batching", "stage", "menu.window.r2d-batching", "r2d-batching", TOOL_TOP, 0, 0},
    {"r2d.profiler", "profile", "menu.window.r2d-profiler", "r2d-profiler", TOOL_TOP, 0, 0},
    {"r2d.preferences", "gear", "menu.edit.r2d-preferences", R2D_COMMAND_PREFERENCES, TOOL_FOOTER, 0, 0},
};
static const R2dToolSet s_skeleton_set = {s_skeleton_tools, R2D_TOOLS};
static const R2dToolSet s_game_set = {s_game_tools, R2D_GAME_TOOLS};

const R2dToolSet *r2d_tool_set(const R2dCfg *args)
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

unsigned int r2d_tool_of(const R2dCfg *args)
{
    return tools_place(r2d_tool_set(args), args->text);
}

int r2d_tool_foreign(const R2dCfg *args)
{
    const R2dToolSet *const own = r2d_tool_set(args);
    const R2dToolSet *const other = (own == &s_game_set) ? &s_skeleton_set : &s_game_set;
    return (tools_place(own, args->text) == own->count) && (tools_place(other, args->text) != other->count);
}

// the tool `at` of the strip of a skeleton used. The editor works on the view that it shows
static void tools_skeleton_used(unsigned int at)
{
    if ((at == R2D_TOOL_SETUP) || (at == R2D_TOOL_ANIMATE))
    {
        EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg,
                   .mode = (at == R2D_TOOL_SETUP) ? R2D_SKELETON_EDITOR_SETUP : R2D_SKELETON_EDITOR_ANIMATE);
    }
    else if ((at == R2D_TOOL_DOPESHEET) || (at == R2D_TOOL_GRAPH))
    {
        // the foot shows in animate mode alone
        EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
        EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg,
                   .at = (at == R2D_TOOL_DOPESHEET) ? R2D_SKELETON_EDITOR_DOPESHEET : R2D_SKELETON_EDITOR_GRAPH);
    }
    else if (at == R2D_TOOL_PLAY)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_PLAY,
                         .now_ms = clock_milliseconds());
    }
    else if (at == R2D_TOOL_PREVIEW)
    {
        EMBED_CALL(r2d_skeleton_preview.turned, R2dSkeletonEditorCfg, .key = NULL);
    }
}

void r2d_tool_used(const R2dCfg *args)
{
    if (args->at == (args->r2d->game ? R2D_GAME_TOOL_PREFERENCES : R2D_TOOL_PREFERENCES))
    {
        r2d_preferences_toggled(args);
    }
    else if (!args->r2d->game)
    {
        tools_skeleton_used(args->at);
    }
    else if (args->at == R2D_GAME_TOOL_BATCHING)
    {
        EMBED_CALL(r2d_game_editor.batched, R2dGameEditorCfg, .key = NULL);
    }
    else if (args->at == R2D_GAME_TOOL_PROFILER)
    {
        EMBED_CALL(r2d_game_editor.profiled, R2dGameEditorCfg, .key = NULL);
    }
}

void r2d_tools_lit(const R2dCfg *args)
{
    const R2dSkeletonEditorShown *const shown = &args->r2d->shown;
    SideMenu *const strip = &args->r2d->chrome.side_menu;
    const int preferring = args->r2d->preferences_view.preferences.displayed;
    strip->collapsed = 0;
    if (args->r2d->game)
    {
        const int batching = EMBED_CALL(r2d_game_editor.batching, R2dGameEditorCfg, .key = NULL);
        const int profiling = EMBED_CALL(r2d_game_editor.profiling, R2dGameEditorCfg, .key = NULL);
        strip->displayed = SIDE_MENU_NONE;
        strip->foot = SIDE_MENU_NONE;
        strip->right = SIDE_MENU_NONE;
        strip->window_lit = (batching ? (1u << R2D_GAME_TOOL_BATCHING) : 0u) |
                            (profiling ? (1u << R2D_GAME_TOOL_PROFILER) : 0u) |
                            (preferring ? (1u << R2D_GAME_TOOL_PREFERENCES) : 0u);
        return;
    }
    strip->displayed = (shown->mode == R2D_SKELETON_EDITOR_SETUP) ? (int)R2D_TOOL_SETUP : (int)R2D_TOOL_ANIMATE;
    strip->foot = (shown->mode != R2D_SKELETON_EDITOR_ANIMATE) ? SIDE_MENU_NONE
                  : (shown->tab == R2D_SKELETON_EDITOR_GRAPH)  ? (int)R2D_TOOL_GRAPH
                                                               : (int)R2D_TOOL_DOPESHEET;
    strip->right = (shown->playing != 0) ? (int)R2D_TOOL_PLAY : SIDE_MENU_NONE;
    strip->window_lit =
        ((shown->preview.open != 0) ? (1u << R2D_TOOL_PREVIEW) : 0u) | (preferring ? (1u << R2D_TOOL_PREFERENCES) : 0u);
}
