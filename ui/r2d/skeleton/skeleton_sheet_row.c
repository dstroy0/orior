// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sheet_row.c: the rows and the keys of the Dopesheet as the view shows them
#include "skeleton_sheet_row.h"
#include "skeleton_sorted.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_skeleton_sheet_row_made(const R2dSkeletonSheetRowCfg *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dDopesheetRow *const from = &args->rows_read[at];
        R2dSkeletonSheetRow *const row = &args->rows_out[at];
        row->kind = from->kind;
        // the draw order and an event each have one timeline, and the record shows the keys of it
        row->expands = (unsigned int)((from->kind == REDDO2D_DOPESHEET_RECORD) &&
                                      (REDDO2D_SKELETON_KIND(from->target) < REDDO2D_SKELETON_EVENT));
        row->expanded = from->expanded;
        row->line = from->line;
        row->first = from->first;
        row->keys = from->keys;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->name,
                   .src = EMBED_CALL(reddo2d_dopesheet.name, Reddo2dDopesheetCfg, .skeleton_read = args->skeleton_read,
                                     .animation = args->animation, .row = from),
                   .cap = REDDO2D_CHAIN_BYTES);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->record,
                   .src = EMBED_CALL(reddo2d_dopesheet.record, Reddo2dDopesheetCfg,
                                     .skeleton_read = args->skeleton_read, .row = from),
                   .cap = REDDO2D_CHAIN_BYTES);
    }
}

void r2d_skeleton_sheet_row_keyed(const R2dSkeletonSheetRowCfg *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dDopesheetKey *const from = &args->keys_read[at];
        const int selected = EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = args->lines_read,
                                        .count = args->lines, .bytes = sizeof(unsigned int), .name = from->line);
        args->keys_out[at] =
            (R2dSkeletonSheetKey){from->frame, from->curve, from->line, (unsigned int)selected, from->part};
    }
}
