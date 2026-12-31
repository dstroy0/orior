// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// orior_raster_reduce_test.c: the host raster and volume reduce a 0 byte the way the device's identity seed does
#include "embed_types.h"
#include "orior_raster.h"
#include "platform/platform.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void reduce_check(int passed, const char *what, unsigned int first, unsigned int second)
{
    s_checks += 1u;
    if (passed != 0)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  passed: ");
        mmgr_line_put(output_line, what);
        mmgr_line_put(output_line, " (");
        mmgr_line_decimal(output_line, first, 1u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, second, 1u);
        mmgr_line_put(output_line, ")");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_put(output_line, " (");
            mmgr_line_decimal(output_line, first, 1u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, second, 1u);
            mmgr_line_put(output_line, ")");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        s_failed += 1u;
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    // Eight alignments of a 2-byte needle over nine bytes. Positioned in rows over two cells, cell 0 takes the bytes 0,
    // 9, 7, 5 and cell 1 takes 0, 3, 4, 6. A 0 comes first in each. Positioned in slabs over two voxels, voxel 0
    // takes 0, 7, 0, 4 and voxel 1 takes 9, 5, 3, 6
    const embed_u8 corpus[9] = {0u, 9u, 7u, 5u, 0u, 3u, 4u, 6u, 1u};
    const embed_u8 needle[2] = {1u, 1u};
    OriorRasterConfig config = {2u, 1u, ORIOR_LAYOUT_ROWS, ORIOR_CHANNEL_BYTE, ORIOR_REDUCE_MIN, 1u};
    embed_u8 pixels[2] = {0u, 0u};
    int rendered = orior_raster_host(pixels, &config, corpus, 9u, needle, 2u, EMBED_NULL, 0u);
    reduce_check((rendered != 0) && (pixels[0] == 0u) && (pixels[1] == 0u),
                 "the raster's minimum retains a 0 byte that arrives first", pixels[0], pixels[1]);
    config.reduce = ORIOR_REDUCE_MAX;
    rendered = orior_raster_host(pixels, &config, corpus, 9u, needle, 2u, EMBED_NULL, 0u);
    reduce_check((rendered != 0) && (pixels[0] == 9u) && (pixels[1] == 6u),
                 "the raster's max over the same bytes is 9 and 6", pixels[0], pixels[1]);
    OriorVolumeConfig volume = {2u, 1u, 1u, ORIOR_VOLUME_SLABS, ORIOR_CHANNEL_BYTE, ORIOR_REDUCE_MIN, 1u};
    embed_u8 voxels[2] = {0u, 0u};
    rendered = orior_volume_render_host(voxels, &volume, corpus, 9u, needle, 2u, EMBED_NULL, 0u, EMBED_NULL);
    reduce_check((rendered != 0) && (voxels[0] == 0u) && (voxels[1] == 3u),
                 "the volume's minimum retains a 0 byte that arrives first and again later", voxels[0], voxels[1]);
    // sixteen cells and eight alignments: the cells nothing reaches write ORIOR_RASTER_EMPTY
    embed_u8 wide[16];
    const OriorRasterConfig sparse = {16u, 1u, ORIOR_LAYOUT_ROWS, ORIOR_CHANNEL_BYTE, ORIOR_REDUCE_MIN, 1u};
    rendered = orior_raster_host(wide, &sparse, corpus, 9u, needle, 2u, EMBED_NULL, 0u);
    unsigned int empty = 0u;
    for (unsigned int cell = 0u; cell < 16u; cell += 1u)
    {
        empty += (wide[cell] == (embed_u8)ORIOR_RASTER_EMPTY) ? 1u : 0u;
    }
    // the eight alignments land on cells 0, 2, ..., 14; of those, two contain the byte 0
    reduce_check((rendered != 0) && (empty == 10u) && (wide[2] == 9u), "a raster wider than its alignments", empty,
                 wide[2]);
    // the products are 2^64 and 2^65 + 1, which a word holds as 0 and as 1
    pixels[0] = 77u;
    const OriorRasterConfig zero = {(embed_word)1u << 32u, (embed_word)1u << 32u, ORIOR_LAYOUT_ROWS,
                                    ORIOR_CHANNEL_BYTE,    ORIOR_REDUCE_MIN,      1u};
    const OriorRasterConfig one = {3u, 0xAAAAAAAAAAAAAAABULL, ORIOR_LAYOUT_ROWS, ORIOR_CHANNEL_BYTE, ORIOR_REDUCE_MIN,
                                   1u};
    rendered = orior_raster_host(pixels, &zero, corpus, 9u, needle, 2u, EMBED_NULL, 0u) +
               orior_raster_host(pixels, &one, corpus, 9u, needle, 2u, EMBED_NULL, 0u);
    reduce_check((rendered == 0) && (pixels[0] == 77u), "a raster of more cells than a word counts is refused",
                 (unsigned int)rendered, pixels[0]);
    voxels[0] = 77u;
    volume.width = 3u;
    volume.height = 0xAAAAAAAAAAAAAAABULL;
    volume.depth = 1u;
    rendered = orior_volume_render_host(voxels, &volume, corpus, 9u, needle, 2u, EMBED_NULL, 0u, EMBED_NULL);
    reduce_check((rendered == 0) && (voxels[0] == 77u), "a volume of more voxels than a word counts is refused",
                 (unsigned int)rendered, voxels[0]);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  orior_raster reduce test: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
