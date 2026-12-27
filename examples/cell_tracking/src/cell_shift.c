// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../includes/base/error_frame/error_note.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../includes/base/exact_types/integers/arm.h"
#include "../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../includes/platform/platform.h"

#define SHIFT_TEXT 64u

typedef struct
{
    OriorExactInteger *positions;
    embed_u64 *values;
    embed_word count;
} CellFrame;

static int shift_from_unsigned(unsigned long long value, OriorExactInteger *result)
{
    char text[SHIFT_TEXT];
    VerbaLinea formed_line_1 = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_decimal(&formed_line_1, value, 1u);
    (void)mmgr_line_finish(&formed_line_1);
    const int written = (int)formed_line_1.at;
    if ((written <= 0) || ((embed_word)written >= EMBED_SIZEOF(text)))
    {
        return 0;
    }
    return orior_exact_from_decimal(text, (embed_word)written, ORIOR_EXACT_DIGITS, result) == ORIOR_EXACT_OK;
}

static int shift_read_frame(const char *path, unsigned long long side_y, unsigned long long side_x, CellFrame *frame)
{
    PlatformFile *handle = platform_file_open(path, "r");
    if (handle == EMBED_NULL)
    {
        return 0;
    }

    unsigned long long z = 0u;
    unsigned long long y = 0u;
    unsigned long long x = 0u;
    unsigned long long value = 0u;
    PlatformFields scanned;
    // The first pass counts the rows, and the frame then takes its cells once at that count
    embed_word rows = 0u;
    while (platform_fields_file(&scanned, handle) && platform_field_u64(&scanned, &z) &&
           platform_field_u64(&scanned, &y) && platform_field_u64(&scanned, &x) && platform_field_u64(&scanned, &value))
    {
        rows += 1u;
    }
    // The frame lasts past this call until program_main gives it back. No call below the caller holds that life: the
    // persistent tier
    const embed_word capacity = (rows != 0u) ? rows : 1u;
    frame->positions = platform_cell_taken(capacity * EMBED_SIZEOF(*frame->positions), platform_place_g_program_owner,
                                           PLATFORM_TIER_PERSISTENT);
    frame->values = platform_cell_taken(capacity * EMBED_SIZEOF(*frame->values), platform_place_g_program_owner,
                                        PLATFORM_TIER_PERSISTENT);
    frame->count = 0u;
    if ((frame->positions == EMBED_NULL) || (frame->values == EMBED_NULL) ||
        (platform_file_seek(handle, 0LL, PLATFORM_FILE_FROM_START) != 0))
    {
        platform_file_close(handle);
        return 0;
    }

    while ((frame->count < rows) && platform_fields_file(&scanned, handle) && platform_field_u64(&scanned, &z) &&
           platform_field_u64(&scanned, &y) && platform_field_u64(&scanned, &x) && platform_field_u64(&scanned, &value))
    {
        const unsigned long long index = (z * side_y * side_x) + (y * side_x) + x;
        if (!shift_from_unsigned(index, &frame->positions[frame->count]))
        {
            platform_file_close(handle);
            return 0;
        }
        frame->values[frame->count] = value;
        frame->count++;
    }
    platform_file_close(handle);
    return 1;
}

static int shift_order(const void *left, const void *right)
{
    return orior_exact_compare((const OriorExactInteger *)left, (const OriorExactInteger *)right);
}

int program_main(int argc, char **argv)
{
    if (argc < 6)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "  usage: cell_shift FRAME_A FRAME_B SIDE_Y SIDE_X MAX_STEP [engine]\n         FRAME_A, "
                          "FRAME_B  text files of \"z y x value\" rows\n         SIDE_Y, SIDE_X    volume extents, for "
                          "the linearization\n         MAX_STEP          largest displacement to sweep, in voxels\n    "
                          "     engine            portable or cuda, default whichever is present");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }

    const unsigned long long side_y = (unsigned long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[3],
                                                                     .end = EMBED_NULL, .base = 10);
    const unsigned long long side_x = (unsigned long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[4],
                                                                     .end = EMBED_NULL, .base = 10);
    const long max_step = (long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[5], .end = EMBED_NULL);

    CellFrame first;
    CellFrame second;
    if (!shift_read_frame(argv[1], side_y, side_x, &first))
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
    if (!shift_read_frame(argv[2], side_y, side_x, &second))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not read ");
            mmgr_line_put(&engine_note.line, argv[2]);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }

    const embed_word total = first.count + second.count;
    OriorExactInteger *positions =
        platform_cell_taken(total * EMBED_SIZEOF(*positions), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u64 *values =
        platform_cell_taken(total * EMBED_SIZEOF(*values), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((positions == EMBED_NULL) || (values == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  out of memory at ");
            mmgr_line_decimal(&engine_note.line, total, 1u);
            mmgr_line_put(&engine_note.line, " positions");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = positions, .src = first.positions,
               .bytes = first.count * EMBED_SIZEOF(*positions));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values, .src = first.values, .bytes = first.count * EMBED_SIZEOF(*values));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = positions + first.count, .src = second.positions,
               .bytes = second.count * EMBED_SIZEOF(*positions));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values + first.count, .src = second.values,
               .bytes = second.count * EMBED_SIZEOF(*values));
    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch = platform_cell_taken((unsigned long long)(total) * (EMBED_SIZEOF(*positions)),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = positions, .bytes = EMBED_SIZEOF(*positions),
                         .scratch = sort_scratch, .count = total, .order = shift_order);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }

    const OriorExactArm *engine = orior_exact_portable_arm();
#if defined(ORIOR_EXACT_HAVE_CUDA) && ORIOR_EXACT_HAVE_CUDA
    if ((argc < 7) || (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = argv[6], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "portable", .ci = EMBED_FALSE)))
    {
        const OriorExactArm *device = orior_exact_cuda_arm();
        if (device != EMBED_NULL)
        {
            engine = device;
        }
    }
#endif

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, total, 1u);
        mmgr_line_put(output_line, " positions from two frames, engine ");
        mmgr_line_put(output_line, engine->name);
        mmgr_line_put(output_line, ", sweeping to ");
        mmgr_line_decimal_signed(output_line, max_step);
        mmgr_line_put(output_line, " voxels\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "dz", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "lag", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "agreement");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    embed_word best = 0u;
    long best_dz = 0;
    for (long dz = 0; dz <= max_step; dz++)
    {
        OriorExactInteger lag;
        const unsigned long long step = (unsigned long long)dz * side_y * side_x;
        if (!shift_from_unsigned(step, &lag))
        {
            continue;
        }
        const embed_word agreed = engine->agreement(positions, values, total, &lag);
        if (agreed == (embed_word)-1)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  the engine errored on the work at dz ");
                mmgr_line_decimal_signed(&engine_note.line, dz);
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            break;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)(dz);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 10u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)(step), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 14u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, agreed, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        if ((dz > 0) && (agreed > best))
        {
            best = agreed;
            best_dz = dz;
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  peak away from zero: dz ");
        mmgr_line_decimal_signed(output_line, best_dz);
        mmgr_line_put(output_line, " at ");
        mmgr_line_decimal(output_line, best, 1u);
        mmgr_line_put(output_line, " agreements.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  Lag zero counts every position against itself and is not a displacement.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(values, platform_place_g_program_owner);
    platform_cell_released(positions, platform_place_g_program_owner);
    platform_cell_released(second.values, platform_place_g_program_owner);
    platform_cell_released(second.positions, platform_place_g_program_owner);
    platform_cell_released(first.values, platform_place_g_program_owner);
    platform_cell_released(first.positions, platform_place_g_program_owner);
    return 0;
}
