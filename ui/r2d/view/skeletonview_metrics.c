// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_metrics.c: the floating Metrics pane of the skeleton view (skeletonview_panes.c), as the Metrics view of
// Spine. Its columns are Skeletons, Attachments and Animation, and the last one shows in animate mode alone.
//
// With an attachment as the selection, some rows show two numbers. The first one is for the selected attachments, and
// the second one for all of them
#include "skeletonview_internal.h"

// the width of a column at the scale 1, and the rows of the longest one under its name
#define METRICS_COLUMN 200
#define METRICS_COLUMNS 3u
#define METRICS_ROWS 8
// the bytes of the two numbers of a row
#define METRICS_BYTES 48u

// the names of the columns, the first metric of each, and the end of the last
static const char *const s_metrics_columns[METRICS_COLUMNS] = {"Skeletons", "Attachments", "Animation"};
static const unsigned int s_metrics_first[METRICS_COLUMNS + 1u] = {REDDO2D_METRICS_BONES, REDDO2D_METRICS_TOTAL,
                                                                   REDDO2D_METRICS_TIMELINES, REDDO2D_METRICS_COUNT};
// the words of the metrics, as Spine names them
static const char *const s_metrics_words[REDDO2D_METRICS_COUNT] = {
    [REDDO2D_METRICS_BONES] = "Bones",
    [REDDO2D_METRICS_BONE_TRANSFORMS] = "Bone transforms",
    [REDDO2D_METRICS_CONSTRAINTS] = "Constraints",
    [REDDO2D_METRICS_SLOTS] = "Slots",
    [REDDO2D_METRICS_TOTAL] = "Total",
    [REDDO2D_METRICS_VISIBLE] = "Visible",
    [REDDO2D_METRICS_VERTICES] = "Vertices",
    [REDDO2D_METRICS_VERTEX_TRANSFORMS] = "Vertex transforms",
    [REDDO2D_METRICS_TRIANGLES] = "Triangles",
    [REDDO2D_METRICS_AREA] = "Area (sq px)",
    [REDDO2D_METRICS_CLIPPING_POLYGONS] = "Clipping polygons",
    [REDDO2D_METRICS_CLIPPED_TRIANGLES] = "Clipped triangles",
    [REDDO2D_METRICS_TIMELINES] = "Timelines",
    [REDDO2D_METRICS_KEYS] = "Keys",
    [REDDO2D_METRICS_BEZIERS] = "Bezier curves",
    [REDDO2D_METRICS_DEFORM_VERTICES] = "Deform vertices"};

// the columns on show: Animation shows in animate mode alone
static unsigned int metrics_columns(const R2dSkeletonEditorShown *shown)
{
    return (shown->mode == R2D_SKELETON_EDITOR_ANIMATE) ? METRICS_COLUMNS : (METRICS_COLUMNS - 1u);
}

void skeletonview_metrics_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int column = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = METRICS_COLUMN);
    const int high = bar - (2 * gap);
    // the columns are a few, far inside an int. Three pads stand between two of them, and one at each side
    const int columns = (int)metrics_columns(args->shown);
    (void)EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                     .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_METRICS,
                     .rect = {0, 0, (columns * (column + (3 * pad))) - pad, (METRICS_ROWS + 1) * high});
}

unsigned int skeletonview_metrics_press(const SkeletonviewCtx *args)
{
    (void)args;
    return WORK_TAKEN;
}

// The number `number` put on `line` with a comma before each three digits from the right
static void metrics_number_put(VerbaLinea *line, unsigned int number)
{
    // an unsigned int has four groups of three digits at most
    static const unsigned int s_groups[4] = {1000000000u, 1000000u, 1000u, 1u};
    int begun = 0;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const unsigned int group = (number / s_groups[at]) % 1000u;
        const int shows = begun || (group != 0u) || (at == 3u);
        if (shows)
        {
            mmgr_line_put(line, begun ? "," : "");
            mmgr_line_decimal(line, group, begun ? 3u : 1u);
        }
        begun = begun || shows;
    }
}

// the row of the metric `at` in `rect`: its word at the left, and its number at the right
static void metrics_row_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonMetricsShown *const metrics = &args->shown->metrics;
    const int both = metrics->picks && (args->at >= REDDO2D_METRICS_VISIBLE) && (args->at <= REDDO2D_METRICS_AREA);
    char text[METRICS_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    if (both)
    {
        metrics_number_put(&line, metrics->picked[args->at]);
        mmgr_line_put(&line, " / ");
    }
    metrics_number_put(&line, metrics->counts[args->at]);
    (void)mmgr_line_finish(&line);
    const Rect rect = args->rect;
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = rect.x,
               .text = s_metrics_words[args->at],
               .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = s_metrics_words[args->at]),
               .color = work->palette->text_2);
    // the width of a word has a pad at each side
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int width = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = text) - (2 * pad);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = rect.x + rect.width - width,
               .text = text, .length = line.at, .color = work->palette->text);
}

void skeletonview_metrics_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_METRICS];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const int top = parts[1].y + parts[1].height + gap;
    // the columns share the width of the pane, and a narrow view makes each of them narrow
    const unsigned int columns = metrics_columns(args->shown);
    const int across = (parts[0].width + pad) / (int)columns;
    for (unsigned int column = 0u; column < columns; column += 1u)
    {
        // a column and a row are one of a few, far inside an int
        Rect row = {parts[0].x + pad + ((int)column * across), top, across - (3 * pad), high};
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = row, .x = row.x,
                   .text = s_metrics_columns[column],
                   .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = s_metrics_columns[column]),
                   .color = work->palette->link);
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){row.x, row.y + row.height - 1, row.width, 1}, .color = work->palette->line);
        for (unsigned int at = s_metrics_first[column]; at < s_metrics_first[column + 1u]; at += 1u)
        {
            row.y += high;
            EMBED_CALL(metrics_row_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .rect = row, .at = at);
        }
    }
}
