// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_resize.c: the pane of the image resize of Spine, in the middle of the viewport. Its title and the name
// of the mesh stand in its top row, the question under them, and then Yes and No.
//
// Yes or Enter scales the texture coordinates of the mesh, and No or Escape leaves the mesh as it is. The cursor of the
// text goes to the statement of the mesh
#include "skeletonview_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the title of the pane, its question, and the words of its buttons
static const char s_resize_title[] = "Image resize";
static const char s_resize_question[] = "Scale the texture coordinates to keep the image contents the same size?";
static const char *const s_resize_words[R2D_SKELETONVIEW_RESIZE_PARTS] = {"", "Yes", "No"};
_Static_assert((R2D_SKELETONVIEW_RESIZE_YES == 1u) && (R2D_SKELETONVIEW_RESIZE_PARTS == 3u),
               "skeletonview_resize.c: Yes and No stand after the ground of the pane");
_Static_assert(EMBED_SIZEOF(s_resize_question) <= SKELETONVIEW_WORD_BYTES, "a word of the view holds the question");

void skeletonview_resize_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const char *const name = args->shown->resize_name;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_RESIZE_PARTS; at += 1u)
    {
        laid->resize_parts[at] = (Rect){0, 0, 0, 0};
    }
    if (name == EMBED_NULL)
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const int titled = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_resize_title) +
                       EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = name);
    const int asked = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_resize_question);
    // the rows of the pane are few, and the pane is a few hundred pixels at most
    const int width = ((titled > asked) ? titled : asked) + (2 * pad);
    const int height = (3 * high) + (2 * pad) + gap;
    const Rect view = laid->viewport;
    const int left = view.x + ((view.width - width) / 2);
    const int top = view.y + ((view.height - height) / 2);
    // a viewport smaller than the pane shows its top left
    const int x = (left > view.x) ? left : view.x;
    const int y = (top > view.y) ? top : view.y;
    laid->resize_parts[0] = (Rect){x, y, width, height};
    const int side = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                .text = s_resize_words[R2D_SKELETONVIEW_RESIZE_YES]);
    const int right = x + width - pad - side;
    const int row_y = y + pad + (2 * high) + gap;
    laid->resize_parts[R2D_SKELETONVIEW_RESIZE_YES] = (Rect){right - gap - side, row_y, side, high};
    laid->resize_parts[R2D_SKELETONVIEW_RESIZE_YES + 1u] = (Rect){right, row_y, side, high};
}

int skeletonview_resize_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    // a button stands over the ground, and so the search goes from the last part to the ground
    for (unsigned int at = R2D_SKELETONVIEW_RESIZE_PARTS; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->resize_parts[at - 1u],
                       .x = work->x, .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_RESIZE + at - 1u;
            return 1;
        }
    }
    return 0;
}

// The answer `yes` on the pane of `shown`, and the cursor of the text on the statement of the mesh
static unsigned int resize_answered(const R2dSkeletonEditorShown *shown, unsigned int yes)
{
    const unsigned int line =
        EMBED_CALL(r2d_skeleton_resize.answered, R2dSkeletonEditorCfg, .key = shown->key, .at = yes);
    if (line == 0u)
    {
        return WORK_TAKEN;
    }
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = line);
    return WORK_EDITED;
}

unsigned int skeletonview_resize_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_RESIZE) || (index >= (R2D_SKELETONVIEW_RESIZE + R2D_SKELETONVIEW_RESIZE_PARTS)))
    {
        return WORK_PASSED;
    }
    const unsigned int part = index - R2D_SKELETONVIEW_RESIZE;
    return (part != 0u) ? resize_answered(args->shown, (part == R2D_SKELETONVIEW_RESIZE_YES) ? 1u : 0u) : WORK_TAKEN;
}

unsigned int skeletonview_resize_key(const SkeletonviewCtx *args)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    if (shown.resize_name == EMBED_NULL)
    {
        return WORK_PASSED;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Enter", .cap = 16ULL))
    {
        return resize_answered(&shown, 1u);
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Escape", .cap = 16ULL))
    {
        return resize_answered(&shown, 0u);
    }
    return WORK_PASSED;
}

void skeletonview_resize_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const char *const name = args->shown->resize_name;
    const Rect pane = laid->resize_parts[0];
    if ((name == EMBED_NULL) || EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = pane))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = pane);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int named = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_resize_title);
    const int high = laid->resize_parts[R2D_SKELETONVIEW_RESIZE_YES].height;
    const Rect title = {pane.x + pad, pane.y + pad, pane.width - (2 * pad), high};
    const Rect question = {title.x, title.y + high, title.width, high};
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = title, .x = title.x, .text = s_resize_title,
               .length = EMBED_SIZEOF(s_resize_title) - 1u, .color = palette->text);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = title, .x = title.x + named, .text = name,
               .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = name), .color = palette->text_2);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = question, .x = question.x,
               .text = s_resize_question, .length = EMBED_SIZEOF(s_resize_question) - 1u, .color = palette->text);
    for (unsigned int at = R2D_SKELETONVIEW_RESIZE_YES; at < R2D_SKELETONVIEW_RESIZE_PARTS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->resize_parts[at],
                   .text = s_resize_words[at], .lit = 0ULL);
    }
}
