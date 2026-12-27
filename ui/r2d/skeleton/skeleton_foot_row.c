// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_foot_row.c: the rows of the view at the foot, the Dopesheet or the Graph
#include "skeleton_foot_row.h"

#include "memoria_operor/memoria_operor.h"

// a row of either view: its kind, its item, the line of its statement, and whether it has a name
typedef struct
{
    unsigned int kind;
    unsigned int target;
    unsigned int line;
    unsigned int named;
} FootRow;

static FootRow foot_row_read(const R2dSkeletonFootRowCfg *args, unsigned int at)
{
    if (args->graph_read != EMBED_NULL)
    {
        const R2dSkeletonGraphRow *const row = &args->graph_read[at];
        return (FootRow){row->kind, row->target, row->line, (row->part == 0u) ? 1u : 0u};
    }
    const R2dSkeletonSheetRow *const row = &args->sheet_read[at];
    return (FootRow){row->kind, row->target, row->line, 1u};
}

R2dSkeletonFootBones r2d_skeleton_foot_row_bones(const R2dSkeletonFootRowCfg *args)
{
    R2dSkeletonFootBones bones = {.count = 0u};
    unsigned int place = 0u;
    int past = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const FootRow row = foot_row_read(args, at);
        const int record = row.kind == REDDO2D_DOPESHEET_RECORD;
        const int bone = record && (REDDO2D_SKELETON_KIND(row.target) == REDDO2D_SKELETON_BONE);
        bones.first = (at == args->first) ? place : bones.first;
        if (bone && (bones.count < REDDO2D_BONES))
        {
            bones.nodes[bones.count] = row.target;
            bones.starts[bones.count] = place;
            bones.count += 1u;
        }
        // the rows of the events and of the draw order stand after the last bone
        past = past || (record && !bone);
        place += row.named;
        bones.starts[bones.count] = past ? bones.starts[bones.count] : place;
    }
    return bones;
}

unsigned int r2d_skeleton_foot_row_picked(const R2dSkeletonFootRowCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->bits_out, .val = 0, .bytes = REDDO2D_BONES / 8u);
    unsigned int line = 0u;
    int bones = 0;
    for (unsigned int at = args->count; at > 0u; at -= 1u)
    {
        const FootRow row = foot_row_read(args, at - 1u);
        const unsigned int index = REDDO2D_SKELETON_INDEX(row.target);
        if (row.kind != REDDO2D_DOPESHEET_RECORD)
        {
            continue;
        }
        const int bone = (REDDO2D_SKELETON_KIND(row.target) == REDDO2D_SKELETON_BONE) && (index < REDDO2D_BONES);
        if (bone)
        {
            args->bits_out[index / 64u] |= 1ULL << (index % 64u);
        }
        line = (bone || !bones) ? row.line : line;
        bones = bones || bone;
    }
    return line;
}

// the lines of the keys of the curve `row`, put after the first `count` lines. The answer is the new count
static unsigned int foot_curve_lines(const R2dSkeletonFootRowCfg *args, const R2dSkeletonGraphRow *row,
                                     unsigned int count)
{
    const int taken = (row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u);
    const int plain = row->curves == 0u;
    const unsigned int keys = taken ? (plain ? 1u : row->keys) : 0u;
    unsigned int lines = count;
    for (unsigned int at = 0u; (at < keys) && (lines < args->room); at += 1u)
    {
        args->lines_out[lines] = plain ? row->line : args->graph_keys[row->first_key + at].line;
        lines += 1u;
    }
    return lines;
}

unsigned int r2d_skeleton_foot_row_lines(const R2dSkeletonFootRowCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (args->graph_read != EMBED_NULL)
        {
            count = foot_curve_lines(args, &args->graph_read[at], count);
            continue;
        }
        const R2dSkeletonSheetRow *const row = &args->sheet_read[at];
        const unsigned int keys = (row->kind != REDDO2D_DOPESHEET_OVERVIEW) ? row->keys : 0u;
        for (unsigned int key = 0u; (key < keys) && (count < args->room); key += 1u)
        {
            args->lines_out[count] = args->sheet_keys[row->first + key].line;
            count += 1u;
        }
    }
    return count;
}
