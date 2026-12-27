// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_grid.c: the grid of a transform constraint in the Inspector, as Spine 4.3 lays it out. A line has a
// property with its least and its most on the target, and then on the bones. The wires go between the two halves, from
// a node of the target to a node of the bones. A drag from a node to one of the other half puts a wire there. The same
// drag takes away a wire that is there
#include "../skeleton/skeleton_key_type.h"
#include "skeletonview_internal.h"

// the numbers of a line stand at the parts of its row round the two nodes
#define GRID_NODE_FROM 2u
#define GRID_NODE_TO 3u
// the parts of a wire, each a straight line
#define GRID_WIRE_PARTS 12u
// the width of the place of the wires, in halves of the height of a line
#define GRID_WIRES 5

// The drag of a wire: 1 while a press holds one, the node of its start, and the place of the pointer
typedef struct
{
    int held;
    unsigned int side;
    unsigned int property;
    int x;
    int y;
} GridWire;
static GridWire s_wire;

// the number of the grid at the part `part` of a row, R2D_SKELETON_GRID_NUMBERS for a part that has none
static unsigned int grid_number(unsigned int part)
{
    if (part < GRID_NODE_FROM)
    {
        return part;
    }
    return ((part > GRID_NODE_TO) && (part <= (GRID_NODE_TO + 2u))) ? (part - 2u) : R2D_SKELETON_GRID_NUMBERS;
}

// the row of the property `property` of the grid, the count of the rows for none
static unsigned int grid_row(const R2dSkeletonConstraintShown *shown, unsigned int property)
{
    unsigned int found = shown->rows;
    for (unsigned int at = 0u; at < shown->rows; at += 1u)
    {
        found = ((shown->row[at].type == R2D_SKELETON_CONSTRAINT_MAP) && (shown->row[at].lit == property)) ? at : found;
    }
    return found;
}

void skeletonview_grid_laid(const SkeletonviewCtx *args)
{
    Rect *const parts = &args->laid_out->constraint[args->at * R2D_SKELETONVIEW_CONSTRAINT_PARTS];
    const int gap =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_GAP);
    const Rect line = args->rect;
    const int wires = (GRID_WIRES * line.height) / 2;
    const int side = line.height / 2;
    // the four numbers share what the wires leave
    const int cell = ((line.x + line.width) - args->start - wires - (2 * gap)) / 4;
    if (cell <= 0)
    {
        return;
    }
    const int middle = args->start + (2 * cell) + gap;
    const int rise = line.y + ((line.height - side) / 2);
    parts[0] = (Rect){args->start, line.y, cell - gap, line.height};
    parts[1] = (Rect){args->start + cell, line.y, cell - gap, line.height};
    parts[GRID_NODE_FROM] = (Rect){middle, rise, side, side};
    parts[GRID_NODE_TO] = (Rect){middle + wires - side, rise, side, side};
    parts[GRID_NODE_TO + 1u] = (Rect){middle + wires + gap, line.y, cell - gap, line.height};
    parts[GRID_NODE_TO + 2u] = (Rect){middle + wires + gap + cell, line.y, cell - gap, line.height};
}

unsigned int skeletonview_grid_press(const SkeletonviewCtx *args, unsigned int part)
{
    const R2dSkeletonConstraintRow *const row = &args->shown->constraint.row[args->at];
    const unsigned int number = grid_number(part);
    if (row->locked)
    {
        return WORK_TAKEN;
    }
    if (number < R2D_SKELETON_GRID_NUMBERS)
    {
        const unsigned int field = (row->lit * R2D_SKELETON_GRID_NUMBERS) + number;
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_GRID + field);
        return WORK_TAKEN;
    }
    if ((part == GRID_NODE_FROM) || (part == GRID_NODE_TO))
    {
        s_wire = (GridWire){.held = 1, .side = part, .property = row->lit, .x = args->work->x, .y = args->work->y};
    }
    return WORK_TAKEN;
}

unsigned int skeletonview_grid_moved(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonConstraintShown *const shown = &args->shown->constraint;
    if (!s_wire.held)
    {
        return WORK_PASSED;
    }
    s_wire.x = work->x;
    s_wire.y = work->y;
    const unsigned int other = (s_wire.side == GRID_NODE_FROM) ? GRID_NODE_TO : GRID_NODE_FROM;
    for (unsigned int at = 0u; at < shown->rows; at += 1u)
    {
        const Rect node = args->laid->constraint[(at * R2D_SKELETONVIEW_CONSTRAINT_PARTS) + other];
        if ((shown->row[at].type == R2D_SKELETON_CONSTRAINT_MAP) &&
            EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = node, .x = work->x, .y = work->y))
        {
            // the wire ends at the first node of the other half
            s_wire.held = 0;
            const int out = s_wire.side == GRID_NODE_FROM;
            return EMBED_CALL(r2d_skeleton_constraint.mapped, R2dSkeletonEditorCfg,
                              .at = out ? s_wire.property : shown->row[at].lit,
                              .to = out ? shown->row[at].lit : s_wire.property)
                       ? WORK_EDITED
                       : WORK_TAKEN;
        }
    }
    return WORK_TAKEN;
}

void skeletonview_grid_released(void)
{
    s_wire.held = 0;
}

// the color of the property `property`, that of its keys
static Color grid_color(const Palette *palette, unsigned int property)
{
    static const unsigned int s_types[REDDO2D_PROPERTIES] = {R2D_SKELETON_KEY_ROTATE,    R2D_SKELETON_KEY_TRANSLATE,
                                                             R2D_SKELETON_KEY_TRANSLATE, R2D_SKELETON_KEY_SCALE,
                                                             R2D_SKELETON_KEY_SCALE,     R2D_SKELETON_KEY_SHEAR};
    return skeletonview_key_color(palette, s_types[property % REDDO2D_PROPERTIES]);
}

// A wire from the place `x0`, `y0` to `x1`, `y1` in the color `color`, level at both ends
static void grid_wire_draw(const SkeletonviewCtx *args, int x0, int y0, int x1, int y1, Color color)
{
    int x = x0;
    int y = y0;
    for (unsigned int part = 1u; part <= GRID_WIRE_PARTS; part += 1u)
    {
        const float share = (float)part / (float)GRID_WIRE_PARTS;
        const float eased = share * share * (3.0f - (2.0f * share));
        // each place is inside the window, far inside an int
        const int next_x = x0 + (int)arith_round_f32(share * (float)(x1 - x0));
        const int next_y = y0 + (int)arith_round_f32(eased * (float)(y1 - y0));
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->work->raster, .x0 = x, .y0 = y,
                   .x1 = next_x, .y1 = next_y, .color = color, .clip = args->laid->inspector);
        x = next_x;
        y = next_y;
    }
}

void skeletonview_grid_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSkeletonConstraintRow *const row = &shown->constraint.row[args->at];
    const Rect *const parts = &args->laid->constraint[args->at * R2D_SKELETONVIEW_CONSTRAINT_PARTS];
    static const char *const s_ends[2] = {"Min", "Max"};
    for (unsigned int part = 0u; part <= (GRID_NODE_TO + 2u); part += 1u)
    {
        const unsigned int number = grid_number(part);
        if (number == R2D_SKELETON_GRID_NUMBERS)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = parts[part],
                       .color = grid_color(work->palette, row->lit));
            continue;
        }
        const unsigned int field = (row->lit * R2D_SKELETON_GRID_NUMBERS) + number;
        const char *const held = shown->constraint.grid_texts[field];
        if ((held[0] == '\0') || row->locked)
        {
            // a number with no wire shows its word, and takes no press
            EMBED_CALL(skeletonview_word_locked_draw, SkeletonviewCtx, .work = work, .rect = parts[part],
                       .text = (held[0] == '\0') ? s_ends[number % 2u] : held);
            continue;
        }
        const int open = shown->field_open && (shown->field == (R2D_SKELETON_FIELD_GRID + field));
        const char *const text = open ? shown->field_text : held;
        const unsigned long long length =
            open ? (unsigned long long)shown->field_length
                 : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_LONG);
        // an open field is 1 or 0
        EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .rect = parts[part],
                   .text = text, .length = length, .lit = (unsigned long long)open);
    }
}

void skeletonview_grid_wires_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonConstraintShown *const shown = &args->shown->constraint;
    const Rect *const parts = args->laid->constraint;
    for (unsigned int from = 0u; (shown->grid != EMBED_NULL) && (from < REDDO2D_PROPERTIES); from += 1u)
    {
        const unsigned int first = grid_row(shown, from);
        for (unsigned int to = 0u; to < REDDO2D_PROPERTIES; to += 1u)
        {
            const unsigned int last = grid_row(shown, to);
            if ((((shown->grid->wires[from] >> to) & 1u) == 0u) || (first >= shown->rows) || (last >= shown->rows))
            {
                continue;
            }
            const Rect start = parts[(first * R2D_SKELETONVIEW_CONSTRAINT_PARTS) + GRID_NODE_FROM];
            const Rect end = parts[(last * R2D_SKELETONVIEW_CONSTRAINT_PARTS) + GRID_NODE_TO];
            if ((start.width > 0) && (end.width > 0))
            {
                // a wire has the color of the property that it gives
                grid_wire_draw(args, start.x + start.width, start.y + (start.height / 2), end.x,
                               end.y + (end.height / 2), grid_color(args->work->palette, to));
            }
        }
    }
    const unsigned int held = grid_row(shown, s_wire.property);
    if (s_wire.held && (held < shown->rows))
    {
        const Rect node = parts[(held * R2D_SKELETONVIEW_CONSTRAINT_PARTS) + s_wire.side];
        const int out = s_wire.side == GRID_NODE_FROM;
        grid_wire_draw(args, out ? (node.x + node.width) : node.x, node.y + (node.height / 2), s_wire.x, s_wire.y,
                       args->work->palette->text);
    }
}
