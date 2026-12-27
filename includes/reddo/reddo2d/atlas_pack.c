// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// atlas_pack.c: the pages and the atlases of groups of images. A group at one scale is a job. The jobs sort once by the
// path of their atlas, and thus the jobs of one atlas come one after the other. Each job packs its images and writes
// its pages. After the last job of an atlas, the text of the atlas goes out.
//
// The box that a mesh keeps is that of its UVs, on whole pixels round them (texture_pack.h). With Auto scale, a job
// whose images take more than one page goes to a lower scale
#include "atlas_pack.h"
#include "../../base/arith/arith.h"
#include "../../formats/jpeg/jpeg_write.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "art.h"
#include "atlas.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "png_write.h"
#include "statement.h"
#include "texture_pack.h"
#include "verba_scribo/verba_linea.h"

// the bytes of the atlas text at most, for the most regions of an atlas
#define ATLAS_PACK_TEXT (64ULL << 20u)
// the least scale and the most scale of an atlas
#define ATLAS_PACK_SCALE_LEAST 0.001
#define ATLAS_PACK_SCALE_MOST 100.0
// the parts of a scale that Auto scale counts
#define ATLAS_PACK_PARTS 100u
// the ground of a JPG page
#define ATLAS_PACK_GROUND 0xff000000u
// the permission bits of a folder for a scale
#define ATLAS_PACK_MODE 0755u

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
#define ATLAS_PACK_WORDS(table_) (EMBED_SIZEOF(table_) / EMBED_SIZEOF((table_)[0]))
// the wrap of the settings that repeats a page: `Repeat`
#define ATLAS_PACK_REPEAT 1u

// A job: a group at a scale of its settings. `path` is the path of its atlas from the folder of the output, with no
// extension. `name_at` is where the name of the atlas starts in it
typedef struct
{
    char path[REDDO2D_CHAIN_BYTES];
    unsigned int name_at;
    unsigned int group;
    unsigned int scale;
} AtlasJob;

// A pack: its call, the job at hand with its group and its scale, and the way to resample. Then come the atlas, the
// count of its pages before the job, and the places of the images of the job
typedef struct
{
    const Reddo2dAtlasPackCfg *args;
    const AtlasJob *job;
    const Reddo2dAtlasGroup *group;
    float scale;
    unsigned int way;
    Reddo2dAtlas atlas;
    unsigned int base;
    Reddo2dTextureImage *placed;
} AtlasPack;

// a number of `pixels` at the scale of the pack, rounded
static embed_i32 atlas_pack_scaled(const AtlasPack *pack, embed_i32 pixels)
{
    // a side times a scale of ATLAS_PACK_SCALE_MOST is far inside an int
    return (embed_i32)arith_round_whole_f32((float)pixels * pack->scale);
}

// a side of `side` pixels at the scale of the pack, 1 at least
static unsigned int atlas_pack_side(const AtlasPack *pack, unsigned int side)
{
    // a side of an image is far inside an int
    const embed_i32 scaled = atlas_pack_scaled(pack, (embed_i32)side);
    return (scaled > 1) ? (unsigned int)scaled : 1u;
}

// the image `at` of the job drawn over `raster`
static unsigned int atlas_pack_drawn(void *context, unsigned int at, Raster *raster)
{
    const AtlasPack *const pack = (const AtlasPack *)context;
    return pack->args->draw(pack->args->context, pack->group->first + at, pack->scale, pack->way, raster);
}

// The `size` bytes at `bytes` written as the file `name` and then `end`, in the folder of the job
static unsigned int atlas_pack_file(const AtlasPack *pack, const char *name, const char *end, const void *bytes,
                                    unsigned long long size)
{
    char path[REDDO2D_ART_PATH];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, pack->args->out);
    mmgr_line_ch(&line, '/');
    (void)mmgr_line_put_n(&line, pack->job->path, pack->job->name_at);
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, end);
    if (mmgr_line_finish(&line) == 0u)
    {
        return REDDO2D_TEXT_LONG;
    }
    return platform_file_written(path, bytes, size) ? REDDO2D_READ : REDDO2D_UNWRITTEN;
}

// The record of the page `page` of `raster` into the atlas. Its name is that of the atlas, and the number of the page
// after the first. The number goes after the separator where the name ends with a digit. 1, or 0 where the name does
// not fit
static int atlas_pack_recorded(AtlasPack *pack, unsigned int page, const Raster *raster)
{
    const Reddo2dPackSettings *const settings = pack->group->settings_read;
    const int across = settings->wraps[0] == ATLAS_PACK_REPEAT;
    const int down = settings->wraps[1] == ATLAS_PACK_REPEAT;
    Reddo2dAtlasPage *const record = &pack->atlas.pages[page];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .val = 0u, .bytes = EMBED_SIZEOF(Reddo2dAtlasPage));
    *record =
        (Reddo2dAtlasPage){.width = raster->width,
                           .height = raster->height,
                           .format = s_formats[settings->pixel_format % ATLAS_PACK_WORDS(s_formats)],
                           .filter_min = s_filters[settings->filters[0] % ATLAS_PACK_WORDS(s_filters)],
                           .filter_mag = s_filters[settings->filters[1] % ATLAS_PACK_WORDS(s_filters)],
                           .repeat = (across ? REDDO2D_ATLAS_REPEAT_X : 0u) | (down ? REDDO2D_ATLAS_REPEAT_Y : 0u),
                           .pma = (settings->premultiply != 0u) ? 1u : 0u,
                           .scale = (pack->scale != 1.0f) ? pack->scale : 0.0f};
    pack->atlas.pages_count = page + 1u;
    const char *const name = pack->job->path + pack->job->name_at;
    VerbaLinea line = mmgr_line_over(record->name, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, name);
    if (page > 0u)
    {
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
        // the cast keeps the bits of the byte
        const int digit = (length != 0u) &&
                          (EMBED_CALL(cellul.digit, CatenaFinitaCfg, .byte = (unsigned char)name[length - 1u]) != 0);
        mmgr_line_put(&line, digit ? pack->args->settings_read->separator : "");
        mmgr_line_decimal(&line, page + 1ULL, 1u);
    }
    mmgr_line_put(&line, (settings->output_format == REDDO2D_PACK_JPG) ? ".jpg" : ".png");
    return mmgr_line_finish(&line) != 0u;
}

// The page `own` of the job in `context` written as a PNG or a JPG, with its record in the atlas
static unsigned int atlas_pack_page(void *context, unsigned int own, const Raster *raster)
{
    AtlasPack *const pack = (AtlasPack *)context;
    const Reddo2dAtlasPackCfg *const args = pack->args;
    const Reddo2dPackSettings *const settings = pack->group->settings_read;
    const unsigned int page = pack->base + own;
    if (!atlas_pack_recorded(pack, page, raster))
    {
        return REDDO2D_TEXT_LONG;
    }
    const int jpeg = settings->output_format == REDDO2D_PACK_JPG;
    // the quality of the settings is from 0 to 1, and the least of the writer is 1
    const double given = arith_min(arith_max(settings->jpeg_quality * 100.0, 1.0), 100.0);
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
    unsigned char *const file = g_platform_guard->temporary_buf_alloc((embed_word)bound, args->owner);
    if (file == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long size = 0ULL;
    unsigned int answer = REDDO2D_READ;
    if (jpeg)
    {
        answer = (EMBED_CALL(formats_jpeg_write.written, JpegWriteCfg, .width = raster->width, .height = raster->height,
                             .raster = raster, .quality = quality, .ground = ATLAS_PACK_GROUND, .out = file,
                             .room = bound, .size_out = &size) == JPEG_WRITTEN)
                     ? REDDO2D_READ
                     : REDDO2D_RANGE;
    }
    else
    {
        answer = EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = raster->width, .height = raster->height,
                            .raster = raster, .out = file, .room = bound, .size_out = &size, .owner = args->owner);
    }
    answer = (answer == REDDO2D_READ) ? atlas_pack_file(pack, pack->atlas.pages[page].name, "", file, size) : answer;
    g_platform_guard->buf_release(file, args->owner);
    return answer;
}

// The region of each image of the job put on the atlas from its place
static void atlas_pack_regions(AtlasPack *pack)
{
    Reddo2dAtlas *const atlas = &pack->atlas;
    for (unsigned int at = 0u; at < pack->group->count; at += 1u)
    {
        const Reddo2dAtlasImage *const image = &pack->args->images_read[pack->group->first + at];
        const Reddo2dTextureImage *const place = &pack->placed[at];
        if (place->page == REDDO2D_NONE)
        {
            continue;
        }
        Reddo2dAtlasRegion *const region = &atlas->regions[atlas->regions_count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = region, .val = 0u, .bytes = EMBED_SIZEOF(Reddo2dAtlasRegion));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = region->name, .src = image->name, .bytes = REDDO2D_CHAIN_BYTES);
        region->page = pack->base + place->page;
        region->index = image->index;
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
        region->has_split = image->has_split;
        region->has_pad = image->has_pad;
        for (unsigned int side = 0u; side < 4u; side += 1u)
        {
            region->split[side] = atlas_pack_scaled(pack, image->split[side]);
            // a pad of -1 is a side with no pad, which no scale changes
            region->pad[side] = (image->pad[side] < 0) ? image->pad[side] : atlas_pack_scaled(pack, image->pad[side]);
        }
        atlas->regions_count += 1u;
    }
}

// the text of the atlas of the job written with its extension
static unsigned int atlas_pack_written(const AtlasPack *pack)
{
    const Reddo2dPackSettings *const settings = pack->args->settings_read;
    PlatformText text;
    // the place of an owner is a row of the list of owners, which an unsigned int holds
    platform_text_begun(&text, ATLAS_PACK_TEXT, platform_owner_place(pack->args->owner), PLATFORM_TIER_MOVABLE);
    const unsigned int plain = (settings->pretty != 0u) ? REDDO2D_ATLAS_PRETTY : REDDO2D_ATLAS_COMPACT;
    EMBED_CALL(reddo2d_atlas.written, Reddo2dAtlasCfg, .atlas_read = &pack->atlas, .text_out = &text,
               .form = (settings->legacy != 0u) ? REDDO2D_ATLAS_LEGACY : plain);
    const char *const bytes = platform_text_bytes(&text);
    const unsigned int answer = (bytes != EMBED_NULL)
                                    ? atlas_pack_file(pack, pack->job->path + pack->job->name_at,
                                                      settings->atlas_extension, bytes, platform_text_size(&text))
                                    : REDDO2D_NO_CELL;
    platform_text_ended(&text);
    return answer;
}

// The job `job` of the group and the scale in it named. A scale with no suffix beside other scales has a folder with
// the scale as its name. 1, or 0 where the path does not fit
static int atlas_pack_named(const Reddo2dAtlasPackCfg *args, AtlasJob *job)
{
    const Reddo2dPackSettings *const settings = args->groups_read[job->group].settings_read;
    const char *const suffix = (job->scale < settings->suffixes_count) ? settings->suffixes[job->scale] : "";
    VerbaLinea line = mmgr_line_over(job->path, EMBED_SIZEOF(job->path));
    if ((settings->scales_count > 1u) && (suffix[0] == '\0'))
    {
        mmgr_line_general(&line, settings->scales[job->scale], 6u, 0u, EMBED_FALSE);
        mmgr_line_ch(&line, '/');
    }
    // the path is under REDDO2D_CHAIN_BYTES, as the finish checks
    job->name_at = (unsigned int)line.at;
    mmgr_line_put(&line, args->name);
    mmgr_line_put(&line, suffix);
    return mmgr_line_finish(&line) != 0u;
}

// the order of two jobs: by the paths of their atlases, then by their groups, then by their scales
static int atlas_pack_order(const void *left, const void *right)
{
    const AtlasJob *const one = (const AtlasJob *)left;
    const AtlasJob *const other = (const AtlasJob *)right;
    // each path is 0 after its end, and the difference of two bytes fits an int
    const int paths =
        (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->path, .other = other->path, .bytes = REDDO2D_CHAIN_BYTES);
    if (paths != 0)
    {
        return paths;
    }
    if (one->group != other->group)
    {
        return (one->group < other->group) ? -1 : 1;
    }
    return (one->scale < other->scale) ? -1 : ((one->scale > other->scale) ? 1 : 0);
}

// the folder of the job made where its path has one. The answer is REDDO2D_READ, REDDO2D_TEXT_LONG or REDDO2D_UNWRITTEN
static unsigned int atlas_pack_folder(const AtlasPack *pack)
{
    char path[REDDO2D_ART_PATH];
    if (pack->job->name_at == 0u)
    {
        return REDDO2D_READ;
    }
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, pack->args->out);
    mmgr_line_ch(&line, '/');
    (void)mmgr_line_put_n(&line, pack->job->path, pack->job->name_at - 1u);
    if (mmgr_line_finish(&line) == 0u)
    {
        return REDDO2D_TEXT_LONG;
    }
    return platform_folders_made(path, ATLAS_PACK_MODE) ? REDDO2D_READ : REDDO2D_UNWRITTEN;
}

// the size of each image of the job at its scale into `placed`, with the box that its meshes keep
static void atlas_pack_sized(const AtlasPack *pack)
{
    for (unsigned int at = 0u; at < pack->group->count; at += 1u)
    {
        const Reddo2dAtlasImage *const image = &pack->args->images_read[pack->group->first + at];
        const unsigned int width = atlas_pack_side(pack, image->width);
        const unsigned int height = atlas_pack_side(pack, image->height);
        Reddo2dTextureImage *const placed = &pack->placed[at];
        const int masked = (pack->group->settings_read->packing == REDDO2D_PACKING_POLYGONS) &&
                           (pack->args->triangles != 0u) && (image->meshed != 0u) && (image->whole == 0u) &&
                           (image->patch == 0u);
        // the pixels outside the triangles do not show, and thus the box of the meshes is the whole box
        *placed = (Reddo2dTextureImage){.width = width,
                                        .height = height,
                                        .covered = masked ? 0u : image->covered,
                                        .patch = image->patch,
                                        .masked = masked ? 1u : 0u};
        for (unsigned int side = 0u; (image->meshed != 0u) && (side < 4u); side += 1u)
        {
            const float most = (float)(((side % 2u) == 0u) ? width : height);
            // a UV outside the image takes its edge, and each place is thus from 0 to a side
            const float place = arith_min_f32(arith_max_f32(image->uvs[side], 0.0f), 1.0f) * most;
            placed->kept[side] = (unsigned int)((side < 2u) ? arith_floor_f32(place) : arith_ceil_f32(place));
        }
    }
}

// The images of the job packed at the scale of the pack, with each page to `page_put`, EMBED_NULL for no page. With
// Auto scale, more than one page is REDDO2D_TOO_LARGE. The answer is REDDO2D_READ or a refusal, with the place of its
// image in `refused_out` of the call
static unsigned int atlas_pack_put(AtlasPack *pack, Reddo2dTexturePagePut page_put)
{
    const Reddo2dAtlasPackCfg *const args = pack->args;
    const Reddo2dPackSettings *const settings = pack->group->settings_read;
    unsigned int pages = 0u;
    unsigned int refused = REDDO2D_NONE;
    atlas_pack_sized(pack);
    const unsigned int answer =
        EMBED_CALL(reddo2d_texture_pack.packed, Reddo2dTexturePackCfg, .settings_read = settings,
                   .images = pack->placed, .count = pack->group->count, .draw = atlas_pack_drawn, .page_put = page_put,
                   .context = pack, .triangles_read = args->triangles_read, .triangles = args->triangles,
                   .triangles_base = pack->group->first, .pages_most = (settings->auto_scale != 0u) ? 1u : 0u,
                   .pages_out = &pages, .refused_out = &refused, .owner = args->owner);
    *args->refused_out = (refused != REDDO2D_NONE) ? (pack->group->first + refused) : REDDO2D_NONE;
    return answer;
}

// Auto scale: the job packed at a lower scale than `scale`, at which its images do not fit on one page. The scale is a
// whole count of the parts of ATLAS_PACK_PARTS of `scale`. Each step packs the images in the middle of the counts that
// stay, and the last count that fits makes the page
static unsigned int atlas_pack_reduced(AtlasPack *pack, double scale)
{
    unsigned int fits = 0u;
    unsigned int past = ATLAS_PACK_PARTS;
    while ((past - fits) > 1u)
    {
        const unsigned int middle = (fits + past) / 2u;
        // a scale is in its range, which a float holds to a millionth
        pack->scale = (float)((scale * middle) / ATLAS_PACK_PARTS);
        const unsigned int answer = atlas_pack_put(pack, EMBED_NULL);
        if ((answer != REDDO2D_READ) && (answer != REDDO2D_TOO_LARGE))
        {
            return answer;
        }
        fits = (answer == REDDO2D_READ) ? middle : fits;
        past = (answer == REDDO2D_READ) ? past : middle;
    }
    if (fits == 0u)
    {
        return REDDO2D_TOO_LARGE;
    }
    pack->scale = (float)((scale * fits) / ATLAS_PACK_PARTS);
    return atlas_pack_put(pack, atlas_pack_page);
}

// The images of the job packed, and its pages written. The answer is REDDO2D_READ or a refusal, with the place of its
// image in `refused_out` of the call
static unsigned int atlas_pack_ran(AtlasPack *pack)
{
    const Reddo2dPackSettings *const settings = pack->group->settings_read;
    const double scale = settings->scales[pack->job->scale];
    if (!(scale >= ATLAS_PACK_SCALE_LEAST) || (scale > ATLAS_PACK_SCALE_MOST))
    {
        return REDDO2D_RANGE;
    }
    // a scale is in its range, which a float holds to a millionth
    pack->scale = (float)scale;
    // a scale past the last way takes that way
    const unsigned int ways = settings->resamplings_count;
    const unsigned int way = (pack->job->scale < ways) ? pack->job->scale : (ways - 1u);
    pack->way = (ways != 0u) ? settings->resamplings[way] : REDDO2D_RESAMPLING_AUTO;
    pack->base = pack->atlas.pages_count;
    unsigned int answer = atlas_pack_folder(pack);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    answer = atlas_pack_put(pack, atlas_pack_page);
    if ((answer == REDDO2D_TOO_LARGE) && (settings->auto_scale != 0u))
    {
        answer = atlas_pack_reduced(pack, scale);
    }
    if (answer == REDDO2D_READ)
    {
        atlas_pack_regions(pack);
    }
    return answer;
}

// The jobs of the call into `jobs`, sorted, and their count into `count_out`. The answer is REDDO2D_READ,
// REDDO2D_TEXT_LONG, or REDDO2D_NO_CELL for the sort
static unsigned int atlas_pack_jobs(const Reddo2dAtlasPackCfg *args, AtlasJob *jobs, unsigned int *count_out)
{
    unsigned int count = 0u;
    for (unsigned int group = 0u; group < args->groups; group += 1u)
    {
        const unsigned int scales = args->groups_read[group].settings_read->scales_count;
        for (unsigned int scale = 0u; scale < scales; scale += 1u)
        {
            jobs[count] = (AtlasJob){.group = group, .scale = scale};
            if (!atlas_pack_named(args, &jobs[count]))
            {
                return REDDO2D_TEXT_LONG;
            }
            count += 1u;
        }
    }
    *count_out = count;
    // no two jobs have the same group and the same scale, and thus none comes twice
    return ((count < 2u) ||
            (statement_sorted(jobs, count, EMBED_SIZEOF(AtlasJob), atlas_pack_order, args->owner) != REDDO2D_NONE))
               ? REDDO2D_READ
               : REDDO2D_NO_CELL;
}

unsigned int reddo2d_atlas_packed(const Reddo2dAtlasPackCfg *args)
{
    *args->refused_out = REDDO2D_NONE;
    if (args->count == 0u)
    {
        return REDDO2D_READ;
    }
    // A page holds one image at least. A group can come into one atlas at more than one scale. Thus the pages and the
    // regions of an atlas are no more than the images times the most scales of a group. Each table is far inside a size
    unsigned int scales = 1u;
    for (unsigned int at = 0u; at < args->groups; at += 1u)
    {
        const unsigned int own = args->groups_read[at].settings_read->scales_count;
        scales = (own > scales) ? own : scales;
    }
    const embed_word most = (embed_word)args->count * scales;
    const embed_word regions = most * EMBED_SIZEOF(Reddo2dAtlasRegion);
    const embed_word pages = most * EMBED_SIZEOF(Reddo2dAtlasPage);
    const embed_word jobs = (embed_word)args->groups * REDDO2D_PACK_SCALES * EMBED_SIZEOF(AtlasJob);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        regions + pages + jobs + (args->count * EMBED_SIZEOF(Reddo2dTextureImage)), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    AtlasPack pack = {.args = args};
    // the room of a table is far below 2^32, as the images of a pack are
    pack.atlas.regions = (Reddo2dAtlasRegion *)(void *)cell;
    pack.atlas.regions_room = (unsigned int)most;
    pack.atlas.pages = (Reddo2dAtlasPage *)(void *)(cell + regions);
    pack.atlas.pages_room = (unsigned int)most;
    pack.placed = (Reddo2dTextureImage *)(void *)(cell + regions + pages + jobs);
    AtlasJob *const table = (AtlasJob *)(void *)(cell + regions + pages);
    unsigned int count = 0u;
    unsigned int answer = atlas_pack_jobs(args, table, &count);
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        pack.job = &table[at];
        pack.group = &args->groups_read[table[at].group];
        answer = atlas_pack_ran(&pack);
        const int last = ((at + 1u) == count) || !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = table[at].path,
                                                             .other = table[at + 1u].path, .cap = REDDO2D_CHAIN_BYTES);
        if ((answer == REDDO2D_READ) && last)
        {
            answer = atlas_pack_written(&pack);
            pack.atlas.pages_count = 0u;
            pack.atlas.regions_count = 0u;
        }
    }
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
