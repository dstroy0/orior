// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_event.c: the properties of an event in the Inspector, under its name, as Spine lays them out.
// They are Integer, Float, String and Audio Path. Volume and Balance follow for an event with an audio path. Each row
// has a field, and a press opens it.
//
// The names of the events that a playback meets stand over the skeleton, at the top of the viewport. Each has a row of
// its own
#include "skeletonview_internal.h"

static const char *const s_event_rows[R2D_SKELETON_EVENT_FIELDS] = {
    [R2D_SKELETON_EVENT_INTEGER] = "Integer", [R2D_SKELETON_EVENT_FLOAT] = "Float",
    [R2D_SKELETON_EVENT_STRING] = "String",   [R2D_SKELETON_EVENT_AUDIO] = "Audio Path",
    [R2D_SKELETON_EVENT_VOLUME] = "Volume",   [R2D_SKELETON_EVENT_BALANCE] = "Balance"};
_Static_assert((R2D_SKELETON_EVENT_VOLUME == (R2D_SKELETON_EVENT_AUDIO + 1u)) &&
                   (R2D_SKELETON_EVENT_BALANCE == (R2D_SKELETON_EVENT_VOLUME + 1u)) &&
                   (R2D_SKELETON_EVENT_FIELDS == (R2D_SKELETON_EVENT_BALANCE + 1u)),
               "skeletonview_event.c: the fields of an audio event come last");

// the count of the rows of the event of `shown`
static unsigned int event_rows(const R2dSkeletonEditorShown *shown)
{
    return shown->event.audible ? R2D_SKELETON_EVENT_FIELDS : R2D_SKELETON_EVENT_VOLUME;
}

int skeletonview_event_height(const SkeletonviewCtx *args)
{
    const int bar =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_BAR);
    // the rows are 6 at most, far inside an int
    const int rows = (int)event_rows(args->shown);
    // an Inspector with no room for the name and the rows shows none of them
    const int fits = args->shown->event.offered && (args->laid->inspector.height >= ((rows + 1) * bar));
    return fits ? (rows * bar) : 0;
}

void skeletonview_event_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int height = skeletonview_event_height(&(SkeletonviewCtx){.work = work, .shown = args->shown, .laid = laid});
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    int column = 0;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_FIELDS; at += 1u)
    {
        const int own = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_event_rows[at]);
        column = (own > column) ? own : column;
    }
    const int left = pad + column + gap;
    const int width = laid->inspector.width - left - pad;
    int top = laid->inspector.y + bar;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_FIELDS; at += 1u)
    {
        const int shows = (height != 0) && (at < event_rows(args->shown)) && (width > 0);
        laid->event[at] =
            shows ? (Rect){laid->inspector.x + left, top + gap, width, bar - (2 * gap)} : (Rect){0, 0, 0, 0};
        top += bar;
    }
}

int skeletonview_event_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_FIELDS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->event[at], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_EVENT + at;
            return 1;
        }
    }
    return 0;
}

unsigned int skeletonview_event_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_EVENT) || (index >= (R2D_SKELETONVIEW_EVENT + R2D_SKELETON_EVENT_FIELDS)))
    {
        return WORK_PASSED;
    }
    EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg,
               .at = R2D_SKELETON_FIELD_EVENT + (index - R2D_SKELETONVIEW_EVENT));
    return WORK_TAKEN;
}

void skeletonview_event_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_FIELDS; at += 1u)
    {
        const Rect field = laid->event[at];
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = field))
        {
            continue;
        }
        const Rect row = {laid->inspector.x, field.y - gap, laid->inspector.width, bar};
        const char *const word = s_event_rows[at];
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){row.x, row.y, row.width, 1},
                   .color = palette->line);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = row, .x = row.x + pad, .text = word,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = REDDO2D_CHAIN_BYTES),
                   .color = palette->text_2);
        const int open = shown->field_open && (shown->field == (R2D_SKELETON_FIELD_EVENT + at));
        const char *const text = open ? shown->field_text : shown->event.texts[at];
        const unsigned long long length =
            open ? (unsigned long long)shown->field_length
                 : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_LONG);
        // an open field is 1 or 0
        EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .rect = field, .text = text,
                   .length = length, .lit = (unsigned long long)open);
    }
}

void skeletonview_event_names_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect viewport = args->laid->viewport;
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (shown->mode != R2D_SKELETON_EDITOR_ANIMATE)
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    int top = viewport.y + bar;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        const char *const name = shown->event.names[at];
        if ((name[0] == '\0') || ((top + bar) > (viewport.y + viewport.height)))
        {
            continue;
        }
        const int width = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = name);
        const int left = viewport.x + ((viewport.width - width) / 2);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work,
                   .rect = (Rect){viewport.x, top, viewport.width, bar},
                   .x = ((left > viewport.x) ? left : viewport.x) + pad, .text = name,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES),
                   .color = work->palette->text);
        top += bar;
    }
}
