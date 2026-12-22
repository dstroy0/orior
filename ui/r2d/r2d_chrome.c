// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_chrome.c: the chrome of r2d, on the thread of the window. R2d holds one GuiChrome, as tab does, and makes the
// calls of tab in the order of tab (ui/gui/src/window.c, window_step.c, window_input.c and thread.c). The frame holds
// one view alone, with no tools in the bar. The bar, the strip and the status bar always show, as in the Unity editor.
// The menu bar stands in the bar (r2d_menus.c).
//
// The strip holds the tools of the editor of the file (r2d_tools.c). Each tool runs its command of the menus, as a key
// or the door runs it.
//
// A rest on a tool shows the label of its command in a tip at the right of the tool. A rest on a control or on the eye
// shows its name in a tip over it. The status bar shows the active animation and its frame
#include "../../includes/window/controls.h"
#include "../../includes/window/lights.h"
#include "r2d.h"
#include "view/viewpanels.h"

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

int r2d_chrome_begun(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const R2dToolSet *const set = r2d_tool_set(args);
    // the lights placed over the largest monitor, once: a size of the window moves no light
    EMBED_CALL(lights_table.display, LightsCfg, .width = r2d->monitor_width, .height = r2d->monitor_height);
    r2d->raster = &r2d->framebuffer.raster[0];
    if (!EMBED_CALL(gui_chrome.begin, GuiChromeCfg, .chrome = &r2d->chrome, .tools = set->tools,
                    .tools_count = set->count, .time_ms = clock_milliseconds()))
    {
        return 0;
    }
    // each tool docks where its window is, as the settings of tab start
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        EMBED_CALL(window_side_menu.dock_set, SideMenuCfg, .side_menu = &r2d->chrome.side_menu, .at = at,
                   .dock = TOOL_DOCK_OWN);
    }
    // the claim takes no edge: the bar, the strip and the status bar stay, as in the Unity editor
    r2d->chrome.autohide_wanted = 0;
    r2d->chrome.strip_edge = 0;
    EMBED_CALL(wordmark_still_table.land, WordmarkStillCfg, .wordmark = &r2d->chrome.wordmark);
    r2d->frame.single_view = 1;
    r2d->frame.top_menu_tools_count = 0u;
    EMBED_CALL(gui_menubar.init, GuiMenubarCfg, .menubar = &r2d->menubar);
    EMBED_CALL(window_tip.init, TipCfg, .tip = &r2d->tip);
    EMBED_CALL(window_pointer.init, PointerCfg, .pointer = &r2d->pointer);
    // no shape is POINTER_SHAPES. Thus the first send carries the picture
    r2d->pointer_shape_sent = POINTER_SHAPES;
    r2d->pointer_shown_sent = 0;
    r2d->pointer_sent = NULL;
    g_window_woken = r2d_ground_painted;
    menus_answers(&(MenusOpenCfg){.disabled = r2d_item_disabled});
    return r2d_preferences_begun(args);
}

void r2d_chrome_ended(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // no paint wakes the window as the chrome lets its rasters go
    g_window_woken = NULL;
    r2d_preferences_ended(args);
    EMBED_CALL(gui_chrome.end, GuiChromeCfg, .chrome = &r2d->chrome, .time_ms = clock_milliseconds());
    EMBED_CALL(framebuffer_rings.free, FramebufferRingsCfg, .framebuffer = &r2d->framebuffer);
    r2d->raster = NULL;
}

int r2d_chrome_sized(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const int system_scale = (args->scale > 0) ? args->scale : SCALE_ONE;
    // the frame takes the scale of the system times the zoom of Preferences
    const int scale = EMBED_CALL(gui_preferences_view.scale, GuiPreferencesViewCfg, .view_read = &r2d->preferences_view,
                                 .system_scale = system_scale);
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
    EMBED_CALL(r2d_menus_closed, R2dCfg, .r2d = r2d);
    r2d->system_scale = system_scale;
    (void)EMBED_CALL(block_framebuffer.fit, BlockFramebufferCfg, .framebuffer = &r2d->framebuffer, .width = args->width,
                     .height = args->height);
    (void)EMBED_CALL(gui_chrome.resized, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                     .ground = &r2d->framebuffer.raster[FRAMEBUFFER_BACKGROUND],
                     .ground_next = &r2d->framebuffer.raster[FRAMEBUFFER_BACKGROUND_NEXT], .palette = r2d->palette,
                     .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .width = args->width, .height = args->height,
                     .scale = scale, .time_ms = clock_milliseconds());
    // the claim follows its switch, which is off
    (void)EMBED_CALL(gui_chrome.claim, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                     .palette = r2d->palette, .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .on = 1,
                     .time_ms = clock_milliseconds());
    EMBED_CALL(r2d_menus_laid, R2dCfg, .r2d = r2d);
    r2d->owed = 1;
    return 1;
}

unsigned int r2d_chrome_hit(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    Rect client[R2D_HIT_CLIENTS];
    ViewHits hits = {.client = client,
                     .clients = EMBED_CALL(r2d_menus_clients, R2dCfg, .r2d = args->r2d, .rects_out = client)};
    EMBED_CALL(gui_chrome.hits, GuiChromeCfg, .chrome_read = &r2d->chrome, .frame_read = &r2d->frame, .hits = &hits,
               .time_ms = clock_milliseconds());
    return EMBED_CALL(gui_chrome.hit_of, GuiChromeCfg, .hits_read = &hits, .x = args->input->x, .y = args->input->y);
}

// The shape of the pointer over the view: a resize shape on a space between two panels and through its drag. A pane of
// the view that covers the space keeps the arrow
static unsigned int r2d_panel_shape(R2d *r2d, const Input *input)
{
    const unsigned int shape = EMBED_CALL(r2d_view_panels.pointed, R2dViewPanelsCfg, .x = input->x, .y = input->y);
    if ((shape == POINTER_ARROW) || (r2d->held != R2D_HELD_NONE))
    {
        return shape;
    }
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame,
                                          .glyphs = &r2d->glyphs, .x = input->x, .y = input->y);
    return ((index >= R2D_PANEL_SPACES) && (index < R2D_PANEL_SPACES + R2D_PANEL_SIZED)) ? shape : POINTER_ARROW;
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
    // over an open menu and over a title the pointer is the arrow, whatever is under the menu
    if (EMBED_CALL(r2d_menus_holds, R2dCfg, .r2d = r2d, .input = input))
    {
        return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &r2d->pointer, .x = input->x,
                          .y = input->y, .shape = POINTER_ARROW, .shown = 1);
    }
    unsigned int shape = EMBED_CALL(gui_chrome.pointer_shape, GuiChromeCfg, .hit = r2d_chrome_hit(args));
    unsigned int at = 0u;
    if (shape == POINTER_SHAPES)
    {
        shape = EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &r2d->chrome.side_menu,
                           .frame = &r2d->frame, .x = input->x, .y = input->y, .at_pointer = &at)
                    ? POINTER_HAND
                    : r2d_panel_shape(r2d, input);
    }
    return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &r2d->pointer, .x = input->x,
                      .y = input->y, .shape = shape, .shown = 1);
}

int r2d_chrome_pressed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    // a press in the top band while the claim keeps the bar away shows the bar at once
    if (EMBED_CALL(gui_chrome.top_band, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame,
                   .palette = r2d->palette, .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .x = input->x,
                   .y = input->y, .time_ms = clock_milliseconds()))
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
    const R2dToolSet *const set = r2d_tool_set(args);
    if (at < set->count)
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = set->tools[at].command);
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
    const unsigned int at = r2d_tool_of(args);
    if (at == r2d_tool_set(args)->count)
    {
        return r2d_import_run(args);
    }
    EMBED_CALL(r2d_tool_used, R2dCfg, .r2d = r2d, .at = at);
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
    const R2dToolSet *const set = EMBED_CALL(r2d_tool_set, R2dCfg, .r2d = r2d);
    const char *label = NULL;
    const char *keys = NULL;
    Rect anchor = {x, y, 1, 1};
    int beside = 0;
    unsigned int at = 0u;
    const unsigned int control = EMBED_CALL(window_controls.hit, ControlsCfg, .frame = &r2d->frame, .x = x, .y = y);
    const unsigned long long now_ms = clock_milliseconds();
    if (EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &r2d->chrome.side_menu,
                   .frame = &r2d->frame, .x = x, .y = y, .at_pointer = &at) &&
        (at < set->count))
    {
        CommandLineItem item;
        label = command_line_message(set->tools[at].label);
        keys = menus_named(&(MenusCfg){.name = set->tools[at].command, .item = &item}) ? item.keys : "";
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
                   .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .menu_open = menus_levels() > 0u,
                   .x = args->input->x, .y = args->input->y, .time_ms = clock_milliseconds());
    r2d->owed = ((bits & GUI_CHROME_OWED) != 0u) || r2d->owed;
    // a menu that is open, or a title, has no tip
    if ((menus_levels() != 0u) || EMBED_CALL(r2d_menus_holds, R2dCfg, .r2d = r2d, .input = args->input))
    {
        EMBED_CALL(r2d_chrome_tip_cleared, R2dCfg, .r2d = r2d);
        return;
    }
    r2d_tip_pointed(r2d, args->input->x, args->input->y);
}

void r2d_chrome_ticked(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if (r2d->frame.width == 0u)
    {
        return;
    }
    r2d_menus_ticked(args);
    // the paint of the lattice that ended, shown
    r2d->owed = EMBED_CALL(gui_ground.shown, GuiGroundCfg, .ground = &r2d->chrome.background_fill) || r2d->owed;
    const unsigned int bits =
        EMBED_CALL(gui_chrome.tick, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                   .icons = &r2d->icons, .palette = r2d->palette, .menubar = &r2d->menubar, .buttons_more_read = NULL,
                   .menu_open = menus_levels() > 0u, .time_ms = clock_milliseconds());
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
    r2d_tools_lit(args);
    const GuiStatus status = {.path = r2d->relative,
                              .indent_tabs = -1,
                              .items = s_r2d_items,
                              .items_count = R2D_ITEMS,
                              .item_text = r2d_item_text};
    const unsigned long long now_ms = clock_milliseconds();
    EMBED_CALL(gui_chrome.parts, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .glyphs = &r2d->glyphs, .icons = &r2d->icons,
               .title = r2d->title, .top_tools = NULL, .marked = TOP_MENU_TOOL_NONE,
               .focused = !(r2d->preferences_view.preferences.displayed && r2d->preferences_view.preferences.focused),
               .status = &status, .time_ms = now_ms);
    EMBED_CALL(gui_menubar_glyphs_frame.titles_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &r2d->menubar,
               .raster = r2d->raster, .glyphs = &r2d->glyphs, .palette = r2d->palette, .frame = &r2d->frame);
    EMBED_CALL(gui_chrome.wordmark, GuiChromeCfg, .chrome = &r2d->chrome, .frame_read = &r2d->frame,
               .palette = r2d->palette, .raster = r2d->raster, .glyphs = &r2d->glyphs, .icons = &r2d->icons,
               .time_ms = now_ms);
    // the open menus go over every part, and the tip over them
    EMBED_CALL(gui_menubar_glyphs_frame.menus_draw, GuiMenubarGlyphsFrameCfg, .menubar_read = &r2d->menubar,
               .raster = r2d->raster, .glyphs = &r2d->glyphs, .palette = r2d->palette, .frame = &r2d->frame);
    // the frame's size is pixels, well inside an int
    EMBED_CALL(tip_raster.draw, TipRasterCfg, .tip = &r2d->tip, .raster = r2d->raster, .glyphs = &r2d->glyphs,
               .palette = r2d->palette, .bounds = (Rect){0, 0, (int)r2d->frame.width, (int)r2d->frame.height},
               .scale = r2d->frame.scale);
}

embed_atomic_word_value r2d_chrome_paced(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    const unsigned long long playing = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = NULL);
    const int moving = r2d->game && EMBED_CALL(r2d_game_editor.moving, R2dGameEditorCfg, .key = NULL);
    if (r2d->chrome.autohide_moving || r2d->chrome.buttons_moving || (playing != 0ULL) || moving)
    {
        return R2D_PACER_REFRESH;
    }
    const unsigned long long now_ms = clock_milliseconds();
    unsigned long long deadlines[GUI_CHROME_WAKES];
    EMBED_CALL(gui_chrome.deadlines, GuiChromeCfg, .chrome_read = &r2d->chrome, .buttons_more_read = NULL,
               .deadlines_out = deadlines, .time_ms = now_ms);
    // the end of the rest of a tip is a deadline beside those of the chrome
    unsigned long long next_ms = EMBED_CALL(window_tip_read.deadline_ms, TipReadCfg, .tip_read = &r2d->tip);
    // the next frame of Preferences, while its window is open
    const unsigned long long preferences_ms = r2d_preferences_deadline_ms(args);
    next_ms =
        ((preferences_ms != 0ULL) && ((next_ms == 0ULL) || (preferences_ms < next_ms))) ? preferences_ms : next_ms;
    // the end of the rest on a row of a menu
    const unsigned long long rest_ms = menus_rest_due();
    next_ms = ((rest_ms != 0ULL) && ((next_ms == 0ULL) || (rest_ms < next_ms))) ? rest_ms : next_ms;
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
