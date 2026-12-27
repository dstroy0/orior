// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_split.c: the pane of Split of Spine for a bone, in the middle of the viewport. Its title stands in its
// top row. Under it stand the field and the slider of the number of bones, then Nested and Fibonacci, then OK and
// Cancel.
//
// An option is lit while it is on. OK or Enter splits the bones, and Enter takes the number of the open field first.
// Cancel or Escape closes the pane
#include "skeletonview_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the title of the pane, and the words of its options and its buttons as Spine names them
static const char s_split_title[] = "Enter the number of bones for the split:";
static const char *const s_split_words[R2D_SKELETONVIEW_SPLIT_PARTS] = {"",          "",   "",      "Nested",
                                                                        "Fibonacci", "OK", "Cancel"};
_Static_assert((R2D_SKELETONVIEW_SPLIT_FIBONACCI == (R2D_SKELETONVIEW_SPLIT_NESTED + 1u)) &&
                   (R2D_SKELETONVIEW_SPLIT_OK == (R2D_SKELETONVIEW_SPLIT_FIBONACCI + 1u)) &&
                   (R2D_SKELETONVIEW_SPLIT_PARTS == (R2D_SKELETONVIEW_SPLIT_OK + 2u)),
               "skeletonview_split.c: the options stand in their order, and OK and Cancel after them");

void skeletonview_split_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_SPLIT_PARTS; at += 1u)
    {
        laid->split_parts[at] = (Rect){0, 0, 0, 0};
    }
    if (!args->shown->split.open)
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const int inner = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_split_title);
    // the pane is one title wide and four rows high
    const int width = inner + (2 * pad);
    const int height = (4 * high) + (3 * gap) + (2 * pad);
    const Rect view = laid->viewport;
    const int left = view.x + ((view.width - width) / 2);
    const int top = view.y + ((view.height - height) / 2);
    // a viewport smaller than the pane shows its top left
    const int x = (left > view.x) ? left : view.x;
    const int y = (top > view.y) ? top : view.y;
    const int half = (inner - gap) / 2;
    const int first = x + pad;
    const int second = first + half + gap;
    const int slider_y = y + pad + high + gap;
    const int options_y = slider_y + high + gap;
    const int buttons_y = options_y + high + gap;
    laid->split_parts[0] = (Rect){x, y, width, height};
    // the line of the slider stands at the right half of its row, and the field at the left half
    laid->split_parts[R2D_SKELETONVIEW_SPLIT_SLIDER] = (Rect){first, slider_y, inner, high};
    laid->split_parts[R2D_SKELETONVIEW_SPLIT_FIELD] = (Rect){first, slider_y, half, high};
    laid->split_parts[R2D_SKELETONVIEW_SPLIT_NESTED] = (Rect){first, options_y, half, high};
    laid->split_parts[R2D_SKELETONVIEW_SPLIT_FIBONACCI] = (Rect){second, options_y, half, high};
    laid->split_parts[R2D_SKELETONVIEW_SPLIT_OK] = (Rect){first, buttons_y, half, high};
    laid->split_parts[R2D_SKELETONVIEW_SPLIT_OK + 1u] = (Rect){second, buttons_y, half, high};
}

int skeletonview_split_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    // a part of the pane stands over its ground, and so the search goes from the last part to the ground
    for (unsigned int at = R2D_SKELETONVIEW_SPLIT_PARTS; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->split_parts[at - 1u],
                       .x = work->x, .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_SPLIT + at - 1u;
            return 1;
        }
    }
    return 0;
}

// OK on the pane of the view `key`: the bones split, and the cursor of the text on the statement of the bone on show
static unsigned int split_taken(const char *key)
{
    const unsigned int line = EMBED_CALL(r2d_skeleton_split.put, R2dSkeletonEditorCfg, .key = key);
    if (line == 0u)
    {
        return WORK_TAKEN;
    }
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = key, .line = line);
    return WORK_EDITED;
}

// the number of bones at the place of the pointer on the slider
static void split_slid(const SkeletonviewCtx *args)
{
    EMBED_CALL(r2d_skeleton_split.slid, R2dSkeletonEditorCfg,
               .place =
                   skeletonview_slider_share(args->laid->split_parts[R2D_SKELETONVIEW_SPLIT_SLIDER], args->work->x));
}

unsigned int skeletonview_split_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_SPLIT) || (index >= (R2D_SKELETONVIEW_SPLIT + R2D_SKELETONVIEW_SPLIT_PARTS)))
    {
        return WORK_PASSED;
    }
    const unsigned int part = index - R2D_SKELETONVIEW_SPLIT;
    switch (part)
    {
    case R2D_SKELETONVIEW_SPLIT_SLIDER:
        split_slid(args);
        break;
    case R2D_SKELETONVIEW_SPLIT_FIELD:
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_SPLIT);
        break;
    case R2D_SKELETONVIEW_SPLIT_NESTED:
    case R2D_SKELETONVIEW_SPLIT_FIBONACCI:
        EMBED_CALL(r2d_skeleton_split.turned, R2dSkeletonEditorCfg,
                   .at = (part == R2D_SKELETONVIEW_SPLIT_NESTED) ? REDDO2D_SPLIT_NESTED : REDDO2D_SPLIT_FIBONACCI);
        break;
    case R2D_SKELETONVIEW_SPLIT_OK:
        return split_taken(args->shown->key);
    case R2D_SKELETONVIEW_SPLIT_OK + 1u:
        EMBED_CALL(r2d_skeleton_split.closed, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        break;
    default:
        // the ground takes the press and does nothing
        break;
    }
    return WORK_TAKEN;
}

unsigned int skeletonview_split_moved(const SkeletonviewCtx *args)
{
    if (!EMBED_CALL(r2d_skeleton_split.held, R2dSkeletonEditorCfg, .key = EMBED_NULL))
    {
        return WORK_PASSED;
    }
    split_slid(args);
    return WORK_TAKEN;
}

unsigned int skeletonview_split_key(const SkeletonviewCtx *args)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    // the open field of another part takes its keys first
    if (!shown.split.open || (shown.field_open && (shown.field != R2D_SKELETON_FIELD_SPLIT)))
    {
        return WORK_PASSED;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Enter", .cap = 16ULL))
    {
        (void)EMBED_CALL(r2d_skeleton_field.key, R2dSkeletonEditorCfg, .name = args->work->name);
        return split_taken(shown.key);
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Escape", .cap = 16ULL))
    {
        EMBED_CALL(r2d_skeleton_field.closed, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        EMBED_CALL(r2d_skeleton_split.closed, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    return WORK_PASSED;
}

void skeletonview_split_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const Rect pane = laid->split_parts[0];
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = pane))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = pane);
    const Rect slider = laid->split_parts[R2D_SKELETONVIEW_SPLIT_SLIDER];
    const int pad = slider.x - pane.x;
    const Rect title = {slider.x, pane.y + pad, slider.width, slider.height};
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = title, .x = title.x, .text = s_split_title,
               .length = EMBED_SIZEOF(s_split_title) - 1u, .color = work->palette->text);
    skeletonview_slider_draw(
        work, &(SkeletonviewSlider){
                  .rect = slider, .text = "", .length = 0u, .share = shown->split.share, .held = shown->split.held});
    const int open = shown->field_open && (shown->field == R2D_SKELETON_FIELD_SPLIT);
    const char *const text = open ? shown->field_text : shown->split.text;
    const unsigned long long length =
        open ? (unsigned long long)shown->field_length
             : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_BYTES);
    // an open field is 1 or 0
    EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .shown = shown,
               .rect = laid->split_parts[R2D_SKELETONVIEW_SPLIT_FIELD], .text = text, .length = length,
               .lit = (unsigned long long)open);
    const unsigned int on[R2D_SKELETONVIEW_SPLIT_PARTS] = {
        [R2D_SKELETONVIEW_SPLIT_NESTED] = shown->split.options & REDDO2D_SPLIT_NESTED,
        [R2D_SKELETONVIEW_SPLIT_FIBONACCI] = shown->split.options & REDDO2D_SPLIT_FIBONACCI};
    for (unsigned int at = R2D_SKELETONVIEW_SPLIT_NESTED; at < R2D_SKELETONVIEW_SPLIT_PARTS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->split_parts[at],
                   .text = s_split_words[at], .lit = (on[at] != 0u) ? 1ULL : 0ULL);
    }
}
