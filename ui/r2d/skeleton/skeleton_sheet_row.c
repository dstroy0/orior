// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sheet_row.c: the rows and the keys of the Dopesheet as the view shows them
#include "skeleton_sheet_row.h"

#include "../../../includes/reddo/reddo2d/dopesheet_row.h"
#include "skeleton_key_type.h"
#include "skeleton_sorted.h"

void r2d_skeleton_sheet_row_made(const R2dSkeletonSheetRowCfg *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dDopesheetRow *const from = &args->rows_read[at];
        R2dSkeletonSheetRow *const row = &args->rows_out[at];
        row->kind = from->kind;
        // the draw order and an event each have one timeline, and the record shows the keys of it
        row->expands = (unsigned int)((from->kind == REDDO2D_DOPESHEET_RECORD) &&
                                      ((REDDO2D_SKELETON_KIND(from->target) < REDDO2D_SKELETON_EVENT) ||
                                       (from->target == REDDO2D_DOPESHEET_EVERY)));
        row->expanded = from->expanded;
        row->line = from->line;
        row->first = from->first;
        row->keys = from->keys;
        row->target = from->target;
        row->timeline = from->timeline;
        row->item = EMBED_CALL(reddo2d_dopesheet_row.line, Reddo2dDopesheetRowCfg, .skeleton_read = args->skeleton_read,
                               .row = from);
        row->type = EMBED_CALL(r2d_skeleton_key_type.row, R2dSkeletonKeyTypeCfg, .skeleton_read = args->skeleton_read,
                               .kind = from->kind, .timeline = from->timeline, .target = from->target);
        VerbaLinea name = mmgr_line_over(row->name, EMBED_SIZEOF(row->name));
        EMBED_CALL(reddo2d_dopesheet_row.named, Reddo2dDopesheetRowCfg, .skeleton_read = args->skeleton_read,
                   .animation = args->animation, .row = from, .out = &name);
        VerbaLinea record = mmgr_line_over(row->record, EMBED_SIZEOF(row->record));
        EMBED_CALL(reddo2d_dopesheet_row.whole, Reddo2dDopesheetRowCfg, .skeleton_read = args->skeleton_read,
                   .row = from, .out = &record);
        // a text with no room ends empty
        (void)mmgr_line_finish(&name);
        (void)mmgr_line_finish(&record);
    }
}

// the line of the statement of the item that the key `key` of `skeleton` keys
static unsigned int row_key_item(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    const Reddo2dDopesheetRow row = {.kind = REDDO2D_DOPESHEET_TIMELINE,
                                     .target = key->target,
                                     .timeline = key->timeline,
                                     .attachment = EMBED_CALL(reddo2d_dopesheet_row.attachment, Reddo2dDopesheetRowCfg,
                                                              .skeleton_read = skeleton, .key_read = key)};
    return EMBED_CALL(reddo2d_dopesheet_row.line, Reddo2dDopesheetRowCfg, .skeleton_read = skeleton, .row = &row);
}

void r2d_skeleton_sheet_row_joined(const R2dSkeletonSheetRowCfg *args)
{
    const Reddo2dKey *const table = args->skeleton_read->keys;
    for (unsigned int row = 0u; row < args->count; row += 1u)
    {
        const Reddo2dDopesheetRow *const from = &args->rows_read[row];
        const unsigned int last = (from->kind == REDDO2D_DOPESHEET_TIMELINE) ? (from->first + from->keys) : from->first;
        for (unsigned int at = from->first; at + 1u < last; at += 1u)
        {
            // the answer is 1 or 0
            args->keys_out[at].joins = (unsigned int)EMBED_CALL(
                reddo2d_dopesheet_clean.joined, Reddo2dDopesheetCfg, .skeleton_read = args->skeleton_read,
                .from_read = &table[args->keys_read[at].key], .to_read = &table[args->keys_read[at + 1u].key]);
        }
    }
}

void r2d_skeleton_sheet_row_keyed(const R2dSkeletonSheetRowCfg *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dDopesheetKey *const from = &args->keys_read[at];
        const int selected = EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = args->lines_read,
                                        .count = args->lines, .bytes = EMBED_SIZEOF(unsigned int), .name = from->line);
        const Reddo2dKey *const key = &args->skeleton_read->keys[from->key];
        args->keys_out[at] = (R2dSkeletonSheetKey){
            .frame = from->frame,
            .curve = from->curve,
            .line = from->line,
            .selected = (unsigned int)selected,
            .part = from->part,
            .item = row_key_item(args->skeleton_read, key),
            .type = EMBED_CALL(r2d_skeleton_key_type.of, R2dSkeletonKeyTypeCfg, .skeleton_read = args->skeleton_read,
                               .timeline = key->timeline, .target = key->target)};
    }
}
