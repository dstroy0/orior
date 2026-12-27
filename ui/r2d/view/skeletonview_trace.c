// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_trace.c: the settings of Trace of Edit Mesh, as Spine names them. They float under the words of Edit
// Mesh while Trace is on, and at the top of the viewport for several meshes. Detail, Concavity, Refinement, Alpha
// threshold and Padding each have a slider, and Refresh comes after them. A drag of a slider makes the hull again at
// each move
#include "skeletonview_internal.h"

// the width of the settings in pixels at the scale 1
#define TRACE_WIDTH 320

static const char *const s_trace_words[R2D_SKELETONVIEW_TRACE_PARTS] = {"Detail",          "Concavity", "Refinement",
                                                                        "Alpha threshold", "Padding",   "Refresh"};

_Static_assert(R2D_SKELETONVIEW_TRACE_PARTS == (R2D_SKELETON_TRACE_SETTINGS + 1u),
               "skeletonview_trace.c: each setting of Trace has one slider, and Refresh comes after them");

void skeletonview_trace_laid(const SkeletonviewCtx *args)
{
    SkeletonviewLaid *const laid = args->laid_out;
    const R2dSkeletonMeshShown *const mesh = &args->shown->mesh;
    const int tracing = mesh->tracing != 0u;
    const int asked = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = TRACE_WIDTH);
    const int wide = (asked < laid->viewport.width) ? asked : laid->viewport.width;
    const int high = tracing ? laid->modes[0].height : 0;
    // the tools and the options of Edit Mesh take two rows, and several meshes have none
    const int top = laid->modes[0].y + ((mesh->editing != 0u) ? (2 * high) : 0);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TRACE_PARTS; at += 1u)
    {
        // a part is one of 6, far inside an int
        laid->mesh_traces[at] = (Rect){laid->viewport.x + ((laid->viewport.width - wide) / 2), top + ((int)at * high),
                                       tracing ? wide : 0, high};
    }
}

void skeletonview_trace_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonMeshShown *const mesh = &args->shown->mesh;
    if (mesh->tracing == 0u)
    {
        return;
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TRACE_PARTS; at += 1u)
    {
        const Rect rect = args->laid->mesh_traces[at];
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = rect, .color = work->palette->surface);
        if (at == R2D_SKELETON_TRACE_REFRESH)
        {
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = rect, .text = s_trace_words[at],
                       .lit = 0ULL);
            continue;
        }
        char text[48];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, s_trace_words[at]);
        mmgr_line_put(&line, " ");
        mmgr_line_decimal(&line, mesh->trace[at], 1u);
        const SkeletonviewSlider slider = {.rect = rect,
                                           .text = text,
                                           .length = line.at,
                                           // a setting is 255 at most, and a float holds it whole
                                           .share = (float)mesh->trace[at] / (float)mesh->trace_most[at],
                                           .held = mesh->trace_held == (at + 1u)};
        skeletonview_slider_draw(work, &slider);
    }
}

unsigned int skeletonview_trace_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_MESH_TRACES) ||
        (index >= (R2D_SKELETONVIEW_MESH_TRACES + R2D_SKELETONVIEW_TRACE_PARTS)))
    {
        return WORK_PASSED;
    }
    const unsigned int at = index - R2D_SKELETONVIEW_MESH_TRACES;
    return EMBED_CALL(r2d_skeleton_mesh.traced, R2dSkeletonEditorCfg, .key = args->shown->key, .at = at,
                      .place = skeletonview_slider_share(args->laid->mesh_traces[at], args->work->x))
               ? WORK_EDITED
               : WORK_TAKEN;
}

unsigned int skeletonview_trace_dragged(const SkeletonviewCtx *args)
{
    const unsigned int held = args->shown->mesh.trace_held;
    if (held == 0u)
    {
        return WORK_PASSED;
    }
    return EMBED_CALL(r2d_skeleton_mesh.valued, R2dSkeletonEditorCfg, .key = args->shown->key,
                      .place = skeletonview_slider_share(args->laid->mesh_traces[held - 1u], args->work->x))
               ? WORK_EDITED
               : WORK_TAKEN;
}
