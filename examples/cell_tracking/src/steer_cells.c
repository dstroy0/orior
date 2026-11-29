// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../src/cu/engine/engine_note.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../includes/platform/platform.h"
#include "../../../src/cu/engine/nbody/orior/orior.h"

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
    if (handle == NULL)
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

    size_t capacity = 1u << 16;
    size_t count = 0u;
    unsigned int *levels = platform_cell_taken(capacity * sizeof(*levels), platform_place_g_program_owner, 0);
    unsigned int *zs = platform_cell_taken(capacity * sizeof(*zs), platform_place_g_program_owner, 0);
    unsigned int *ys = platform_cell_taken(capacity * sizeof(*ys), platform_place_g_program_owner, 0);
    unsigned int *xs = platform_cell_taken(capacity * sizeof(*xs), platform_place_g_program_owner, 0);
    if ((levels == NULL) || (zs == NULL) || (ys == NULL) || (xs == NULL))
    {
        return 1;
    }

    unsigned int z = 0u;
    unsigned int y = 0u;
    unsigned int x = 0u;
    unsigned int value = 0u;
    PlatformFields scanned;
    while ((platform_fields_file(&scanned, handle) && platform_field_u32(&scanned, &z) &&
            platform_field_u32(&scanned, &y) && platform_field_u32(&scanned, &x) &&
            platform_field_u32(&scanned, &value)))
    {
        if (count == capacity)
        {
            capacity *= 2u;
            levels = platform_cell_grown(levels, (capacity / 2u) * sizeof(*levels), capacity * sizeof(*levels),
                                         platform_place_g_program_owner, 0);
            zs = platform_cell_grown(zs, (capacity / 2u) * sizeof(*zs), capacity * sizeof(*zs),
                                     platform_place_g_program_owner, 0);
            ys = platform_cell_grown(ys, (capacity / 2u) * sizeof(*ys), capacity * sizeof(*ys),
                                     platform_place_g_program_owner, 0);
            xs = platform_cell_grown(xs, (capacity / 2u) * sizeof(*xs), capacity * sizeof(*xs),
                                     platform_place_g_program_owner, 0);
            if ((levels == NULL) || (zs == NULL) || (ys == NULL) || (xs == NULL))
            {
                return 1;
            }
        }
        zs[count] = z;
        ys[count] = y;
        xs[count] = x;
        levels[count] = value;
        count++;
    }
    platform_file_close(handle);

    embed_u8 *field = platform_cell_taken(count, platform_place_g_program_owner, 0);
    if (field == NULL)
    {
        return 1;
    }
    for (size_t at = 0u; at < count; at++)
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
        void *const sort_scratch = platform_cell_taken((unsigned long long)(ORIOR_STEER_SYMBOLS) * (sizeof(*ranked)),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ranked, .bytes = sizeof(*ranked), .scratch = sort_scratch,
                         .count = ORIOR_STEER_SYMBOLS, .order = steer_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }

    const unsigned long share =
        (unsigned long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[2], .end = NULL, .base = 10);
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = admitted, .bytes = sizeof(admitted), .val = 0);
    unsigned int taken = 0u;
    for (unsigned int at = 0u; at < ORIOR_STEER_SYMBOLS; at++)
    {
        if (ranked[at].occurrences == 0u)
        {
            break;
        }
        if ((spent + ranked[at].occurrences) > budget)
        {
            break;
        }
        admitted[ranked[at].level] = 1u;
        spent += ranked[at].occurrences;
        if (taken < 8u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, sizeof linea_piece);
                mmgr_line_decimal(&linea_piece_line, (embed_u64)(taken), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 5u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, sizeof linea_piece);
                mmgr_line_decimal(&linea_piece_line, (embed_u64)(ranked[at].level), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 6u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, sizeof linea_piece);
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
    if (out != NULL)
    {
        for (size_t at = 0u; at < count; at++)
        {
            if (admitted[field[at]])
            {
                unsigned long long formed_mark_1;
                (void)(formed_mark_1 = platform_file_mark(out), mmgr_line_decimal(platform_file_line(out), zs[at], 1u),
                       mmgr_line_put(platform_file_line(out), " "),
                       mmgr_line_decimal(platform_file_line(out), ys[at], 1u),
                       mmgr_line_put(platform_file_line(out), " "),
                       mmgr_line_decimal(platform_file_line(out), xs[at], 1u),
                       mmgr_line_put(platform_file_line(out), " "),
                       mmgr_line_decimal(platform_file_line(out), levels[at], 1u),
                       mmgr_line_put(platform_file_line(out), "\n"), platform_file_written_since(out, formed_mark_1));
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
    return 0;
}
