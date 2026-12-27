// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../includes/compute/instrument/orior/orior.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/engine/render/orior_raster.h"
#include "embed_types.h"

#include "memoria_operor/memoria_operor.h"

#define RASTER_CORPUS 65536u

#define RASTER_EDGE 256u

#define RASTER_NEEDLE 24u

static void build_field(embed_u8 *corpus, embed_word length)
{
    embed_u32 state = 2463534242u;

    for (embed_word at = 0u; at < length; at += 1u)
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;

        const embed_u32 roll = state % 1000u;
        if (roll < 400u)
        {
            corpus[at] = 0x41u;
        }
        else if (roll < 700u)
        {
            corpus[at] = 0x42u;
        }
        else if (roll < 900u)
        {
            corpus[at] = 0x43u;
        }
        else
        {
            corpus[at] = (embed_u8)(0x50u + (state % 40u));
        }
    }
}

static embed_word filled_cells(const embed_u8 *pixels, embed_word cells)
{
    embed_word filled = 0u;

    for (embed_word cell = 0u; cell < cells; cell += 1u)
    {
        if (pixels[cell] != (embed_u8)ORIOR_RASTER_EMPTY)
        {
            filled += 1u;
        }
    }
    return filled;
}

static embed_word first_difference(const embed_u8 *left, const embed_u8 *right, embed_word cells)
{
    for (embed_word cell = 0u; cell < cells; cell += 1u)
    {
        if (left[cell] != right[cell])
        {
            return cell;
        }
    }
    return cells;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    int failed = 0;

    embed_u8 *corpus =
        (embed_u8 *)platform_cell_taken(RASTER_CORPUS, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const embed_word cells = (embed_word)RASTER_EDGE * RASTER_EDGE;
    embed_u8 *host_pixels =
        (embed_u8 *)platform_cell_taken(cells, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 *device_pixels =
        (embed_u8 *)platform_cell_taken(cells, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 *survivors = EMBED_NULL;
    if ((corpus == EMBED_NULL) || (host_pixels == EMBED_NULL) || (device_pixels == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(host_pixels, platform_place_g_program_owner);
        platform_cell_released(device_pixels, platform_place_g_program_owner);
        return 1;
    }
    build_field(corpus, RASTER_CORPUS);

    embed_u8 needle[RASTER_NEEDLE];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = needle, .src = corpus + (RASTER_CORPUS / 3u),
               .bytes = EMBED_SIZEOF(needle));

    const embed_word alignments = (RASTER_CORPUS - RASTER_NEEDLE) + 1u;
    survivors = (embed_u8 *)platform_cell_taken(alignments, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (survivors == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(host_pixels, platform_place_g_program_owner);
        platform_cell_released(device_pixels, platform_place_g_program_owner);
        return 1;
    }

    embed_word spawned[ORIOR_STEER_ANCHORS];
    const embed_word coarms = ORIOR_STEER_CALL(
        orior_steer_spawn_coarms, OriorSteerDescent, .place = platform_place_g_program_owner, .offsets = spawned,
        .count = ORIOR_STEER_ANCHORS, .corpus = corpus, .corpus_len = RASTER_CORPUS, .needle = needle,
        .needle_len = RASTER_NEEDLE, .survivors = survivors, .survivors_length = alignments, .sample_stride = 1u);
    OriorRasterProbe steered[ORIOR_STEER_ANCHORS];
    for (embed_word index = 0u; index < coarms; index += 1u)
    {
        steered[index].origin = spawned[index];
        steered[index].step = 1u;
        steered[index].length = 1u;
    }

    OriorRasterProbe plain[ORIOR_STEER_ANCHORS];
    const embed_word cell_span = RASTER_NEEDLE / ORIOR_STEER_ANCHORS;
    for (embed_word index = 0u; index < ORIOR_STEER_ANCHORS; index += 1u)
    {
        plain[index].origin = (index * cell_span) + ((cell_span > 1u) ? ((index * 7u) % cell_span) : 0u);
        plain[index].step = 1u;
        plain[index].length = 1u;
    }

    const int have_device = orior_raster_device_available();
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  OBJECT UNDER EXAMINATION: ");
        mmgr_line_decimal(output_line, RASTER_CORPUS, 1u);
        mmgr_line_put(output_line, " bytes, ");
        mmgr_line_decimal(output_line, alignments, 1u);
        mmgr_line_put(output_line, " alignments, raster ");
        mmgr_line_decimal(output_line, RASTER_EDGE, 1u);
        mmgr_line_put(output_line, "x");
        mmgr_line_decimal(output_line, RASTER_EDGE, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  steered probe set: ");
        mmgr_line_decimal(output_line, coarms, 1u);
        mmgr_line_put(output_line, " probes. device rasterizer: ");
        mmgr_line_put(output_line, have_device ? "present" : "absent, host graded alone");
        mmgr_line_put(output_line, "\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "layout", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "channel", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "filled", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "host/device", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "verdict", 14u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    embed_word reference_filled = 0u;
    int reference_taken = 0;

    for (unsigned int which_layout = 0u; which_layout < ORIOR_RASTER_LAYOUTS; which_layout += 1u)
    {
        for (unsigned int which_channel = 0u; which_channel < ORIOR_RASTER_CHANNELS; which_channel += 1u)
        {
            OriorRasterConfig config;
            config.width = RASTER_EDGE;
            config.height = RASTER_EDGE;
            config.layout = (OriorRasterLayout)which_layout;
            config.channel = (OriorRasterChannel)which_channel;
            config.reduce = ORIOR_REDUCE_MIN;
            config.gain = 1u;

            if (orior_raster_host(host_pixels, &config, corpus, RASTER_CORPUS, needle, RASTER_NEEDLE, steered,
                                  coarms) == 0)
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "  ");
                    mmgr_line_put_right(output_line, orior_raster_layout_name(config.layout), 12u);
                    mmgr_line_put(output_line, " ");
                    mmgr_line_put_right(output_line, orior_raster_channel_name(config.channel), 14u);
                    mmgr_line_put(output_line, "   host render errored");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                failed += 1;
                continue;
            }

            const embed_word filled = filled_cells(host_pixels, cells);

            if (reference_taken == 0)
            {
                reference_filled = filled;
                reference_taken = 1;
            }

            const char *verdict = "ok";
            if (filled != reference_filled)
            {
                verdict = "FAILS";
                failed += 1;
            }

            const char *agreement = "host only";
            if (have_device != 0)
            {
                if (orior_raster_device(device_pixels, &config, corpus, RASTER_CORPUS, needle, RASTER_NEEDLE, steered,
                                        coarms) == 0)
                {
                    agreement = "device errored";
                    verdict = "FAILS";
                    failed += 1;
                }
                else
                {
                    const embed_word differ = first_difference(host_pixels, device_pixels, cells);
                    if (differ == cells)
                    {
                        agreement = "identical";
                    }
                    else
                    {
                        agreement = "DIFFER";
                        verdict = "FAILS";
                        failed += 1;
                    }
                }
            }

            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  ");
                mmgr_line_put_right(output_line, orior_raster_layout_name(config.layout), 12u);
                mmgr_line_put(output_line, " ");
                mmgr_line_put_right(output_line, orior_raster_channel_name(config.channel), 14u);
                mmgr_line_put(output_line, " ");
                mmgr_line_decimal_columns(output_line, filled, 10u);
                mmgr_line_put(output_line, " ");
                mmgr_line_put_right(output_line, agreement, 12u);
                mmgr_line_put(output_line, " ");
                mmgr_line_put_right(output_line, verdict, 14u);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }

            char path[128];
            {
                VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
                mmgr_line_put(&buffer_line, "raster_");
                mmgr_line_put(&buffer_line, orior_raster_layout_name(config.layout));
                mmgr_line_put(&buffer_line, "_");
                mmgr_line_put(&buffer_line, orior_raster_channel_name(config.channel));
                mmgr_line_put(&buffer_line, ".pgm");
                (void)mmgr_line_finish(&buffer_line);
            }
            if (orior_raster_write_pgm(path, host_pixels, config.width, config.height) == 0)
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "    could not write ");
                    mmgr_line_put(output_line, path);
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                failed += 1;
            }
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  FRAME RATE, death-level channel, rows layout, ");
        mmgr_line_decimal(output_line, (embed_word)200u, 1u);
        mmgr_line_put(output_line, " frames each\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "probe set", 22u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "frames", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "seconds", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "frames/second", 14u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    OriorRasterConfig timing;
    timing.width = RASTER_EDGE;
    timing.height = RASTER_EDGE;
    timing.layout = ORIOR_LAYOUT_ROWS;
    timing.channel = ORIOR_CHANNEL_DEATH_LEVEL;
    timing.reduce = ORIOR_REDUCE_MIN;
    timing.gain = 1u;

    const embed_word frames = 200u;
    for (unsigned int which = 0u; which < 2u; which += 1u)
    {
        const OriorRasterProbe *set = (which == 0u) ? plain : steered;
        const embed_word count = (which == 0u) ? (embed_word)ORIOR_STEER_ANCHORS : coarms;

        const unsigned long long opened = platform_clock_ns();
        for (embed_word frame = 0u; frame < frames; frame += 1u)
        {
            (void)orior_raster_host(host_pixels, &timing, corpus, RASTER_CORPUS, needle, RASTER_NEEDLE, set, count);
        }
        const unsigned long long closed = platform_clock_ns();

        const double seconds = (double)(closed - opened) / 1.0e9;
        const double rate = (seconds > 0.0) ? ((double)frames / seconds) : 0.0;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_right(output_line, (which == 0u) ? "spatial, unsteered" : "steered coarms", 22u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, frames, 12u);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)(seconds), 3u, 12u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)(rate), 1u, 14u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  VOLUME SWEEP, ");
        mmgr_line_decimal(output_line, (unsigned)ORIOR_VOLUME_LAYOUTS, 1u);
        mmgr_line_put(output_line, " layouts by ");
        mmgr_line_decimal(output_line, (unsigned)ORIOR_RASTER_CHANNELS, 1u);
        mmgr_line_put(output_line, " channels into 32 by 32 by 32\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const int have_device_volume = orior_volume_device_available();
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_right(output_line, "layout", 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "channel", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "filled", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "collisions", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "host/device", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "verdict", 10u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    const embed_word volume_edge = 32u;
    const embed_word volume_cells = volume_edge * volume_edge * volume_edge;
    embed_u8 *const voxels =
        (embed_u8 *)platform_cell_taken(volume_cells, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 *const device_voxels =
        (embed_u8 *)platform_cell_taken(volume_cells, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_word *const seen = (embed_word *)platform_cell_taken(volume_cells * EMBED_SIZEOF(embed_word),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);

    if ((voxels == EMBED_NULL) || (device_voxels == EMBED_NULL) || (seen == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  volume allocation failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        failed += 1;
    }
    else
    {
        for (unsigned layout = 0u; layout < ORIOR_VOLUME_LAYOUTS; layout += 1u)
        {
            for (unsigned channel = 0u; channel < ORIOR_RASTER_CHANNELS; channel += 1u)
            {
                const OriorVolumeConfig config = {
                    volume_edge,      volume_edge, volume_edge, (OriorVolumeLayout)layout, (OriorRasterChannel)channel,
                    ORIOR_REDUCE_MAX, 1u};

                const int rendered = orior_volume_render_host(voxels, &config, corpus, RASTER_CORPUS, needle,
                                                              RASTER_NEEDLE, steered, coarms, EMBED_NULL);
                if (rendered == 0)
                {
                    {
                        VerbaLinea *const output_line = platform_line_out();
                        mmgr_line_put(output_line, "  ");
                        mmgr_line_put_right(output_line, orior_volume_layout_name((OriorVolumeLayout)layout), 16u);
                        mmgr_line_put(output_line, " ");
                        mmgr_line_put_right(output_line, orior_raster_channel_name((OriorRasterChannel)channel), 14u);
                        mmgr_line_put(output_line, " ");
                        mmgr_line_put_right(output_line, "-", 10u);
                        mmgr_line_put(output_line, " ");
                        mmgr_line_put_right(output_line, "-", 12u);
                        mmgr_line_put(output_line, " ");
                        mmgr_line_put_right(output_line, "-", 14u);
                        mmgr_line_put(output_line, " ");
                        mmgr_line_put_right(output_line, "ERROR", 10u);
                        mmgr_line_ch(output_line, '\n');
                        platform_line_out_ended();
                    }
                    failed += 1;
                    continue;
                }

                for (embed_word cell = 0u; cell < volume_cells; cell += 1u)
                {
                    seen[cell] = 0u;
                }

                embed_word collisions = 0u;
                const embed_word checked = (alignments < volume_cells) ? alignments : volume_cells;
                for (embed_word at = 0u; at < checked; at += 1u)
                {
                    const embed_word cell = orior_volume_cell_for(&config, at);
                    if (cell >= volume_cells)
                    {
                        collisions += 1u;
                        continue;
                    }
                    seen[cell] += 1u;
                    if (seen[cell] > 1u)
                    {
                        collisions += 1u;
                    }
                }

                embed_word filled = 0u;
                for (embed_word cell = 0u; cell < volume_cells; cell += 1u)
                {
                    if (voxels[cell] != (embed_u8)ORIOR_RASTER_EMPTY)
                    {
                        filled += 1u;
                    }
                }

                const char *agreement = "host only";
                int device_failed = 0;
                if (have_device_volume != 0)
                {
                    if (orior_volume_device(device_voxels, &config, corpus, RASTER_CORPUS, needle, RASTER_NEEDLE,
                                            steered, coarms, EMBED_NULL) == 0)
                    {
                        agreement = "device errored";
                        device_failed = 1;
                    }
                    else if (first_difference(voxels, device_voxels, volume_cells) != volume_cells)
                    {
                        agreement = "DIFFERS";
                        device_failed = 1;
                    }
                    else
                    {
                        agreement = "ok";
                    }
                }

                const int row_ok = (collisions == 0u) && (device_failed == 0);
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "  ");
                    mmgr_line_put_right(output_line, orior_volume_layout_name((OriorVolumeLayout)layout), 16u);
                    mmgr_line_put(output_line, " ");
                    mmgr_line_put_right(output_line, orior_raster_channel_name((OriorRasterChannel)channel), 14u);
                    mmgr_line_put(output_line, " ");
                    mmgr_line_decimal_columns(output_line, filled, 10u);
                    mmgr_line_put(output_line, " ");
                    mmgr_line_decimal_columns(output_line, collisions, 12u);
                    mmgr_line_put(output_line, " ");
                    mmgr_line_put_right(output_line, agreement, 14u);
                    mmgr_line_put(output_line, " ");
                    mmgr_line_put_right(output_line, row_ok ? "ok" : "FAILS", 10u);
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                failed += (row_ok == 0) ? 1 : 0;
            }
        }

        const OriorVolumeConfig sample = {
            volume_edge,      volume_edge, volume_edge, ORIOR_VOLUME_MORTON, ORIOR_CHANNEL_DEATH_LEVEL,
            ORIOR_REDUCE_MAX, 1u};
        if (orior_volume_render_host(voxels, &sample, corpus, RASTER_CORPUS, needle, RASTER_NEEDLE, steered, coarms,
                                     EMBED_NULL) != 0)
        {
            if (orior_volume_write_raw("orior_volume_morton_death.raw", voxels, &sample) == 0)
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "  the volume could not be written");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                failed += 1;
            }
            else
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "\n  wrote orior_volume_morton_death.raw with its sidecar, ");
                mmgr_line_decimal(output_line, volume_cells, 1u);
                mmgr_line_put(output_line, " bytes");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  device volume renderer: ");
            mmgr_line_put(output_line, (orior_volume_device_available() != 0) ? "present" : "absent, host only");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    platform_cell_released(voxels, platform_place_g_program_owner);
    platform_cell_released(device_voxels, platform_place_g_program_owner);
    platform_cell_released(seen, platform_place_g_program_owner);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_decimal_signed(output_line, failed);
        mmgr_line_put(output_line, " check(s) failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(host_pixels, platform_place_g_program_owner);
    platform_cell_released(device_pixels, platform_place_g_program_owner);
    platform_cell_released(survivors, platform_place_g_program_owner);
    return (failed == 0) ? 0 : 1;
}
