// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// side_menu.c: the tool side_menu and the frame's gap down the right, each tinted with the ink.
//
// The buttons of the top group go down from the head of the side_menu. The buttons of the foot group go up from its
// foot. The page's side_menu gives the position of each button.
#include "side_menu.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "lights.h"

#include "block.h"

typedef struct
{
    GuiSideMenu *side_menu;
    const GuiFrame *frame;
    const GuiRect *strip;
    unsigned long long time_ms;
    unsigned int at;
} SideMenuCtx;

// the tools, the top group then the foot group
const GuiTool g_gui_tools[] = {
    {"explorer", "folder", "tool.explorer", "edit-view", GUI_TOOL_TOP, 0, 1},
    {"search", "search", "tool.search", "search", GUI_TOOL_TOP, 0, 1},
    {"references", "references", "tool.references", "", GUI_TOOL_TOP, 0, 1},
    {"structure", "structure", "tool.structure", "", GUI_TOOL_TOP, 0, 1},
    {"commit", "commit", "tool.commit", "commit-view", GUI_TOOL_TOP, 0, 1},
    {"review", "review", "tool.review", "", GUI_TOOL_TOP, 0, 1},
    {"more", "more", "tool.more-tool-windows", "", GUI_TOOL_TOP, 1, 0},
    {"run", "run", "tool.run", "run-view", GUI_TOOL_FOOTER, 0, 0},
    {"debug", "debug", "tool.debug", "debug-view", GUI_TOOL_FOOTER, 0, 0},
    {"terminal", "terminal", "tool.terminal", "terminal-view", GUI_TOOL_FOOTER, 0, 0},
    {"profile", "profile", "tool.profile", "profile-view", GUI_TOOL_FOOTER, 0, 0},
    {"containers", "containers", "tool.containers", "containers-view", GUI_TOOL_FOOTER, 0, 0},
    {"database", "database", "tool.database", "database-view", GUI_TOOL_FOOTER, 0, 0},
    {"comms", "comms", "tool.comms", "comms-view", GUI_TOOL_FOOTER, 0, 0},
    {"plugins", "plugins", "tool.plugins", "", GUI_TOOL_FOOTER, 0, 0},
    {"problems", "problems", "tool.problems", "", GUI_TOOL_FOOTER, 0, 1},
    {"tests", "tests", "tool.tests", "", GUI_TOOL_FOOTER, 0, 1},
    {"git", "git", "tool.git", "", GUI_TOOL_FOOTER, 0, 1},
    {"runs", "runs", "tool.runs", "", GUI_TOOL_FOOTER, 0, 1},
};
const unsigned int g_gui_tools_count = sizeof(g_gui_tools) / sizeof(g_gui_tools[0]);
_Static_assert(sizeof(g_gui_tools) / sizeof(g_gui_tools[0]) <= GUI_BEAD_TOOLS_MAX, "the bead's atlas holds frames a tool");
_Static_assert(sizeof(g_gui_tools) / sizeof(g_gui_tools[0]) <= GUI_SIDE_MENU_TOOLS_MAX, "the side menu holds its tools");
_Static_assert(GUI_SIDE_MENU_TOOLS_MAX <= 32u, "the frame's mask of hidden icons holds a bit for each tool");

// Each tool's dock that a call set, one more than its GUI_TOOL_DOCK_*, by its place among the tools. A 0 is no dock
// set, and the tool docks where its window is
static unsigned char s_side_menu_docks[GUI_SIDE_MENU_TOOLS_MAX];

unsigned int gui_side_menu_dock(const GuiSideMenuCfg *args)
{
    if (args->at >= g_gui_tools_count)
    {
        return GUI_TOOL_DOCK_BOTTOM;
    }
    if (s_side_menu_docks[args->at] != 0u)
    {
        return (unsigned int)s_side_menu_docks[args->at] - 1u;
    }
    return g_gui_tools[args->at].side ? GUI_TOOL_DOCK_LEFT : GUI_TOOL_DOCK_BOTTOM;
}

void gui_side_menu_dock_set(const GuiSideMenuCfg *args)
{
    if ((args->at < g_gui_tools_count) && (args->dock <= GUI_TOOL_DOCK_OWN))
    {
        // a dock is below 3, and one more than it fits in a byte. The tool's own dock is no dock set
        s_side_menu_docks[args->at] =
            (args->dock == GUI_TOOL_DOCK_OWN) ? 0u : (unsigned char)(args->dock + 1u);
    }
}

void gui_side_menu_init(const GuiSideMenuInitCfg *args)
{
    args->side_menu->pointed = GUI_SIDE_MENU_NONE;
    args->side_menu->displayed = GUI_SIDE_MENU_NONE;
    args->side_menu->foot = GUI_SIDE_MENU_NONE;
    args->side_menu->right = GUI_SIDE_MENU_NONE;
    args->side_menu->collapsed = 0;
    args->side_menu->problems_marked = 0;
    args->side_menu->runs_live = 0u;
    args->side_menu->runs_panicked = 0u;
    EMBED_CALL(gui_buttons.init, GuiButtonsCfg, .buttons = &args->side_menu->buttons);
}

// whether the frame hides the icon of the tool `at`
EMBED_INLINE int side_menu_hidden(const SideMenuCtx *args)
{
    return (args->frame->strip_hidden & (1u << args->at)) != 0u;
}

// the bead's cell top left for the tool `at`: the button's, the margin out. The cell keeps the button's side while the
// frame hides the tool, and the bake keeps its frames
EMBED_INLINE GuiRect side_menu_bead_cell(const SideMenuCtx *args)
{
    const GuiRect button =
        EMBED_CALL(gui_side_menu.button, GuiSideMenuCfg, .frame = args->frame, .strip = args->strip, .at = args->at);
    const int pad =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_BEAD_PAD, .scale = args->frame->scale);
    const int side =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_SIDE_MENU_BUTTON, .scale = args->frame->scale);
    return (GuiRect){button.x - pad, button.y - pad, side, side};
}

GuiRect gui_side_menu_button(const GuiSideMenuCfg *args)
{
    const int scale = args->frame->scale;
    const int side = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_SIDE_MENU_BUTTON, .scale = scale);
    const int pitch =
        side + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_SIDE_MENU_BUTTON_GAP, .scale = scale);
    const int pad = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_SIDE_MENU_PAD, .scale = scale);
    // the strip that holds the button: the strip that the caller passes, else that of the frame
    const GuiRect strip = (args->strip != NULL) ? *args->strip : args->frame->side_menu;
    const int x = strip.x + ((strip.width - side) / 2);
    const unsigned int at = (args->at < g_gui_tools_count) ? args->at : 0u;
    // a hidden tool's button has no width and no height, and holds no pixel
    const int shown = !EMBED_CALL(side_menu_hidden, SideMenuCtx, .frame = args->frame, .at = at) ? side : 0;
    if (g_gui_tools[at].group == GUI_TOOL_TOP)
    {
        unsigned int before = 0u;
        for (unsigned int each = 0u; each < at; each += 1u)
        {
            before += ((g_gui_tools[each].group == GUI_TOOL_TOP) &&
                       !EMBED_CALL(side_menu_hidden, SideMenuCtx, .frame = args->frame, .at = each))
                          ? 1u
                          : 0u;
        }
        // the tools before are far fewer than an int counts
        return (GuiRect){x, strip.y + pad + ((int)before * pitch), shown, shown};
    }
    unsigned int after = 0u;
    for (unsigned int each = at + 1u; each < g_gui_tools_count; each += 1u)
    {
        after += ((g_gui_tools[each].group == GUI_TOOL_FOOTER) &&
                  !EMBED_CALL(side_menu_hidden, SideMenuCtx, .frame = args->frame, .at = each))
                     ? 1u
                     : 0u;
    }
    // the tools after are far fewer than an int counts
    return (GuiRect){x, strip.y + strip.height - pad - side - ((int)after * pitch), shown, shown};
}

int gui_side_menu_hit(const GuiSideMenuFrameCfg *args)
{
    unsigned int *at = args->at_pointer;
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->frame->side_menu, .x = args->x,
                    .y = args->y))
    {
        return 0;
    }
    for (unsigned int each = 0u; each < g_gui_tools_count; each += 1u)
    {
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                       .rect = EMBED_CALL(gui_side_menu.button, GuiSideMenuCfg, .frame = args->frame, .at = each),
                       .x = args->x, .y = args->y))
        {
            *at = each;
            return 1;
        }
    }
    return 0;
}

int gui_side_menu_move(const GuiSideMenuFrameXCfg *args)
{
    unsigned int at = 0u;
    // the tools are fewer than an int counts
    const int pointed = EMBED_CALL(gui_side_menu_frame.hit, GuiSideMenuFrameCfg, .frame = args->frame, .x = args->x,
                                   .y = args->y, .at_pointer = &at)
                            ? (int)at
                            : GUI_SIDE_MENU_NONE;
    if (pointed == args->side_menu->pointed)
    {
        return 0;
    }
    args->side_menu->pointed = pointed;
    return 1;
}

void gui_side_menu_leave(const GuiSideMenuFrameXCfg *args)
{
    args->side_menu->pointed = GUI_SIDE_MENU_NONE;
}

void gui_side_menu_press(const GuiSideMenuFrameXCfg *args)
{
    if ((args->at < 0) || ((unsigned int)args->at >= g_gui_tools_count))
    {
        return;
    }
    // the tool's place is not negative
    EMBED_CALL(gui_buttons_move.press, GuiButtonsMoveCfg, .buttons = &args->side_menu->buttons, .tool = (unsigned int)args->at,
               .time_ms = args->time_ms);
}

void gui_side_menu_release(const GuiSideMenuFrameXCfg *args)
{
    EMBED_CALL(gui_buttons_move.release, GuiButtonsMoveCfg, .buttons = &args->side_menu->buttons, .time_ms = args->time_ms);
}

void gui_side_menu_draw(const GuiSideMenuFrameRasterCfg *args)
{
    GuiIcons *icons = args->icons;
    // the side_menu's pane is the slat its edge shows, whole outside the claim, positioned by the frame's base; the tools are
    // in the slat
    const GuiRect pane = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->frame->side_menu_band,
                                    .other = args->frame->side_menu);
    const int scale = args->frame->scale;
    const unsigned int icon =
        (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_SIDE_MENU_ICON, .scale = scale);
    const float stroke = GUI_SIDE_MENU_STROKE * (float)icon / GUI_ICON_UNITS;
    // the atlas of the beads, arranged for the size of the buttons and the lights of the window. The cell of each
    // button is at its place at rest. The slide of the strip then moves the beads without a new bake. The frames of a
    // button bake the first time that it draws
    const unsigned int side =
        (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_SIDE_MENU_BUTTON, .scale = scale);
    const unsigned int reach =
        (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_BEAD_REACH, .scale = scale);
    GuiRect cells[GUI_BEAD_TOOLS_MAX];
    GuiRect rest[GUI_BEAD_TOOLS_MAX];
    for (unsigned int at = 0u; at < g_gui_tools_count; at += 1u)
    {
        cells[at] = EMBED_CALL(side_menu_bead_cell, SideMenuCtx, .frame = args->frame, .at = at);
        rest[at] = EMBED_CALL(side_menu_bead_cell, SideMenuCtx, .frame = args->frame, .strip = &args->frame->side_menu_rest,
                              .at = at);
    }
    GuiLight lights[GUI_LIGHTS_MAX];
    const unsigned int light_count = EMBED_CALL(gui_lights_table.lights, GuiLightsCfg, .lights = lights, .frame = args->frame);
    // the atlas's pixels over the first segment of the block's bead part
    const GuiButtonsBakeCfg sizes = {
        .width = side,
        .height = side,
        .pad = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_BEAD_PAD, .scale = scale),
        .reach = (reach < 3u) ? 3u : reach,
        .tools = g_gui_tools_count};
    unsigned char *const span = EMBED_CALL(gui_block_part.span, GuiBlockPartCfg, .part = GUI_BLOCK_BEAD, .segment = 0u,
                                           .bytes = gui_buttons_bake_table.bytes(&sizes));
    (void)EMBED_CALL(gui_buttons_bake_table.bake, GuiButtonsBakeCfg, .buttons = args->buttons, .palette = args->palette,
                     .width = sizes.width, .height = sizes.height, .pad = sizes.pad, .reach = sizes.reach, .cells = rest,
                     .tools = sizes.tools, .lights = lights, .light_count = light_count,
                     .pixels = (GuiColor *)(void *)span);
    for (unsigned int at = 0u; at < g_gui_tools_count; at += 1u)
    {
        const GuiRect button = EMBED_CALL(gui_side_menu.button, GuiSideMenuCfg, .frame = args->frame, .at = at);
        const GuiRect on = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = button, .other = pane);
        if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = on))
        {
            continue;
        }
        // the tools are fewer than an int counts
        const int displayed = ((args->side_menu_read->displayed == (int)at) && !args->side_menu_read->collapsed) ||
                              (args->side_menu_read->foot == (int)at) || (args->side_menu_read->right == (int)at) ||
                              (args->side_menu_read->terminal_open && (at == args->side_menu_read->terminal_at));
        const int pointed = args->side_menu_read->pointed == (int)at;
        // each tool's icon on the glass, then its bead of water over the icon
        const GuiMask *const mask_bits = EMBED_CALL(gui_icons.icon, GuiIconsCfg, .icons = icons,
                                                    .name = g_gui_tools[at].glyph, .size = icon, .stroke = stroke);
        if (mask_bits != NULL)
        {
            GuiColor color;
            if (pointed)
            {
                color = args->palette->top_menu_bright;
            }
            else if (displayed)
            {
                color = args->palette->signal;
            }
            else
            {
                color = args->palette->status_text;
            }
            // the icon's side is far inside what an int represents
            EMBED_CALL(gui_raster_xy_color.mask_bits, GuiRasterXYColorCfg, .raster = args->raster,
                       .mask_bits = mask_bits, .x = button.x + ((button.width - (int)icon) / 2),
                       .y = button.y + ((button.height - (int)icon) / 2), .color = color, .clip = on);
        }
        // the mark of a tool, a dot at the top right corner of the button. The mark of the Problems tool is in the color
        // of the error while it has its mark. The mark of the Runs tool is in signal while a run is live. It is in the
        // color of the error while a live run panicked
        int marked = 0;
        GuiColor mark_color = args->palette->error;
        if (cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = "problems", .cap = 32ULL}))
        {
            marked = args->side_menu_read->problems_marked;
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = "runs", .cap = 32ULL}))
        {
            marked = args->side_menu_read->runs_live != 0u;
            mark_color = (args->side_menu_read->runs_panicked != 0u) ? args->palette->error : args->palette->signal;
        }
        if (marked)
        {
            const int mark =
                EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_SIDE_MENU_MARK, .scale = scale);
            const int in =
                EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_SIDE_MENU_MARK_IN, .scale = scale);
            const GuiRect dot = {button.x + button.width - in - mark, button.y + in, mark, mark};
            // the dot's corners round by half its side, the dot a circle
            EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = args->raster,
                       .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = dot, .other = on),
                       .radius = (unsigned int)(mark / 2), .color = mark_color);
        }
        EMBED_CALL(gui_buttons_draw_table.draw, GuiButtonsDrawCfg, .buttons = args->buttons, .raster = args->raster, .tool = at,
                   .x = cells[at].x, .y = cells[at].y, .time_ms = args->time_ms, .clip = pane);
    }
}
