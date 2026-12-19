// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// side_menu.c: the tool side_menu and the frame's gap down the right, each tinted with the ink.
//
// The buttons of the top group go down from the head of the side_menu. The buttons of the foot group go up from its
// foot. The page's side_menu gives the position of each button.
#include "side_menu.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "lights.h"
#include "memoria_operor/memoria_operor.h"

#include "block.h"

typedef struct
{
    SideMenu *side_menu;
    const SideMenu *side_menu_read;
    const WindowFrame *frame;
    const Rect *strip;
    unsigned long long time_ms;
    unsigned int at;
} SideMenuCtx;

// The tools are the side_menu's, which the program gives. A list past SIDE_MENU_TOOLS_MAX draws and takes presses
// only on the first SIDE_MENU_TOOLS_MAX tools
_Static_assert(SIDE_MENU_TOOLS_MAX <= BEAD_TOOLS_MAX, "the bead's atlas holds frames a tool");
_Static_assert(SIDE_MENU_TOOLS_MAX <= 32u, "the frame's mask of hidden icons holds a bit for each tool");

// the count of the side_menu's tools, SIDE_MENU_TOOLS_MAX at most, and 0 where the side_menu has no list
EMBED_INLINE unsigned int side_menu_count(const SideMenuCtx *args)
{
    const unsigned int count = (args->side_menu_read->tools != NULL) ? args->side_menu_read->tools_count : 0u;
    return (count < SIDE_MENU_TOOLS_MAX) ? count : SIDE_MENU_TOOLS_MAX;
}

unsigned int side_menu_dock(const SideMenuCfg *args)
{
    const SideMenu *const side_menu = args->side_menu_read;
    if (args->at >= EMBED_CALL(side_menu_count, SideMenuCtx, .side_menu_read = side_menu))
    {
        return TOOL_DOCK_BOTTOM;
    }
    if (side_menu->docks[args->at] != 0u)
    {
        return (unsigned int)side_menu->docks[args->at] - 1u;
    }
    return side_menu->tools[args->at].side ? TOOL_DOCK_LEFT : TOOL_DOCK_BOTTOM;
}

void side_menu_dock_set(const SideMenuCfg *args)
{
    if ((args->at < EMBED_CALL(side_menu_count, SideMenuCtx, .side_menu_read = args->side_menu)) &&
        (args->dock <= TOOL_DOCK_OWN))
    {
        // a dock is below 3, and one more than it fits in a byte. The tool's own dock is no dock set
        args->side_menu->docks[args->at] = (args->dock == TOOL_DOCK_OWN) ? 0u : (unsigned char)(args->dock + 1u);
    }
}

void side_menu_init(const SideMenuInitCfg *args)
{
    args->side_menu->pointed = SIDE_MENU_NONE;
    args->side_menu->displayed = SIDE_MENU_NONE;
    args->side_menu->foot = SIDE_MENU_NONE;
    args->side_menu->right = SIDE_MENU_NONE;
    args->side_menu->collapsed = 0;
    args->side_menu->problems_marked = 0;
    args->side_menu->runs_live = 0u;
    args->side_menu->runs_panicked = 0u;
    args->side_menu->tools = NULL;
    args->side_menu->tools_count = 0u;
    memor.set(&(MemoriaCfg){.dst = args->side_menu->docks, .val = 0, .bytes = sizeof(args->side_menu->docks)});
    EMBED_CALL(window_buttons.init, ButtonsCfg, .buttons = &args->side_menu->buttons);
}

// whether the frame hides the icon of the tool `at`
EMBED_INLINE int side_menu_hidden(const SideMenuCtx *args)
{
    return (args->frame->strip_hidden & (1u << args->at)) != 0u;
}

// the bead's cell top left for the tool `at`: the button's, the margin out. The cell keeps the button's side while the
// frame hides the tool, and the bake keeps its frames
EMBED_INLINE Rect side_menu_bead_cell(const SideMenuCtx *args)
{
    const Rect button = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = args->side_menu_read,
                                   .frame = args->frame, .strip = args->strip, .at = args->at);
    const int pad =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_PAD, .scale = args->frame->scale);
    const int side =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SIDE_MENU_BUTTON, .scale = args->frame->scale);
    return (Rect){button.x - pad, button.y - pad, side, side};
}

Rect side_menu_button(const SideMenuCfg *args)
{
    const int scale = args->frame->scale;
    const int side = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SIDE_MENU_BUTTON, .scale = scale);
    const int pitch =
        side + EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SIDE_MENU_BUTTON_GAP, .scale = scale);
    const int pad = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SIDE_MENU_PAD, .scale = scale);
    // the strip that holds the button: the strip that the caller passes, else that of the frame
    const Rect strip = (args->strip != NULL) ? *args->strip : args->frame->side_menu;
    const int x = strip.x + ((strip.width - side) / 2);
    const unsigned int count = EMBED_CALL(side_menu_count, SideMenuCtx, .side_menu_read = args->side_menu_read);
    // a side_menu with no tools has no button
    if (count == 0u)
    {
        return (Rect){x, strip.y + pad, 0, 0};
    }
    const unsigned int at = (args->at < count) ? args->at : 0u;
    const Tool *const tools = args->side_menu_read->tools;
    // a hidden tool's button has no width and no height, and holds no pixel
    const int shown = !EMBED_CALL(side_menu_hidden, SideMenuCtx, .frame = args->frame, .at = at) ? side : 0;
    if (tools[at].group == TOOL_TOP)
    {
        unsigned int before = 0u;
        for (unsigned int each = 0u; each < at; each += 1u)
        {
            before += ((tools[each].group == TOOL_TOP) &&
                       !EMBED_CALL(side_menu_hidden, SideMenuCtx, .frame = args->frame, .at = each))
                          ? 1u
                          : 0u;
        }
        // the tools before are far fewer than an int counts
        return (Rect){x, strip.y + pad + ((int)before * pitch), shown, shown};
    }
    unsigned int after = 0u;
    for (unsigned int each = at + 1u; each < count; each += 1u)
    {
        after += ((tools[each].group == TOOL_FOOTER) &&
                  !EMBED_CALL(side_menu_hidden, SideMenuCtx, .frame = args->frame, .at = each))
                     ? 1u
                     : 0u;
    }
    // the tools after are far fewer than an int counts
    return (Rect){x, strip.y + strip.height - pad - side - ((int)after * pitch), shown, shown};
}

int side_menu_hit(const SideMenuFrameCfg *args)
{
    unsigned int *at = args->at_pointer;
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->frame->side_menu, .x = args->x,
                    .y = args->y))
    {
        return 0;
    }
    const unsigned int count = EMBED_CALL(side_menu_count, SideMenuCtx, .side_menu_read = args->side_menu_read);
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = args->side_menu_read,
                                          .frame = args->frame, .at = each),
                       .x = args->x, .y = args->y))
        {
            *at = each;
            return 1;
        }
    }
    return 0;
}

int side_menu_move(const SideMenuFrameXCfg *args)
{
    unsigned int at = 0u;
    // the tools are fewer than an int counts
    const int pointed = EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = args->side_menu,
                                   .frame = args->frame, .x = args->x, .y = args->y, .at_pointer = &at)
                            ? (int)at
                            : SIDE_MENU_NONE;
    if (pointed == args->side_menu->pointed)
    {
        return 0;
    }
    args->side_menu->pointed = pointed;
    return 1;
}

void side_menu_leave(const SideMenuFrameXCfg *args)
{
    args->side_menu->pointed = SIDE_MENU_NONE;
}

void side_menu_press(const SideMenuFrameXCfg *args)
{
    if ((args->at < 0) ||
        ((unsigned int)args->at >= EMBED_CALL(side_menu_count, SideMenuCtx, .side_menu_read = args->side_menu)))
    {
        return;
    }
    // the tool's place is not negative
    EMBED_CALL(buttons_move.press, ButtonsMoveCfg, .buttons = &args->side_menu->buttons, .tool = (unsigned int)args->at,
               .time_ms = args->time_ms);
}

void side_menu_release(const SideMenuFrameXCfg *args)
{
    EMBED_CALL(buttons_move.release, ButtonsMoveCfg, .buttons = &args->side_menu->buttons, .time_ms = args->time_ms);
}

void side_menu_draw(const SideMenuFrameRasterCfg *args)
{
    Icons *icons = args->icons;
    // the side_menu's pane is the slat its edge shows, whole outside the claim, positioned by the frame's base; the
    // tools are in the slat
    const Rect pane = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->frame->side_menu_band,
                                 .other = args->frame->side_menu);
    const int scale = args->frame->scale;
    const unsigned int icon =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SIDE_MENU_ICON, .scale = scale);
    const float stroke = SIDE_MENU_STROKE * (float)icon / ICON_UNITS;
    // the atlas of the beads, arranged for the size of the buttons and the lights of the window. The cell of each
    // button is at its place at rest. The slide of the strip then moves the beads without a new bake. The frames of a
    // button bake the first time that it draws
    const unsigned int side =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SIDE_MENU_BUTTON, .scale = scale);
    const unsigned int reach =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_REACH, .scale = scale);
    const SideMenu *const side_menu = args->side_menu_read;
    const unsigned int count = EMBED_CALL(side_menu_count, SideMenuCtx, .side_menu_read = side_menu);
    // a side_menu with no tools draws no bead
    if (count == 0u)
    {
        return;
    }
    const Tool *const tools = side_menu->tools;
    Rect cells[BEAD_TOOLS_MAX];
    Rect rest[BEAD_TOOLS_MAX];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        cells[at] =
            EMBED_CALL(side_menu_bead_cell, SideMenuCtx, .side_menu_read = side_menu, .frame = args->frame, .at = at);
        rest[at] = EMBED_CALL(side_menu_bead_cell, SideMenuCtx, .side_menu_read = side_menu, .frame = args->frame,
                              .strip = &args->frame->side_menu_rest, .at = at);
    }
    Light lights[LIGHTS_MAX];
    const unsigned int light_count = EMBED_CALL(lights_table.lights, LightsCfg, .lights = lights, .frame = args->frame);
    // the atlas's pixels over the first segment of the block's bead part
    const ButtonsBakeCfg sizes = {
        .width = side,
        .height = side,
        .pad = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_PAD, .scale = scale),
        .reach = (reach < 3u) ? 3u : reach,
        .tools = count};
    unsigned char *const span = EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_BEAD, .segment = 0u,
                                           .bytes = buttons_bake_table.bytes(&sizes));
    (void)EMBED_CALL(buttons_bake_table.bake, ButtonsBakeCfg, .buttons = args->buttons, .palette = args->palette,
                     .width = sizes.width, .height = sizes.height, .pad = sizes.pad, .reach = sizes.reach,
                     .cells = rest, .tools = sizes.tools, .lights = lights, .light_count = light_count,
                     .pixels = (Color *)(void *)span);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Rect button = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = side_menu,
                                       .frame = args->frame, .at = at);
        const Rect on = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = button, .other = pane);
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = on))
        {
            continue;
        }
        // the tools are fewer than an int counts
        const int displayed = ((args->side_menu_read->displayed == (int)at) && !args->side_menu_read->collapsed) ||
                              (args->side_menu_read->foot == (int)at) || (args->side_menu_read->right == (int)at) ||
                              (args->side_menu_read->terminal_open && (at == args->side_menu_read->terminal_at));
        const int pointed = args->side_menu_read->pointed == (int)at;
        // each tool's icon on the glass, then its bead of water over the icon
        const RasterMask *const mask_bits = EMBED_CALL(window_icons.icon, IconsCfg, .icons = icons,
                                                       .name = tools[at].glyph, .size = icon, .stroke = stroke);
        if (mask_bits != NULL)
        {
            Color color;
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
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = args->raster, .mask_bits = mask_bits,
                       .x = button.x + ((button.width - (int)icon) / 2),
                       .y = button.y + ((button.height - (int)icon) / 2), .color = color, .clip = on);
        }
        // the mark of a tool, a dot at the top right corner of the button. The mark of the Problems tool is in the
        // color of the error while it has its mark. The mark of the Runs tool is in signal while a run is live. It is
        // in the color of the error while a live run panicked
        int marked = 0;
        Color mark_color = args->palette->error;
        if (cellul.eq(&(CatenaFinitaCfg){.src = tools[at].name, .other = "problems", .cap = 32ULL}))
        {
            marked = args->side_menu_read->problems_marked;
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = tools[at].name, .other = "runs", .cap = 32ULL}))
        {
            marked = args->side_menu_read->runs_live != 0u;
            mark_color = (args->side_menu_read->runs_panicked != 0u) ? args->palette->error : args->palette->signal;
        }
        if (marked)
        {
            const int mark =
                EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SIDE_MENU_MARK, .scale = scale);
            const int in =
                EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = SIDE_MENU_MARK_IN, .scale = scale);
            const Rect dot = {button.x + button.width - in - mark, button.y + in, mark, mark};
            // the dot's corners round by half its side, the dot a circle
            EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = args->raster,
                       .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = dot, .other = on),
                       .radius = (unsigned int)(mark / 2), .color = mark_color);
        }
        EMBED_CALL(buttons_draw_table.draw, ButtonsDrawCfg, .buttons = args->buttons, .raster = args->raster,
                   .tool = at, .x = cells[at].x, .y = cells[at].y, .time_ms = args->time_ms, .clip = pane);
    }
}
