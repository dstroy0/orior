// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_atlas.c: the pages and the atlas of the images of an export, by the settings of the texture packer. Each scale
// of the settings gives an atlas of its own. A suffix goes after the name of the atlas. With no suffix, the atlases of
// more than one scale go into a folder for each scale.
//
// A group of the art and inline shapes paint at the scale. A PNG goes to its scaled size by the way that the
// settings give. The box that a mesh keeps is that of its UVs, on whole pixels round them (texture_pack.h)
#include "../../arith/arith.h"
#include "../../formats/jpeg/jpeg_write.h"
#include "../../platform/platform_pool.h"
#include "../../raster/raster_resampled.h"
#include "bake_internal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "export_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "png_write.h"
#include "texture_pack.h"
#include "verba_scribo/verba_linea.h"

_Static_assert((REDDO2D_RESAMPLING_AUTO == RASTER_RESAMPLED_AUTO) &&
                   (REDDO2D_RESAMPLING_BICUBIC == RASTER_RESAMPLED_BICUBIC),
               "export_atlas.c: the words of scaleResampling must be the ways of raster_resampled.h");

// the bytes of the atlas text at most, for the most regions of an atlas
#define EXPORT_ATLAS_BYTES (64ULL << 20u)
// the least scale and the most scale of an atlas
#define EXPORT_SCALE_LEAST 0.001
#define EXPORT_SCALE_MOST 100.0
// the ground of a JPG page
#define EXPORT_GROUND 0xff000000u

// the filters of an atlas in the order of the words of the settings, and its formats in that order
static const unsigned int s_filters[] = {REDDO2D_ATLAS_NEAREST,
                                         REDDO2D_ATLAS_LINEAR,
                                         REDDO2D_ATLAS_MIPMAP,
                                         REDDO2D_ATLAS_MIPMAP_NEAREST_NEAREST,
                                         REDDO2D_ATLAS_MIPMAP_LINEAR_NEAREST,
                                         REDDO2D_ATLAS_MIPMAP_NEAREST_LINEAR,
                                         REDDO2D_ATLAS_MIPMAP_LINEAR_LINEAR};
static const unsigned int s_formats[] = {REDDO2D_ATLAS_RGBA8888, REDDO2D_ATLAS_RGBA4444, REDDO2D_ATLAS_RGB888,
                                         REDDO2D_ATLAS_RGB565,   REDDO2D_ATLAS_ALPHA,    REDDO2D_ATLAS_LUMINANCE_ALPHA,
                                         REDDO2D_ATLAS_INTENSITY};
#define EXPORT_WORDS_OF(table_) (sizeof(table_) / sizeof((table_)[0]))
// the wrap of the settings that repeats a page: `Repeat`
#define EXPORT_WRAP_REPEAT 1u

// A pack of the export: its call, its settings, and its images. Then come the atlas with the places of the images, and
// the scale with its way to resample. Last are the folder of the atlas, with its `/`, and the name in that folder
typedef struct
{
    const Reddo2dExportCfg *args;
    const Reddo2dPackSettings *settings;
    const ExportImages *found;
    Reddo2dAtlas atlas;
    float scale;
    unsigned int way;
    char folder[REDDO2D_CHAIN_BYTES];
    char name[REDDO2D_CHAIN_BYTES];
} ExportPack;

// a side of `side` pixels at the scale of the pack, 1 at least
static unsigned int export_scaled(const ExportPack *pack, unsigned int side)
{
    // a side times a scale of EXPORT_SCALE_MOST is far inside an unsigned int
    const long long scaled = arith_round_whole_f32((float)side * pack->scale);
    return (scaled > 1) ? (unsigned int)scaled : 1u;
}

// The image `at` of the pack `context` drawn over the canvas `raster`, which has its scaled size
static unsigned int export_pack_drawn(void *context, unsigned int at, Raster *raster)
{
    const ExportPack *const pack = (const ExportPack *)context;
    const ExportImage *const image = &pack->found->images[at];
    if ((image->kind != BAKE_PART) || ((raster->width == image->width) && (raster->height == image->height)))
    {
        return export_image_drawn(pack->args, image, pack->scale, raster);
    }
    // a PNG of the art is in the pool, and thus its bytes fit a size
    const size_t bytes = (size_t)image->width * image->height * sizeof(Color);
    Raster whole = {.width = image->width,
                    .height = image->height,
                    .pixels = g_platform_guard->temporary_buf_alloc(bytes, pack->args->owner)};
    if (whole.pixels == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = whole.pixels, .val = 0u, .bytes = bytes);
    unsigned int answer = export_image_drawn(pack->args, image, 1.0f, &whole);
    if ((answer == REDDO2D_READ) && (EMBED_CALL(raster_resample.put, RasterResampledCfg, .target = raster,
                                                .source = &whole, .way = pack->way) == 0u))
    {
        answer = REDDO2D_RANGE;
    }
    g_platform_guard->buf_release(whole.pixels, pack->args->owner);
    return answer;
}

// the `size` bytes at `bytes` written as the file `name` and then `end` in the folder of the pack
static unsigned int export_pack_file(const ExportPack *pack, const char *name, const char *end, const void *bytes,
                                     unsigned long long size)
{
    char path[2u * REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, pack->folder);
    mmgr_line_put(&line, name);
    return (mmgr_line_finish(&line) != 0u) ? export_file_written(pack->args, path, end, bytes, size)
                                           : REDDO2D_TEXT_LONG;
}

// The record of the page `page` of `raster` into the atlas. Its name is that of the atlas, and the number of the page
// after the first. The number goes after a `_` where the name ends with a digit. 1, or 0 where the name does not fit
static int export_page_recorded(ExportPack *pack, unsigned int page, const Raster *raster)
{
    const Reddo2dPackSettings *const settings = pack->settings;
    const int across = settings->wraps[0] == EXPORT_WRAP_REPEAT;
    const int down = settings->wraps[1] == EXPORT_WRAP_REPEAT;
    Reddo2dAtlasPage *const record = &pack->atlas.pages[page];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .val = 0u, .bytes = sizeof(Reddo2dAtlasPage));
    *record =
        (Reddo2dAtlasPage){.width = raster->width,
                           .height = raster->height,
                           .format = s_formats[settings->pixel_format % EXPORT_WORDS_OF(s_formats)],
                           .filter_min = s_filters[settings->filters[0] % EXPORT_WORDS_OF(s_filters)],
                           .filter_mag = s_filters[settings->filters[1] % EXPORT_WORDS_OF(s_filters)],
                           .repeat = (across ? REDDO2D_ATLAS_REPEAT_X : 0u) | (down ? REDDO2D_ATLAS_REPEAT_Y : 0u),
                           .pma = (settings->premultiply != 0u) ? 1u : 0u,
                           .scale = (pack->scale != 1.0f) ? pack->scale : 0.0f};
    pack->atlas.pages_count = page + 1u;
    VerbaLinea line = mmgr_line_over(record->name, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, pack->name);
    if (page > 0u)
    {
        const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = pack->name, .cap = REDDO2D_CHAIN_BYTES);
        // the cast keeps the bits of the byte
        const int digit = (length != 0u) && (EMBED_CALL(cellul.digit, CatenaFinitaCfg,
                                                        .byte = (unsigned char)pack->name[length - 1u]) != 0);
        mmgr_line_put(&line, digit ? "_" : "");
        mmgr_line_decimal(&line, page + 1ULL, 1u);
    }
    mmgr_line_put(&line, (settings->output_format == REDDO2D_PACK_JPG) ? ".jpg" : ".png");
    return mmgr_line_finish(&line) != 0u;
}

// The page `page` of the pack `context` written as a PNG or a JPG, with its record in the atlas
static unsigned int export_page_written(void *context, unsigned int page, const Raster *raster)
{
    ExportPack *const pack = (ExportPack *)context;
    const Reddo2dExportCfg *const args = pack->args;
    if (!export_page_recorded(pack, page, raster))
    {
        return REDDO2D_TEXT_LONG;
    }
    const int jpeg = pack->settings->output_format == REDDO2D_PACK_JPG;
    // the quality of the settings is from 0 to 1, and the least of the writer is 1
    const double given = arith_min(arith_max(pack->settings->jpeg_quality * 100.0, 1.0), 100.0);
    const unsigned int quality = (unsigned int)arith_round(given);
    const unsigned long long bound =
        jpeg ? EMBED_CALL(formats_jpeg_write.bound, JpegWriteCfg, .width = raster->width, .height = raster->height,
                          .quality = quality)
             : EMBED_CALL(reddo2d_png.bound, Reddo2dPngCfg, .width = raster->width, .height = raster->height);
    if (bound == 0ULL)
    {
        return REDDO2D_RANGE;
    }
    // the bound of a page is inside the bytes of a size, as the side of a page is
    unsigned char *const file = g_platform_guard->temporary_buf_alloc((size_t)bound, args->owner);
    if (file == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long size = 0ULL;
    unsigned int answer = REDDO2D_READ;
    if (jpeg)
    {
        answer = (EMBED_CALL(formats_jpeg_write.written, JpegWriteCfg, .width = raster->width, .height = raster->height,
                             .raster = raster, .quality = quality, .ground = EXPORT_GROUND, .out = file, .room = bound,
                             .size_out = &size) == JPEG_WRITTEN)
                     ? REDDO2D_READ
                     : REDDO2D_RANGE;
    }
    else
    {
        answer = EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = raster->width, .height = raster->height,
                            .raster = raster, .out = file, .room = bound, .size_out = &size, .owner = args->owner);
    }
    answer = (answer == REDDO2D_READ) ? export_pack_file(pack, pack->atlas.pages[page].name, "", file, size) : answer;
    g_platform_guard->buf_release(file, args->owner);
    return answer;
}

// The region of each image of the pack put on the atlas from its place in `placed`, and the atlas written
static unsigned int export_atlas_written(ExportPack *pack, const Reddo2dTextureImage *placed)
{
    const Reddo2dPackSettings *const settings = pack->settings;
    Reddo2dAtlas *const atlas = &pack->atlas;
    atlas->regions_count = 0u;
    for (unsigned int at = 0u; at < pack->found->count; at += 1u)
    {
        const Reddo2dTextureImage *const place = &placed[at];
        if (place->page == REDDO2D_NONE)
        {
            continue;
        }
        Reddo2dAtlasRegion *const region = &atlas->regions[atlas->regions_count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = region, .val = 0u, .bytes = sizeof(Reddo2dAtlasRegion));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = region->name, .src = pack->found->images[at].name,
                   .bytes = REDDO2D_CHAIN_BYTES);
        region->page = place->page;
        region->index = REDDO2D_ATLAS_NO_INDEX;
        region->x = place->x;
        region->y = place->y;
        region->width = place->trim_width;
        region->height = place->trim_height;
        region->rotate = (place->turned != 0u) ? 90.0f : 0.0f;
        // a side of an image is far inside an int, and the atlas counts the cut of the foot from the foot up
        region->offset_x = (embed_i32)place->left;
        region->offset_y = (embed_i32)(place->height - place->top - place->trim_height);
        region->original_width = place->width;
        region->original_height = place->height;
        atlas->regions_count += 1u;
    }
    PlatformText text;
    platform_text_begun(&text, EXPORT_ATLAS_BYTES, (unsigned int)pack->args->owner->place, PLATFORM_TIER_MOVABLE);
    const unsigned int plain = (settings->pretty != 0u) ? REDDO2D_ATLAS_PRETTY : REDDO2D_ATLAS_COMPACT;
    EMBED_CALL(reddo2d_atlas.written, Reddo2dAtlasCfg, .atlas_read = atlas, .text_out = &text,
               .form = (settings->legacy != 0u) ? REDDO2D_ATLAS_LEGACY : plain);
    const char *const bytes = platform_text_bytes(&text);
    const unsigned int answer = (bytes != NULL) ? export_pack_file(pack, pack->name, settings->atlas_extension, bytes,
                                                                   platform_text_size(&text))
                                                : REDDO2D_NO_CELL;
    platform_text_ended(&text);
    return answer;
}

// The folder and the name of the atlas of the scale `at` of the settings. A scale with no suffix beside other scales
// has a folder with the scale as its name. The answer is REDDO2D_READ, REDDO2D_TEXT_LONG, or REDDO2D_UNWRITTEN for a
// folder that no file system makes
static unsigned int export_pack_named(ExportPack *pack, unsigned int at)
{
    const Reddo2dPackSettings *const settings = pack->settings;
    const char *const suffix = (at < settings->suffixes_count) ? settings->suffixes[at] : "";
    VerbaLinea name = mmgr_line_over(pack->name, sizeof(pack->name));
    mmgr_line_put(&name, pack->args->sheet->skeleton.name);
    mmgr_line_put(&name, suffix);
    VerbaLinea folder = mmgr_line_over(pack->folder, sizeof(pack->folder));
    if ((settings->scales_count <= 1u) || (suffix[0] != '\0'))
    {
        (void)mmgr_line_finish(&folder);
        return (mmgr_line_finish(&name) != 0u) ? REDDO2D_READ : REDDO2D_TEXT_LONG;
    }
    char path[REDDO2D_ART_PATH];
    VerbaLinea whole = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&whole, pack->args->out);
    mmgr_line_ch(&whole, '/');
    mmgr_line_general(&whole, settings->scales[at], 6u, 0u, EMBED_FALSE);
    mmgr_line_general(&folder, settings->scales[at], 6u, 0u, EMBED_FALSE);
    mmgr_line_ch(&folder, '/');
    if ((mmgr_line_finish(&name) == 0u) || (mmgr_line_finish(&whole) == 0u) || (mmgr_line_finish(&folder) == 0u))
    {
        return REDDO2D_TEXT_LONG;
    }
    return (platform_folder_is(path) || platform_folder_made(path)) ? REDDO2D_READ : REDDO2D_UNWRITTEN;
}

// the size of each image at the scale of the pack into `placed`, with the box that its meshes keep
static void export_images_scaled(const ExportPack *pack, Reddo2dTextureImage *placed)
{
    for (unsigned int at = 0u; at < pack->found->count; at += 1u)
    {
        const ExportImage *const image = &pack->found->images[at];
        const unsigned int width = export_scaled(pack, image->width);
        const unsigned int height = export_scaled(pack, image->height);
        placed[at] = (Reddo2dTextureImage){.width = width, .height = height, .covered = image->covered};
        for (unsigned int side = 0u; (image->meshed != 0u) && (side < 4u); side += 1u)
        {
            const float most = (float)(((side % 2u) == 0u) ? width : height);
            // a UV outside the image takes its edge, and each place is thus from 0 to a side
            const float place = arith_min_f32(arith_max_f32(image->uvs[side], 0.0f), 1.0f) * most;
            placed[at].kept[side] = (unsigned int)((side < 2u) ? arith_floor_f32(place) : arith_ceil_f32(place));
        }
    }
}

// The atlas of the scale `at` of the settings packed and written, with the tables of `pack` and of `placed`. The answer
// is REDDO2D_READ, or a refusal, at the line of the attachment for a refusal of an image
static unsigned int export_scale_packed(ExportPack *pack, unsigned int at, Reddo2dTextureImage *placed)
{
    const Reddo2dExportCfg *const args = pack->args;
    const Reddo2dPackSettings *const settings = pack->settings;
    const double scale = settings->scales[at];
    if (!(scale >= EXPORT_SCALE_LEAST) || (scale > EXPORT_SCALE_MOST))
    {
        return REDDO2D_RANGE;
    }
    // a scale is in its range, which a float holds to a millionth
    pack->scale = (float)scale;
    // a scale past the last way takes that way
    const unsigned int ways = settings->resamplings_count;
    pack->way = (ways != 0u) ? settings->resamplings[(at < ways) ? at : (ways - 1u)] : REDDO2D_RESAMPLING_AUTO;
    unsigned int answer = export_pack_named(pack, at);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    export_images_scaled(pack, placed);
    pack->atlas.pages_count = 0u;
    unsigned int pages = 0u;
    unsigned int refused = REDDO2D_NONE;
    answer = EMBED_CALL(reddo2d_texture_pack.packed, Reddo2dTexturePackCfg, .settings_read = settings, .images = placed,
                        .count = pack->found->count, .draw = export_pack_drawn, .page_put = export_page_written,
                        .context = pack, .pages_out = &pages, .refused_out = &refused, .owner = args->owner);
    if (refused != REDDO2D_NONE)
    {
        *args->line_out = args->sheet->skeleton.attachments[pack->found->images[refused].attachment].line;
    }
    return (answer == REDDO2D_READ) ? export_atlas_written(pack, placed) : answer;
}

unsigned int export_packed(const Reddo2dExportCfg *args, const ExportImages *found)
{
    if (found->count == 0u)
    {
        return REDDO2D_READ;
    }
    Reddo2dExportSettings defaults;
    if (args->packer_read == NULL)
    {
        EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = &defaults);
    }
    ExportPack pack = {
        .args = args, .settings = (args->packer_read != NULL) ? args->packer_read : &defaults.packer, .found = found};
    // a page holds one image at least, and thus the pages are no more than the images. A table of each is far inside a
    // size
    const size_t count = found->count;
    const size_t regions = count * sizeof(Reddo2dAtlasRegion);
    const size_t pages = count * sizeof(Reddo2dAtlasPage);
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc(regions + pages + (count * sizeof(Reddo2dTextureImage)), args->owner);
    if (cell == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    pack.atlas.regions = (Reddo2dAtlasRegion *)(void *)cell;
    pack.atlas.regions_room = found->count;
    pack.atlas.pages = (Reddo2dAtlasPage *)(void *)(cell + regions);
    pack.atlas.pages_room = found->count;
    Reddo2dTextureImage *const placed = (Reddo2dTextureImage *)(void *)(cell + regions + pages);
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < pack.settings->scales_count); at += 1u)
    {
        answer = export_scale_packed(&pack, at, placed);
    }
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
