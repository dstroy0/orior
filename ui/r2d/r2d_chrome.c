// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_chrome.c: the chrome of r2d, on the thread of the window. R2d holds one GuiChrome, as tab does, and makes the
// calls of tab in the order of tab (ui/gui/src/window.c, window_step.c, window_input.c and thread.c). The frame holds
// one view alone, with no tools in the bar and no menu bar.
//
// The strip holds the tools of r2d. Each tool runs its command of the menu R2D_MENU, as a key or the door runs it.
// Setup and Animate set the mode of the editor, and the tool of the mode is lit. Dopesheet and Graph set the view at
// the foot, and the tool of that view is lit. Play starts and stops the play, and its tool is lit while the animation plays.
//
// Preview opens and closes the floating Preview of the editor. Preferences, at the foot of the strip, opens and closes
// the floating Preferences. The tool of each floating window is lit while the window is open.
//
// A rest on a tool shows the label of its command in a tip at the right of the tool. A rest on a control or on the eye
// shows its name in a tip over it. The status bar shows the active animation and its frame
#include "../../includes/window/controls.h"
#include "../../includes/window/lights.h"
#include "r2d.h"

// The word of the pacer for a wake at each refresh: the chrome moves or an animation plays. A word past it is a wait
// of its value less R2D_PACER_DELAYED milliseconds. The longest wait is R2D_PACER_LONGEST_MS, and the window then
// reads its deadlines again
#define R2D_PACER_REFRESH 1u
#define R2D_PACER_DELAYED 2u
#define R2D_PACER_LONGEST_MS 1000ULL
// the pause of the pacer where the system has no refresh to wait for
#define R2D_PAUSE_MS 16ULL

// The items of the status bar, from the right: the frame on show, then the active animation
#define R2D_ITEM_FRAME 0u
#define R2D_ITEM_ANIMATION 1u
#define R2D_ITEMS 2u

// The tools of the strip at their places. Each opens no menu and has no side pane. The label of a tool is the label of
// its command in the menu R2D_MENU, and a press runs that command
static const Tool s_r2d_tools[R2D_TOOLS] = {
    {"r2d.setup", "structure", "menu.r2d.r2d-setup", "r2d-setup", TOOL_TOP, 0, 0},
    {"r2d.animate", "sim", "menu.r2d.r2d-animate", "r2d-animate", TOOL_TOP, 0, 0},
    {"r2d.dopesheet", "pipeline", "menu.r2d.r2d-dopesheet", "r2d-dopesheet", TOOL_TOP, 0, 0},
    {"r2d.graph", "profile", "menu.r2d.r2d-graph", "r2d-graph", TOOL_TOP, 0, 0},
    {"r2d.play", "play", "menu.r2d.r2d-play", "r2d-play", TOOL_TOP, 0, 0},
    {"r2d.preview", "view", "menu.r2d.r2d-preview", "r2d-preview", TOOL_TOP, 0, 0},
    {"r2d.preferences", "gear", "menu.r2d.r2d-preferences", "r2d-preferences", TOOL_FOOTER, 0, 0},
};

// the commands of the menu of r2d that step the undo of the view, and the command that writes the view to its file
#define R2D_COMMAND_UNDO "undo"
#define R2D_COMMAND_REDO "redo"
#define R2D_COMMAND_SAVE "save"

static const GuiStatusItem s_r2d_items[R2D_ITEMS] = {
    {"r2d.frame", GUI_STATUS_ITEM_HOST},
    {"r2d.animation", GUI_STATUS_ITEM_HOST},
};

// The end of a paint of the lattice wakes the window, until r2d ends. The grounds' thread calls it
static void r2d_ground_painted(void)
{
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &g_r2d.paced) != R2D_PACER_ENDED)
    {
        EMBED_CALL(system_table.wake, SystemCfg, .system = g_r2d.system);
    }
}

// The text of the item `item`: the active animation's name, or its frame on show and its count of frames. An item is
// empty in setup mode and where no animation is active
static void r2d_item_text(const GuiStatusbarCfg *args)
{
    const R2dSkeletonEditorShown *const shown = &g_r2d.shown;
    VerbaLinea line = {args->text, args->size, 0ULL};
    if ((shown->mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown->span != NULL))
    {
        if (args->item == R2D_ITEM_ANIMATION)
        {
            mmgr_line_put(&line, shown->span->name);
        }
        else
        {
            mmgr_line_decimal(&line, shown->at, 1u);
            mmgr_line_ch(&line, '/');
            mmgr_line_decimal(&line, shown->span->frames, 1u);
        }
    }
    (void)mmgr_line_finish(&line);
}

// the place among the tools of the tool whose command is `name`, R2D_TOOLS where no tool has it
static unsigned int r2d_tool_of(const char *name)
{
    unsigned int at = 0u;
    while ((at < R2D_TOOLS) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_r2d_tools[at].command, .other = name, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

// Whether the reader cannot choose `item` in r2d: an item that the menu R2D_MENU does not hold
static int r2d_item_disabled(const CommandLineItem *item)
{
    return !EMBED_CALL(r2d_command_named, R2dCfg, .text = item->command);
}

int r2d_chrome_begun(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // the lights placed over the largest monitor, once: a size of the window moves no light
    EMBED_CALL(lights_table.display, LightsCfg, .width = r2d->monitor_width, .height = r2d->monitor_height);
    r2d->raster = &r2d->framebuffer.raster[0];
    if (!EMBED_CALL(gui_chrome.begin, GuiChromeCfg, .chrome = &r2d->chrome, .tools = s_r2d_tools,
                    .tools_count = R2D_TOOLS, .time_ms = clock_milliseconds()))
    {
        return 0;
    }
    // each tool docks where its window is, as the settings of tab start
    for (unsigned int at = 0u; at < R2D_TOOLS; at += 1u)
    {
        EMBED_CALL(window_side_menu.dock_set, SideMenuCfg, .side_menu = &r2d->chrome.side_menu, .at = at,
                   .dock = TOOL_DOCK_OWN);
    }
    // the claim takes the edges while the reader works in the view, and the strip comes back as the other parts do
    r2d->chrome.autohide_wanted = 1;
    r2d->chrome.strip_edge = 0;
    EMBED_CALL(wordmark_still_table.land, WordmarkStillCfg, .wordmark = &r2d->chrome.wordmark);
    r2d->frame.single_view = 1;
    r2d->frame.top_menu_tools_count = 0u;
    EMBED_CALL(window_tip.init, TipCfg, .tip = &r2d->tip);
    EMBED_CALL(window_pointer.init, PointerCfg, .pointer = &r2d->pointer);
    // no shape is POINTER_SHAPES. Thus the first send carries the picture
    r2d->pointer_shape_sent = POINTER_SHAPES;
    r2d->pointer_shown_sent = 0;
    g_window_woken = r2d_ground_painted;
    menus_answers(&(MenusOpenCfg){.disabled = r2d_item_disabled});
    return 1;
}

void r2d_chrome_ended(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // no paint wakes the window as the chrome lets its rasters go
    g_window_woken = NULL;
    EMBED_CALL(gui_chrome.end, GuiChromeCfg, .chrome = &r2d->chrome, .time_ms = clock_milliseconds());
    EMBED_CALL(framebuffer_rings.free, FramebufferRingsCfg, .framebuffer = &r2d->framebuffer);
    r2d->raster = NULL;
}

int r2d_chrome_sized(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const int scale = (args->scale > 0) ? args->scale : SCALE_ONE;
    // Every take of the size comes first, and nothing of the window changes before them. A size past the capacity of
    // the rasters, or a take that the block refuses, keeps the size that the window has
    if ((r2d->framebuffer.pages == NULL) &&
        !EMBED_CALL(block_framebuffer.init, BlockFramebufferCfg, .framebuffer = &r2d->framebuffer, .width = args->width,
                    .height = args->height))
    {
        return 0;
    }
    if (!EMBED_CALL(frame_buffer_framebuffer.fits, FramebufferCfg, .framebuffer_read = &r2d->framebuffer,
                    .width = args->width, .height = args->height))
    {
        return 0;
    }
    if (!EMBED_CALL(gui_chrome.taken, GuiChromeCfg, .chrome = &r2d->chrome, .width = args->width,
                    .height = args->height))
    {
        return 0;
    }
    (void)EMBED_CALL(block_framebuffer.fit, BlockFramebufferCfg, .framebuffer = &r2d->framebuffer, .width = args->width,
                     .height = args->height);
    (void)EMBED_CALL(gui_chrome.resized, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                     .ground = &r2d->framebuffer.raster[FRAMEBUFFER_BACKGROUND],
                     .ground_next = &r2d->framebuffer.raster[FRAMEBUFFER_BACKGROUND_NEXT], .palette = r2d->palette,
                     .menubar = NULL, .glyphs = &r2d->glyphs, .width = args->width, .height = args->height,
                     .scale = scale, .time_ms = clock_milliseconds());
    // the view always has the keys, and the claim takes the edges from the first size on
    (void)EMBED_CALL(gui_chrome.claim, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                     .palette = r2d->palette, .menubar = NULL, .glyphs = &r2d->glyphs, .on = 1,
                     .time_ms = clock_milliseconds());
    r2d->owed = 1;
    return 1;
}

unsigned int r2d_chrome_hit(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    Rect client[R2D_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_chrome.hits, GuiChromeCfg, .chrome_read = &r2d->chrome, .frame_read = &r2d->frame, .hits = &hits,
               .time_ms = clock_milliseconds());
    return EMBED_CALL(gui_chrome.hit_of, GuiChromeCfg, .hits_read = &hits, .x = args->input->x, .y = args->input->y);
}

int r2d_chrome_pointed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    if (input == NULL)
    {
        return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &r2d->pointer, .x = r2d->pointer.x,
                          .y = r2d->pointer.y, .shape = r2d->pointer.shape, .shown = 0);
    }
    unsigned int shape = EMBED_CALL(gui_chrome.pointer_shape, GuiChromeCfg, .hit = r2d_chrome_hit(args));
    unsigned int at = 0u;
    if (shape == POINTER_SHAPES)
    {
        shape = EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &r2d->chrome.side_menu,
                           .frame = &r2d->frame, .x = input->x, .y = input->y, .at_pointer = &at)
                    ? POINTER_HAND
                    : POINTER_ARROW;
    }
    return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &r2d->pointer, .x = input->x,
                      .y = input->y, .shape = shape, .shown = 1);
}

// The tool `at` of the strip used: a mode set, a view put at the foot, or the play started or stopped. Preview and
// Preferences each open or close their window. The editor works on the view that it shows
static void r2d_tool_used(unsigned int at)
{
    if ((at == R2D_TOOL_SETUP) || (at == R2D_TOOL_ANIMATE))
    {
        EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg,
                   .mode = (at == R2D_TOOL_SETUP) ? R2D_SKELETON_EDITOR_SETUP : R2D_SKELETON_EDITOR_ANIMATE);
    }
    else if ((at == R2D_TOOL_DOPESHEET) || (at == R2D_TOOL_GRAPH))
    {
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
    else if (at == R2D_TOOL_PREFERENCES)
    {
        EMBED_CALL(r2d_skeleton_preferences.turned, R2dSkeletonEditorCfg, .key = NULL);
    }
}

int r2d_chrome_pressed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    // a press in the top band while the claim keeps the bar away shows the bar at once
    if (EMBED_CALL(gui_chrome.top_band, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                   .palette = r2d->palette, .menubar = NULL, .glyphs = &r2d->glyphs, .x = input->x, .y = input->y,
                   .time_ms = clock_milliseconds()))
    {
        r2d->owed = 1;
        return 1;
    }
    const unsigned int hit = r2d_chrome_hit(args);
    // the control's bead flattens with the press, and the system acts on it at the release
    (void)EMBED_CALL(gui_chrome.press, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame, .hit = hit,
                     .x = input->x, .y = input->y, .time_ms = clock_milliseconds());
    if (hit != HIT_CLIENT)
    {
        r2d->owed = 1;
        return 1;
    }
    unsigned int at = 0u;
    if ((input->button != BUTTON_LEFT) ||
        !EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &r2d->chrome.side_menu,
                    .frame = &r2d->frame, .x = input->x, .y = input->y, .at_pointer = &at))
    {
        return 0;
    }
    // the tools are fewer than an int counts
    EMBED_CALL(gui_chrome.tool_press, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame, .at = (int)at,
               .time_ms = clock_milliseconds());
    if (at < R2D_TOOLS)
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = s_r2d_tools[at].command);
    }
    r2d->owed = 1;
    return 1;
}

// The undo or the redo that `name` names, sent to the view as a key, as the keys of tab send it (window_step.c). 1, or
// 0 with the reason said
static int r2d_view_stepped(R2d *r2d, const char *name)
{
    const ViewInput keyed = {.type = EDITOR_VIEW_KEY, .name = name};
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if (!EMBED_CALL(view_input_table.input, ViewInputCfg, .key = r2d->view_key, .input = &keyed, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    return 1;
}

// The view written to its file, as tab saves a tab (window_tabs.c). 1, or 0 with the reason said
static int r2d_view_saved(R2d *r2d)
{
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if (!EMBED_CALL(view_save_table.save, ViewSaveCfg, .key = r2d->view_key, .full = r2d->path, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason) == 0;
    }
    return 1;
}

int r2d_command_run(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const char *const name = args->text;
    if (!EMBED_CALL(r2d_command_named, R2dCfg, .text = name))
    {
        return REACH_NONE;
    }
    r2d->owed = 1;
    const int undo =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_UNDO, .cap = LABEL_MAX_LEN);
    if (undo || EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_REDO, .cap = LABEL_MAX_LEN))
    {
        return r2d_view_stepped(r2d, name);
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = R2D_COMMAND_SAVE, .cap = LABEL_MAX_LEN))
    {
        return r2d_view_saved(r2d);
    }
    const unsigned int at = r2d_tool_of(name);
    if (at == R2D_TOOLS)
    {
        return EMBED_CALL(r2d_import_run, R2dCfg, .r2d = r2d, .text = name, .words = args->words, .count = args->count);
    }
    r2d_tool_used(at);
    return 1;
}

void r2d_chrome_released(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    const unsigned int pressed = r2d->chrome.pressed;
    if (input->button != BUTTON_RIGHT)
    {
        r2d->chrome.pressed = HIT_CLIENT;
    }
    // a bead that a press flattened springs back
    EMBED_CALL(gui_chrome.release, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .buttons_more = NULL, .time_ms = clock_milliseconds());
    r2d->owed = 1;
    // a control pressed and let go over itself acts, as the view of tab acts (ui/gui/src/thread.c)
    if ((input->button == BUTTON_RIGHT) || (pressed == HIT_CLIENT) || (r2d_chrome_hit(args) != pressed))
    {
        return;
    }
    const unsigned int act =
        (pressed == HIT_MINIMIZE) ? ACT_MINIMIZE : ((pressed == HIT_MAXIMIZE) ? ACT_MAXIMIZE : ACT_CLOSE);
    EMBED_CALL(system_table.act, SystemCfg, .system = r2d->system, .act = act);
}

void r2d_chrome_tip_cleared(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    r2d->owed =
        EMBED_CALL(tip_pointer.point, TipPointCfg, .tip = &r2d->tip, .label = NULL, .time_ms = clock_milliseconds()) ||
        r2d->owed;
}

// The tip for the pointer at x, y, as the tips of tab are (ui/gui/src/window_input.c). A tool of the strip shows the
// label and the keys of its command at the right of its button. A control shows its name over it, and the eye in the
// bar shows the name of the program over it. No tip shows elsewhere
static void r2d_tip_pointed(R2d *r2d, int x, int y)
{
    static const char *const s_control_labels[WINDOW_CONTROLS] = {"window.minimize", "window.maximize", "window.close"};
    const char *label = NULL;
    const char *keys = NULL;
    Rect anchor = {x, y, 1, 1};
    int beside = 0;
    unsigned int at = 0u;
    const unsigned int control = EMBED_CALL(window_controls.hit, ControlsCfg, .frame = &r2d->frame, .x = x, .y = y);
    const unsigned long long now_ms = clock_milliseconds();
    if (EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &r2d->chrome.side_menu,
                   .frame = &r2d->frame, .x = x, .y = y, .at_pointer = &at) &&
        (at < R2D_TOOLS))
    {
        CommandLineItem item;
        label = command_line_message(s_r2d_tools[at].label);
        keys = menus_named(&(MenusCfg){.name = s_r2d_tools[at].command, .item = &item}) ? item.keys : "";
        anchor = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &r2d->chrome.side_menu,
                            .frame = &r2d->frame, .at = at);
        beside = 1;
    }
    else if (control < WINDOW_CONTROLS)
    {
        label = command_line_message(s_control_labels[control]);
        anchor = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = &r2d->frame, .which = control);
    }
    else if (EMBED_CALL(wordmark_frame.holds, WordmarkFrameCfg, .wordmark_read = &r2d->chrome.wordmark,
                        .frame = &r2d->frame, .x = x, .y = y, .now_ms = now_ms))
    {
        label = "orior";
        anchor = EMBED_CALL(wordmark_frame.logo_square, WordmarkFrameCfg, .frame = &r2d->frame, .now_ms = now_ms);
    }
    r2d->owed = EMBED_CALL(tip_pointer.point, TipPointCfg, .tip = &r2d->tip, .label = label, .keys = keys,
                           .anchor = anchor, .beside = beside, .time_ms = now_ms) ||
                r2d->owed;
}

void r2d_chrome_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if (args->input == NULL)
    {
        EMBED_CALL(r2d_chrome_tip_cleared, R2dCfg, .r2d = r2d);
        EMBED_CALL(gui_chrome.leave, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
                   .time_ms = clock_milliseconds());
        r2d->owed = 1;
        return;
    }
    const unsigned int bits =
        EMBED_CALL(gui_chrome.move, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame, .palette = r2d->palette,
                   .menubar = NULL, .glyphs = &r2d->glyphs, .menu_open = 0, .x = args->input->x, .y = args->input->y,
                   .time_ms = clock_milliseconds());
    r2d->owed = ((bits & GUI_CHROME_OWED) != 0u) || r2d->owed;
    r2d_tip_pointed(r2d, args->input->x, args->input->y);
}

void r2d_chrome_ticked(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if (r2d->frame.width == 0u)
    {
        return;
    }
    // the paint of the lattice that ended, shown
    r2d->owed = EMBED_CALL(gui_ground.shown, GuiGroundCfg, .ground = &r2d->chrome.background_fill) || r2d->owed;
    const unsigned int bits =
        EMBED_CALL(gui_chrome.tick, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                   .icons = &r2d->icons, .palette = r2d->palette, .menubar = NULL, .buttons_more_read = NULL,
                   .menu_open = 0, .time_ms = clock_milliseconds());
    r2d->owed = ((bits & GUI_CHROME_OWED) != 0u) || r2d->owed;
    r2d->owed = EMBED_CALL(tip_time.tick, TipTimeCfg, .tip = &r2d->tip, .time_ms = clock_milliseconds()) || r2d->owed;
}

void r2d_chrome_ground(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const unsigned long long now_ms = clock_milliseconds();
    (void)EMBED_CALL(gui_chrome.ground, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
                     .palette = r2d->palette, .raster = r2d->raster, .time_ms = now_ms);
    EMBED_CALL(gui_chrome.panes, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .time_ms = now_ms);
}

void r2d_chrome_parts(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const R2dSkeletonEditorShown *const shown = &r2d->shown;
    SideMenu *const strip = &r2d->chrome.side_menu;
    // The tool of the mode, the tool of the view at the foot in animate mode, and the play while it plays. Preview and
    // Preferences are each lit while their window is open
    strip->displayed = (shown->mode == R2D_SKELETON_EDITOR_SETUP) ? (int)R2D_TOOL_SETUP : (int)R2D_TOOL_ANIMATE;
    strip->collapsed = 0;
    strip->foot = (shown->mode != R2D_SKELETON_EDITOR_ANIMATE) ? SIDE_MENU_NONE
                  : (shown->tab == R2D_SKELETON_EDITOR_GRAPH)  ? (int)R2D_TOOL_GRAPH
                                                               : (int)R2D_TOOL_DOPESHEET;
    strip->right = (shown->playing != 0) ? (int)R2D_TOOL_PLAY : SIDE_MENU_NONE;
    strip->window_lit = ((shown->preview.open != 0) ? (1u << R2D_TOOL_PREVIEW) : 0u) |
                        ((shown->preferences_open != 0) ? (1u << R2D_TOOL_PREFERENCES) : 0u);
    const GuiStatus status = {.path = r2d->relative,
                              .indent_tabs = -1,
                              .items = s_r2d_items,
                              .items_count = R2D_ITEMS,
                              .item_text = r2d_item_text};
    const unsigned long long now_ms = clock_milliseconds();
    EMBED_CALL(gui_chrome.parts, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .glyphs = &r2d->glyphs, .icons = &r2d->icons,
               .title = r2d->title, .top_tools = NULL, .marked = TOP_MENU_TOOL_NONE, .focused = 1, .status = &status,
               .time_ms = now_ms);
    EMBED_CALL(gui_chrome.wordmark, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .glyphs = &r2d->glyphs, .icons = &r2d->icons,
               .time_ms = now_ms);
    // the frame's size is pixels, well inside an int
    EMBED_CALL(tip_raster.draw, TipRasterCfg, .tip = &r2d->tip, .raster = r2d->raster, .glyphs = &r2d->glyphs,
               .palette = r2d->palette, .bounds = (Rect){0, 0, (int)r2d->frame.width, (int)r2d->frame.height},
               .scale = r2d->frame.scale);
}

embed_atomic_word_value r2d_chrome_paced(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    const unsigned long long playing = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = NULL);
    if (r2d->chrome.autohide_moving || r2d->chrome.buttons_moving || (playing != 0ULL))
    {
        return R2D_PACER_REFRESH;
    }
    const unsigned long long now_ms = clock_milliseconds();
    unsigned long long deadlines[GUI_CHROME_WAKES];
    EMBED_CALL(gui_chrome.deadlines, GuiChromeCfg, .chrome_read = &r2d->chrome, .buttons_more_read = NULL,
               .deadlines_out = deadlines, .time_ms = now_ms);
    // the end of the rest of a tip is a deadline beside those of the chrome
    unsigned long long next_ms = EMBED_CALL(window_tip_read.deadline_ms, TipReadCfg, .tip_read = &r2d->tip);
    for (unsigned int at = 0u; at < GUI_CHROME_WAKES; at += 1u)
    {
        if ((deadlines[at] != 0ULL) && ((next_ms == 0ULL) || (deadlines[at] < next_ms)))
        {
            next_ms = deadlines[at];
        }
    }
    if (next_ms == 0ULL)
    {
        return R2D_PACER_STILL;
    }
    // a deadline that passed waits the least, 1 millisecond
    const unsigned long long wait_ms = (next_ms > now_ms) ? (next_ms - now_ms) : 1ULL;
    return (embed_atomic_word_value)(((wait_ms < R2D_PACER_LONGEST_MS) ? wait_ms : R2D_PACER_LONGEST_MS) +
                                     R2D_PACER_DELAYED);
}

void r2d_paced(void *context)
{
    // Explicit cast reads the context as the state that the start gave
    R2d *const r2d = (R2d *)context;
    for (;;)
    {
        const embed_atomic_word_value paced =
            EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->paced);
        if (paced == R2D_PACER_ENDED)
        {
            return;
        }
        if (paced == R2D_PACER_STILL)
        {
            (void)embed_word_wait(
                &(EmbedWordWaitCfg){.word = &r2d->paced, .old_value = paced, .nanoseconds = EMBED_WAIT_INFINITE});
            continue;
        }
        if (paced == R2D_PACER_REFRESH)
        {
            if (system_refresh_wait() == 0)
            {
                platform_paused(R2D_PAUSE_MS);
            }
            EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
            continue;
        }
        // A wait for the deadline, which a new word ends first. Where the word is the same at the end, the deadline
        // came: the word goes still and the window wakes. The wait is no longer than R2D_PACER_LONGEST_MS, far inside
        // the nanoseconds of a word
        (void)embed_word_wait(
            &(EmbedWordWaitCfg){.word = &r2d->paced,
                                .old_value = paced,
                                .nanoseconds = (embed_word)(paced - R2D_PACER_DELAYED) * (embed_word)1000000u});
        embed_atomic_word_value expected = paced;
        if (EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &r2d->paced,
                       .expected = &expected, .value = R2D_PACER_STILL))
        {
            EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
        }
    }
}

void r2d_pace_told(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const embed_atomic_word_value next = r2d_chrome_paced(args);
    const embed_atomic_word_value was =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->paced);
    if ((was != R2D_PACER_ENDED) && (was != next))
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->paced, .value = next);
        embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->paced});
    }
}
