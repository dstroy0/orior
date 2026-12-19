// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// top_menu.c: the bar across the top, on the pane that the base of the frame positions.
//
// The name of the tree in the interface face sits at its right before the tools, as the page's bar ends
// with it. The program's tools come next, each its icon in a button. The controls sit at the right end. The menu bar
// part draws the titles of the menu bar over it.
#include "top_menu.h"
#include "../arith/arith.h"
#include "block.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "lights.h"

// the gap in the page's pixels between the tree's name and the bar's tools, 0.7rem, and the name's max width, 16rem
#define TOP_MENU_GAP 11
#define TOP_MENU_NAME_WIDTH 256

typedef struct
{
    const TopMenuRasterCfg *drawn;
    const WindowFrame *frame;
    unsigned int which;
    Rect button;
    Rect clip;
    Color color;
} TopMenuCtx;

// the tools that the frame lays out: the program's count, at most TOP_MENU_TOOLS, and none where the frame hides them
EMBED_INLINE unsigned int top_menu_count(const TopMenuCtx *args)
{
    const WindowFrame *const frame = args->frame;
    if (frame->top_menu_tools.width == 0)
    {
        return 0u;
    }
    return (frame->top_menu_tools_count < TOP_MENU_TOOLS) ? frame->top_menu_tools_count : TOP_MENU_TOOLS;
}

Rect top_menu_tool_rect(const TopMenuCfg *args)
{
    const int side = args->frame->top_menu_tools.height;
    const int gap =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TOP_MENU_TOOL_GAP, .scale = args->frame->scale);
    // the row of the tools that holds the button: the one passed in, else the row of the frame. The place of a tool is
    // one of four
    const Rect tools = (args->tools != NULL) ? *args->tools : args->frame->top_menu_tools;
    const int at = tools.x + ((int)args->which * (side + gap));
    const Rect button = {at, tools.y, side, side};
    return button;
}

unsigned int top_menu_tools_hit(const TopMenuCfg *args)
{
    // hidden tools have no width, and no tool takes a press
    const unsigned int shown = EMBED_CALL(top_menu_count, TopMenuCtx, .frame = args->frame);
    for (unsigned int which = 0u; which < shown; which += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = args->frame, .which = which),
                       .x = args->x, .y = args->y))
        {
            return which;
        }
    }
    return TOP_MENU_TOOL_NONE;
}

// a tool's character icon, the one character of its glyph's name, in the bold interface face centred in its button
EMBED_INLINE void top_menu_character_draw(const TopMenuCtx *args)
{
    const TopMenuRasterCfg *const drawn = args->drawn;
    const unsigned int size =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = (int)TOP_MENU_TOOL_CHARACTER,
                                 .scale = drawn->frame->scale);
    const char *const character = drawn->tool_list[args->which].glyph;
    const float measured = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = drawn->glyphs,
                                      .face = FACE_HEAD_BOLD, .size = size, .text = character, .length = 1ULL);
    const int baseline =
        EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = drawn->glyphs, .face = FACE_HEAD_BOLD,
                   .size = size, .top = args->button.y, .pixel_height = args->button.height);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = drawn->raster, .glyphs = drawn->glyphs,
                     .face = FACE_HEAD_BOLD, .size = size,
                     .x_f32 = (float)args->button.x + (((float)args->button.width - measured) / 2.0f), .y = baseline,
                     .text = character, .length = 1ULL, .color = args->color, .clip = args->clip);
}

// a tool's icon by its glyph's name, centred in its button
EMBED_INLINE void top_menu_icon_draw(const TopMenuCtx *args)
{
    const TopMenuRasterCfg *const drawn = args->drawn;
    const unsigned int icon = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = TOP_MENU_TOOL_ICON, .scale = drawn->frame->scale);
    const RasterMask *const mask_bits =
        EMBED_CALL(window_icons.icon, IconsCfg, .icons = drawn->icons, .name = drawn->tool_list[args->which].glyph,
                   .size = icon, .stroke = TOP_MENU_TOOL_STROKE * (float)icon / ICON_UNITS);
    if (mask_bits == NULL)
    {
        return;
    }
    // the icon's side is far inside what an int represents
    EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = drawn->raster, .mask_bits = mask_bits,
               .x = args->button.x + ((args->button.width - (int)icon) / 2),
               .y = args->button.y + ((args->button.height - (int)icon) / 2), .color = args->color, .clip = args->clip);
}

// The beads of the tools arranged, one for each tool at its rest place on the top menu row, where the row has no
// claim. The lights of the window light them. The frames of a tool bake the first time that the call draws it
EMBED_INLINE void top_menu_beads_positioned(const TopMenuCtx *args)
{
    const TopMenuRasterCfg *const drawn = args->drawn;
    const WindowFrame *const frame = drawn->frame;
    const int scale = frame->scale;
    const int side = frame->top_menu_tools.height;
    const int pad = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_PAD, .scale = scale);
    const int reach = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_REACH, .scale = scale);
    const int rest_y = ((frame->top_menu.height - side) / 2) - pad;
    const unsigned int count = EMBED_CALL(top_menu_count, TopMenuCtx, .frame = frame);
    Rect cells[TOP_MENU_TOOLS];
    for (unsigned int which = 0u; which < count; which += 1u)
    {
        const Rect button = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = frame,
                                       .tools = &frame->top_menu_tools_rest, .which = which);
        cells[which] = (Rect){button.x - pad, rest_y, 0, 0};
    }
    Light lights[LIGHTS_MAX];
    const unsigned int light_count = EMBED_CALL(lights_table.lights, LightsCfg, .lights = lights, .frame = frame);
    // the sides are a few pixels, which an unsigned int holds; the atlas's pixels over the second segment of the
    // block's bead part
    const ButtonsBakeCfg sizes = {.width = (unsigned int)side,
                                  .height = (unsigned int)side,
                                  .pad = (unsigned int)pad,
                                  .reach = (reach < 3) ? 3u : (unsigned int)reach,
                                  .tools = count};
    unsigned char *const span = EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_BEAD, .segment = 1u,
                                           .bytes = buttons_bake_table.bytes(&sizes));
    (void)EMBED_CALL(buttons_bake_table.bake, ButtonsBakeCfg, .buttons = drawn->buttons, .palette = drawn->palette,
                     .width = sizes.width, .height = sizes.height, .pad = sizes.pad, .reach = sizes.reach,
                     .cells = cells, .tools = sizes.tools, .lights = lights, .light_count = light_count,
                     .pixels = (Color *)(void *)span);
}

// the tools of the bar drawn: each its icon on the glass, and the pointed one in the bright color. The marked tool has
// a dot at its top right corner. Each tool has its bead of water over its icon
EMBED_INLINE void top_menu_tools_draw(const TopMenuCtx *args)
{
    const TopMenuRasterCfg *const drawn = args->drawn;
    const unsigned int count = EMBED_CALL(top_menu_count, TopMenuCtx, .frame = drawn->frame);
    const int scale = drawn->frame->scale;
    const int pad = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_PAD, .scale = scale);
    const int mark =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TOP_MENU_TOOL_MARK, .scale = scale);
    const int mark_in =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TOP_MENU_TOOL_MARK_IN, .scale = scale);
    for (unsigned int which = 0u; which < count; which += 1u)
    {
        const Rect button = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = drawn->frame, .which = which);
        const Rect on = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = button, .other = args->clip);
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = on))
        {
            continue;
        }
        const int pointed = drawn->pointed == which;
        const Color color = pointed ? drawn->palette->top_menu_bright : drawn->palette->status_text;
        if (drawn->tool_list[which].glyph[1] == '\0')
        {
            EMBED_CALL(top_menu_character_draw, TopMenuCtx, .drawn = drawn, .which = which, .button = button,
                       .clip = on, .color = color);
        }
        else
        {
            EMBED_CALL(top_menu_icon_draw, TopMenuCtx, .drawn = drawn, .which = which, .button = button, .clip = on,
                       .color = color);
        }
        if (which == drawn->marked)
        {
            const Rect dot = {button.x + button.width - mark_in - mark, button.y + mark_in, mark, mark};
            // the side of the mark is a few pixels. Its half is thus its radius
            EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = drawn->raster, .rect = dot,
                       .radius = (unsigned int)mark / 2u, .color = drawn->palette->signal);
        }
        EMBED_CALL(buttons_draw_table.draw, ButtonsDrawCfg, .buttons = drawn->buttons, .raster = drawn->raster,
                   .tool = which, .x = button.x - pad, .y = button.y - pad, .time_ms = drawn->time_ms,
                   .clip = args->clip);
    }
}

void top_menu_draw(const TopMenuRasterCfg *args)
{
    Raster *raster = args->raster;
    Glyphs *glyphs = args->glyphs;
    // the bar's pane is the slat its edge shows, whole outside the claim, positioned by the frame's base
    const Rect pane = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->frame->top_menu_band,
                                 .other = args->frame->top_menu);
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = (int)HEAD_SIZE, .scale = args->frame->scale);
    const int baseline =
        EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = glyphs, .face = FACE_HEAD, .size = size,
                   .top = args->frame->top_menu.y, .pixel_height = args->frame->top_menu.height);
    unsigned long long length = 0ULL;
    length = cellul.len(&(CatenaFinitaCfg){.src = args->title, .cap = LABEL_MAX});
    const int max = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TOP_MENU_NAME_WIDTH,
                               .scale = args->frame->scale);
    const float measured = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = glyphs,
                                      .face = FACE_HEAD, .size = size, .text = args->title, .length = length);
    const int pixel_width = (measured > (float)max) ? max : (int)arith_round_f32(measured);
    const int right = args->frame->top_menu_tools.x - EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                                 .pixels = TOP_MENU_GAP, .scale = args->frame->scale);
    const Rect clip = {right - pixel_width, args->frame->top_menu.y, pixel_width, args->frame->top_menu.height};
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                     .face = FACE_HEAD, .size = size, .x_f32 = (float)(right - pixel_width), .y = baseline,
                     .text = args->title, .length = length, .color = args->palette->top_menu_text,
                     .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = clip, .other = pane));
    // hidden tools, or no tools, have no width, and the row draws no tool and no bead
    if ((args->frame->top_menu_tools.width == 0) || (args->tool_list == NULL))
    {
        return;
    }
    EMBED_CALL(top_menu_beads_positioned, TopMenuCtx, .drawn = args);
    EMBED_CALL(top_menu_tools_draw, TopMenuCtx, .drawn = args, .clip = pane);
}
