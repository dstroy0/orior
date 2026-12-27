// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_ghosts.c: the floating `Ghosting` pane of the skeleton view (skeletonview_panes.c), as the `Ghosting`
// view of Spine, and the ghosts in the viewport. The pane has the sections Frames, Keys and Motion Vectors. A press on
// the name of a section folds it.
//
// The first row of a section has its checks. Then come its two colors and its two selects, and then its sliders. The
// options stand under the sections: Anchor, On top and Loop, the buttons of the bones, and the two offsets.
//
// A press on a color opens the picker, and a press on a select opens its list (skeletonview_bone_pane.c)
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"

// the width of the pane at the scale 1, and the rows of an open section
#define GHOSTS_WIDTH 320
#define GHOSTS_SECTION_ROWS (2 + (int)R2D_SKELETON_GHOST_SECTION_SLIDERS)
// the row of the options and one for each offset
#define GHOSTS_OPTION_ROWS 3
// a row has this many equal shares: the name of a section takes the first ones, and each check the rest
#define GHOSTS_SHARES 20

// the words of the pane, as Spine names them
static const char *const s_ghosts_sections[R2D_SKELETON_GHOST_SECTIONS] = {"Frames", "Keys", "Motion Vectors"};
static const char *const s_ghosts_checks[R2D_SKELETON_GHOST_CHECKS] = {"Before", "After", "Current"};
static const char *const s_ghosts_sliders[R2D_SKELETON_GHOST_SLIDERS] = {
    "Before frames", "After frames", "Frame step", "Before frames", "After frames", "Key frame step",
    "Before frames", "After frames", "Threshold",  "X offset",      "Y offset"};
static const char *const s_ghosts_options[R2D_SKELETON_GHOST_OPTIONS] = {"Anchor", "On top", "Loop"};
// the ways of the select of the images, and then those of the select of the outline
static const char *const s_ghosts_ways[2][R2D_SKELETON_GHOST_WAYS] = {{"None", "Images", "Solid"},
                                                                      {"None", "Silhouette", "Xray"}};

const char *skeletonview_ghosts_way(unsigned int look, unsigned int way)
{
    return s_ghosts_ways[look % 2u][way % R2D_SKELETON_GHOST_WAYS];
}

// the part of the row `row` from its share `from` on, `shares` shares wide
static Rect ghosts_part(Rect row, int from, int shares)
{
    const int left = (row.width * from) / GHOSTS_SHARES;
    const int right = (row.width * (from + shares)) / GHOSTS_SHARES;
    return (Rect){row.x + left, row.y, right - left, row.height};
}

// the open section `section` laid from the row `row` on, under its name
static void ghosts_section_laid(Rect *parts, unsigned int section, Rect row, int gap)
{
    const unsigned int checks = (section == R2D_SKELETON_GHOST_FRAMES) ? R2D_SKELETON_GHOST_CHECKS : 2u;
    // the numbers of the parts of a row are small, far inside an int
    for (unsigned int at = 0u; at < checks; at += 1u)
    {
        parts[R2D_SKELETONVIEW_GHOST_CHECK + (R2D_SKELETON_GHOST_CHECKS * section) + at] =
            ghosts_part(row, 8 + (4 * (int)at), 4);
    }
    row.y += row.height;
    const Rect tight = {row.x, row.y + (gap / 2), row.width, row.height - gap};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        Rect color = ghosts_part(tight, 4 * (int)side, 4);
        color.width -= gap;
        parts[R2D_SKELETONVIEW_GHOST_COLOR + (2u * section) + side] = color;
        if (section != R2D_SKELETON_GHOST_MOTION)
        {
            parts[R2D_SKELETONVIEW_GHOST_LOOK + (2u * section) + side] = ghosts_part(row, 8 + (6 * (int)side), 6);
        }
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_GHOST_SECTION_SLIDERS; at += 1u)
    {
        row.y += row.height;
        parts[R2D_SKELETONVIEW_GHOST_SLIDER + (R2D_SKELETON_GHOST_SECTION_SLIDERS * section) + at] = row;
    }
}

void skeletonview_ghosts_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int folded = args->shown->ghosts.folded;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_GHOSTING];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GHOSTS_WIDTH);
    const int high = bar - (2 * gap);
    int rows = GHOSTS_OPTION_ROWS;
    for (unsigned int section = 0u; section < R2D_SKELETON_GHOST_SECTIONS; section += 1u)
    {
        rows += (((folded >> section) & 1u) != 0u) ? 1 : GHOSTS_SECTION_ROWS;
    }
    // a gap parts each section from the next
    const int apart = (int)R2D_SKELETON_GHOST_SECTIONS * gap;
    const Rect content = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                    .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_GHOSTING,
                                    .rect = {0, 0, width, (rows * high) + apart});
    Rect row = {content.x, content.y, content.width, high};
    for (unsigned int section = 0u; section < R2D_SKELETON_GHOST_SECTIONS; section += 1u)
    {
        const int open = ((folded >> section) & 1u) == 0u;
        parts[R2D_SKELETONVIEW_GHOST_SECTION + section] = ghosts_part(row, 0, 8);
        if (open)
        {
            ghosts_section_laid(parts, section, row, gap);
        }
        row.y += ((open ? GHOSTS_SECTION_ROWS : 1) * high) + gap;
    }
    // the options are a few, far inside an int
    for (unsigned int at = 0u; at < R2D_SKELETON_GHOST_OPTIONS; at += 1u)
    {
        parts[R2D_SKELETONVIEW_GHOST_OPTION + at] = ghosts_part(row, 5 * (int)at, 5);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_GHOST_BUTTONS; at += 1u)
    {
        const int from = ((int)R2D_SKELETON_GHOST_BUTTONS - (int)at) * high;
        parts[R2D_SKELETONVIEW_GHOST_BUTTON + at] = (Rect){row.x + row.width - from, row.y, high, high};
    }
    for (unsigned int at = R2D_SKELETON_GHOST_OFFSETS; at < R2D_SKELETON_GHOST_SLIDERS; at += 1u)
    {
        row.y += high;
        parts[R2D_SKELETONVIEW_GHOST_SLIDER + at] = row;
    }
}

// the slider `at` put at the place of the pointer
static void ghosts_slid(const SkeletonviewCtx *args)
{
    const Rect rect = args->laid->panes[R2D_SKELETON_PANE_GHOSTING][R2D_SKELETONVIEW_GHOST_SLIDER + args->at];
    EMBED_CALL(r2d_skeleton_ghosts.slid, R2dSkeletonEditorCfg, .at = args->at,
               .place = skeletonview_slider_share(rect, args->work->x));
}

unsigned int skeletonview_ghosts_press(const SkeletonviewCtx *args)
{
    const unsigned int at = args->at;
    if (at >= R2D_SKELETONVIEW_GHOST_BUTTON)
    {
        EMBED_CALL(r2d_skeleton_ghosts.buttoned, R2dSkeletonEditorCfg, .at = at - R2D_SKELETONVIEW_GHOST_BUTTON);
    }
    else if (at >= R2D_SKELETONVIEW_GHOST_OPTION)
    {
        EMBED_CALL(r2d_skeleton_ghosts.optioned, R2dSkeletonEditorCfg, .at = at - R2D_SKELETONVIEW_GHOST_OPTION);
    }
    else if (at >= R2D_SKELETONVIEW_GHOST_SLIDER)
    {
        EMBED_CALL(ghosts_slid, SkeletonviewCtx, .work = args->work, .laid = args->laid,
                   .at = at - R2D_SKELETONVIEW_GHOST_SLIDER);
    }
    else if (at >= R2D_SKELETONVIEW_GHOST_COLOR)
    {
        // the selects follow the colors, and so do their panes
        EMBED_CALL(r2d_skeleton_bone_color.opened, R2dSkeletonEditorCfg,
                   .at = R2D_SKELETON_BONE_PANE_GHOST_COLOR + (at - R2D_SKELETONVIEW_GHOST_COLOR));
    }
    else if (at >= R2D_SKELETONVIEW_GHOST_CHECK)
    {
        const unsigned int check = at - R2D_SKELETONVIEW_GHOST_CHECK;
        EMBED_CALL(r2d_skeleton_ghosts.checked, R2dSkeletonEditorCfg, .to = check / R2D_SKELETON_GHOST_CHECKS,
                   .at = check % R2D_SKELETON_GHOST_CHECKS);
    }
    else
    {
        EMBED_CALL(r2d_skeleton_ghosts.folded, R2dSkeletonEditorCfg, .to = at - R2D_SKELETONVIEW_GHOST_SECTION);
    }
    return WORK_TAKEN;
}

int skeletonview_ghosts_dragged(const SkeletonviewCtx *args)
{
    const unsigned int slider = args->shown->ghosts.slider;
    if ((slider == 0u) || (slider > R2D_SKELETON_GHOST_SLIDERS))
    {
        return 0;
    }
    EMBED_CALL(ghosts_slid, SkeletonviewCtx, .work = args->work, .laid = args->laid, .at = slider - 1u);
    return 1;
}

// the color `at`: its left half over the squares of a clear ground, and its right half with no alpha
static void ghosts_color_draw(const SkeletonviewCtx *args)
{
    const Rect rect = args->laid->panes[R2D_SKELETON_PANE_GHOSTING][R2D_SKELETONVIEW_GHOST_COLOR + args->at];
    const unsigned int color = args->shown->ghosts.colors[args->at];
    const int half = rect.width / 2;
    if (rect.width <= 0)
    {
        return;
    }
    EMBED_CALL(skeletonview_clear_draw, SkeletonviewCtx, .work = args->work,
               .rect = (Rect){rect.x, rect.y, half, rect.height}, .color = color >> 8u, .at = color & 0xffu);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = args->work,
               .rect = (Rect){rect.x + half, rect.y, rect.width - half, rect.height},
               .color = 0xff000000u | (color >> 8u));
}

static void ghosts_slider_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonGhostsShown *const ghosts = &args->shown->ghosts;
    const float number = ghosts->sliders[args->at];
    const int offsets = args->at >= R2D_SKELETON_GHOST_OFFSETS;
    char text[48];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, s_ghosts_sliders[args->at]);
    mmgr_line_put(&line, " ");
    const embed_word word = line.at;
    // two places after the point hold a typed number, and 0.0 takes the sign off a 0
    mmgr_line_general(&line, ((double)arith_round_f32(100.0f * number) / 100.0) + 0.0, 15u, 0u, EMBED_FALSE);
    // the middle of the slider of an offset is 0
    const float share = offsets ? (0.5f + (number / (2.0f * R2D_SKELETON_GHOST_OFFSET_MOST)))
                                : (number / R2D_SKELETON_GHOST_FRAMES_MOST);
    const SkeletonviewSlider slider = {
        .rect = args->laid->panes[R2D_SKELETON_PANE_GHOSTING][R2D_SKELETONVIEW_GHOST_SLIDER + args->at],
        .text = text,
        .length = line.at,
        .share = share,
        .held = ghosts->slider == (args->at + 1u),
        .shown = args->shown,
        .word = word,
        .field = R2D_SKELETON_SLIDER(R2D_SKELETON_PANE_GHOSTING, args->at)};
    skeletonview_slider_draw(args->work, &slider);
}

void skeletonview_ghosts_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_GHOSTING];
    const R2dSkeletonGhostsShown *const ghosts = &args->shown->ghosts;
    const unsigned int opened = args->shown->picker.pane;
    for (unsigned int section = 0u; section < R2D_SKELETON_GHOST_SECTIONS; section += 1u)
    {
        const Rect name = parts[R2D_SKELETONVIEW_GHOST_SECTION + section];
        const int folded = ((ghosts->folded >> section) & 1u) != 0u;
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                   .rect = (Rect){name.x, name.y, name.height, name.height}, .text = folded ? "chevron" : "down",
                   .lit = 0ULL);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = name, .x = name.x + name.height,
                   .text = s_ghosts_sections[section],
                   .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = s_ghosts_sections[section]),
                   .color = work->palette->text);
        for (unsigned int at = 0u; at < R2D_SKELETON_GHOST_CHECKS; at += 1u)
        {
            const Rect check = parts[R2D_SKELETONVIEW_GHOST_CHECK + (R2D_SKELETON_GHOST_CHECKS * section) + at];
            if (check.width > 0)
            {
                EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = check,
                           .text = s_ghosts_checks[at],
                           .lit = (unsigned long long)((ghosts->checks[section] >> at) & 1u));
            }
        }
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_GHOST_COLORS; at += 1u)
    {
        EMBED_CALL(ghosts_color_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = args->laid,
                   .at = at);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_GHOST_LOOKS; at += 1u)
    {
        const Rect look = parts[R2D_SKELETONVIEW_GHOST_LOOK + at];
        if (look.width > 0)
        {
            // the pane of a select is open or not, and so 1 or 0
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = look,
                       .text = skeletonview_ghosts_way(at, ghosts->looks[at]),
                       .lit = (unsigned long long)(opened == (R2D_SKELETON_BONE_PANE_GHOST_LOOK + at)));
        }
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_GHOST_SLIDERS; at += 1u)
    {
        EMBED_CALL(ghosts_slider_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = args->laid,
                   .at = at);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_GHOST_OPTIONS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_GHOST_OPTION + at], .text = s_ghosts_options[at],
                   .lit = (unsigned long long)((ghosts->options >> at) & 1u));
    }
    const int locked = ((ghosts->buttons >> R2D_SKELETON_GHOST_LOCK) & 1u) != 0u;
    const char *const icons[R2D_SKELETON_GHOST_BUTTONS] = {"bone_bone", locked ? "lock" : "unlock", "refresh"};
    for (unsigned int at = 0u; at < R2D_SKELETON_GHOST_BUTTONS; at += 1u)
    {
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_GHOST_BUTTON + at], .text = icons[at],
                   .lit = (unsigned long long)((ghosts->buttons >> at) & 1u));
    }
}

void skeletonview_ghosts_layer_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonGhostsShown *const ghosts = &args->shown->ghosts;
    const unsigned int top = (ghosts->options >> R2D_SKELETON_GHOST_TOP) & 1u;
    if (top != args->at)
    {
        return;
    }
    const R2dSheetFrame *const layer = &ghosts->layer;
    if ((layer->width != 0u) && (layer->height != 0u))
    {
        // the offsets and the sides of the layer are a few thousand pixels, far inside a float
        const Rect place = {
            EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)layer->offset_x,
                       .start = laid->box.x),
            EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)layer->offset_y,
                       .start = laid->box.y),
            EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)layer->width, .start = 0),
            EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)layer->height, .start = 0)};
        if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = place))
        {
            skeletonview_image_draw((WindowImageCfg){.raster = work->raster,
                                                     .place = place,
                                                     .clip = laid->viewport,
                                                     .source = {layer->page, 0u, 0u, layer->width, layer->height},
                                                     .row = r2d_skeleton_editor_row});
        }
    }
    for (unsigned int at = 0u; at < ghosts->line_count; at += 1u)
    {
        const R2dSkeletonGhostLine *const line = &ghosts->lines[at];
        skeletonview_frame_line(args, line->ends[0], line->ends[1], line->ends[2], line->ends[3], line->color);
    }
}
