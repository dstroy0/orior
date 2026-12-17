// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// base.c: the frame's base composed through the map. The map is a list of rectangles, each of one layer. A later
// rectangle goes over an earlier one. The top and bottom edges of the rectangles cut the rows into bands. In a band,
// the left and right edges of the rectangles over it are in order. Each span between two edges is a run of the layer
// of the last rectangle over it.
//
// The code draws a row run by run from the runs of its band. A run of the ground of a part blends with the one entry
// of its layer, and the compiler spreads that blend across the lanes. A run of the sheet or of a pane blends pixel by
// pixel with the entry of the grain's level there. The code reads those entries straight along the tile tables.
//
// An entry at a grain level folds the tint of the layer and the white of the grain into one blend. The lattice keeps
// (255 - tint) * (255 - grain) / 255 of itself. It takes the tint's color by its alpha and the rest of the grain, and
// white by the grain. A layer with no grain is the blend of the fill itself, to the bit.
//
// The glass sheet of the map lies everywhere outside the work. The inside of the work is the grounds of its parts.
// The ring of its lines and the column of the map are the lattice. A hole that a part makes in the work is the
// sheet. The squares of its fillets keep the ground of the part, and the outline rounds them.
//
// A pane that slid in is its thinner tint, put from its edges in the words of the frame. The row or column that an
// edge falls in takes the share of the edge. The pane is square at its corners here, and the pane draws its own corners
#include "base.h"

#include "memoria_operor/memoria_operor.h"

#include "block.h"


// the tile tables' words: the sheet's tile and the pane's, each a word a pixel of the grain's tile, in each of the
// three lanes
#define BASE_TILE_WORDS (2u * GUI_GRAIN_TILE * GUI_GRAIN_TILE)

int gui_base_init(const GuiBaseWidthCfg *args)
{
    unsigned int width = args->width;
    unsigned int height = args->height;
    memor.set(&(MemoriaCfg){.dst = args->base, .val = 0, .bytes = sizeof(*args->base)});
    args->base->width = width;
    args->base->height = height;
    // the tiles lie in the base tiles part of the block
    args->base->tile_red_blue = (unsigned int *)(void *)EMBED_CALL(gui_block_part.span, GuiBlockPartCfg,
                                                                  .part = GUI_BLOCK_BASE_TILES,
                                                                  .bytes = 3ULL * BASE_TILE_WORDS * sizeof(unsigned int));
    if (args->base->tile_red_blue == NULL)
    {
        return 0;
    }
    args->base->tile_green = args->base->tile_red_blue + BASE_TILE_WORDS;
    args->base->tile_remainder = args->base->tile_green + BASE_TILE_WORDS;
    return 1;
}

void gui_base_resize(const GuiBaseWidthCfg *args)
{
    unsigned int width = args->width;
    unsigned int height = args->height;
    args->base->width = width;
    args->base->height = height;
    args->base->layers = 0u;
    args->base->bands = 0u;
    args->base->positioned = 0;
}

typedef struct
{
    GuiBaseEntry *entry;
    GuiColor color;
    unsigned int grain;
    GuiBase *base;
    GuiRect rect;
    unsigned int layer;
    int edge;
    int share;
    GuiEdges edges;
    unsigned int *edges_u32s;
    unsigned int count;
    unsigned int value;
    GuiColor lattice;
    const GuiBaseEntry *entry_read;
    const GuiBase *base_read;
    GuiColor *out;
    const GuiColor *under;
    unsigned int tile;
    unsigned int row;
    unsigned int column;
} BaseCtx;
// the entry of `color` over the lattice, with `grain` of white over that:
//   - each lane is the channel of the color by its alpha and by the rest of the grain, over 255. Add white by the
//     grain, and half of 255 for the round.
//   - the rest that the lattice keeps is the rest of the alpha by the rest of the grain, over 255.
//
// The sum of a lane with the channel of the lattice by the rest is below 65536
EMBED_INLINE void base_entry_set(const BaseCtx *args)
{
    const unsigned int alpha = GUI_ALPHA_OF(args->color);
    const unsigned int grain_remainder = 255u - args->grain;
    const unsigned int white = 255u * args->grain;
    const unsigned int red = (((GUI_RED_OF(args->color) * alpha * grain_remainder) + 127u) / 255u) + white;
    const unsigned int green = (((GUI_GREEN_OF(args->color) * alpha * grain_remainder) + 127u) / 255u) + white;
    const unsigned int blue = (((GUI_BLUE_OF(args->color) * alpha * grain_remainder) + 127u) / 255u) + white;
    args->entry->red_blue = (red << 16u) + blue + 0x00800080u;
    args->entry->green = green + 0x80u;
    args->entry->rest = (((255u - alpha) * grain_remainder) + 127u) / 255u;
}

// the entries from `entry` of `color` at each part that the share of a part in a fade can be at, other than the whole.
// The first is at a sixteenth of its alpha, and the last at fifteen, with no grain
EMBED_INLINE void base_parts_set(const BaseCtx *args)
{
    for (unsigned int part = 1u; part < GUI_BASE_PARTS; part += 1u)
    {
        // an alpha by a share of sixteenths, rounded, is a byte
        const GuiColor faded = (args->color & 0x00ffffffu) |
                               ((((GUI_ALPHA_OF(args->color) * part) + (GUI_BASE_PARTS / 2u)) / GUI_BASE_PARTS) << 24u);
        EMBED_CALL(base_entry_set, BaseCtx, .entry = &args->entry[part - 1u], .color = faded, .grain = 0u);
    }
}

// the part that the `share` of GUI_FIXED_ONE of a part in a fade is at, GUI_BASE_PARTS whole and 0 none. A share is no
// more than GUI_FIXED_ONE and not negative
EMBED_INLINE unsigned int base_part_of(const BaseCtx *args)
{
    return (args->share >= GUI_FIXED_ONE) ? GUI_BASE_PARTS
                                          : (((unsigned int)args->share * GUI_BASE_PARTS) / GUI_FIXED_ONE);
}

// `rect` of `layer`, positioned on the map over all that came before, no further than the map. The call does not
// position a rectangle past their capacity
EMBED_INLINE void base_layout(const BaseCtx *args)
{
    GuiRect rect = args->rect;
    // the map's sides are far inside what an int represents
    const GuiRect on = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = rect,
                                  .other = (GuiRect){0, 0, (int)args->base->width, (int)args->base->height});
    if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = on) || (args->base->layers >= GUI_BASE_LAYERS))
    {
        return;
    }
    args->base->layer[args->base->layers] = (GuiBaseLayer){on, args->layer};
    args->base->layers += 1u;
}

// the pixel an edge in the frame's words falls in, the floor of its whole part
EMBED_INLINE int base_pixel_get(const BaseCtx *args)
{
    return (args->edge >= 0) ? args->edge / GUI_FIXED_ONE : -((-args->edge + (GUI_FIXED_ONE - 1)) / GUI_FIXED_ONE);
}

// the layer of the edge of a pane at `share` of GUI_FIXED_ONE of the pixel that it falls in. It is the pane itself at a
// whole share, the part at the nearest sixteenth, or nothing at none
EMBED_INLINE unsigned int base_part_layer(const BaseCtx *args)
{
    // a share of GUI_FIXED_ONE in sixteenths, rounded, is a small count
    const int part = ((args->share * (int)GUI_BASE_PARTS) + (GUI_FIXED_ONE / 2)) / GUI_FIXED_ONE;
    if (part >= (int)GUI_BASE_PARTS)
    {
        return GUI_BASE_PANE;
    }
    return (part <= 0) ? GUI_BASE_CLEAR : GUI_BASE_PANE_PART + (((unsigned int)part - 1u) * GUI_BASE_GRAIN_LEVELS);
}

// a pane, positioned from its `edges` in the words of the frame. The pixels that it covers whole get its layer. The row
// or column that an edge falls in gets the share of the edge in it. The rows go across the whole width of the pane, and
// the columns down its whole height. A corner takes the layer of the column
static void base_pane_layout(const BaseCtx *args)
{
    if ((args->edges.right <= args->edges.left) || (args->edges.bottom <= args->edges.top))
    {
        return;
    }
    const int left_pixel = EMBED_CALL(base_pixel_get, BaseCtx, .edge = args->edges.left);
    const int top_pixel = EMBED_CALL(base_pixel_get, BaseCtx, .edge = args->edges.top);
    const int right_pixel = EMBED_CALL(base_pixel_get, BaseCtx, .edge = args->edges.right);
    const int bottom_pixel = EMBED_CALL(base_pixel_get, BaseCtx, .edge = args->edges.bottom);
    const int left_share = GUI_FIXED_ONE - (args->edges.left - (left_pixel * GUI_FIXED_ONE));
    const int top_share = GUI_FIXED_ONE - (args->edges.top - (top_pixel * GUI_FIXED_ONE));
    const int right_share = args->edges.right - (right_pixel * GUI_FIXED_ONE);
    const int bottom_share = args->edges.bottom - (bottom_pixel * GUI_FIXED_ONE);
    const unsigned int left_layer = EMBED_CALL(base_part_layer, BaseCtx, .share = left_share);
    const unsigned int top_layer = EMBED_CALL(base_part_layer, BaseCtx, .share = top_share);
    const unsigned int right_layer = EMBED_CALL(base_part_layer, BaseCtx, .share = right_share);
    const unsigned int bottom_layer = EMBED_CALL(base_part_layer, BaseCtx, .share = bottom_share);
    // the pixels covered whole: from the edge's pixel where the edge covers it whole, else from the next
    const int full_left = (left_layer == GUI_BASE_PANE) ? left_pixel : left_pixel + 1;
    const int full_top = (top_layer == GUI_BASE_PANE) ? top_pixel : top_pixel + 1;
    const int full_right = right_pixel + ((right_layer == GUI_BASE_PANE) ? 1 : 0);
    const int full_bottom = bottom_pixel + ((bottom_layer == GUI_BASE_PANE) ? 1 : 0);
    const int across = right_pixel + ((right_layer == GUI_BASE_CLEAR) ? 0 : 1) - left_pixel;
    const int down = bottom_pixel + ((bottom_layer == GUI_BASE_CLEAR) ? 0 : 1) - top_pixel;
    EMBED_CALL(base_layout, BaseCtx, .base = args->base,
               .rect = (GuiRect){full_left, full_top, full_right - full_left, full_bottom - full_top},
               .layer = GUI_BASE_PANE);
    if ((top_layer != GUI_BASE_PANE) && (top_layer != GUI_BASE_CLEAR))
    {
        EMBED_CALL(base_layout, BaseCtx, .base = args->base, .rect = (GuiRect){left_pixel, top_pixel, across, 1},
                   .layer = top_layer);
    }
    if ((bottom_layer != GUI_BASE_PANE) && (bottom_layer != GUI_BASE_CLEAR))
    {
        EMBED_CALL(base_layout, BaseCtx, .base = args->base, .rect = (GuiRect){left_pixel, bottom_pixel, across, 1},
                   .layer = bottom_layer);
    }
    if ((left_layer != GUI_BASE_PANE) && (left_layer != GUI_BASE_CLEAR))
    {
        EMBED_CALL(base_layout, BaseCtx, .base = args->base, .rect = (GuiRect){left_pixel, top_pixel, 1, down},
                   .layer = left_layer);
    }
    if ((right_layer != GUI_BASE_PANE) && (right_layer != GUI_BASE_CLEAR))
    {
        EMBED_CALL(base_layout, BaseCtx, .base = args->base, .rect = (GuiRect){right_pixel, top_pixel, 1, down},
                   .layer = right_layer);
    }
}

unsigned int gui_base_layer_at(const GuiBaseCfg *args)
{
    for (unsigned int at = args->base_read->layers; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = args->base_read->layer[at - 1u].rect,
                       .x = args->x, .y = args->y))
        {
            return args->base_read->layer[at - 1u].layer;
        }
    }
    return GUI_BASE_CLEAR;
}

// `value`, put among `edges`, `count` of them in ascending order, where it is not among them. The result is the count
// after
EMBED_INLINE unsigned int base_edge_append(const BaseCtx *args)
{
    unsigned int at = 0u;
    while ((at < args->count) && (args->edges_u32s[at] < args->value))
    {
        at += 1u;
    }
    if ((at < args->count) && (args->edges_u32s[at] == args->value))
    {
        return args->count;
    }
    for (unsigned int back = args->count; back > at; back -= 1u)
    {
        args->edges_u32s[back] = args->edges_u32s[back - 1u];
    }
    args->edges_u32s[at] = args->value;
    return args->count + 1u;
}

// the bands and their runs, read from the positioned rectangles. The bands cut at the top and bottom of each rectangle.
// The runs of a band cut at the left and right of each rectangle over it. Each run takes the layer of the last
// rectangle positioned over its start. Runs of one layer join
EMBED_INLINE void base_bands_read(const BaseCtx *args)
{
    GuiBase *base = args->base;
    unsigned int rows[GUI_BASE_BANDS + 1u];
    unsigned int cuts = 0u;
    cuts = EMBED_CALL(base_edge_append, BaseCtx, .edges_u32s = rows, .count = cuts, .value = 0u);
    cuts = EMBED_CALL(base_edge_append, BaseCtx, .edges_u32s = rows, .count = cuts, .value = base->height);
    for (unsigned int at = 0u; at < base->layers; at += 1u)
    {
        // a rectangle positioned lies on the map: its edges are not negative
        const GuiRect rect = base->layer[at].rect;
        cuts = EMBED_CALL(base_edge_append, BaseCtx, .edges_u32s = rows, .count = cuts, .value = (unsigned int)rect.y);
        cuts = EMBED_CALL(base_edge_append, BaseCtx, .edges_u32s = rows, .count = cuts,
                          .value = (unsigned int)(rect.y + rect.height));
    }
    base->bands = cuts - 1u;
    for (unsigned int band = 0u; band < cuts; band += 1u)
    {
        base->band_from[band] = rows[band];
    }
    unsigned int positioned_runs = 0u;
    for (unsigned int band = 0u; band < base->bands; band += 1u)
    {
        base->run_first[band] = positioned_runs;
        GuiBaseRun *const band_runs = &base->run[positioned_runs];
        // the band's row and width are far inside what an int represents
        const int y = (int)base->band_from[band];
        unsigned int columns[GUI_BASE_RUNS + 1u];
        unsigned int edges = 0u;
        edges = EMBED_CALL(base_edge_append, BaseCtx, .edges_u32s = columns, .count = edges, .value = 0u);
        edges = EMBED_CALL(base_edge_append, BaseCtx, .edges_u32s = columns, .count = edges, .value = base->width);
        for (unsigned int at = 0u; at < base->layers; at += 1u)
        {
            const GuiRect rect = base->layer[at].rect;
            if ((y >= rect.y) && (y < rect.y + rect.height))
            {
                edges = EMBED_CALL(base_edge_append, BaseCtx, .edges_u32s = columns, .count = edges,
                                   .value = (unsigned int)rect.x);
                edges = EMBED_CALL(base_edge_append, BaseCtx, .edges_u32s = columns, .count = edges,
                                   .value = (unsigned int)(rect.x + rect.width));
            }
        }
        unsigned int runs = 0u;
        for (unsigned int edge = 0u; edge + 1u < edges; edge += 1u)
        {
            const unsigned int layer =
                EMBED_CALL(gui_base_table.layer_at, GuiBaseCfg, .base_read = base, .x = (int)columns[edge], .y = y);
            if ((runs > 0u) && (band_runs[runs - 1u].layer == layer))
            {
                band_runs[runs - 1u].count += columns[edge + 1u] - columns[edge];
                continue;
            }
            band_runs[runs] = (GuiBaseRun){columns[edge], columns[edge + 1u] - columns[edge], layer};
            runs += 1u;
        }
        positioned_runs += runs;
    }
    base->run_first[base->bands] = positioned_runs;
}

void gui_base_paint(const GuiBaseFrameCfg *args)
{
    if ((args->base->tile_red_blue == NULL) ||
        (args->base->painted && (args->base->editor_background == args->palette->editor_background) &&
         (args->base->side_background == args->palette->side_background) &&
         (args->base->surface == args->palette->surface) && (args->base->glass == args->palette->glass)))
    {
        return;
    }
    args->base->painted = 1;
    args->base->positioned = 0;
    args->base->editor_background = args->palette->editor_background;
    args->base->side_background = args->palette->side_background;
    args->base->surface = args->palette->surface;
    args->base->glass = args->palette->glass;
    const GuiColor pane = EMBED_CALL(gui_glass.pane_tint, GuiGlassCfg, .glass = args->palette->glass);
    EMBED_CALL(base_entry_set, BaseCtx, .entry = &args->base->entry[GUI_BASE_CLEAR], .color = 0u, .grain = 0u);
    EMBED_CALL(base_entry_set, BaseCtx, .entry = &args->base->entry[GUI_BASE_EDITOR],
               .color = args->palette->editor_background, .grain = 0u);
    EMBED_CALL(base_entry_set, BaseCtx, .entry = &args->base->entry[GUI_BASE_SIDE],
               .color = args->palette->side_background, .grain = 0u);
    EMBED_CALL(base_entry_set, BaseCtx, .entry = &args->base->entry[GUI_BASE_TABS], .color = args->palette->surface,
               .grain = 0u);
    // the surface of the tabs row, and the grounds of the side and of the editor, at each sixteenth of their alpha. They
    // are for the time when the claim fades the row, the pane of the side slides, and the panel of the terminal arrives
    EMBED_CALL(base_parts_set, BaseCtx, .entry = &args->base->entry[GUI_BASE_TABS_PART],
               .color = args->palette->surface);
    EMBED_CALL(base_parts_set, BaseCtx, .entry = &args->base->entry[GUI_BASE_SIDE_PART],
               .color = args->palette->side_background);
    EMBED_CALL(base_parts_set, BaseCtx, .entry = &args->base->entry[GUI_BASE_EDITOR_PART],
               .color = args->palette->editor_background);
    for (unsigned int level = 0u; level < GUI_BASE_GRAIN_LEVELS; level += 1u)
    {
        EMBED_CALL(base_entry_set, BaseCtx, .entry = &args->base->entry[GUI_BASE_GLASS + level],
                   .color = args->palette->glass, .grain = level);
        EMBED_CALL(base_entry_set, BaseCtx, .entry = &args->base->entry[GUI_BASE_PANE + level], .color = pane,
                   .grain = level);
    }
    // a pane's edge at each sixteenth: the ink at an alpha between the sheet's and the pane's by the share
    for (unsigned int part = 1u; part < GUI_BASE_PARTS; part += 1u)
    {
        // an alpha between two bytes by a share of sixteenths, rounded, is a byte
        const int sheet_alpha = (int)GUI_ALPHA_OF(args->palette->glass);
        const int pane_alpha = (int)GUI_ALPHA_OF(pane);
        const GuiColor alpha =
            (GuiColor)(sheet_alpha +
                       ((((pane_alpha - sheet_alpha) * (int)part) + ((int)GUI_BASE_PARTS / 2)) / (int)GUI_BASE_PARTS));
        const GuiColor edge = (pane & 0x00ffffffu) | (alpha << 24u);
        for (unsigned int level = 0u; level < GUI_BASE_GRAIN_LEVELS; level += 1u)
        {
            EMBED_CALL(base_entry_set, BaseCtx,
                       .entry = &args->base->entry[GUI_BASE_PANE_PART + ((part - 1u) * GUI_BASE_GRAIN_LEVELS) + level],
                       .color = edge, .grain = level);
        }
    }
    // the sheet's and the pane's entries arranged as the tile is
    const unsigned char *const grain = gui_grain();
    for (unsigned int at = 0u; at < GUI_GRAIN_TILE * GUI_GRAIN_TILE; at += 1u)
    {
        const GuiBaseEntry *const sheet = &args->base->entry[GUI_BASE_GLASS + grain[at]];
        const GuiBaseEntry *const paned = &args->base->entry[GUI_BASE_PANE + grain[at]];
        args->base->tile_red_blue[at] = sheet->red_blue;
        args->base->tile_green[at] = sheet->green;
        args->base->tile_remainder[at] = sheet->rest;
        args->base->tile_red_blue[(GUI_GRAIN_TILE * GUI_GRAIN_TILE) + at] = paned->red_blue;
        args->base->tile_green[(GUI_GRAIN_TILE * GUI_GRAIN_TILE) + at] = paned->green;
        args->base->tile_remainder[(GUI_GRAIN_TILE * GUI_GRAIN_TILE) + at] = paned->rest;
    }
}

int gui_base_layout(const GuiBaseFrameCfg *args)
{
    const GuiFrame *frame = args->frame;
    int controls_steady = args->controls_steady;
    gui_base_frame.paint(args);
    const int same =
        args->base->positioned &&
        (memor.cmp(&(MemoriaCfg){.src = &args->base->frame, .other = frame, .bytes = sizeof(*frame)}) == 0) &&
        (args->base->controls_steady == controls_steady);
    if (same || (args->base->tile_red_blue == NULL))
    {
        return 0;
    }
    args->base->frame = *frame;
    args->base->controls_steady = controls_steady;
    // the sheet everywhere. The lattice in the work, inside the grounds of its parts, the column of the map and the ring
    // of the lines. The sides of the map are far inside what an int holds
    args->base->layers = 0u;
    EMBED_CALL(base_layout, BaseCtx, .base = args->base,
               .rect = (GuiRect){0, 0, (int)args->base->width, (int)args->base->height}, .layer = GUI_BASE_GLASS);
    EMBED_CALL(base_layout, BaseCtx, .base = args->base, .rect = frame->work, .layer = GUI_BASE_CLEAR);
    // the ground of the side where its pane is as it slides, inside the inside of the work. It shows at its displayed
    // share, by sixteenths. The side that it leaves stays the lattice
    const unsigned int side_part = EMBED_CALL(base_part_of, BaseCtx, .share = frame->side_share);
    if (side_part != 0u)
    {
        EMBED_CALL(base_layout, BaseCtx, .base = args->base,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = frame->side_pane,
                                      .other = frame->inside),
                   .layer = (side_part >= GUI_BASE_PARTS) ? GUI_BASE_SIDE : (GUI_BASE_SIDE_PART + side_part - 1u));
    }
    // the surface of the tabs row at its displayed share, by sixteenths. No part of it leaves the lattice
    const unsigned int tabs_part = EMBED_CALL(base_part_of, BaseCtx, .share = frame->tabs_share);
    if (tabs_part != 0u)
    {
        EMBED_CALL(base_layout, BaseCtx, .base = args->base, .rect = frame->tabs,
                   .layer = (tabs_part >= GUI_BASE_PARTS) ? GUI_BASE_TABS : (GUI_BASE_TABS_PART + tabs_part - 1u));
    }
    // the editor's ground under its text and under its two scrollbars and the corner where they meet
    EMBED_CALL(base_layout, BaseCtx, .base = args->base,
               .rect = (GuiRect){frame->editor.x, frame->editor.y, frame->editor.width + frame->editor_bar.width,
                                 frame->editor.height + frame->editor_bar_across.height},
               .layer = GUI_BASE_EDITOR);
    // the ground of the editor's second split, the editor's own ground. The split has no rectangle while it is off
    if ((frame->split.width > 0) && (frame->split.height > 0))
    {
        EMBED_CALL(base_layout, BaseCtx, .base = args->base, .rect = frame->split, .layer = GUI_BASE_EDITOR);
    }
    // the panel of the terminal on the ink at half, as the side is, and its views on the ground of the editor. Each is
    // where it is as it arrives, inside the inside of the work, at the part of its opacity so far
    const unsigned int terminal_part = EMBED_CALL(base_part_of, BaseCtx, .share = frame->terminal_share);
    if (terminal_part != 0u)
    {
        EMBED_CALL(base_layout, BaseCtx, .base = args->base,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = frame->terminal_drawn,
                                      .other = frame->inside),
                   .layer =
                       (terminal_part >= GUI_BASE_PARTS) ? GUI_BASE_SIDE : (GUI_BASE_SIDE_PART + terminal_part - 1u));
        EMBED_CALL(base_layout, BaseCtx, .base = args->base,
                   .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                      .one = frame->terminal_views_drawn, .other = frame->inside),
                   .layer = (terminal_part >= GUI_BASE_PARTS) ? GUI_BASE_EDITOR
                                                              : (GUI_BASE_EDITOR_PART + terminal_part - 1u));
    }
    // each hole the sheet, its fillets' squares saved what position there
    GuiRect holes[4];
    const unsigned int count = EMBED_CALL(gui_frame_holes_table.holes, GuiFrameHolesCfg, .frame_read = frame, .holes = holes);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        GuiRect saved[4];
        unsigned int under[4];
        const unsigned int fillets =
            EMBED_CALL(gui_raster_radius.notch_fillets, GuiRasterRadiusCfg, .work = frame->work, .notch = holes[at],
                       .radius = frame->radius, .squares = saved);
        for (unsigned int fillet = 0u; fillet < fillets; fillet += 1u)
        {
            under[fillet] = EMBED_CALL(gui_base_table.layer_at, GuiBaseCfg, .base_read = args->base,
                                       .x = saved[fillet].x, .y = saved[fillet].y);
        }
        EMBED_CALL(base_layout, BaseCtx, .base = args->base, .rect = holes[at], .layer = GUI_BASE_GLASS);
        for (unsigned int fillet = 0u; fillet < fillets; fillet += 1u)
        {
            EMBED_CALL(base_layout, BaseCtx, .base = args->base, .rect = saved[fillet], .layer = under[fillet]);
        }
    }
    // the panes that slid in, each the slat that its edge shows, and the pane of the controls where it is. The code
    // positions each from its edges in the words of the frame. As the pane of the controls comes down, it shows at the
    // part of its share. Its tint is between that of the sheet and that of a pane
    EMBED_CALL(base_pane_layout, BaseCtx, .base = args->base, .edges = frame->bar_edges);
    EMBED_CALL(base_pane_layout, BaseCtx, .base = args->base, .edges = frame->side_menu_edges);
    EMBED_CALL(base_pane_layout, BaseCtx, .base = args->base, .edges = frame->status_edges);
    if (controls_steady)
    {
        EMBED_CALL(base_pane_layout, BaseCtx, .base = args->base, .edges = frame->controls_edges);
    }
    else if (frame->controls_pane_share > 0)
    {
        EMBED_CALL(base_layout, BaseCtx, .base = args->base, .rect = frame->controls_pane,
                   .layer = EMBED_CALL(base_part_layer, BaseCtx, .share = frame->controls_pane_share));
    }
    EMBED_CALL(base_bands_read, BaseCtx, .base = args->base);
    args->base->positioned = 1;
    args->base->positioned_count += 1u;
    return 1;
}

// `lattice` with the entry's layer over it
EMBED_INLINE GuiColor base_blend(const BaseCtx *args)
{
    const unsigned int red_blue = args->entry_read->red_blue + ((args->lattice & 0x00ff00ffu) * args->entry_read->rest);
    const unsigned int green = args->entry_read->green + (((args->lattice >> 8u) & 0xffu) * args->entry_read->rest);
    const unsigned int red_blue_out = ((red_blue + ((red_blue >> 8u) & 0x00ff00ffu)) >> 8u) & 0x00ff00ffu;
    const unsigned int green_out = ((green + (green >> 8u)) >> 8u) & 0xffu;
    return 0xff000000u | red_blue_out | (green_out << 8u);
}

// `count` pixels of the sheet or a pane, drawn into `out` from the `under` pixels of the lattice, or from `color` where
// under is NULL. The code reads the tile tables straight along from `row`, the row of the tile, and from `column`. It
// wraps at the side of the tile. The lanes of each pixel are the channels of the lattice by the rest from the table,
// plus the lanes from the table
EMBED_INLINE void base_tiled_draw(const BaseCtx *args)
{
    unsigned int column = args->column;
    unsigned int at = 0u;
    while (at < args->count)
    {
        const unsigned int chunk =
            ((args->count - at) < (GUI_GRAIN_TILE - column)) ? args->count - at : GUI_GRAIN_TILE - column;
        const unsigned int from = args->tile + (args->row * GUI_GRAIN_TILE) + column;
        const unsigned int *const red_blue = args->base_read->tile_red_blue + from;
        const unsigned int *const green = args->base_read->tile_green + from;
        const unsigned int *const rest = args->base_read->tile_remainder + from;
        GuiColor *const run = args->out + at;
        if (args->under != NULL)
        {
            const GuiColor *const lattice = args->under + at;
            for (unsigned int px = 0u; px < chunk; px += 1u)
            {
                const unsigned int lanes = red_blue[px] + ((lattice[px] & 0x00ff00ffu) * rest[px]);
                const unsigned int lane_at = green[px] + (((lattice[px] >> 8u) & 0xffu) * rest[px]);
                run[px] = 0xff000000u | (((lanes + ((lanes >> 8u) & 0x00ff00ffu)) >> 8u) & 0x00ff00ffu) |
                          ((((lane_at + (lane_at >> 8u)) >> 8u) & 0xffu) << 8u);
            }
        }
        else
        {
            for (unsigned int px = 0u; px < chunk; px += 1u)
            {
                const unsigned int lanes = red_blue[px] + ((args->color & 0x00ff00ffu) * rest[px]);
                const unsigned int lane_at = green[px] + (((args->color >> 8u) & 0xffu) * rest[px]);
                run[px] = 0xff000000u | (((lanes + ((lanes >> 8u) & 0x00ff00ffu)) >> 8u) & 0x00ff00ffu) |
                          ((((lane_at + (lane_at >> 8u)) >> 8u) & 0xffu) << 8u);
            }
        }
        at += chunk;
        column = 0u;
    }
}

// a run of `count` pixels of one layer, drawn into `out` from the `under` pixels of the lattice, or from `color` where
// under is NULL. Where nothing is over the lattice, the code copies it whole. The ground of a part blends with its one
// entry across the run. The sheet or a pane goes through the tile tables from the `row` and `column` of the tile
EMBED_INLINE void base_run_draw(const BaseCtx *args)
{
    unsigned int column = args->column;
    if (args->layer == GUI_BASE_CLEAR)
    {
        if (args->under != NULL)
        {
            memor.cpy(&(MemoriaCfg){
                .dst = args->out, .src = args->under, .bytes = (unsigned long long)args->count * sizeof(GuiColor)});
            return;
        }
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            args->out[at] = args->color;
        }
        return;
    }
    if (args->layer < GUI_BASE_GLASS)
    {
        const GuiBaseEntry *const entry = &args->base_read->entry[args->layer];
        if (args->under != NULL)
        {
            for (unsigned int at = 0u; at < args->count; at += 1u)
            {
                args->out[at] = EMBED_CALL(base_blend, BaseCtx, .lattice = args->under[at], .entry_read = entry);
            }
            return;
        }
        const GuiColor one = EMBED_CALL(base_blend, BaseCtx, .lattice = args->color, .entry_read = entry);
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            args->out[at] = one;
        }
        return;
    }
    if (args->layer >= GUI_BASE_PANE_PART)
    {
        // a pane's edge, a row or a column of pixels: each pixel's entry its part at the grain's level there, read
        // from the tile
        const unsigned char *const tile_row = gui_grain() + (args->row * GUI_GRAIN_TILE);
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            args->out[at] =
                EMBED_CALL(base_blend, BaseCtx, .lattice = (args->under != NULL) ? args->under[at] : args->color,
                           .entry_read = &args->base_read->entry[args->layer + tile_row[column]]);
            column = (column + 1u == GUI_GRAIN_TILE) ? 0u : column + 1u;
        }
        return;
    }
    EMBED_CALL(base_tiled_draw, BaseCtx, .base_read = args->base_read, .out = args->out, .under = args->under,
               .color = args->color, .count = args->count,
               .tile = (args->layer == GUI_BASE_GLASS) ? 0u : GUI_GRAIN_TILE * GUI_GRAIN_TILE, .row = args->row,
               .column = column);
}

void gui_base_draw(const GuiBaseRasterCfg *args)
{
    if (args->base_read->positioned)
    {
        const GuiBaseMap own = {args->base_read->bands, args->base_read->band_from, args->base_read->run_first,
                                args->base_read->run};
        EMBED_CALL(gui_base_raster.map_draw, GuiBaseRasterCfg, .base_read = args->base_read, .map = &own,
                   .raster = args->raster, .background_fill = args->background_fill, .color = args->color);
    }
}

void gui_base_map_draw(const GuiBaseRasterCfg *args)
{
    if ((args->raster->pixels == NULL) || (args->raster->width != args->base_read->width) ||
        (args->raster->height != args->base_read->height))
    {
        return;
    }
    const int from_background = (args->background_fill != NULL) && (args->background_fill->pixels != NULL) &&
                                (args->background_fill->width == args->base_read->width) &&
                                (args->background_fill->height == args->base_read->height);
    // The rows and the columns that the clip of the raster lets the frame write, the whole raster where the clip is
    // empty. The sides of the clip lie on the raster and are not negative
    const GuiRect clip = args->raster->clip;
    const int clipped = (clip.width > 0) && (clip.height > 0);
    const unsigned int top = clipped ? (unsigned int)clip.y : 0u;
    const unsigned int foot = clipped ? (unsigned int)(clip.y + clip.height) : args->base_read->height;
    const unsigned int left = clipped ? (unsigned int)clip.x : 0u;
    const unsigned int right = clipped ? (unsigned int)(clip.x + clip.width) : args->base_read->width;
    for (unsigned int band = 0u; band < args->map->bands; band += 1u)
    {
        const GuiBaseRun *const runs = &args->map->run[args->map->run_first[band]];
        const unsigned int count = args->map->run_first[band + 1u] - args->map->run_first[band];
        const unsigned int band_top = (args->map->band_from[band] > top) ? args->map->band_from[band] : top;
        const unsigned int band_foot = (args->map->band_from[band + 1u] < foot) ? args->map->band_from[band + 1u] : foot;
        for (unsigned int y = band_top; y < band_foot; y += 1u)
        {
            GuiColor *const out = args->raster->pixels + (y * args->base_read->width);
            const GuiColor *const under =
                from_background ? args->background_fill->pixels + (y * args->base_read->width) : NULL;
            for (unsigned int at = 0u; at < count; at += 1u)
            {
                // each run cut to the clip's columns
                const GuiBaseRun *const one = &runs[at];
                const unsigned int from = (one->from > left) ? one->from : left;
                const unsigned int end = ((one->from + one->count) < right) ? (one->from + one->count) : right;
                if (from >= end)
                {
                    continue;
                }
                EMBED_CALL(base_run_draw, BaseCtx, .base_read = args->base_read, .out = out + from,
                           .under = (under != NULL) ? under + from : NULL, .color = args->color, .count = end - from,
                           .layer = one->layer, .row = y % GUI_GRAIN_TILE, .column = from % GUI_GRAIN_TILE);
            }
        }
    }
}
