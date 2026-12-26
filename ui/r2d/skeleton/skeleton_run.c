// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_run.c: a change of the text of a skeleton as one run, and the read of the skeleton that the change comes
// from
#include "skeleton_run.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../includes/text/text.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

int r2d_skeleton_run_read(const R2dSkeletonRunCfg *args)
{
    Reddo2dSkeletonCounts counts;
    if ((args->length >= REDDO2D_FILE_BYTES) ||
        // a text under REDDO2D_FILE_BYTES fits an unsigned int
        (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = args->text,
                    .length = (unsigned int)args->length, .counts_out = &counts) != REDDO2D_READ))
    {
        return 0;
    }
    // the tables of a text under REDDO2D_FILE_BYTES fit a size_t
    const size_t bytes = (size_t)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts);
    void *const cell = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (cell == NULL)
    {
        return 0;
    }
    Reddo2dSkeleton skeleton;
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &skeleton);
    // a text under REDDO2D_FILE_BYTES fits an unsigned int
    const int read =
        EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = args->text, .length = (unsigned int)args->length,
                   .skeleton = &skeleton, .owner = args->owner, .line_out = &line) == REDDO2D_READ;
    if (read)
    {
        args->use(&skeleton, args->context);
    }
    g_platform_guard->buf_release(cell, args->owner);
    return read;
}

void r2d_skeleton_run_used(const EachTextLengthCfg *args)
{
    R2dSkeletonRunUse *const used = (R2dSkeletonRunUse *)args->context;
    if (used->run != NULL)
    {
        used->run->text = args->text;
        used->run->length = args->length;
        used->run->owner = used->owner;
    }
    used->read = EMBED_CALL(r2d_skeleton_run_read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                            .use = used->use, .context = used->context, .owner = used->owner);
}

unsigned long long r2d_skeleton_run_end(const R2dSkeletonRunCfg *args)
{
    unsigned long long breaks = 0ULL;
    unsigned long long last = 0ULL;
    TextLine line = {0ULL, 0ULL, 0ULL};
    int ends = 0;
    // The walk jumps from each line break to the next. The last line stops at the end of the text, with no line break
    while (!ends)
    {
        last = line.next;
        line = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = args->text, .at = last, .size = args->length);
        ends = line.stop == args->length;
        breaks += ends ? 0ULL : 1ULL;
    }
    // the last line of a text under REDDO2D_FILE_BYTES fits a size_t
    *args->units_out = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = args->text + last,
                                  .size = (size_t)(args->length - last));
    return breaks;
}

// the place in the text of the run of the line `line` from 1, the end of the text for 0
static Position run_place(const R2dSkeletonRun *run, unsigned int line)
{
    Position place = {(unsigned long long)line - 1ULL, 0ULL};
    if ((line == 0u) && (run->past != 0u))
    {
        // the text of the run ends before this line, and the text of the view goes on
        place.line = (unsigned long long)run->past - 1ULL;
    }
    else if (line == 0u)
    {
        place.line = EMBED_CALL(r2d_skeleton_run_end, R2dSkeletonRunCfg, .text = run->text, .length = run->length,
                                .units_out = &place.col);
    }
    return place;
}

void r2d_skeleton_run_made(const R2dSkeletonRunCfg *args)
{
    R2dSkeletonRun *const run = args->run;
    run->ends[0] = run_place(run, args->places_read[0]);
    run->ends[1] = run_place(run, args->places_read[1]);
    run->bytes = args->bytes;
    run->line = args->line;
}

int r2d_skeleton_run_filled(const R2dSkeletonRunCfg *args)
{
    R2dSkeletonRun *const run = args->run;
    const size_t bytes = (size_t)platform_text_size(args->text_out);
    run->cell = args->made ? g_platform_guard->temporary_buf_alloc(bytes + 1u, run->owner) : NULL;
    const int made =
        (run->cell != NULL) && ((bytes == 0u) || platform_text_read(args->text_out, 0ULL, run->cell, bytes));
    platform_text_ended(args->text_out);
    run->bytes = bytes;
    run->line = made ? 1u : 0u;
    return made;
}

int r2d_skeleton_run_renamed(const R2dSkeletonRunCfg *args)
{
    R2dSkeletonRun *const run = args->run;
    // the new lines grow through the edit, and thus they go onto the movable tier. One cell then takes them at their
    // size
    PlatformText lines;
    platform_text_begun(&lines, REDDO2D_FILE_BYTES, platform_owner_place(run->owner), PLATFORM_TIER_MOVABLE);
    unsigned int places[2] = {0u, 0u};
    PlatformArray *const pieces =
        EMBED_CALL(r2d_skeleton_run_pieced, R2dSkeletonRunCfg, .run = run, .way = REDDO2D_PIECES_RENAME);
    const int made = EMBED_CALL(reddo2d_edit_tree.renamed, Reddo2dEditTreeCfg, .skeleton_read = args->skeleton_read,
                                .lines = run->lines, .context = run->key, .nodes_read = args->nodes_read,
                                .names_read = args->names_read, .nodes = args->nodes, .options = args->options,
                                .out = &lines.line, .places_out = places, .pieces_out = pieces, .owner = run->owner);
    return EMBED_CALL(r2d_skeleton_run_filled, R2dSkeletonRunCfg, .run = run, .text_out = &lines, .made = made);
}

int r2d_skeleton_run_edited(const R2dSkeletonRunCfg *args)
{
    R2dSkeletonRun *const run = args->run;
    PlatformText lines;
    platform_text_begun(&lines, REDDO2D_FILE_BYTES, platform_owner_place(run->owner), PLATFORM_TIER_MOVABLE);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    Reddo2dEditCfg values = *args->values_read;
    values.text = NULL;
    values.length = 0u;
    values.lines = run->lines;
    values.context = run->key;
    values.out = &lines.line;
    values.places_out = places;
    values.lines_out = &line;
    values.pieces_out =
        EMBED_CALL(r2d_skeleton_run_pieced, R2dSkeletonRunCfg, .run = run, .way = REDDO2D_PIECES_RENAME);
    values.owner = run->owner;
    const int edited = args->edit(&values);
    const int made =
        EMBED_CALL(r2d_skeleton_run_filled, R2dSkeletonRunCfg, .run = run, .text_out = &lines, .made = edited);
    run->line = made ? line : 0u;
    return made;
}

char *r2d_skeleton_run_taken(const R2dSkeletonRunCfg *args)
{
    const R2dSkeletonRun *const run = args->run;
    PlatformText said;
    platform_text_begun(&said, REDDO2D_FILE_BYTES, platform_owner_place(run->owner), PLATFORM_TIER_MOVABLE);
    const int read = EMBED_CALL(run->lines, Reddo2dSkeletonLinesCfg, .context = run->key, .first = args->line,
                                .last = args->last, .out = &said.line) &&
                     (mmgr_line_ok(&said.line) != EMBED_FALSE);
    // a text under REDDO2D_FILE_BYTES fits a size_t
    const size_t bytes = read ? (size_t)platform_text_size(&said) : 0u;
    char *cell = read ? g_platform_guard->temporary_buf_alloc(bytes + 1u, run->owner) : NULL;
    if ((cell != NULL) && (bytes != 0u) && !platform_text_read(&said, 0ULL, cell, bytes))
    {
        g_platform_guard->buf_release(cell, run->owner);
        cell = NULL;
    }
    if (cell != NULL)
    {
        cell[bytes] = '\0';
        *args->length_out = bytes;
    }
    platform_text_ended(&said);
    return cell;
}

PlatformArray *r2d_skeleton_run_pieced(const R2dSkeletonRunCfg *args)
{
    PlatformArray *const pieces = &args->run->pieces;
    // the pieces grow through the walk of the edit, and the write of the run reads them after it
    platform_array_begun(pieces, sizeof(Reddo2dSkeletonPiece), platform_owner_place(args->run->owner),
                         PLATFORM_TIER_MOVABLE);
    args->run->way = args->way;
    return pieces;
}

void r2d_skeleton_run_ended(const R2dSkeletonRunCfg *args)
{
    if (args->run->pieces.element != 0ULL)
    {
        platform_array_ended(&args->run->pieces);
    }
}

// the byte of the text of the run where the place `place` is: the start of its line, or the end of the text
static size_t run_byte(const R2dSkeletonRun *run, Position place)
{
    const char *const from = (place.col == 0ULL)
                                 ? EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = run->text,
                                              .end = run->text + run->length, .lines = place.line)
                                 : NULL;
    // a text under REDDO2D_FILE_BYTES fits a size_t, and the line starts inside it
    return (from != NULL) ? (size_t)(from - run->text) : (size_t)run->length;
}

char *r2d_skeleton_run_spliced(const R2dSkeletonRunCfg *args)
{
    const R2dSkeletonRun *const run = args->run;
    const size_t from = run_byte(run, run->ends[0]);
    const size_t to = run_byte(run, run->ends[1]);
    // the second end of a run is not before the first, and the length fits a size_t
    const size_t rest = (size_t)run->length - to;
    char *const whole = g_platform_guard->temporary_buf_alloc(from + run->bytes + rest + 1u, args->owner);
    if (whole != NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole, .src = run->text, .bytes = from);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole + from, .src = run->cell, .bytes = run->bytes);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole + from + run->bytes, .src = run->text + to, .bytes = rest);
        *args->length_out = from + run->bytes + rest;
    }
    return whole;
}
