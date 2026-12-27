// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_panes.c: the floating panes of the skeleton view, one for each view of Spine that stands beside the
// viewport. A pane has its title and a close mark in its top row. A drag of the title moves it, and a press on it puts
// it over the other panes.
//
// One table has the title of each pane, the count of its parts, and the side of the viewport that it starts at. Its own
// calls follow there. The parts of a pane start with its ground, its title and its close mark, and this file has these
// three. The calls of the pane get a part of their own in `at`
#include "skeletonview_internal.h"

// A pane. `press` and `right_press` answer with WORK_*, and `wheel` and `dragged` answer 1 where the pane took them. A
// pane with no list and no slider has no `wheel` or no `dragged`
typedef struct
{
    const char *title;
    unsigned int parts;
    int starts_right;
    void (*laid)(const SkeletonviewCtx *args);
    unsigned int (*press)(const SkeletonviewCtx *args);
    unsigned int (*right_press)(const SkeletonviewCtx *args);
    int (*wheel)(const SkeletonviewCtx *args);
    int (*dragged)(const SkeletonviewCtx *args);
    void (*draw)(const SkeletonviewCtx *args);
    // the first part and the count of the sliders whose numbers take a typed text
    unsigned int slider;
    unsigned int sliders;
} SkeletonviewPane;

// the panes in the order of R2D_SKELETON_PANE_*
static const SkeletonviewPane s_view_panes[R2D_SKELETON_PANES] = {
    {"Preview", R2D_SKELETONVIEW_PREVIEW_PARTS, 0, skeletonview_preview_laid, skeletonview_preview_press,
     skeletonview_preview_right_press, skeletonview_preview_wheel, skeletonview_preview_dragged,
     skeletonview_preview_draw, R2D_SKELETONVIEW_PREVIEW_SLIDERS, R2D_SKELETON_PREVIEW_SLIDERS},
    {"Weights", R2D_SKELETONVIEW_WEIGHTS_PARTS, 1, skeletonview_weights_laid, skeletonview_weights_press,
     skeletonview_weights_right_press, skeletonview_weights_wheel, skeletonview_weights_dragged,
     skeletonview_weights_draw, R2D_SKELETONVIEW_WEIGHTS_SLIDER, R2D_SKELETON_WEIGHTS_SLIDERS},
    {"Mesh Tools", R2D_SKELETONVIEW_SOFT_PARTS, 0, skeletonview_soft_laid, skeletonview_soft_press, EMBED_NULL,
     EMBED_NULL, skeletonview_soft_dragged, skeletonview_soft_draw, R2D_SKELETONVIEW_SOFT_SLIDER,
     R2D_SKELETON_SOFT_SLIDERS},
    {"Animations", R2D_SKELETONVIEW_LIST_PIN, 0, skeletonview_animations_laid, skeletonview_animations_press,
     skeletonview_animations_right_press, skeletonview_animations_wheel, EMBED_NULL, skeletonview_animations_draw, 0u,
     0u},
    {"Skins", R2D_SKELETONVIEW_LIST_PARTS, 0, skeletonview_skins_laid, skeletonview_skins_press,
     skeletonview_skins_right_press, skeletonview_skins_wheel, skeletonview_skins_dragged, skeletonview_skins_draw, 0u,
     0u},
    {"Playback", R2D_SKELETONVIEW_PLAYBACK_PARTS, 0, skeletonview_playback_laid, skeletonview_playback_press,
     EMBED_NULL, EMBED_NULL, skeletonview_playback_dragged, skeletonview_playback_draw,
     R2D_SKELETONVIEW_PLAYBACK_SLIDER, R2D_SKELETON_PLAYBACK_SLIDERS},
    {"Slot Color", R2D_SKELETONVIEW_TINT_PARTS, 0, skeletonview_tint_laid, skeletonview_tint_press, EMBED_NULL,
     EMBED_NULL, EMBED_NULL, skeletonview_tint_draw, 0u, 0u},
    {"Ghosting", R2D_SKELETONVIEW_GHOST_PARTS, 0, skeletonview_ghosts_laid, skeletonview_ghosts_press, EMBED_NULL,
     EMBED_NULL, skeletonview_ghosts_dragged, skeletonview_ghosts_draw, R2D_SKELETONVIEW_GHOST_SLIDER,
     R2D_SKELETON_GHOST_SLIDERS},
    {"Metrics", R2D_SKELETONVIEW_METRICS_PARTS, 0, skeletonview_metrics_laid, skeletonview_metrics_press, EMBED_NULL,
     EMBED_NULL, EMBED_NULL, skeletonview_metrics_draw, 0u, 0u},
    {"Outline", R2D_SKELETONVIEW_OUTLINE_PARTS, 1, skeletonview_outline_laid, skeletonview_outline_press,
     skeletonview_outline_right_press, skeletonview_outline_wheel, skeletonview_outline_dragged,
     skeletonview_outline_draw, 0u, 0u},
    {"Timeline", R2D_SKELETONVIEW_TIMELINE_PARTS, 0, skeletonview_timeline_laid, skeletonview_timeline_press,
     skeletonview_timeline_right_press, skeletonview_timeline_wheel, skeletonview_timeline_dragged,
     skeletonview_timeline_draw, 0u, 0u},
    {"Export", R2D_SKELETONVIEW_EXPORT_PARTS, 0, skeletonview_export_laid, skeletonview_export_press,
     skeletonview_export_right_press, skeletonview_export_wheel, skeletonview_export_dragged, skeletonview_export_draw,
     R2D_SKELETONVIEW_EXPORT_PREVIEW + R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER, 1u},
    {"Pack Settings", R2D_SKELETONVIEW_PACK_PARTS, 0, skeletonview_pack_laid, skeletonview_pack_press, EMBED_NULL,
     EMBED_NULL, EMBED_NULL, skeletonview_pack_draw, 0u, 0u},
    {"Texture Packer", R2D_SKELETONVIEW_TEXTURE_PARTS, 0, skeletonview_packer_laid, skeletonview_packer_press,
     EMBED_NULL, EMBED_NULL, EMBED_NULL, skeletonview_packer_draw, 0u, 0u},
    {"Texture Unpacker", R2D_SKELETONVIEW_TEXTURE_PARTS, 0, skeletonview_unpacker_laid, skeletonview_unpacker_press,
     EMBED_NULL, EMBED_NULL, EMBED_NULL, skeletonview_unpacker_draw, 0u, 0u},
    {"Audio", R2D_SKELETONVIEW_AUDIO_PARTS, 0, skeletonview_audio_laid, skeletonview_audio_press,
     skeletonview_audio_right_press, skeletonview_audio_wheel, skeletonview_audio_dragged, skeletonview_audio_draw,
     R2D_SKELETONVIEW_AUDIO_VOLUME, 1u},
    {"Problems", R2D_SKELETONVIEW_PROBLEMS_PARTS, 1, skeletonview_problems_laid, skeletonview_problems_press,
     EMBED_NULL, skeletonview_problems_wheel, EMBED_NULL, skeletonview_problems_draw, 0u, 0u},
    {"Import PSD", R2D_SKELETONVIEW_TEXTURE_PARTS, 0, skeletonview_psd_laid, skeletonview_psd_press, EMBED_NULL,
     EMBED_NULL, EMBED_NULL, skeletonview_psd_draw, 0u, 0u},
};
_Static_assert((R2D_SKELETONVIEW_PREVIEW_PARTS <= R2D_SKELETONVIEW_PANE_PARTS) &&
                   (R2D_SKELETONVIEW_WEIGHTS_PARTS <= R2D_SKELETONVIEW_PANE_PARTS) &&
                   (R2D_SKELETONVIEW_GHOST_PARTS <= R2D_SKELETONVIEW_PANE_PARTS) &&
                   (R2D_SKELETONVIEW_EXPORT_PARTS <= R2D_SKELETONVIEW_PANE_PARTS),
               "skeletonview_panes.c: the parts of a pane pass R2D_SKELETONVIEW_PANE_PARTS");

void skeletonview_panes_laid(const SkeletonviewCtx *args)
{
    for (unsigned int pane = 0u; pane < R2D_SKELETON_PANES; pane += 1u)
    {
        for (unsigned int part = 0u; part < R2D_SKELETONVIEW_PANE_PARTS; part += 1u)
        {
            args->laid_out->panes[pane][part] = (Rect){0, 0, 0, 0};
        }
        if (args->shown->panes.pane[pane].open)
        {
            s_view_panes[pane].laid(args);
        }
    }
}

Rect skeletonview_pane_framed(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonPane *const pane = &args->shown->panes.pane[args->at];
    Rect *const parts = args->laid_out->panes[args->at];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const Rect view = work->rect;
    const Rect port = args->laid_out->viewport;
    const int width = (args->rect.width < view.width) ? args->rect.width : view.width;
    const int height = args->rect.height + (2 * pad) + high + gap;
    const int start = s_view_panes[args->at].starts_right ? (port.x + port.width - width - pad) : (port.x + pad);
    // Each pane starts one row lower than the pane before it, and thus each title shows. The number of a pane is one of
    // a few. A place of a pane is a few thousand pixels, far inside a float and an int
    const int start_y = port.y + (bar * (1 + (int)args->at));
    const int wanted_x = pane->placed ? (view.x + (int)pane->place[0]) : start;
    const int wanted_y = pane->placed ? (view.y + (int)pane->place[1]) : start_y;
    const int right = view.x + view.width - width;
    const int foot = view.y + view.height - height;
    const int before_x = (wanted_x > right) ? right : wanted_x;
    const int before_y = (wanted_y > foot) ? foot : wanted_y;
    const int x = (before_x < view.x) ? view.x : before_x;
    const int y = (before_y < view.y) ? view.y : before_y;
    const int inner = width - (2 * pad);
    parts[0] = (Rect){x, y, width, height};
    parts[1] = (Rect){x + pad, y + pad, inner - high, high};
    parts[2] = (Rect){x + width - pad - high, y + pad, high, high};
    return (Rect){x + pad, y + pad + high + gap, inner, args->rect.height};
}

int skeletonview_panes_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    // the pane on top is the last of the order, and a part of a pane stands over its ground
    for (unsigned int place = R2D_SKELETON_PANES; place > 0u; place -= 1u)
    {
        const unsigned int pane = args->shown->panes.order[place - 1u];
        const Rect *const parts = args->laid->panes[pane];
        if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = parts[0], .x = work->x, .y = work->y))
        {
            continue;
        }
        unsigned int part = s_view_panes[pane].parts - 1u;
        while ((part > 0u) && !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = parts[part],
                                          .x = work->x, .y = work->y))
        {
            part -= 1u;
        }
        *work->index_out = R2D_SKELETONVIEW_PANE(pane) + part;
        return 1;
    }
    return 0;
}

unsigned int skeletonview_panes_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    if ((work->index < R2D_SKELETONVIEW_PANE(0u)) || (work->index >= R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANES)))
    {
        return WORK_PASSED;
    }
    const unsigned int pane = (work->index - R2D_SKELETONVIEW_PANE(0u)) / R2D_SKELETONVIEW_PANE_SPAN;
    const unsigned int part = (work->index - R2D_SKELETONVIEW_PANE(0u)) % R2D_SKELETONVIEW_PANE_SPAN;
    const Rect ground = args->laid->panes[pane][0];
    EMBED_CALL(r2d_skeleton_panes.raised, R2dSkeletonEditorCfg, .at = pane);
    if (part == 1u)
    {
        // the grip is the place of the press in the pane, a few hundred pixels at most
        EMBED_CALL(r2d_skeleton_panes.held, R2dSkeletonEditorCfg, .at = pane, .x = (float)(work->x - ground.x),
                   .y = (float)(work->y - ground.y));
    }
    else if (part == 2u)
    {
        EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = pane);
    }
    if ((part < R2D_SKELETONVIEW_PANE_OWN) || (part >= s_view_panes[pane].parts))
    {
        return WORK_TAKEN;
    }
    // a press on the left half of a slider opens the field of its number
    const Rect row = args->laid->panes[pane][part];
    const unsigned int slider = part - s_view_panes[pane].slider;
    const int numbered = (part >= s_view_panes[pane].slider) && (slider < s_view_panes[pane].sliders);
    if (numbered && (work->x < (row.x + (row.width / 2))))
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SLIDER(pane, slider));
        return WORK_TAKEN;
    }
    return s_view_panes[pane].press(
        &(SkeletonviewCtx){.work = work, .shown = args->shown, .laid = args->laid, .at = part});
}

unsigned int skeletonview_panes_right_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    if ((work->index < R2D_SKELETONVIEW_PANE(0u)) || (work->index >= R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANES)))
    {
        return WORK_PASSED;
    }
    const unsigned int pane = (work->index - R2D_SKELETONVIEW_PANE(0u)) / R2D_SKELETONVIEW_PANE_SPAN;
    const unsigned int part = (work->index - R2D_SKELETONVIEW_PANE(0u)) % R2D_SKELETONVIEW_PANE_SPAN;
    const int own = (part >= R2D_SKELETONVIEW_PANE_OWN) && (part < s_view_panes[pane].parts);
    return (own && (s_view_panes[pane].right_press != EMBED_NULL))
               ? s_view_panes[pane].right_press(
                     &(SkeletonviewCtx){.work = work, .shown = args->shown, .laid = args->laid, .at = part})
               : WORK_TAKEN;
}

int skeletonview_panes_wheel(const SkeletonviewCtx *args)
{
    unsigned int index = 0u;
    WorkCfg work = *args->work;
    work.index_out = &index;
    if (!EMBED_CALL(skeletonview_panes_hit, SkeletonviewCtx, .work = &work, .shown = args->shown, .laid = args->laid))
    {
        return 0;
    }
    // the pane under the pointer takes the wheel, also where it has no list
    const unsigned int pane = (index - R2D_SKELETONVIEW_PANE(0u)) / R2D_SKELETONVIEW_PANE_SPAN;
    if (s_view_panes[pane].wheel != EMBED_NULL)
    {
        (void)s_view_panes[pane].wheel(args);
    }
    return 1;
}

int skeletonview_panes_dragged(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonPanesShown *const panes = &args->shown->panes;
    if (panes->held != 0u)
    {
        // a place in the view is a few thousand pixels, far inside a float
        return EMBED_CALL(r2d_skeleton_panes.placed, R2dSkeletonEditorCfg,
                          .x = (float)(work->x - work->rect.x) - panes->grip[0],
                          .y = (float)(work->y - work->rect.y) - panes->grip[1]);
    }
    int taken = 0;
    for (unsigned int pane = 0u; !taken && (pane < R2D_SKELETON_PANES); pane += 1u)
    {
        taken =
            panes->pane[pane].open && (s_view_panes[pane].dragged != EMBED_NULL) && s_view_panes[pane].dragged(args);
    }
    return taken;
}

void skeletonview_panes_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int place = 0u; place < R2D_SKELETON_PANES; place += 1u)
    {
        const unsigned int pane = args->shown->panes.order[place];
        const Rect *const parts = args->laid->panes[pane];
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = parts[0]))
        {
            continue;
        }
        EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = parts[0]);
        const char *const title = s_view_panes[pane].title;
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = parts[1], .x = parts[1].x, .text = title,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = title, .cap = NAME_MAX_LEN),
                   .color = work->palette->text);
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = parts[2], .text = "close",
                   .lit = 0ULL);
        s_view_panes[pane].draw(args);
    }
}
