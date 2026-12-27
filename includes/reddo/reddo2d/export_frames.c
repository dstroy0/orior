// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_frames.c: the frames of an export kept for a texture atlas. The streams grow on a text of the movable tier.
// The packer asks for one image at once, and its stream then goes back to pixels
#include "export_frames.h"

#include "../../codecs/deflate/deflate.h"
#include "../../codecs/inflate/inflate.h"
#include "../../graphics/raster/raster_resampled.h"
#include "../../platform/platform_pool.h"
#include "atlas.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "folder_images.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of the streams at most
#define FRAMES_BYTES (1ULL << 30u)
// the work of the matcher on a stream, the least one, as a stream lives as long as the export
#define FRAMES_LEVEL 1u

unsigned int export_frames_begun(const ExportFramesCfg *args)
{
    ExportFrames *const frames = args->frames;
    *frames = (ExportFrames){.room = args->count, .owner = args->owner};
    // the frames of an export are 2^20 at most, and their records fit a size
    const embed_word streams = (embed_word)args->count * EMBED_SIZEOF(*frames->streams);
    const embed_word images = (embed_word)args->count * EMBED_SIZEOF(Reddo2dAtlasImage);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(streams + images, args->owner);
    // the place of an owner is a row of the list of owners, which an unsigned int holds
    platform_text_begun(&frames->text, FRAMES_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_MOVABLE);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    frames->streams = (unsigned long long (*)[2])(void *)cell;
    frames->images = (Reddo2dAtlasImage *)(void *)(cell + streams);
    return REDDO2D_READ;
}

// the bytes `bytes` of the raster `context` from `from` on, for the deflate
static void frames_filled(void *context, void *room, unsigned long long from, unsigned long long bytes,
                          unsigned char *to)
{
    const Raster *const raster = (const Raster *)context;
    (void)room;
    // the bytes of a raster fit a size
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = (const unsigned char *)(const void *)raster->pixels + from,
               .bytes = (embed_word)bytes);
}

unsigned int export_frames_put(const ExportFramesCfg *args)
{
    ExportFrames *const frames = args->frames;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    if (length >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    if (frames->count >= frames->room)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dAtlasImage image = {.index = REDDO2D_ATLAS_NO_INDEX,
                               .width = args->raster->width,
                               .height = args->raster->height,
                               .covered = 1u,
                               .whole = 1u};
    const embed_word named =
        (args->indexed != 0u) ? reddo2d_folder_image_index(args->name, length, &image.index) : length;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = image.name, .src = args->name, .bytes = named);
    Raster raster = *args->raster;
    unsigned int adler = 0u;
    // both sides widen before the product
    const long long bytes = deflate_raw_encode(
        &(DeflateRequest){.filled = frames_filled,
                          .context = &raster,
                          .in_bytes = (unsigned long long)raster.width * raster.height * EMBED_SIZEOF(Color),
                          .out = args->out,
                          .out_capacity = args->bytes,
                          .adler_out = &adler,
                          .level = FRAMES_LEVEL});
    if (bytes == ENGINE_BYTES_ERROR)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long *const stream = frames->streams[frames->count];
    stream[0] = platform_text_size(&frames->text);
    // a count that is not the error is not negative
    stream[1] = (unsigned long long)bytes;
    (void)mmgr_line_put_n(&frames->text.line, (const char *)args->out, (embed_word)stream[1]);
    frames->images[frames->count] = image;
    frames->count += 1u;
    return mmgr_line_ok(&frames->text.line) ? REDDO2D_READ : REDDO2D_TOO_LARGE;
}

// The pixels of the frame `at` into `pixels`, which has the size of the frame. The answer is REDDO2D_READ, or
// REDDO2D_NO_CELL where the pool has no cell for its stream
static unsigned int frames_read(const ExportFrames *frames, unsigned int at, Color *pixels)
{
    const Reddo2dAtlasImage *const image = &frames->images[at];
    const unsigned long long *const stream = frames->streams[at];
    // a stream is inside FRAMES_BYTES, which a size holds
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc((embed_word)stream[1], frames->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned long long bytes = (unsigned long long)image->width * image->height * EMBED_SIZEOF(Color);
    const int whole =
        platform_text_read(&frames->text, stream[0], cell, stream[1]) &&
        (inflate_raw_decode(&(EngineBytesRequest){
             .in = cell, .in_bytes = stream[1], .out = (unsigned char *)(void *)pixels, .out_capacity = bytes}) ==
         (long long)bytes);
    g_platform_guard->buf_release(cell, frames->owner);
    return whole ? REDDO2D_READ : REDDO2D_NO_CELL;
}

// the frame `at` of the ExportFrames `context` drawn as a pack asks for it: Reddo2dAtlasDraw
static unsigned int frames_drawn(void *context, unsigned int at, float scale, unsigned int way, Raster *raster)
{
    // the size of the raster gives the scale
    (void)scale;
    const ExportFrames *const frames = (const ExportFrames *)context;
    const Reddo2dAtlasImage *const image = &frames->images[at];
    if ((raster->width == image->width) && (raster->height == image->height))
    {
        return frames_read(frames, at, raster->pixels);
    }
    Raster source = {.width = image->width, .height = image->height};
    // a side is REDDO2D_PNG_SIDE at most, and its bytes fit a size
    source.pixels = g_platform_guard->temporary_buf_alloc(
        (embed_word)source.width * source.height * EMBED_SIZEOF(Color), frames->owner);
    if (source.pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned int answer = frames_read(frames, at, source.pixels);
    if (answer == REDDO2D_READ)
    {
        answer =
            (EMBED_CALL(raster_resample.put, RasterResampledCfg, .target = raster, .source = &source, .way = way) != 0u)
                ? REDDO2D_READ
                : REDDO2D_RANGE;
    }
    g_platform_guard->buf_release(source.pixels, frames->owner);
    return answer;
}

unsigned int export_frames_packed(const ExportFramesCfg *args)
{
    ExportFrames *const frames = args->frames;
    const Reddo2dAtlasGroup group = {.settings_read = args->packer_read, .count = frames->count};
    unsigned int refused = REDDO2D_NONE;
    return EMBED_CALL(reddo2d_atlas_pack.packed, Reddo2dAtlasPackCfg, .settings_read = args->packer_read,
                      .images_read = frames->images, .count = frames->count, .groups_read = &group, .groups = 1u,
                      .out = args->folder, .name = args->name, .draw = frames_drawn, .context = frames,
                      .refused_out = &refused, .owner = frames->owner);
}

void export_frames_ended(const ExportFramesCfg *args)
{
    ExportFrames *const frames = args->frames;
    if (frames->streams != EMBED_NULL)
    {
        g_platform_guard->buf_release(frames->streams, frames->owner);
    }
    platform_text_ended(&frames->text);
}
