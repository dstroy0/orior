// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_export_names.c: the list of the animations or of the skins in the Export pane (skeletonview_export.c),
// as the boxes of Spine have it. The list stands under the open field Animation or Skin. It shows the entries of the
// Animations pane or of the Skins pane. A press on a name puts it into the field, and the wheel over the list scrolls
// it.
//
// A first press on Single takes the name of the active animation or of the active skin
#include "skeletonview_internal.h"

#include "../skeleton/skeleton_export.h"

// the list of the row `row` of the settings, R2D_SKELETON_LIST_*, and REDDO2D_NONE for a row with no list
static unsigned int names_list(unsigned int row)
{
    R2dSkeletonExportPlace place = {0};
    EMBED_CALL(r2d_skeleton_export.placed, R2dSkeletonExportCfg, .at = row, .place_out = &place);
    return (place.names == R2D_SKELETON_EXPORT_ANIMATIONS) ? R2D_SKELETON_LIST_ANIMATION_NAMES
           : (place.names == R2D_SKELETON_EXPORT_SKINS)    ? R2D_SKELETON_LIST_SKIN_NAMES
                                                           : REDDO2D_NONE;
}

// the row of the settings whose field is open and has a list, REDDO2D_NONE for none
static unsigned int names_open(const R2dSkeletonEditorShown *shown)
{
    const int exported = shown->field_open && (shown->field >= R2D_SKELETON_FIELD_EXPORT) &&
                         (shown->field < (R2D_SKELETON_FIELD_EXPORT + R2D_SKELETON_EXPORT_SHOWN));
    const unsigned int row = exported ? (shown->field - R2D_SKELETON_FIELD_EXPORT) : 0u;
    return (exported && (names_list(row) != REDDO2D_NONE)) ? row : REDDO2D_NONE;
}

// the name of the row `row` of the tree, EMBED_NULL past its rows
static const char *names_named(const R2dSkeletonEditorShown *shown, unsigned int row)
{
    return (row < shown->rows) ? shown->tree[row].name : EMBED_NULL;
}

// `name` put into the row `row` of the settings
static void names_put(unsigned int row, const char *name)
{
    // a name of a skeleton is REDDO2D_CHAIN_BYTES at most, which an unsigned int holds
    EMBED_CALL(r2d_skeleton_exporter.typed, R2dSkeletonExporterCfg, .at = row, .text = name,
               .length =
                   (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES));
}

void skeletonview_export_names_laid(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const unsigned int open = names_open(shown);
    if (open == REDDO2D_NONE)
    {
        return;
    }
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_EXPORT];
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = EMBED_CALL(r2d_skeleton_export.rows, R2dSkeletonExportCfg,
                                          .settings_read = shown->exporter.settings, .rows_out = rows);
    unsigned int at = 0u;
    while ((at < count) && (rows[at] != open))
    {
        at += 1u;
    }
    const Rect field = (at < count) ? parts[R2D_SKELETONVIEW_EXPORT_ROW + at] : (Rect){0, 0, 0, 0};
    const unsigned int list = names_list(open);
    for (unsigned int entry = 0u; entry < R2D_SKELETON_LIST_ROWS; entry += 1u)
    {
        // the entries of a list on show are a few, far inside an int
        const int down = (int)(entry + 1u) * field.height;
        parts[R2D_SKELETONVIEW_EXPORT_NAME + entry] = (names_named(shown, shown->lists.rows[list][entry]) != EMBED_NULL)
                                                          ? (Rect){field.x, field.y + down, field.width, field.height}
                                                          : (Rect){0, 0, 0, 0};
    }
}

unsigned int skeletonview_export_names_press(const SkeletonviewCtx *args)
{
    const unsigned int open = names_open(args->shown);
    if ((open != REDDO2D_NONE) && (args->at < R2D_SKELETON_LIST_ROWS))
    {
        const char *const name = names_named(args->shown, args->shown->lists.rows[names_list(open)][args->at]);
        if (name != EMBED_NULL)
        {
            names_put(open, name);
        }
    }
    return WORK_TAKEN;
}

int skeletonview_export_names_wheel(const SkeletonviewCtx *args)
{
    const unsigned int open = names_open(args->shown);
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_EXPORT];
    int over = 0;
    for (unsigned int entry = 0u; (open != REDDO2D_NONE) && (entry < R2D_SKELETON_LIST_ROWS); entry += 1u)
    {
        over |= EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                           .rect = parts[R2D_SKELETONVIEW_EXPORT_NAME + entry], .x = args->work->x, .y = args->work->y);
    }
    if (over)
    {
        EMBED_CALL(r2d_skeleton_lists.scrolled, R2dSkeletonEditorCfg, .at = names_list(open), .rows = args->work->rows);
    }
    return over;
}

void skeletonview_export_names_started(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = EMBED_CALL(r2d_skeleton_export.rows, R2dSkeletonExportCfg,
                                          .settings_read = shown->exporter.settings, .rows_out = rows);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int list = names_list(rows[at]);
        if (list == REDDO2D_NONE)
        {
            continue;
        }
        const char *const text = EMBED_CALL(r2d_skeleton_exporter.text, R2dSkeletonExporterCfg, .at = rows[at]);
        const char *const active = names_named(shown, shown->lists.active[list - R2D_SKELETON_LIST_ANIMATION_NAMES]);
        const char *const name = (active != EMBED_NULL) ? active : names_named(shown, shown->lists.rows[list][0]);
        if ((text != EMBED_NULL) && (text[0] == '\0') && (name != EMBED_NULL))
        {
            names_put(rows[at], name);
        }
    }
}

void skeletonview_export_names_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const unsigned int open = names_open(shown);
    if (open == REDDO2D_NONE)
    {
        return;
    }
    const Rect *const parts = &args->laid->panes[R2D_SKELETON_PANE_EXPORT][R2D_SKELETONVIEW_EXPORT_NAME];
    const unsigned int list = names_list(open);
    unsigned int count = 0u;
    while ((count < R2D_SKELETON_LIST_ROWS) && (parts[count].width > 0))
    {
        count += 1u;
    }
    // the entries on show are a few, far inside an int
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = args->work,
               .rect = {parts[0].x, parts[0].y, parts[0].width, (int)count * parts[0].height});
    for (unsigned int entry = 0u; entry < count; entry += 1u)
    {
        const char *const name = shown->tree[shown->lists.rows[list][entry]].name;
        const int own =
            (shown->field_length == EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES)) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = shown->field_text, .bytes = shown->field_length) ==
             0);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work, .rect = parts[entry], .text = name,
                   .lit = own ? 1ULL : 0ULL);
    }
}
