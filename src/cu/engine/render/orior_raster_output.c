// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// orior_raster_output.c: the PGM, the volume and the device entry points
#include "embed_types.h"
#include "file_defs/qry/writer/qry_member.h"
#include "orior_raster_internal.h"
#include "platform/platform.h"

// The bytes of a PGM header at max. The header is "P5\n", then two counts of 20 digits at max with a space between.
// Then come "\n255\n" and the terminator of the line
#define ORIOR_RASTER_PGM_HEAD_BYTES 64u

// The bytes of the notes of a volume at max. The notes have a fixed text, and the call refuses notes that do not fit
#define ORIOR_VOLUME_NOTES_BYTES 1024u

int orior_raster_write_pgm(const char *path, const embed_u8 *pixels, embed_word width, embed_word height)
{
    if ((path == EMBED_NULL) || (pixels == EMBED_NULL))
    {
        return 0;
    }

    // a size that an embed_word does not count has no file
    const embed_word cells = orior_raster_cells(width, height, 1u);
    if (cells == 0u)
    {
        return 0;
    }
    // the file in one cell of the temporary tier, at the count of its bytes: the header, then the pixels
    const unsigned long long bytes = (unsigned long long)ORIOR_RASTER_PGM_HEAD_BYTES + cells;
    char *const file =
        (char *)platform_cell_taken(bytes, (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (file == EMBED_NULL)
    {
        return 0;
    }
    // the PGM header: the magic, the width and height, and the largest gray value
    VerbaLinea line = mmgr_line_over(file, (embed_word)bytes);
    mmgr_line_put(&line, "P5\n");
    mmgr_line_decimal(&line, width, 1u);
    mmgr_line_put(&line, " ");
    mmgr_line_decimal(&line, height, 1u);
    mmgr_line_put(&line, "\n255\n");
    (void)mmgr_line_put_n(&line, (const char *)pixels, cells);
    const int written = (mmgr_line_ok(&line) != 0) && (qry_member_written(path, file, line.at) != 0ULL);
    platform_cell_released(file, (unsigned int)platform_place_g_engine_owner);
    return written ? 1 : 0;
}

const char *orior_volume_layout_name(OriorVolumeLayout layout)
{
    if (layout == ORIOR_VOLUME_SLABS)
    {
        return "slabs";
    }
    if (layout == ORIOR_VOLUME_BOUSTRO)
    {
        return "boustrophedon";
    }
    if (layout == ORIOR_VOLUME_MORTON)
    {
        return "morton";
    }
    if (layout == ORIOR_VOLUME_HELIX)
    {
        return "helix";
    }
    return "unknown";
}

/**
 * @brief Whether a value is a power of two and not zero.
 *
 * @param[in] value The extent to test.
 * @return          1 where the value is a power of two, 0 otherwise.
 */
static int volume_is_power_of_two(embed_word value)
{
    return ((value != 0u) && ((value & (value - 1u)) == 0u)) ? 1 : 0;
}

embed_word orior_volume_cell_for(const OriorVolumeConfig *config, embed_word alignment)
{
    if (config == EMBED_NULL)
    {
        return 0u;
    }

    const embed_word width = config->width;
    const embed_word height = config->height;
    const embed_word depth = config->depth;
    // A volume with no cells, or with more cells than an embed_word counts, has no block to map into. Its product would
    // wrap, and a wrap to 0 would divide by zero below
    const embed_word cells = orior_raster_cells(width, height, depth);
    if (cells == 0u)
    {
        return 0u;
    }

    // Out of range folds back into the block. Every layout below is a bijection on `[0, cells)`,
    // and an alignment count above the block size must land at some place. A wrap keeps the map
    // total, and this comment states it, so that an out of bounds write does not decide it.
    const embed_word at = alignment % cells;
    const embed_word sheet = width * height;

    switch (config->layout)
    {
    case ORIOR_VOLUME_SLABS: {
        return at;
    }
    case ORIOR_VOLUME_BOUSTRO: {
        const embed_word slab = at / sheet;
        const embed_word within = at % sheet;
        embed_word row = within / width;
        embed_word column = within % width;

        // Reverse every other row, then reverse the row order of every other slab. Consecutive
        // alignments stay adjacent across a row boundary and across a slab boundary both.
        if ((row % 2u) == 1u)
        {
            column = (width - 1u) - column;
        }
        if ((slab % 2u) == 1u)
        {
            row = (height - 1u) - row;
        }
        return (slab * sheet) + (row * width) + column;
    }
    case ORIOR_VOLUME_MORTON: {
        // An error, and no new map, where the extents are not powers of two. The interleave is
        // a bijection only then. A silent fallback would make two configurations render the
        // same, while they report different layouts.
        if ((volume_is_power_of_two(width) == 0) || (volume_is_power_of_two(height) == 0) ||
            (volume_is_power_of_two(depth) == 0))
        {
            return cells;
        }

        embed_word x = 0u;
        embed_word y = 0u;
        embed_word z = 0u;
        // each axis takes a bit in its turn, and an axis with no bit left takes none
        embed_word left = at;
        for (embed_word bit = 1u; (bit < width) || (bit < height) || (bit < depth); bit <<= 1u)
        {
            if (bit < width)
            {
                x |= (left & 1u) * bit;
                left >>= 1u;
            }
            if (bit < height)
            {
                y |= (left & 1u) * bit;
                left >>= 1u;
            }
            if (bit < depth)
            {
                z |= (left & 1u) * bit;
                left >>= 1u;
            }
        }
        return (z * sheet) + (y * width) + x;
    }
    case ORIOR_VOLUME_HELIX: {
        const embed_word slab = at / sheet;
        const embed_word within = at % sheet;
        const embed_word row = within / width;
        const embed_word column = (within + slab) % width;

        // A shear by the depth index. An add of the slab to the column is a bijection on each row,
        // because it is an addition modulo the width. Thus a feature at a fixed corpus offset
        // advances one column for each slab, and winds through the block.
        return (slab * sheet) + (row * width) + column;
    }
    default: {
        return cells;
    }
    }
}

int orior_volume_render_host(embed_u8 *voxels, const OriorVolumeConfig *config, const embed_u8 *corpus,
                             embed_word corpus_len, const embed_u8 *needle, embed_word needle_len,
                             const OriorRasterProbe *probes, embed_word probe_count, const void *census_in)
{
    // RESERVED, NOT READ, AND NOT DELETED. The call builds the census below from `corpus`, and
    // discards one that a caller supplied. The parameter stays, because a tunable with no reader is
    // an integration point and not dead weight. The header states that at the declaration. It is
    // not the rarity source.
    (void)census_in;

    if ((voxels == EMBED_NULL) || (config == EMBED_NULL) || (corpus == EMBED_NULL) || (needle == EMBED_NULL) ||
        (needle_len == 0u) || (needle_len > corpus_len))
    {
        return 0;
    }
    if ((probes == EMBED_NULL) && (probe_count != 0u))
    {
        return 0;
    }

    const embed_word cells = orior_raster_cells(config->width, config->height, config->depth);
    if (cells == 0u)
    {
        return 0;
    }
    // which cells an alignment reached; a cell nothing reaches writes ORIOR_RASTER_EMPTY
    embed_u8 *const filled =
        (embed_u8 *)platform_cell_cleared((unsigned long long)(cells), (unsigned long long)(1u),
                                          (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (filled == EMBED_NULL)
    {
        return 0;
    }
    for (embed_word cell = 0u; cell < cells; cell += 1u)
    {
        voxels[cell] = (embed_u8)ORIOR_RASTER_EMPTY;
    }

    // The channel, the gain and the reduce rule belong to the raster, and the call reads them
    // through a raster configuration that it builds here. A second build of them for three
    // dimensions would be a second copy of a decision that has one place. The two copies would
    // answer differently the first time that a change adds a channel to one of them.
    const OriorRasterConfig flat = {config->width,   config->height, ORIOR_LAYOUT_ROWS,
                                    config->channel, config->reduce, config->gain};

    OriorRasterCensus census;
    raster_census(&census, corpus, corpus_len);

    const embed_word alignments = (corpus_len - needle_len) + 1u;
    for (embed_word at = 0u; at < alignments; at += 1u)
    {
        const embed_word cell = orior_volume_cell_for(config, at);
        if (cell >= cells)
        {
            // The layout gave an error on this configuration. The same error on every alignment
            // shows the error as an empty volume, and not as a partial one.
            platform_cell_released(filled, (unsigned int)platform_place_g_engine_owner);
            return 0;
        }

        const embed_u8 value = orior_raster_sample(&flat, corpus, needle, needle_len, probes, probe_count, at,
                                                   census.occurrences, census.total);
        raster_reduce(voxels, filled, cell, value, config->reduce);
    }
    platform_cell_released(filled, (unsigned int)platform_place_g_engine_owner);
    return 1;
}

int orior_volume_render(embed_u8 *voxels, const OriorVolumeConfig *config, const embed_u8 *corpus,
                        embed_word corpus_len, const embed_u8 *needle, embed_word needle_len,
                        const OriorRasterProbe *probes, embed_word probe_count, const void *census)
{
    // DEVICE FIRST WHERE THERE IS ONE, exactly as orior_raster_render does for a sheet. Both arms
    // produce the same bytes. This is a performance choice and never a correctness one.
    if ((orior_volume_device_available() != 0) &&
        (orior_volume_device(voxels, config, corpus, corpus_len, needle, needle_len, probes, probe_count, census) != 0))
    {
        return 1;
    }
    return orior_volume_render_host(voxels, config, corpus, corpus_len, needle, needle_len, probes, probe_count,
                                    census);
}

int orior_volume_write_raw(const char *path, const embed_u8 *voxels, const OriorVolumeConfig *config)
{
    if ((path == EMBED_NULL) || (voxels == EMBED_NULL) || (config == EMBED_NULL))
    {
        return 0;
    }

    // the voxels are one block already, and they go whole to the run's writer
    const embed_word cells = orior_raster_cells(config->width, config->height, config->depth);
    if (cells == 0u)
    {
        return 0;
    }
    if (qry_member_written(path, voxels, cells) == 0ULL)
    {
        return 0;
    }

    // The sidecar, because Netpbm has no volume container, and a new one would make this tree the
    // only reader of its own output. A generated file states that a program made it, and names that
    // program. A person who finds the .raw alone can then find out what to do with it.
    char sidecar[512];
    VerbaLinea formed_line_1 = mmgr_line_over(sidecar, EMBED_SIZEOF(sidecar));
    mmgr_line_put(&formed_line_1, path);
    mmgr_line_put(&formed_line_1, ".txt");
    (void)mmgr_line_finish(&formed_line_1);
    const int used = (int)formed_line_1.at;
    if ((used <= 0) || ((embed_word)used >= EMBED_SIZEOF(sidecar)))
    {
        return 0;
    }

    char text[ORIOR_VOLUME_NOTES_BYTES];
    VerbaLinea notes = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&notes, "generated by orior_volume_write_raw in the engine's render/orior_raster_*.c\n");
    mmgr_line_put(&notes, "format raw unsigned 8 bit, x fastest then y then z, no header, no padding\n");
    mmgr_line_put(&notes, "width ");
    mmgr_line_decimal(&notes, config->width, 1u);
    mmgr_line_put(&notes, "\nheight ");
    mmgr_line_decimal(&notes, config->height, 1u);
    mmgr_line_put(&notes, "\ndepth ");
    mmgr_line_decimal(&notes, config->depth, 1u);
    mmgr_line_put(&notes, "\nbytes ");
    mmgr_line_decimal(&notes, cells, 1u);
    mmgr_line_put(&notes, "\nlayout ");
    mmgr_line_put(&notes, orior_volume_layout_name(config->layout));
    mmgr_line_put(&notes, "\nchannel ");
    mmgr_line_put(&notes, orior_raster_channel_name(config->channel));
    mmgr_line_put(&notes, "\nreduce ");
    mmgr_line_put(&notes, (config->reduce == ORIOR_REDUCE_MAX) ? "max" : "min");
    mmgr_line_put(&notes, "\ngain ");
    mmgr_line_decimal(&notes, (unsigned)config->gain, 1u);
    mmgr_line_put(&notes, "\n");
    return ((mmgr_line_ok(&notes) != 0) && (qry_member_written(sidecar, text, notes.at) != 0ULL)) ? 1 : 0;
}

#if !defined(ORIOR_RASTER_HAVE_CUDA) || !ORIOR_RASTER_HAVE_CUDA

/* BOTH ARMS DEFINED. A build without the device renderer still carries these symbols. A driver
 * written against both arms links and runs against either. A caller checks that the available
 * test returns zero before it calls the other. The other then gives an error, and does not
 * pretend. */

int orior_raster_device_available(void)
{
    return 0;
}

// the host's stand-in for the device's render, which writes the pixels through this same signature
int orior_raster_device(embed_u8 *pixels, const OriorRasterConfig *config, const embed_u8 *corpus, // NOSONAR
                        embed_word corpus_len, const embed_u8 *needle, embed_word needle_len,
                        const OriorRasterProbe *probes, embed_word probe_count)
{
    (void)pixels;
    (void)config;
    (void)corpus;
    (void)corpus_len;
    (void)needle;
    (void)needle_len;
    (void)probes;
    (void)probe_count;
    return 0;
}

int orior_volume_device_available(void)
{
    return 0;
}

// the host's stand-in for the device's render, which writes the voxels through this same signature
int orior_volume_device(embed_u8 *voxels, const OriorVolumeConfig *config, const embed_u8 *corpus, // NOSONAR
                        embed_word corpus_len, const embed_u8 *needle, embed_word needle_len,
                        const OriorRasterProbe *probes, embed_word probe_count, const void *census)
{
    (void)voxels;
    (void)config;
    (void)corpus;
    (void)corpus_len;
    (void)needle;
    (void)needle_len;
    (void)probes;
    (void)probe_count;
    (void)census;
    return 0;
}

#endif
