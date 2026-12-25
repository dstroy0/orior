// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_pack.c: the floating Pack Settings pane of the skeleton view (skeletonview_panes.c). It has the settings
// of the texture packer in two columns, then Defaults, Load and Save. Those of Export and those of the Texture Packer
// share this pane, and it shows those of the pane that opened it
#include "skeletonview_internal.h"

#include "../skeleton/skeleton_export.h"

// the widths in pixels of the page: the pane, the name of a setting, and a button
#define PACK_WIDTH 640
#define PACK_LABEL 120
#define PACK_BUTTON 84
#define PACK_COLUMNS 2u

static const char *const s_pack_buttons[R2D_SKELETONVIEW_PACK_BUTTONS] = {"Defaults", "Load", "Save"};

// the rows of the settings on show into `rows`, and their count
static unsigned int pack_rows(const SkeletonviewCtx *args, unsigned int *rows)
{
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    // the Texture Packer has the rows of the packer and its own
    return EMBED_CALL(r2d_skeleton_export.rows, R2dSkeletonExportCfg, .settings_read = exporter->packer,
                      .packer = (exporter->packs != 0u) ? 2 : 1, .rows_out = rows);
}

void skeletonview_pack_turned(const SkeletonviewCtx *args)
{
    const int open = args->shown->panes.pane[R2D_SKELETON_PANE_PACK].open;
    const int own = args->shown->exporter.packs == args->at;
    EMBED_CALL(r2d_skeleton_exporter.packing, R2dSkeletonExporterCfg, .at = args->at);
    if (open && !own)
    {
        EMBED_CALL(r2d_skeleton_panes.raised, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PACK);
        return;
    }
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PACK);
}

void skeletonview_pack_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_PACK];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PACK_WIDTH);
    const int button = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PACK_BUTTON);
    const int step = bar - gap;
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = pack_rows(args, rows);
    // the settings are a few dozen, and a row and a column are one of a few, far inside an int
    const unsigned int most = (count + PACK_COLUMNS - 1u) / PACK_COLUMNS;
    const int height = (int)most * step;
    const Rect content = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                    .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_PACK,
                                    .rect = {0, 0, width, height + (2 * step)});
    const int column = content.width / (int)PACK_COLUMNS;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        parts[R2D_SKELETONVIEW_PACK_ROW + at] = (Rect){content.x + ((int)(at / most) * column),
                                                       content.y + ((int)(at % most) * step), column - gap, step - gap};
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PACK_BUTTONS; at += 1u)
    {
        parts[R2D_SKELETONVIEW_PACK_DEFAULTS + at] =
            (Rect){content.x + ((int)at * (button + gap)), content.y + height, button, step - gap};
    }
}

unsigned int skeletonview_pack_press(const SkeletonviewCtx *args)
{
    if (args->at == R2D_SKELETONVIEW_PACK_DEFAULTS)
    {
        EMBED_CALL(r2d_skeleton_exporter.defaulted, R2dSkeletonExporterCfg, .at = R2D_SKELETON_EXPORT_SHOWN);
        return WORK_TAKEN;
    }
    if (args->at > R2D_SKELETONVIEW_PACK_DEFAULTS)
    {
        const int loads = args->at == (R2D_SKELETONVIEW_PACK_DEFAULTS + 1u);
        (void)EMBED_CALL(r2d_skeleton_exporter.asked, R2dSkeletonExporterCfg,
                         .at = loads ? R2D_SKELETON_EXPORTER_PACK_LOAD : R2D_SKELETON_EXPORTER_PACK_SAVE);
        return WORK_TAKEN;
    }
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int at = args->at - R2D_SKELETONVIEW_PACK_ROW;
    if (at < pack_rows(args, rows))
    {
        EMBED_CALL(skeletonview_setting_press, SkeletonviewCtx, .shown = args->shown, .at = rows[at]);
    }
    return WORK_TAKEN;
}

// the setting `row` in `rect`: its name, and its value beside it. A check has its name alone
static void pack_row_draw(const SkeletonviewCtx *args, Rect rect, unsigned int row)
{
    const int across = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = PACK_LABEL);
    const int checks =
        EMBED_CALL(r2d_skeleton_export.form, R2dSkeletonExportCfg, .at = row) == R2D_SKELETON_EXPORT_CHECK;
    if (!checks)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work,
                   .rect = {rect.x, rect.y, across, rect.height},
                   .text = EMBED_CALL(r2d_skeleton_export.label, R2dSkeletonExportCfg, .at = row), .lit = 0ULL);
    }
    EMBED_CALL(skeletonview_setting_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown,
               .rect = checks ? rect : (Rect){rect.x + across, rect.y, rect.width - across, rect.height}, .at = row);
}

void skeletonview_pack_draw(const SkeletonviewCtx *args)
{
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_PACK];
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = pack_rows(args, rows);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        pack_row_draw(args, parts[R2D_SKELETONVIEW_PACK_ROW + at], rows[at]);
    }
    static const unsigned int s_tasks[R2D_SKELETONVIEW_PACK_BUTTONS] = {
        R2D_SKELETON_EXPORTER_NONE, R2D_SKELETON_EXPORTER_PACK_LOAD, R2D_SKELETON_EXPORTER_PACK_SAVE};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PACK_BUTTONS; at += 1u)
    {
        const int runs = (at != 0u) && (args->shown->exporter.task == s_tasks[at]);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work,
                   .rect = parts[R2D_SKELETONVIEW_PACK_DEFAULTS + at], .text = s_pack_buttons[at],
                   .lit = runs ? 1ULL : 0ULL);
    }
    const Rect first = parts[R2D_SKELETONVIEW_PACK_DEFAULTS];
    const Rect ground = parts[0];
    EMBED_CALL(skeletonview_refusal_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown,
               .rect = (Rect){first.x, first.y, ground.x + ground.width - first.x, first.height},
               .at = R2D_SKELETON_EXPORTER_SETTINGS);
}
