// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tabs.c: the tabs row. Each tab is as wide as its padding, the mark of changes not saved where it has them, its name
// and its close mark. The tabs are in one strip, and the row shows the part of the strip from the frame's
// `tabs_left`. The row's edges cut the tabs that cross them
#include "tabs.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/window/block.h"
#include "../../../includes/window/lights.h"
#include "../../cli/src/notebooks/notebook_cells.h"

// the close mark's text, and its text while the close waits on a second
static const char s_close[] = "\xc3\x97";
static const char s_close_waiting[] = "\xc3\x97?";

const char *gui_tab_name(const GuiTabsCfg *args)
{
    // the tab's path copied into the tabs' own buffer, its name inside it, which the caller reads before the next tab
    static char s_tab_path[CLI_PATH_MAX_LEN];
    const char *const name = cli_view_name_at(&(CliViewAtCfg){.at = args->at, .path_out = s_tab_path});
    *args->length = (name != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_PATH_MAX_LEN}) : 0ULL;
    return (name != NULL) ? name : "";
}

typedef struct
{
    GuiGlyphs *glyphs;
    unsigned int tab;
    unsigned int size;
    int scale;
    unsigned long long *length;
    const GuiTabsGlyphsFrameCfg *drawn;
    unsigned int count;
    GuiRaster *raster;
    GuiRect box;
    GuiRect clip;
    unsigned int radius;
    unsigned int corners;
    GuiColor color;
    char *group;
    const GuiFrame *frame;
} TabsCtx;

// the shown tab's tint over its box, cut to `clip`. That is `color` at its own alpha along the box's edges, down to
// nothing at the box's center. Each pixel's alpha is the greater of its shares across and down from the center. The
// code leaves a pixel outside a rounded top corner as it is
EMBED_INLINE void tabs_tint_draw(const TabsCtx *args)
{
    GuiRaster *const raster = args->raster;
    const GuiRect box = args->box;
    const GuiRect met = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->clip,
                                   .other = (GuiRect){0, 0, (int)raster->width, (int)raster->height});
    if ((box.width <= 0) || (box.height <= 0) || EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = met))
    {
        return;
    }
    const float half_width = (float)box.width / 2.0f;
    const float half_height = (float)box.height / 2.0f;
    const float center_x = (float)box.x + half_width;
    const float center_y = (float)box.y + half_height;
    const float radius = (float)args->radius;
    const unsigned int edge_alpha = GUI_ALPHA_OF(args->color);
    for (int y = met.y; y < met.y + met.height; y += 1)
    {
        GuiColor *const row = raster->pixels + ((unsigned long long)(unsigned int)y * raster->width);
        const float down = ((float)y + 0.5f) - center_y;
        for (int x = met.x; x < met.x + met.width; x += 1)
        {
            const float across = ((float)x + 0.5f) - center_x;
            // a top corner rounded: the code leaves the pixel where it lies past the corner's arc
            const int at_left = across < -(half_width - radius);
            const int at_right = across > half_width - radius;
            const int at_top = down < -(half_height - radius);
            if (at_top && ((at_left && ((args->corners & GUI_RASTER_CORNER_TOP_LEFT) != 0u)) ||
                           (at_right && ((args->corners & GUI_RASTER_CORNER_TOP_RIGHT) != 0u))))
            {
                const float corner_x = arith_abs_f32(across) - (half_width - radius);
                const float corner_y = -down - (half_height - radius);
                if ((corner_x * corner_x) + (corner_y * corner_y) > radius * radius)
                {
                    continue;
                }
            }
            const float share_x = arith_abs_f32(across) / half_width;
            const float share_y = arith_abs_f32(down) / half_height;
            const float share = (share_x > share_y) ? share_x : share_y;
            // the share is within 1. Thus the alpha is within the color's own, a byte
            const unsigned int alpha = (unsigned int)(((float)edge_alpha * share) + 0.5f);
            row[(unsigned int)x] =
                EMBED_CALL(gui_color.over, GuiRasterCfg, .color = (args->color & 0x00ffffffu) | (alpha << 24u),
                           .background_color = row[(unsigned int)x]);
        }
    }
}

// the close mark the tab `tab` shows, ×? while its close waits on a second, its length into `length`
EMBED_INLINE const char *tabs_close_text(const TabsCtx *args)
{
    const int closing = cli_view_closing(&(CliViewAtCfg){.at = args->tab});
    *args->length = closing ? (sizeof(s_close_waiting) - 1u) : (sizeof(s_close) - 1u);
    return closing ? s_close_waiting : s_close;
}

// whether the tab `tab` has changes not saved, in its text or in the notebook open under its key
EMBED_INLINE int tabs_changed(const TabsCtx *args)
{
    char key[CLI_NAME_MAX_LEN];
    return cli_view_key(&(CliViewAtCfg){.at = args->tab, .key_out = key}) &&
           (EMBED_CALL(cli_view_table.modified, CliViewCfg, .key = key) ||
            EMBED_CALL(cli_notebook_cells_save.dirty, CliNotebookCellsSaveCfg, .key = key));
}

// the width the dot of changes not saved and the gap after it take before the tab `tab`'s name, 0 where it has none
EMBED_INLINE int tabs_changed_width(const TabsCtx *args)
{
    if (!tabs_changed(args))
    {
        return 0;
    }
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_DOT, .scale = args->scale) +
           EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_GAP, .scale = args->scale);
}

// a tab's width: its padding each side, the mark of changes not saved, its name, the gap and the close mark with its
// padding
EMBED_INLINE int tabs_width(const TabsCtx *args)
{
    GuiGlyphs *glyphs = args->glyphs;
    const unsigned int tab = args->tab;
    unsigned int size = args->size;
    int scale = args->scale;
    unsigned long long length = 0ULL;
    const char *const name = EMBED_CALL(gui_tabs.tab_name, GuiTabsCfg, .at = tab, .length = &length);
    const float text = EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = glyphs,
                                  .face = GUI_FACE_CODE, .size = size, .text = name, .length = length);
    unsigned long long close_length = 0ULL;
    const char *const close_text = EMBED_CALL(tabs_close_text, TabsCtx, .tab = tab, .length = &close_length);
    const float close = EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = glyphs,
                                   .face = GUI_FACE_CODE, .size = size, .text = close_text, .length = close_length);
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_PAD_LEFT, .scale = scale) +
           EMBED_CALL(tabs_changed_width, TabsCtx, .glyphs = glyphs, .tab = tab, .size = size, .scale = scale) +
           (int)arith_round_f32(text) +
           EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_GAP, .scale = scale) +
           EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_CLOSE_PAD, .scale = scale) +
           (int)arith_round_f32(close) +
           EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_CLOSE_PAD, .scale = scale) +
           EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_PAD_RIGHT, .scale = scale);
}

// A group's first tab has a group, and the tab before it has another group or none. Whether the tab `tab` is one,
// with its group into `group`, sized CLI_VIEW_GROUP
EMBED_INLINE int tabs_group_first(const TabsCtx *args)
{
    if (!cli_view_group_at(&(CliViewAtCfg){.at = args->tab, .group_out = args->group}) || (args->group[0] == '\0'))
    {
        return 0;
    }
    if (args->tab == 0u)
    {
        return 1;
    }
    char before[CLI_VIEW_GROUP];
    (void)cli_view_group_at(&(CliViewAtCfg){.at = args->tab - 1u, .group_out = before});
    return !cellul.eq(&(CatenaFinitaCfg){.src = before, .other = args->group, .cap = CLI_VIEW_GROUP});
}

// the width of the label of `group`: its padding each side, its name and the space after it
EMBED_INLINE int tabs_group_width(const TabsCtx *args)
{
    const float text = EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = args->glyphs,
                                  .face = GUI_FACE_CODE, .size = args->size, .text = args->group,
                                  .length = cellul.len(&(CatenaFinitaCfg){.src = args->group, .cap = CLI_VIEW_GROUP}));
    return (2 *
            EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_GROUP_PAD, .scale = args->scale)) +
           (int)arith_round_f32(text) +
           EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_SPACE, .scale = args->scale);
}

// the width of the label before the tab `tab`, 0 where the tab is not its group's first
EMBED_INLINE int tabs_label_width(const TabsCtx *args)
{
    char group[CLI_VIEW_GROUP];
    if (!EMBED_CALL(tabs_group_first, TabsCtx, .tab = args->tab, .group = group))
    {
        return 0;
    }
    return EMBED_CALL(tabs_group_width, TabsCtx, .glyphs = args->glyphs, .size = args->size, .scale = args->scale,
                      .group = group);
}

// the width of the tab `tab` in the row, 0 where its group folds
EMBED_INLINE int tabs_shown_width(const TabsCtx *args)
{
    if (cli_view_folded(&(CliViewAtCfg){.at = args->tab}))
    {
        return 0;
    }
    return EMBED_CALL(tabs_width, TabsCtx, .glyphs = args->glyphs, .tab = args->tab, .size = args->size,
                      .scale = args->scale);
}

// The left of the label before the tab `tab` in the row. That is the row's start, then each tab before with its label
EMBED_INLINE int tabs_left(const TabsCtx *args)
{
    const GuiFrame *const frame = args->frame;
    const unsigned int count = cli_view_count();
    // the tabs are clear of the work's lines: room before the first
    const int clear =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_CLEAR, .scale = frame->scale);
    // the code slides the strip of tabs left by the pixels that the row holds left of its view
    int x = frame->tabs.x + clear - frame->tabs_left;
    for (unsigned int each = 0u; (each < args->tab) && (each < count); each += 1u)
    {
        x += EMBED_CALL(tabs_label_width, TabsCtx, .glyphs = args->glyphs, .tab = each, .size = args->size,
                        .scale = frame->scale) +
             EMBED_CALL(tabs_shown_width, TabsCtx, .glyphs = args->glyphs, .tab = each, .size = args->size,
                        .scale = frame->scale);
    }
    return x;
}

// the row's rectangle at the x and the width of `box`, less the room above and the line
EMBED_INLINE GuiRect tabs_row_rect(const TabsCtx *args)
{
    const GuiFrame *const frame = args->frame;
    const int clear =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_CLEAR, .scale = frame->scale);
    // a tab is whole in the row, which the claim lifts out of the work's head
    return (GuiRect){args->box.x, frame->tabs_row.y + clear, args->box.width,
                     frame->tabs_row.height - clear -
                         EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = frame->scale)};
}

GuiRect gui_tab_rect(const GuiTabsGlyphsCfg *args)
{
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = (int)GUI_TAB_SIZE, .scale = args->frame->scale);
    const int scale = args->frame->scale;
    const int x =
        EMBED_CALL(tabs_left, TabsCtx, .glyphs = args->glyphs, .tab = args->at, .size = size, .frame = args->frame) +
        EMBED_CALL(tabs_label_width, TabsCtx, .glyphs = args->glyphs, .tab = args->at, .size = size, .scale = scale);
    const int pixel_width = (args->at < cli_view_count())
                                ? EMBED_CALL(tabs_shown_width, TabsCtx, .glyphs = args->glyphs, .tab = args->at,
                                             .size = size, .scale = scale)
                                : 0;
    return EMBED_CALL(tabs_row_rect, TabsCtx, .frame = args->frame, .box = (GuiRect){x, 0, pixel_width, 0});
}

GuiRect gui_tab_group_rect(const GuiTabsGlyphsCfg *args)
{
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = (int)GUI_TAB_SIZE, .scale = args->frame->scale);
    const int x =
        EMBED_CALL(tabs_left, TabsCtx, .glyphs = args->glyphs, .tab = args->at, .size = size, .frame = args->frame);
    const int pixel_width = EMBED_CALL(tabs_label_width, TabsCtx, .glyphs = args->glyphs, .tab = args->at, .size = size,
                                       .scale = args->frame->scale);
    return EMBED_CALL(tabs_row_rect, TabsCtx, .frame = args->frame, .box = (GuiRect){x, 0, pixel_width, 0});
}

int gui_tabs_whole(const GuiTabsGlyphsCfg *args)
{
    // the place after the last tab, put back by the slide, less the row's left edge
    const GuiRect after = EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = args->glyphs,
                                     .frame = args->frame, .at = cli_view_count());
    return after.x + args->frame->tabs_left - args->frame->tabs.x;
}

GuiRect gui_tab_close_rect(const GuiTabsGlyphsCfg *args)
{
    GuiGlyphs *glyphs = args->glyphs;
    const GuiRect rect =
        EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = glyphs, .frame = args->frame, .at = args->at);
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = (int)GUI_TAB_SIZE, .scale = args->frame->scale);
    unsigned long long close_length = 0ULL;
    const char *const close_text = EMBED_CALL(tabs_close_text, TabsCtx, .tab = args->at, .length = &close_length);
    const float close = EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = glyphs,
                                   .face = GUI_FACE_CODE, .size = size, .text = close_text, .length = close_length);
    const int pixel_width = (2 * EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_CLOSE_PAD,
                                            .scale = args->frame->scale)) +
                            (int)arith_round_f32(close);
    return (GuiRect){rect.x + rect.width -
                         EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_PAD_RIGHT,
                                    .scale = args->frame->scale) -
                         pixel_width,
                     rect.y, pixel_width, rect.height};
}

int gui_tabs_hit(const GuiTabsGlyphsFrameCountCfg *args)
{
    unsigned int *at = args->at_pointer;
    int *closing = args->closing;
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->frame->tabs, .x = args->x,
                    .y = args->y))
    {
        return 0;
    }
    const unsigned int count = cli_view_count();
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        if ((args->grouped != NULL) &&
            EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                       .rect = EMBED_CALL(gui_tabs_glyphs.group_rect, GuiTabsGlyphsCfg, .glyphs = args->glyphs,
                                          .frame = args->frame, .at = each),
                       .x = args->x, .y = args->y))
        {
            *at = each;
            *closing = 0;
            *args->grouped = 1;
            return 1;
        }
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                       .rect = EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = args->glyphs,
                                          .frame = args->frame, .at = each),
                       .x = args->x, .y = args->y))
        {
            *at = each;
            *closing = EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                                  .rect = EMBED_CALL(gui_tabs_glyphs.tab_close_rect, GuiTabsGlyphsCfg,
                                                     .glyphs = args->glyphs, .frame = args->frame, .at = each),
                                  .x = args->x, .y = args->y);
            return 1;
        }
    }
    return 0;
}

// The beads over the first GUI_TABS_BEADS tabs of `count`, drawn as their presses are at `time_ms`. The code lays the
// atlas out for the widest tab in the tab's shape. Each tab's cell is at its place in the row's whole strip with the
// row at rest, lit by the window's lights. It goes over the second segment of the block's tab beads part. A cell at the
// row's rest, the frame's tabs_rest, keeps its bake while the claim and a side pane move the row. The code draws the
// bead where the tab is, and gives 0, as no tab waits to bake
EMBED_INLINE unsigned int tabs_beads_draw(const TabsCtx *args)
{
    const GuiTabsGlyphsFrameCfg *const drawn = args->drawn;
    const GuiFrame *const frame = drawn->frame;
    const int scale = frame->scale;
    const unsigned int tools = (args->count < GUI_TABS_BEADS) ? args->count : GUI_TABS_BEADS;
    if ((drawn->buttons == NULL) || (tools == 0u))
    {
        return 0u;
    }
    const int pad = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_BEAD_PAD, .scale = scale);
    const int reach = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_BEAD_REACH, .scale = scale);
    const int gap = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_SPACE, .scale = scale);
    const int radius = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_RADIUS, .scale = scale);
    // a tab at the row's rest: the tab clear of the row's top and its line, at its own offset along the row
    const int clear = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_CLEAR, .scale = scale);
    const int rest_top = frame->tabs_rest.y + clear;
    const int tall = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TABS_HEIGHT, .scale = scale) -
                     clear - EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = scale);
    GuiRect cells[GUI_TABS_BEADS];
    GuiRect placed[GUI_TABS_BEADS];
    int widest = 0;
    for (unsigned int at = 0u; at < tools; at += 1u)
    {
        const GuiRect rect =
            EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = drawn->glyphs, .frame = frame, .at = at);
        // a folded tab has no box, and its cell is one pixel wide, which the draw skips
        const int wide = (rect.width > gap) ? (rect.width - gap) : 1;
        cells[at] = (GuiRect){frame->tabs_rest.x + (rect.x - frame->tabs.x) + frame->tabs_left - pad, rest_top - pad,
                              wide, tall};
        placed[at] = (GuiRect){rect.x - pad, rect.y - pad, (rect.width > gap) ? wide : 0, tall};
        widest = (cells[at].width > widest) ? cells[at].width : widest;
    }
    GuiLight lights[GUI_LIGHTS_MAX];
    const unsigned int light_count =
        EMBED_CALL(gui_lights_table.lights, GuiLightsCfg, .lights = lights, .frame = frame);
    // the sides are a few pixels, which an unsigned int holds
    const GuiButtonsBakeCfg sizes = {.width = (unsigned int)widest,
                                     .height = (unsigned int)tall,
                                     .pad = (unsigned int)pad,
                                     .reach = (reach < 3) ? 3u : (unsigned int)reach,
                                     .tools = tools};
    unsigned char *const span = EMBED_CALL(gui_block_part.span, GuiBlockPartCfg, .part = GUI_BLOCK_TAB_BEADS,
                                           .segment = 1u, .bytes = gui_buttons_bake_table.bytes(&sizes));
    if (!EMBED_CALL(gui_buttons_bake_table.bake, GuiButtonsBakeCfg, .buttons = drawn->buttons,
                    .palette = drawn->palette, .width = sizes.width, .height = sizes.height, .pad = sizes.pad,
                    .reach = sizes.reach, .shape = GUI_BEAD_SHAPE_TAB, .radius = (unsigned int)radius, .cells = cells,
                    .tools = tools, .lights = lights, .light_count = light_count, .pixels = (GuiColor *)(void *)span))
    {
        return 0u;
    }
    for (unsigned int at = 0u; at < tools; at += 1u)
    {
        if (placed[at].width == 0)
        {
            continue;
        }
        // the beads fade with the row's share as the claim lifts it away; a share is within GUI_FIXED_ONE
        EMBED_CALL(gui_buttons_draw_table.draw, GuiButtonsDrawCfg, .buttons = drawn->buttons, .raster = drawn->raster,
                   .tool = at, .x = placed[at].x, .y = placed[at].y, .time_ms = drawn->time_ms, .clip = frame->tabs,
                   .fade = (unsigned int)(255 - ((255 * frame->tabs_share) / GUI_FIXED_ONE)));
    }
    return 0u;
}

// The label of the group of the tab `tab` in `box`, cut to the row. It is a box with round top corners, filled in
// `color` at a quarter of its alpha, with an edge in `color`. The group's name goes on it in `color`
EMBED_INLINE void tabs_label_draw(const TabsCtx *args)
{
    const GuiTabsGlyphsFrameCfg *const drawn = args->drawn;
    const int scale = drawn->frame->scale;
    const GuiRect met =
        EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->box, .other = drawn->frame->tabs);
    if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = met))
    {
        return;
    }
    char group[CLI_VIEW_GROUP];
    (void)cli_view_group_at(&(CliViewAtCfg){.at = args->tab, .group_out = group});
    const unsigned int radius =
        (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_RADIUS, .scale = scale);
    const int gap = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_SPACE, .scale = scale);
    const GuiRect box = {met.x, met.y, met.width - gap, met.height};
    const unsigned int top = ((met.x == args->box.x) ? GUI_RASTER_CORNER_TOP_LEFT : 0u) |
                             ((met.x + met.width == args->box.x + args->box.width) ? GUI_RASTER_CORNER_TOP_RIGHT : 0u);
    EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = drawn->raster, .rect = box,
               .radius = radius, .color = GUI_FRAME_FADED(args->color, GUI_FIXED_ONE / 4), .corners = top);
    EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = drawn->raster, .rect = box,
               .radius = radius, .color = args->color, .corners = top,
               .stroke = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = scale));
    const int baseline =
        EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = drawn->glyphs, .face = GUI_FACE_CODE,
                   .size = args->size, .top = args->box.y, .pixel_height = args->box.height);
    (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = drawn->raster,
                     .glyphs = drawn->glyphs, .face = GUI_FACE_CODE, .size = args->size,
                     .x_f32 = (float)(args->box.x + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                               .pixels = GUI_TAB_GROUP_PAD, .scale = scale)),
                     .y = baseline, .text = group,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = group, .cap = CLI_VIEW_GROUP}),
                     .color = args->color, .clip = met);
}

unsigned int gui_tabs_draw(const GuiTabsGlyphsFrameCfg *args)
{
    GuiRaster *raster = args->raster;
    GuiGlyphs *glyphs = args->glyphs;
    const int scale = args->frame->scale;
    const int one = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 1, .scale = scale);
    // the row's colors at the shown share of it, as the claim fades the row while it lifts it away. The row that is
    // away has nothing to draw, as its beads, cut to a row of no height, would draw whole
    const int share = args->frame->tabs_share;
    if (share <= 0)
    {
        return 0u;
    }
    const GuiColor line_color = GUI_FRAME_FADED(args->palette->line, share);
    const GuiColor displayed_line = GUI_FRAME_FADED(args->palette->tab_line, share);
    const GuiColor box_line = GUI_FRAME_FADED(args->palette->widget_line, share);
    const GuiColor ground = GUI_FRAME_FADED(args->palette->tab_background, share);
    const GuiColor ground_idle = GUI_FRAME_FADED(args->palette->tab_inactive, share);
    const GuiColor mark = GUI_FRAME_FADED(args->palette->hover, share);
    const GuiColor text = GUI_FRAME_FADED(args->palette->text, share);
    const GuiColor text_2 = GUI_FRAME_FADED(args->palette->text_2, share);
    const GuiColor text_3 = GUI_FRAME_FADED(args->palette->text_3, share);
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
               .rect = (GuiRect){args->frame->tabs.x, args->frame->tabs.y + args->frame->tabs.height - one,
                                 args->frame->tabs.width, one},
               .color = line_color);
    const unsigned int size = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                       .pixels = (int)GUI_TAB_SIZE, .scale = scale);
    const unsigned int count = cli_view_count();
    const int displayed = cli_view_displayed();
    const GuiColor group_colors[GUI_TAB_GROUP_COLORS] = {args->palette->signal, args->palette->link,
                                                         args->palette->note,   args->palette->warning,
                                                         args->palette->number, args->palette->hover};
    const int gap = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_SPACE, .scale = scale);
    const int line_height =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_LINE, .scale = scale);
    // the groups met along the row, the color of the last, and the right end of its line so far
    unsigned int groups = 0u;
    GuiColor group_color = 0u;
    int line_to = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const GuiRect label =
            EMBED_CALL(gui_tabs_glyphs.group_rect, GuiTabsGlyphsCfg, .glyphs = glyphs, .frame = args->frame, .at = at);
        if (label.width > 0)
        {
            group_color = GUI_FRAME_FADED(group_colors[groups % GUI_TAB_GROUP_COLORS], share);
            groups += 1u;
            EMBED_CALL(tabs_label_draw, TabsCtx, .drawn = args, .tab = at, .box = label, .color = group_color,
                       .size = size);
            line_to = label.x + label.width - gap;
        }
        const GuiRect rect =
            EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = glyphs, .frame = args->frame, .at = at);
        // the code does not draw a tab left of the row's view, or the tabs after one right of it
        if (rect.x >= args->frame->tabs.x + args->frame->tabs.width)
        {
            break;
        }
        const GuiRect met =
            EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = rect, .other = args->frame->tabs);
        if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = met))
        {
            continue;
        }
        // the tabs are fewer than an int counts
        const int shown = (int)at == displayed;
        // Each tab is a box, its top corners rounded and its foot open on the row's line. A line one pixel wide goes up
        // its sides and over its top, and a gap goes before the next. Every tab is clear glass that the lattice shows
        // through under its bead. The shown tab carries its tint along its edges, down to nothing at its center, in the
        // tab's line. The others are in the widget's line
        const unsigned int radius = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                             .pixels = GUI_TAB_RADIUS, .scale = scale);
        const GuiRect box = {met.x, met.y, met.width - gap, met.height};
        // a corner is round only where the row's edge does not cut the tab
        const unsigned int top = ((met.x == rect.x) ? GUI_RASTER_CORNER_TOP_LEFT : 0u) |
                                 ((met.x + met.width == rect.x + rect.width) ? GUI_RASTER_CORNER_TOP_RIGHT : 0u);
        if (shown)
        {
            EMBED_CALL(tabs_tint_draw, TabsCtx, .raster = raster, .box = box, .clip = met, .radius = radius,
                       .corners = top, .color = ground);
        }
        else
        {
            EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster, .rect = box,
                       .radius = radius, .color = ground_idle, .corners = top);
        }
        EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = raster, .rect = box, .radius = radius,
                   .color = shown ? displayed_line : box_line, .corners = top, .stroke = one);
        const int baseline =
            EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = glyphs, .face = GUI_FACE_CODE,
                       .size = size, .top = rect.y, .pixel_height = rect.height);
        const int left =
            rect.x + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_PAD_LEFT, .scale = scale);
        // the dot of changes not saved before the name, in the hover's color, drawn as a disc at the tab's middle
        if (EMBED_CALL(tabs_changed, TabsCtx, .tab = at))
        {
            const int dot =
                EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_TAB_DOT, .scale = scale);
            EMBED_CALL(gui_raster_color.dot, GuiRasterColorCfg, .raster = raster, .color = mark,
                       .x_f32 = (float)left + ((float)dot / 2.0f), .y_f32 = (float)rect.y + ((float)rect.height / 2.0f),
                       .radius_f32 = (float)dot / 2.0f, .clip = met);
        }
        unsigned long long length = 0ULL;
        const char *const name = EMBED_CALL(gui_tabs.tab_name, GuiTabsCfg, .at = at, .length = &length);
        (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                         .face = GUI_FACE_CODE, .size = size,
                         .x_f32 = (float)(left + EMBED_CALL(tabs_changed_width, TabsCtx, .glyphs = glyphs, .tab = at,
                                                            .size = size, .scale = scale)),
                         .y = baseline, .text = name, .length = length, .color = shown ? text : text_2, .clip = met);
        const GuiRect close = EMBED_CALL(gui_tabs_glyphs.tab_close_rect, GuiTabsGlyphsCfg, .glyphs = glyphs,
                                         .frame = args->frame, .at = at);
        unsigned long long close_length = 0ULL;
        const char *const close_text = EMBED_CALL(tabs_close_text, TabsCtx, .tab = at, .length = &close_length);
        (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                         .face = GUI_FACE_CODE, .size = size,
                         .x_f32 = (float)(close.x + EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                               .pixels = GUI_TAB_CLOSE_PAD, .scale = scale)),
                         .y = baseline, .text = close_text, .length = close_length, .color = text_3, .clip = met);
        // A tab of a group carries the group's line over its foot, from the end of the line before it. A tab left of
        // the row's view draws no line, and the next tab's line starts at its end, which the row cuts
        char group[CLI_VIEW_GROUP];
        if (cli_view_group_at(&(CliViewAtCfg){.at = at, .group_out = group}) && (group[0] != '\0'))
        {
            const GuiRect line = {line_to, rect.y + rect.height - line_height, rect.x + rect.width - gap - line_to,
                                  line_height};
            line_to = rect.x + rect.width - gap;
            EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = raster,
                       .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = line,
                                          .other = args->frame->tabs),
                       .color = group_color);
        }
    }
    return EMBED_CALL(tabs_beads_draw, TabsCtx, .drawn = args, .count = count);
}
