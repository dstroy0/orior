// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_values.c: the number fields of the transform tools, in the second row of the toolbar. Each field stands
// under the word of its tool. They show while a bone is the selection (skeleton_editor.c).
//
// A press opens a field, and a drag up or down from it changes its number. The wheel over a field changes it too. A
// toolbar with no room for the fields at their least width shows none
#include "skeletonview_internal.h"

#include "../../../includes/window/input_event.h"

// the most width and the least width of a field, and the room between the two fields of a tool
#define VALUES_WIDE 52
#define VALUES_LEAST 34
#define VALUES_BETWEEN 2

_Static_assert(R2D_SKELETON_VALUES == ((2u * R2D_SKELETONVIEW_TOOLS) - 1u),
               "skeletonview_values.c: Rotate has one field, and each tool after it has two");

// the width of the fields of the tool `tool` where each is `width` wide
static int values_width(unsigned int tool, int width, int between)
{
    return (tool == REDDO2D_TOOL_ROTATE) ? width : ((2 * width) + between);
}

int skeletonview_values_width(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const int most = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = VALUES_WIDE);
    const int least = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = VALUES_LEAST);
    const int between = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = VALUES_BETWEEN);
    // the widths of the words of the tools stand in `words` of the layout, with their key buttons in `keying`
    for (int width = most; width >= least; width -= 1)
    {
        int adds = 0;
        for (unsigned int tool = 0u; tool < R2D_SKELETONVIEW_TOOLS; tool += 1u)
        {
            const int over =
                values_width(tool, width, between) - args->laid->words[tool].width - args->laid->keying[tool].width;
            adds += (over > 0) ? over : 0;
        }
        if (adds <= args->pixels)
        {
            return width;
        }
    }
    return 0;
}

int skeletonview_values_column(const SkeletonviewCtx *args)
{
    const int between = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = VALUES_BETWEEN);
    return values_width(args->at, args->pixels, between);
}

void skeletonview_values_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int between = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = VALUES_BETWEEN);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    for (unsigned int at = 0u; at < R2D_SKELETON_VALUES; at += 1u)
    {
        const int width = (args->shown->values[at] != EMBED_NULL) ? args->pixels : 0;
        const Rect word = laid->words[(at + 1u) / 2u];
        const int second = (at != 0u) && ((at % 2u) == 0u);
        laid->values[at] = (Rect){word.x + (second ? (width + between) : 0), word.y + word.height + gap, width,
                                  (width != 0) ? word.height : 0};
    }
}

void skeletonview_values_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    for (unsigned int at = 0u; at < R2D_SKELETON_VALUES; at += 1u)
    {
        if (shown->values[at] == EMBED_NULL)
        {
            continue;
        }
        const int open = shown->field_open && (shown->field == (R2D_SKELETON_FIELD_VALUES + at));
        const char *const text = open ? shown->field_text : shown->values[at];
        const unsigned long long length =
            open ? (unsigned long long)shown->field_length
                 : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_BYTES);
        // an open field is 1 or 0
        EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = args->work, .shown = shown,
                   .rect = args->laid->values[at], .text = text, .length = length, .lit = (unsigned long long)open);
    }
}

unsigned int skeletonview_values_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_VALUES) || (index >= (R2D_SKELETONVIEW_VALUES + R2D_SKELETON_VALUES)))
    {
        return WORK_PASSED;
    }
    // a place in the window is far inside a float
    EMBED_CALL(r2d_skeleton_value.pressed, R2dSkeletonEditorCfg, .at = index - R2D_SKELETONVIEW_VALUES,
               .y = (float)args->work->y);
    return WORK_TAKEN;
}

unsigned int skeletonview_values_dragged(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    if (!EMBED_CALL(r2d_skeleton_value.held, R2dSkeletonEditorCfg, .key = EMBED_NULL))
    {
        return WORK_PASSED;
    }
    const unsigned int keep = ((work->mods & MOD_SHIFT) != 0u) ? REDDO2D_EDIT_ANGLE : 0u;
    // a place in the window is far inside a float
    return EMBED_CALL(r2d_skeleton_value.dragged, R2dSkeletonEditorCfg, .y = (float)work->y, .keep = keep) ? WORK_EDITED
                                                                                                           : WORK_TAKEN;
}

unsigned int skeletonview_values_wheel(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int keep = ((work->mods & MOD_SHIFT) != 0u) ? REDDO2D_EDIT_ANGLE : 0u;
    for (unsigned int at = 0u; at < R2D_SKELETON_VALUES; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->values[at], .x = work->x,
                       .y = work->y))
        {
            return EMBED_CALL(r2d_skeleton_value.turned, R2dSkeletonEditorCfg, .at = at, .rows = work->rows,
                              .keep = keep)
                       ? WORK_EDITED
                       : WORK_TAKEN;
        }
    }
    return WORK_PASSED;
}
