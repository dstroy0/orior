// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_paths.c: Edit Path of Spine in the skeleton view. While it is on, New, Create and Delete float at the
// top of the viewport, and the tool is lit. A press on one picks it, and a right press in the viewport changes the
// tool.
//
// A press in the viewport goes to the tool. A press that finds no vertex and no curve begins a box. At the release,
// the vertices of the path in the box become the selection, and with Ctrl they join it
#include "skeletonview_internal.h"

#include "../../../includes/window/input_event.h"

// the tools of Edit Path, as Spine names them, in the order of R2D_SKELETON_PATH_*
static const char *const s_path_tool_words[R2D_SKELETONVIEW_PATH_TOOL_WORDS] = {"New", "Create", "Delete"};
_Static_assert(R2D_SKELETONVIEW_PATH_TOOL_WORDS == R2D_SKELETON_PATH_TOOLS,
               "skeletonview_paths.c: each tool of Edit Path has one word");

void skeletonview_paths_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int editing = args->shown->path_editing != 0u;
    int widths[R2D_SKELETONVIEW_PATH_TOOL_WORDS];
    int whole = 0;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PATH_TOOL_WORDS; at += 1u)
    {
        widths[at] =
            editing ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_path_tool_words[at])
                    : 0;
        whole += widths[at];
    }
    EMBED_CALL(skeletonview_mesh_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    int x = laid->viewport.x + ((laid->viewport.width - whole) / 2);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PATH_TOOL_WORDS; at += 1u)
    {
        laid->path_tools[at] = (Rect){x, laid->modes[0].y, widths[at], editing ? laid->modes[0].height : 0};
        x += widths[at];
    }
}

void skeletonview_paths_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    skeletonview_mesh_draw(args);
    if (args->shown->path_editing == 0u)
    {
        return;
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PATH_TOOL_WORDS; at += 1u)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = args->laid->path_tools[at],
                   .color = work->palette->surface);
        // a pick is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = args->laid->path_tools[at],
                   .text = s_path_tool_words[at], .lit = (unsigned long long)(at == args->shown->path_tool));
    }
}

unsigned int skeletonview_paths_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_PATH_TOOLS) ||
        (index >= (R2D_SKELETONVIEW_PATH_TOOLS + R2D_SKELETONVIEW_PATH_TOOL_WORDS)))
    {
        return skeletonview_mesh_press(args);
    }
    EMBED_CALL(r2d_skeleton_paths.picked, R2dSkeletonEditorCfg, .key = args->shown->key,
               .at = index - R2D_SKELETONVIEW_PATH_TOOLS);
    return WORK_TAKEN;
}

unsigned int skeletonview_paths_viewport_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    if (args->shown->mesh.editing != 0u)
    {
        return skeletonview_mesh_viewport_press(args);
    }
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        return WORK_TAKEN;
    }
    const SkeletonviewPlace place = EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = work, .laid = args->laid);
    const int adds = (work->mods & MOD_CONTROL) != 0u;
    const unsigned int answer =
        EMBED_CALL(r2d_skeleton_paths.pressed, R2dSkeletonEditorCfg, .key = args->shown->key, .x = place.x,
                   .y = place.y, .grip = place.grip, .adds = adds, .at = work->clicks);
    if (answer == R2D_SKELETON_PATH_EDITED)
    {
        return WORK_EDITED;
    }
    if (answer == R2D_SKELETON_PATH_PASSED)
    {
        EMBED_CALL(r2d_skeleton_bones.boxed, R2dSkeletonEditorCfg, .x = place.x, .y = place.y, .adds = adds);
    }
    return WORK_TAKEN;
}
