// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../includes/base/error_frame/error_note.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../includes/compute/instrument/orior/orior.h"
#include "../../../includes/platform/platform.h"

typedef struct
{
    unsigned int level;
    embed_u64 occurrences;
    embed_u64 magnitude;
} SteerLevel;

static int steer_order(const void *left, const void *right)
{
    const SteerLevel *a = (const SteerLevel *)left;
    const SteerLevel *b = (const SteerLevel *)right;
    if ((a->occurrences == 0u) != (b->occurrences == 0u))
    {
        return (a->occurrences == 0u) ? 1 : -1;
    }
    if (a->occurrences < b->occurrences)
    {
        return -1;
    }
    return (a->occurrences > b->occurrences) ? 1 : 0;
}

int program_main(int argc, char **argv)
{
    if (argc < 3)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "  usage: steer_cells VOLUME_TXT SHARE\n         VOLUME_TXT  rows of \"z y x level\", the "
                          "whole field\n         SHARE       parts per thousand of the field to admit as cells");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }

    PlatformFile *handle = platform_file_open(argv[1], "r");
    if (handle == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not read ");
            mmgr_line_put(&engine_note.line, argv[1]);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }

    unsigned int z = 0u;
    unsigned int y = 0u;
    unsigned int x = 0u;
    unsigned int value = 0u;
    PlatformFields scanned;
    // The first pass counts the rows, and the columns then take their cells once at that count
    embed_word rows = 0u;
    while (platform_fields_file(&scanned, handle) && platform_field_u32(&scanned, &z) &&
           platform_field_u32(&scanned, &y) && platform_field_u32(&scanned, &x) && platform_field_u32(&scanned, &value))
    {
        rows += 1u;
    }
    const embed_word capacity = (rows != 0u) ? rows : 1u;
    unsigned int *const levels =
        platform_cell_taken(capacity * EMBED_SIZEOF(*levels), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const zs =
        platform_cell_taken(capacity * EMBED_SIZEOF(*zs), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const ys =
        platform_cell_taken(capacity * EMBED_SIZEOF(*ys), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const xs =
        platform_cell_taken(capacity * EMBED_SIZEOF(*xs), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((levels == EMBED_NULL) || (zs == EMBED_NULL) || (ys == EMBED_NULL) || (xs == EMBED_NULL) ||
        (platform_file_seek(handle, 0LL, PLATFORM_FILE_FROM_START) != 0))
    {
        platform_file_close(handle);
        return 1;
    }

    embed_word count = 0u;
    while ((count < rows) && platform_fields_file(&scanned, handle) && platform_field_u32(&scanned, &z) &&
           platform_field_u32(&scanned, &y) && platform_field_u32(&scanned, &x) && platform_field_u32(&scanned, &value))
    {
        zs[count] = z;
        ys[count] = y;
        xs[count] = x;
        levels[count] = value;
        count++;
    }
    platform_file_close(handle);

    embed_u8 *const field = platform_cell_taken(capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (field == EMBED_NULL)
    {
        return 1;
    }
    for (embed_word at = 0u; at < count; at++)
    {
        field[at] = (embed_u8)(levels[at] & 0xFFu);
    }

    OriorFieldCensus census;
    orior_field_census(field, count, &census);

    SteerLevel ranked[ORIOR_STEER_SYMBOLS];
    for (unsigned int level = 0u; level < ORIOR_STEER_SYMBOLS; level++)
    {
        ranked[level].level = level;
        ranked[level].occurrences = census.occurrences[level];
        ranked[level].magnitude = orior_steer_magnitude(&census, (embed_u8)level);
    }
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch =
            platform_cell_taken((unsigned long long)(ORIOR_STEER_SYMBOLS) * (EMBED_SIZEOF(ranked[0])),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ranked, .bytes = EMBED_SIZEOF(*ranked), .scratch = sort_scratch,
                         .count = ORIOR_STEER_SYMBOLS, .order = steer_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }

    const unsigned long share =
        (unsigned long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[2], .end = EMBED_NULL, .base = 10);
    const embed_u64 budget = (census.total * (embed_u64)share) / 1000u;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  field ");
        mmgr_line_decimal(output_line, (unsigned long long)census.total, 1u);
        mmgr_line_put(output_line, " voxels, ");
        mmgr_line_decimal(output_line, census.distinct, 1u);
        mmgr_line_put(output_line, " distinct levels, admitting ");
        mmgr_line_decimal(output_line, (unsigned long long)budget, 1u);
        mmgr_line_put(output_line, " voxels (");
        mmgr_line_decimal(output_line, share, 1u);
        mmgr_line_put(output_line, " per mille)");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  rank  level  occurrences  magnitude");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    embed_u64 spent = 0u;
    unsigned char admitted[ORIOR_STEER_SYMBOLS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = admitted, .bytes = EMBED_SIZEOF(admitted), .val = 0);
    unsigned int taken = 0u;
    // the levels taken by count, until one occurs nowhere or the budget has no room for it
    for (unsigned int at = 0u;
         (at < ORIOR_STEER_SYMBOLS) && (ranked[at].occurrences != 0u) && ((spent + ranked[at].occurrences) <= budget);
         at++)
    {
        admitted[ranked[at].level] = 1u;
        spent += ranked[at].occurrences;
        if (taken < 8u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)(taken), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 5u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)(ranked[at].level), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 6u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned long long)ranked[at].occurrences), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 12u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, (unsigned long long)ranked[at].magnitude, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        taken++;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_decimal(output_line, taken, 1u);
        mmgr_line_put(output_line, " levels admitted, ");
        mmgr_line_decimal(output_line, (unsigned long long)spent, 1u);
        mmgr_line_put(output_line, " voxels, ");
        mmgr_line_fixed(output_line, (double)(census.total ? (1000.0 * (double)spent / (double)census.total) : 0.0), 3u,
                        0u, EMBED_FALSE);
        mmgr_line_put(output_line, " per mille of the field");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    PlatformFile *out = platform_file_open("steered.txt", "w");
    if (out != EMBED_NULL)
    {
        for (embed_word at = 0u; at < count; at++)
        {
            if (admitted[field[at]])
            {
                const unsigned long long row_mark = platform_file_mark(out);
                VerbaLinea *const row = platform_file_line(out);
                mmgr_line_decimal(row, zs[at], 1u);
                mmgr_line_put(row, " ");
                mmgr_line_decimal(row, ys[at], 1u);
                mmgr_line_put(row, " ");
                mmgr_line_decimal(row, xs[at], 1u);
                mmgr_line_put(row, " ");
                mmgr_line_decimal(row, levels[at], 1u);
                mmgr_line_put(row, "\n");
                (void)platform_file_written_since(out, row_mark);
            }
        }
        platform_file_close(out);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  wrote steered.txt");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    platform_cell_released(field, platform_place_g_program_owner);
    platform_cell_released(xs, platform_place_g_program_owner);
    platform_cell_released(ys, platform_place_g_program_owner);
    platform_cell_released(zs, platform_place_g_program_owner);
    platform_cell_released(levels, platform_place_g_program_owner);
    return 0;
}
