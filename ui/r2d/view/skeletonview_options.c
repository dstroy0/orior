// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_options.c: the viewport options of Spine at the foot of the viewport, on its right. Each row has the
// word of its kind and three buttons: selection, visibility and name tags. A button that is on stands on the ground of
// the selection.
//
// The name tags draw over the bones. A press on a tag is a press on the row of the tree with its name, and thus it
// selects the item
#include "skeletonview_internal.h"

static const char *const s_options_words[R2D_SKELETON_OPTION_KINDS] = {"Bones", "Images", "Others"};
static const char *const s_options_icons[R2D_SKELETON_OPTION_COLUMNS] = {"pointer", "view", "tag"};
_Static_assert((R2D_SKELETON_OPTION_BONES == 0u) && (R2D_SKELETON_OPTION_IMAGES == 1u) &&
                   (R2D_SKELETON_OPTION_OTHERS == 2u) && (R2D_SKELETON_OPTION_NAME == 2u),
               "skeletonview_options.c: the words and the icons are in the order of the options");
_Static_assert(R2D_SKELETONVIEW_OPTION_GROUND == R2D_SKELETON_OPTION_KINDS * R2D_SKELETON_OPTION_COLUMNS,
               "skeletonview_options.c: the ground of the panel stands after its buttons");

void skeletonview_options_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    int word = 0;
    for (unsigned int kind = 0u; kind < R2D_SKELETON_OPTION_KINDS; kind += 1u)
    {
        const int own =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_options_words[kind]);
        word = (own > word) ? own : word;
    }
    // the kinds and the columns are 3 each, far inside an int
    const int width = word + ((int)R2D_SKELETON_OPTION_COLUMNS * (high + gap)) + gap;
    const int height = ((int)R2D_SKELETON_OPTION_KINDS * (high + gap)) + gap;
    const Rect view = laid->viewport;
    // a viewport with less room than the panel shows none
    const int fits = (view.width >= (width + (2 * pad))) && (view.height >= (height + (2 * pad)));
    const int x = view.x + view.width - width - pad;
    const int y = view.y + view.height - height - pad;
    laid->options[R2D_SKELETONVIEW_OPTION_GROUND] = fits ? (Rect){x, y, width, height} : (Rect){0, 0, 0, 0};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_OPTION_GROUND; at += 1u)
    {
        const int down = (int)(at / R2D_SKELETON_OPTION_COLUMNS);
        const int across = (int)(at % R2D_SKELETON_OPTION_COLUMNS);
        laid->options[at] =
            fits ? (Rect){x + word + gap + (across * (high + gap)), y + gap + (down * (high + gap)), high, high}
                 : (Rect){0, 0, 0, 0};
    }
}

// the box of the name tag `at`, with its middle on the place of the tag
static Rect options_tag_rect(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonTag *const tag = &args->shown->tags[args->at];
    const R2dSkeletonTreeRow *const row = &args->shown->tree[tag->row];
    const int gap =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_BAR) -
        (2 * gap);
    const int width =
        EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = args->work, .text = row->name + row->hidden);
    const int x = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = tag->x, .start = laid->box.x);
    const int y = EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = tag->y, .start = laid->box.y);
    return (Rect){x - (width / 2), y - (high / 2), width, high};
}

int skeletonview_options_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_OPTION_PARTS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->options[at], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_OPTIONS + at;
            return 1;
        }
    }
    // Edit Path and Edit Mesh take each press in the viewport, and a tag takes none of theirs
    const int tagged = ((shown->path_editing | shown->mesh.editing) == 0u) &&
                       !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box) &&
                       EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->viewport,
                                  .x = work->x, .y = work->y);
    // a later tag stands over an earlier one, and so the search goes from the last tag
    for (unsigned int at = tagged ? shown->tag_count : 0u; at > 0u; at -= 1u)
    {
        const Rect rect =
            options_tag_rect(&(SkeletonviewCtx){.work = work, .shown = shown, .laid = args->laid, .at = at - 1u});
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = rect, .x = work->x, .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_TAGS + shown->tags[at - 1u].row;
            return 1;
        }
    }
    return 0;
}

unsigned int skeletonview_options_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index >= R2D_SKELETONVIEW_TAGS) && (index < (R2D_SKELETONVIEW_TAGS + R2D_SKELETON_EDITOR_TREE_ROWS)))
    {
        return EMBED_CALL(skeletonview_row_press, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                          .at = index - R2D_SKELETONVIEW_TAGS);
    }
    if ((index < R2D_SKELETONVIEW_OPTIONS) || (index >= (R2D_SKELETONVIEW_OPTIONS + R2D_SKELETONVIEW_OPTION_PARTS)))
    {
        return WORK_PASSED;
    }
    // the ground of the panel is past the last option, and changes none
    EMBED_CALL(r2d_skeleton_options.turned, R2dSkeletonEditorCfg, .at = index - R2D_SKELETONVIEW_OPTIONS);
    return WORK_TAKEN;
}

void skeletonview_options_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const SkeletonviewLaid *const laid = args->laid;
    const Palette *const palette = args->work->palette;
    // a tag that the edge of the viewport cuts stays inside it
    WorkCfg inside = *args->work;
    inside.rect = laid->viewport;
    const unsigned int tags =
        EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->box) ? 0u : shown->tag_count;
    for (unsigned int at = 0u; at < tags; at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &shown->tree[shown->tags[at].row];
        const Rect rect = options_tag_rect(&(SkeletonviewCtx){.work = &inside, .shown = shown, .laid = laid, .at = at});
        const int lit = (row->selected != 0u) || (row->picked != 0u) || ((unsigned long long)row->line == args->lit);
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = &inside, .rect = rect, .color = palette->surface);
        // a lit tag is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = &inside, .rect = rect,
                   .text = row->name + row->hidden, .lit = (unsigned long long)lit);
    }
    const Rect ground = laid->options[R2D_SKELETONVIEW_OPTION_GROUND];
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = ground))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = args->work, .rect = ground);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_OPTION_GROUND; at += 1u)
    {
        const Rect rect = laid->options[at];
        if ((at % R2D_SKELETON_OPTION_COLUMNS) == 0u)
        {
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work,
                       .rect = (Rect){ground.x, rect.y, rect.x - ground.x, rect.height},
                       .text = s_options_words[at / R2D_SKELETON_OPTION_COLUMNS], .lit = 0ULL);
        }
        // an option is 1 or 0
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = args->work, .rect = rect,
                   .text = s_options_icons[at % R2D_SKELETON_OPTION_COLUMNS],
                   .lit = (unsigned long long)((shown->options >> at) & 1u));
    }
}
