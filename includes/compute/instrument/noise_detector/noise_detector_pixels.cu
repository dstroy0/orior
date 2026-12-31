// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_detector_pixels.cu: the noise table and pixel noise
#include "file_defs/qry/writer/qry_member.h"
#include "memoria_operor/memoria_operor.h"
#include "noise_detector_internal.h"
#include "platform/platform.h"

int noise_table_open(const char *set, const char *file, const char *header, char path[ENGINE_PATH_CAPACITY],
                     PlatformText *table, unsigned int place, EngineError *error)
{
    VerbaLinea formed_line_1 = mmgr_line_over(path, ENGINE_PATH_CAPACITY);
    mmgr_line_put(&formed_line_1, set);
    mmgr_line_put(&formed_line_1, "/");
    mmgr_line_put(&formed_line_1, file);
    (void)mmgr_line_finish(&formed_line_1);
    const int named = (mmgr_line_ok(&formed_line_1) != 0) && (formed_line_1.at != 0u);
    noise_table_begun(table, place);
    mmgr_line_put(noise_table_line(table), header);
    return NOISE_DETECTOR_CHECK(named, set, error, ENGINE_ERROR_REQUEST) &&
           NOISE_DETECTOR_IO(mmgr_line_ok(noise_table_line(table)) != 0, path, error);
}

int noise_table_closed(PlatformText *table, const char *path, int whole, EngineError *error)
{
    // a table of the movable tier goes to the writer as one block of the temporary tier
    const char *const bytes = whole ? platform_text_bytes(table) : EMBED_NULL;
    const int written = (bytes != EMBED_NULL) && (mmgr_line_ok(noise_table_line(table)) != 0) &&
                        (qry_member_written(path, bytes, platform_text_size(table)) != 0);
    platform_text_ended(table);
    return whole ? NOISE_DETECTOR_IO(written, path, error) : 0;
}

extern "C" long noise_clips_set(const NoiseSetRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return NOISE_DETECTOR_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned int place = request->place;
    const NoiseSettings *const settings = request->settings;
    static const char *const files[NOISE_CLIPS_TABLES] = {"noise_clips.tsv", "noise_values.tsv", "noise_spikes.tsv"};
    static const char *const headers[NOISE_CLIPS_TABLES] = {
        "sample\tleast\tmax\tnever_present_between\tat_zero\tat_top\tconstant\tconstant_zero\tconstant_top\tz_least"
        "\tz_max\ty_least\ty_max\tx_least\tx_max\n",
        "sample\tvalue\tcount\tconstant_voxels\n",
        "sample\tlowest_mean\ttriples\tspikes_16\tdips_16\tspikes_32\tdips_32\tspikes_64\tdips_64\tspikes_128"
        "\tdips_128\n"};
    char paths[NOISE_CLIPS_TABLES][ENGINE_PATH_CAPACITY];
    // each table zero until it begins, which a text ends as it is
    PlatformText tables[NOISE_CLIPS_TABLES] = {};
    int ok = NOISE_DETECTOR_CHECK((request->set != EMBED_NULL) && (request->samples != EMBED_NULL) &&
                                      (request->load != EMBED_NULL) && noise_settings_valid(request->settings),
                                  request, error, ENGINE_ERROR_REQUEST);
    for (unsigned int type = 0u; ok && (type < NOISE_CLIPS_TABLES); type += 1u)
    {
        ok = noise_table_open(request->set, files[type], headers[type], paths[type], &tables[type], place, error);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  clips: every value counted; the voxel-frames at 0 and at the lane's top, 65535; "
                                   "the voxels whose every frame is one value, and the box they sit in");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  and each frame against the frames beside it: a spike clears both from above by "
                                   "16, 32, 64 or 128, a dip from below (symmetric noise gives them equal)");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    NoiseClips *const clips =
        (NoiseClips *)platform_cell_taken(EMBED_SIZEOF(NoiseClips), place, PLATFORM_TIER_TEMPORARY);
    ok = ok && NOISE_DETECTOR_CHECK(clips != EMBED_NULL, &clips, error, ENGINE_ERROR_RESOURCE);
    const unsigned long long began = platform_epoch_microseconds();
    for (unsigned int sample = 0u; ok && (sample < request->count); sample += 1u)
    {
        const char *const name = request->samples[sample];
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        unsigned short *volume = EMBED_NULL;
        ok = NOISE_DETECTOR_CHECK(request->load(request->set, name, extent, &volume, error) == 0L, name, error,
                                  ENGINE_ERROR_REQUEST) &&
             (noise_clips_sample(volume, extent, clips, place, error) == 0L);
        platform_cell_released(volume, place);
        ok = ok && NOISE_DETECTOR_IO(noise_clips_rows(tables, name, clips) != 0, paths[NOISE_TABLE_CLIPS], error);
        if (ok != 0)
        {
            noise_clips_summary(name, settings, clips);
        }
    }
    platform_cell_released(clips, place);
    for (unsigned int type = 0u; type < NOISE_CLIPS_TABLES; type += 1u)
    {
        ok = noise_table_closed(&tables[type], paths[type], ok, error);
    }
    if (ok != 0)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  clips: ");
        mmgr_line_decimal(output_line, request->count, 1u);
        mmgr_line_put(output_line, " samples in ");
        mmgr_line_decimal(output_line, (platform_epoch_microseconds() - began) / 1000ULL, 1u);
        mmgr_line_put(output_line, " ms; the counts are in ");
        mmgr_line_put(output_line, paths[NOISE_TABLE_CLIPS]);
        mmgr_line_put(output_line, ", ");
        mmgr_line_put(output_line, paths[NOISE_TABLE_VALUES]);
        mmgr_line_put(output_line, " and ");
        mmgr_line_put(output_line, paths[NOISE_TABLE_SPIKES]);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (ok != 0) ? 0L : NOISE_DETECTOR_ERROR;
}

// the pixel maps' halves: the z planes below the middle, then those from it up
#define NOISE_PIXEL_HALVES 2u

// each pixel and half contains its static voxels, their values summed over the frames, and their frame differences
// squared and summed
#define NOISE_PIXEL_VOXELS 0u

#define NOISE_PIXEL_VALUES 1u

#define NOISE_PIXEL_SQUARES 2u

#define NOISE_PIXEL_SUMS 3u

#define NOISE_PIXEL_CELLS(plane_voxels_) ((plane_voxels_) * NOISE_PIXEL_HALVES * NOISE_PIXEL_SUMS)

// 1 where the volume has two frames and a voxel, and a word holds the squares of a pixel. They total at max the
// voxel-frames of the sample times 65535 squared
static int noise_pixels_bounded(const unsigned long long extent[4])
{
    const unsigned long long frames = extent[0];
    const unsigned long long voxels = noise_frame_voxels(extent);
    return (frames >= 2ULL) && (voxels != 0ULL) && (frames <= (~0ULL / voxels)) &&
           ((frames * voxels) <= (~0ULL / (65535ULL * 65535ULL)));
}

// Every camera pixel's static voxels in each half of the z planes. The code counts them, sums their values over the
// frames, and squares and sums their frame differences. A voxel's pixel is its (y, x). Every z plane of a light sheet
// stack is one exposure of the same pixels. A fixed pattern, a hot pixel or a dust shadow repeats in both halves, and
// the cells, which differ between the halves, do not.
static long noise_pixels_sample(const unsigned short *volume, const unsigned long long extent[4],
                                const NoiseSettings *settings, unsigned long long *maps, unsigned long long *ceiling,
                                unsigned int place, EngineError *error)
{
    const unsigned long long frames = extent[0];
    const unsigned long long depth = extent[1];
    // the caller bounds the extent (noise_pixels_bounded), thus no product wraps
    const unsigned long long plane_voxels = extent[2] * extent[3];
    const unsigned long long voxels = depth * plane_voxels;
    unsigned char *const mask =
        (unsigned char *)platform_cell_taken((embed_word)voxels, place, PLATFORM_TIER_TEMPORARY);
    int ok = NOISE_DETECTOR_CHECK(mask != EMBED_NULL, &mask, error, ENGINE_ERROR_RESOURCE) &&
             NOISE_DETECTOR_CHECK(noise_static_mask(volume, frames, voxels, settings, 0u, mask, ceiling, place) != 0,
                                  mask, error, ENGINE_ERROR_RESOURCE);
    if (ok != 0)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = maps,
                   .bytes = (embed_word)NOISE_PIXEL_CELLS(plane_voxels) * EMBED_SIZEOF(unsigned long long), .val = 0);
        const unsigned long long middle = depth / 2ULL;
        // frame by frame and plane by plane. The code reads the volume in order, and the first frame also counts the
        // voxels
        for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
        {
            for (unsigned long long z = 0ULL; z < depth; z += 1ULL)
            {
                const unsigned long long half = (z < middle) ? 0ULL : 1ULL;
                const unsigned char *const plane_mask = &mask[z * plane_voxels];
                const unsigned short *const lanes = &volume[(frame * voxels) + (z * plane_voxels)];
                // the same plane one frame earlier; the first frame has none and reads itself
                const unsigned short *const earlier =
                    (frame != 0ULL) ? &volume[((frame - 1ULL) * voxels) + (z * plane_voxels)] : lanes;
                for (unsigned long long pixel = 0ULL; pixel < plane_voxels; pixel += 1ULL)
                {
                    if (plane_mask[pixel] == 0u)
                    {
                        continue;
                    }
                    unsigned long long *const cell = &maps[((pixel * NOISE_PIXEL_HALVES) + half) * NOISE_PIXEL_SUMS];
                    cell[NOISE_PIXEL_VOXELS] += (frame == 0ULL) ? 1ULL : 0ULL;
                    cell[NOISE_PIXEL_VALUES] += lanes[pixel];
                    if (frame != 0ULL)
                    {
                        const long long moved = (long long)lanes[pixel] - (long long)earlier[pixel];
                        // a square is never negative. It re-signs to unsigned long long exactly
                        cell[NOISE_PIXEL_SQUARES] += (unsigned long long)(moved * moved);
                    }
                }
            }
        }
    }
    platform_cell_released(mask, place);
    return (ok != 0) ? 0L : NOISE_DETECTOR_ERROR;
}

static int noise_pixels_rows(PlatformText *table, const char *name, const unsigned long long extent[4],
                             const unsigned long long *maps)
{
    const unsigned long long width = extent[3];
    const unsigned long long plane_voxels = extent[2] * width;
    int ok = 1;
    for (unsigned long long pixel = 0ULL; ok && (pixel < plane_voxels); pixel += 1ULL)
    {
        const unsigned long long *const lower = &maps[(pixel * NOISE_PIXEL_HALVES) * NOISE_PIXEL_SUMS];
        const unsigned long long *const upper = &lower[NOISE_PIXEL_SUMS];
        if ((lower[NOISE_PIXEL_VOXELS] == 0ULL) && (upper[NOISE_PIXEL_VOXELS] == 0ULL))
        {
            continue;
        }
        unsigned long long formed_mark_1;
        ok = (formed_mark_1 = noise_table_mark(table), mmgr_line_put(noise_table_line(table), name),
              mmgr_line_put(noise_table_line(table), "\t"),
              mmgr_line_decimal(noise_table_line(table), pixel / width, 1u),
              mmgr_line_put(noise_table_line(table), "\t"),
              mmgr_line_decimal(noise_table_line(table), pixel % width, 1u),
              mmgr_line_put(noise_table_line(table), "\t"),
              mmgr_line_decimal(noise_table_line(table), lower[NOISE_PIXEL_VOXELS], 1u),
              mmgr_line_put(noise_table_line(table), "\t"),
              mmgr_line_decimal(noise_table_line(table), lower[NOISE_PIXEL_VALUES], 1u),
              mmgr_line_put(noise_table_line(table), "\t"),
              mmgr_line_decimal(noise_table_line(table), lower[NOISE_PIXEL_SQUARES], 1u),
              mmgr_line_put(noise_table_line(table), "\t"),
              mmgr_line_decimal(noise_table_line(table), upper[NOISE_PIXEL_VOXELS], 1u),
              mmgr_line_put(noise_table_line(table), "\t"),
              mmgr_line_decimal(noise_table_line(table), upper[NOISE_PIXEL_VALUES], 1u),
              mmgr_line_put(noise_table_line(table), "\t"),
              mmgr_line_decimal(noise_table_line(table), upper[NOISE_PIXEL_SQUARES], 1u),
              mmgr_line_put(noise_table_line(table), "\n"), noise_table_written_since(table, formed_mark_1)) > 0;
    }
    return ok;
}

extern "C" long noise_pixels_set(const NoiseSetRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return NOISE_DETECTOR_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned int place = request->place;
    const NoiseSettings *const settings = request->settings;
    char path[ENGINE_PATH_CAPACITY];
    // the table zero until it begins, which a text ends as it is
    PlatformText table = {};
    int ok = NOISE_DETECTOR_CHECK((request->set != EMBED_NULL) && (request->samples != EMBED_NULL) &&
                                      (request->load != EMBED_NULL) && noise_settings_valid(request->settings),
                                  request, error, ENGINE_ERROR_REQUEST) &&
             noise_table_open(request->set, "noise_pixels.tsv",
                              "sample\ty\tx\tlower_voxels\tlower_values\tlower_squares\tupper_voxels\tupper_values"
                              "\tupper_squares\n",
                              path, &table, place, error);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  pixels: every camera pixel's static voxels (");
        noise_share_put(output_line, settings);
        mmgr_line_put(output_line, " and never touch either end of the lane), counted, their values summed and their "
                                   "frame differences squared, in the z planes below the middle and from it up");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const unsigned long long began = platform_epoch_microseconds();
    unsigned long long *maps = EMBED_NULL;
    unsigned long long max_cells = 0ULL;
    for (unsigned int sample = 0u; ok && (sample < request->count); sample += 1u)
    {
        const char *const name = request->samples[sample];
        unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        unsigned short *volume = EMBED_NULL;
        ok = NOISE_DETECTOR_CHECK(request->load(request->set, name, extent, &volume, error) == 0L, name, error,
                                  ENGINE_ERROR_REQUEST) &&
             NOISE_DETECTOR_CHECK(noise_pixels_bounded(extent), extent, error, ENGINE_ERROR_REQUEST);
        const unsigned long long cells = (ok != 0) ? NOISE_PIXEL_CELLS(extent[2] * extent[3]) : 0ULL;
        // the maps grow to the widest plane the set contains
        if (ok && (cells > max_cells))
        {
            platform_cell_released(maps, place);
            maps = (unsigned long long *)platform_cell_taken((embed_word)cells * EMBED_SIZEOF(unsigned long long),
                                                             place, PLATFORM_TIER_TEMPORARY);
            max_cells = (maps != EMBED_NULL) ? cells : 0ULL;
            ok = NOISE_DETECTOR_CHECK(maps != EMBED_NULL, &maps, error, ENGINE_ERROR_RESOURCE);
        }
        unsigned long long ceiling = 0ULL;
        ok = ok && (noise_pixels_sample(volume, extent, settings, maps, &ceiling, place, error) == 0L);
        platform_cell_released(volume, place);
        ok = ok && NOISE_DETECTOR_IO(noise_pixels_rows(&table, name, extent, maps) != 0, path, error);
        if (ok != 0)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  ");
                mmgr_line_put_columns(output_line, name, 24u);
                mmgr_line_put(output_line, " static means up to ");
                mmgr_line_decimal(output_line, ceiling, 1u);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            platform_line_flushed();
        }
    }
    platform_cell_released(maps, place);
    ok = noise_table_closed(&table, path, ok, error);
    if (ok != 0)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  pixels: ");
        mmgr_line_decimal(output_line, request->count, 1u);
        mmgr_line_put(output_line, " samples in ");
        mmgr_line_decimal(output_line, (platform_epoch_microseconds() - began) / 1000ULL, 1u);
        mmgr_line_put(output_line, " ms; every pixel's sums are in ");
        mmgr_line_put(output_line, path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (ok != 0) ? 0L : NOISE_DETECTOR_ERROR;
}
