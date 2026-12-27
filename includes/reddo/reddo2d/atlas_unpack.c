// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// atlas_unpack.c: the read of the atlas, and the write of each of its images. One page is in the pool at once, and its
// images go out before the next page comes in.
//
// The turn of a region is against the clock. The pixel at `i` across and `j` down of an image of `width` by `height`
// lies on its page at one of these places:
// - with no turn: `i` across and `j` down.
// - at 90: `j` across and `width - 1 - i` down.
// - at 180: `width - 1 - i` across and `height - 1 - j` down.
// - at 270: `height - 1 - j` across and `i` down
#include "atlas_unpack.h"
#include "../../base/arith/arith.h"
#include "../../graphics/raster/raster_straight.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "art.h"
#include "atlas.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "export_internal.h"
#include "image_file.h"
#include "memoria_operor/memoria_operor.h"
#include "ninepatch.h"
#include "png_write.h"
#include "texture_mask.h"
#include "verba_scribo/verba_linea.h"

// the bytes of an atlas at most
#define UNPACK_ATLAS_BYTES (1ULL << 26u)
// the permission bits of a folder that the call makes
#define UNPACK_MODE 0755u

// An unpack: its call, the atlas, and the page at hand. With skeletons, `images` has what their meshes show of each
// region, in the order of the regions, and `triangles` has the triangles. Else `images` is EMBED_NULL
typedef struct
{
    const Reddo2dAtlasUnpackCfg *args;
    Reddo2dAtlas atlas;
    Raster page;
    Reddo2dAtlasImage *images;
    ExportTriangles triangles;
} AtlasUnpack;

// the refusal `answer` of the file at `path`, with that path for the caller
static unsigned int unpack_refused(const Reddo2dAtlasUnpackCfg *args, const char *path, unsigned int answer)
{
    VerbaLinea line = mmgr_line_over(args->refused_out, REDDO2D_ART_PATH);
    mmgr_line_put(&line, path);
    (void)mmgr_line_finish(&line);
    return answer;
}

// The bytes of `path` before its last slash of either kind, 0 for a path with no folder
static embed_word unpack_folder(const char *path)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_ART_PATH);
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
    // each mark lies inside the path
    const embed_word ends[2] = {(slash != EMBED_NULL) ? (embed_word)(slash - path) : 0u,
                                (back != EMBED_NULL) ? (embed_word)(back - path) : 0u};
    return (ends[0] > ends[1]) ? ends[0] : ends[1];
}

// 1 where `name` is a path that stays in its folder. It has no drive, no slash at its start and no part `..`
static int unpack_name_inside(const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    int inside = (length != 0u) && (name[0] != '/') && (name[0] != '\\') &&
                 (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = name, .cap = length, .byte = ':') == EMBED_NULL);
    embed_word at = 0u;
    while (inside && (at < length))
    {
        const embed_word part =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name + at, .cap = length - at, .other = "/\\");
        inside = !((part == 2u) && (name[at] == '.') && (name[at + 1u] == '.'));
        at += part + 1u;
    }
    return inside;
}

// The place on the page of the pixel `across`, `down` of the region, turned by `quarters` quarters against the clock
static embed_word unpack_place(const Reddo2dAtlasRegion *region, unsigned int quarters, unsigned int across,
                               unsigned int down, unsigned int stride)
{
    const unsigned int right = region->width - 1u - across;
    const unsigned int foot = region->height - 1u - down;
    const unsigned int x[4] = {across, down, right, foot};
    const unsigned int y[4] = {down, right, foot, across};
    // a place is inside the page, as the caller checks, and its product fits a size
    return ((embed_word)(region->y + y[quarters]) * stride) + region->x + x[quarters];
}

// The pixels of `region` put on the image `raster`, whose first pixel is `edge` pixels inside. The colors are straight
// where `straight` is 1. 1, or 0 for a region past its page or past its image, or with a wrong turn
static int unpack_pixels_put(const AtlasUnpack *unpack, const Reddo2dAtlasRegion *region, unsigned int straight,
                             unsigned int edge, const Raster *raster)
{
    // a turn is from 0 to below 360 degrees
    const float turns = region->rotate / 90.0f;
    const unsigned int quarters = (unsigned int)arith_floor_f32(turns);
    const int turned = (quarters % 2u) != 0u;
    const unsigned long long wide = turned ? region->height : region->width;
    const unsigned long long tall = turned ? region->width : region->height;
    const long long top = (long long)region->original_height - region->offset_y - region->height;
    const int inside = (turns == (float)quarters) && (quarters < 4u) && ((region->x + wide) <= unpack->page.width) &&
                       ((region->y + tall) <= unpack->page.height) && (region->offset_x >= 0) && (top >= 0) &&
                       (region->offset_y >= 0) &&
                       (((unsigned long long)region->offset_x + region->width) <= region->original_width);
    if (!inside)
    {
        return 0;
    }
    for (unsigned int line = 0u; line < region->height; line += 1u)
    {
        // the offsets are not below 0, as the check above gives, and the box is inside the image
        Color *const row = raster->pixels + (((embed_word)top + edge + line) * raster->width) + edge + region->offset_x;
        for (unsigned int at = 0u; at < region->width; at += 1u)
        {
            const Color color = unpack->page.pixels[unpack_place(region, quarters, at, line, unpack->page.width)];
            row[at] = (straight != 0u) ? raster_straight(color) : color;
        }
    }
    return 1;
}

// The pixels of `raster` outside the triangles of the region `at` made clear, where only meshes show it. The answer is
// REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int unpack_masked(const AtlasUnpack *unpack, unsigned int at, const Raster *raster)
{
    const Reddo2dAtlasRegion *const region = &unpack->atlas.regions[at];
    const CellOwner *const owner = unpack->args->owner;
    const Reddo2dAtlasImage *const image = (unpack->images != EMBED_NULL) ? &unpack->images[at] : EMBED_NULL;
    const unsigned int first = texture_mask_first(unpack->triangles.table, unpack->triangles.count, at);
    const unsigned int end = texture_mask_first(unpack->triangles.table, unpack->triangles.count, at + 1u);
    if ((image == EMBED_NULL) || (image->whole != 0u) || (region->has_split != 0u) || (first == end) ||
        (region->width == 0u) || (region->height == 0u))
    {
        return REDDO2D_READ;
    }
    // the box of the region is inside its image, as the copy of its pixels checks
    const Reddo2dTextureImage box = {.width = region->original_width,
                                     .height = region->original_height,
                                     .left = (unsigned int)region->offset_x,
                                     .top = region->original_height - (unsigned int)region->offset_y - region->height,
                                     .trim_width = region->width,
                                     .trim_height = region->height};
    const unsigned int words = PACK_GROUND_WORDS(box.trim_width);
    embed_u64 *const mask = g_platform_guard->temporary_buf_alloc(
        texture_mask_words(box.trim_width, box.trim_height) * EMBED_SIZEOF(embed_u64), owner);
    if (mask == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    texture_mask_drawn(&box, unpack->triangles.table + first, end - first, mask);
    for (unsigned int line = 0u; line < box.trim_height; line += 1u)
    {
        Color *const row = raster->pixels + ((embed_word)(box.top + line) * raster->width) + box.left;
        const embed_u64 *const bits = mask + ((embed_word)line * words);
        for (unsigned int across = 0u; across < box.trim_width; across += 1u)
        {
            // the bit of the pixel, 0 or 1, becomes a word of 0 or of all ones
            const Color kept = 0u - (Color)((bits[across / PACK_GROUND_BITS] >> (across % PACK_GROUND_BITS)) & 1ULL);
            row[across] &= kept;
        }
    }
    g_platform_guard->buf_release(mask, owner);
    return REDDO2D_READ;
}

// the raster `raster` written as the PNG at `path`, in a folder that the call makes
static unsigned int unpack_written(const AtlasUnpack *unpack, char *path, const Raster *raster)
{
    const CellOwner *const owner = unpack->args->owner;
    const embed_word folder = unpack_folder(path);
    const char mark = path[folder];
    path[folder] = '\0';
    const int made = platform_folders_made(path, UNPACK_MODE);
    path[folder] = mark;
    if (!made)
    {
        return REDDO2D_UNWRITTEN;
    }
    const unsigned long long bound =
        EMBED_CALL(reddo2d_png.bound, Reddo2dPngCfg, .width = raster->width, .height = raster->height);
    if (bound == 0ULL)
    {
        return REDDO2D_RANGE;
    }
    // the bound of an image is inside the bytes of a size, as its sides are REDDO2D_PNG_SIDE at most
    unsigned char *const file = g_platform_guard->temporary_buf_alloc((embed_word)bound, owner);
    if (file == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long size = 0ULL;
    unsigned int answer =
        EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = raster->width, .height = raster->height,
                   .raster = raster, .out = file, .room = bound, .size_out = &size, .owner = owner);
    answer = ((answer == REDDO2D_READ) && !platform_file_written(path, file, size)) ? REDDO2D_UNWRITTEN : answer;
    g_platform_guard->buf_release(file, owner);
    return answer;
}

// The path of the file of `region` into `path`, of REDDO2D_ART_PATH bytes. 1, or 0 where it does not fit
static int unpack_path(const AtlasUnpack *unpack, const Reddo2dAtlasRegion *region, char *path)
{
    VerbaLinea line = mmgr_line_over(path, REDDO2D_ART_PATH);
    mmgr_line_put(&line, unpack->args->out);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, region->name);
    if (region->index >= 0)
    {
        mmgr_line_ch(&line, '_');
        mmgr_line_decimal(&line, (unsigned long long)region->index, 1u);
    }
    mmgr_line_put(&line, (region->has_split != 0u) ? ".9.png" : ".png");
    return mmgr_line_finish(&line) != 0u;
}

// The image of the region `at` made in a cell and written. The answer is REDDO2D_READ or a refusal
static unsigned int unpack_region(const AtlasUnpack *unpack, unsigned int at)
{
    const Reddo2dAtlasRegion *const region = &unpack->atlas.regions[at];
    const CellOwner *const owner = unpack->args->owner;
    const Reddo2dAtlasPage *const page = &unpack->atlas.pages[region->page];
    const unsigned int edge = (region->has_split != 0u) ? 1u : 0u;
    char path[REDDO2D_ART_PATH];
    if (!unpack_path(unpack, region, path))
    {
        return unpack_refused(unpack->args, region->name, REDDO2D_TEXT_LONG);
    }
    if (!unpack_name_inside(region->name))
    {
        return REDDO2D_UNKNOWN;
    }
    if ((region->original_width == 0u) || (region->original_height == 0u) ||
        (region->original_width > (REDDO2D_PNG_SIDE - 2u)) || (region->original_height > (REDDO2D_PNG_SIDE - 2u)))
    {
        return REDDO2D_RANGE;
    }
    Raster raster = {.width = region->original_width + (2u * edge), .height = region->original_height + (2u * edge)};
    // a side is REDDO2D_PNG_SIDE at most, and its bytes fit a size
    const embed_word bytes = (embed_word)raster.width * raster.height * EMBED_SIZEOF(Color);
    raster.pixels = g_platform_guard->temporary_buf_alloc(bytes, owner);
    if (raster.pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = raster.pixels, .val = 0u, .bytes = bytes);
    const unsigned int straight = ((unpack->args->straight != 0u) || (page->pma != 0u)) ? 1u : 0u;
    unsigned int answer = unpack_pixels_put(unpack, region, straight, edge, &raster) ? REDDO2D_READ : REDDO2D_RANGE;
    answer = (answer == REDDO2D_READ) ? unpack_masked(unpack, at, &raster) : answer;
    if ((answer == REDDO2D_READ) && (edge != 0u))
    {
        Reddo2dAtlasImage lines = {.has_split = region->has_split, .has_pad = region->has_pad};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lines.split, .src = region->split, .bytes = EMBED_SIZEOF(lines.split));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lines.pad, .src = region->pad, .bytes = EMBED_SIZEOF(lines.pad));
        EMBED_CALL(reddo2d_ninepatch.drawn, Reddo2dNinepatchCfg, .raster = &raster, .image = &lines);
    }
    if (answer == REDDO2D_READ)
    {
        answer = unpack_written(unpack, path, &raster);
        answer = (answer == REDDO2D_READ) ? answer : unpack_refused(unpack->args, path, answer);
    }
    g_platform_guard->buf_release(raster.pixels, owner);
    return answer;
}

// The page `at` read into a cell, and its images written. The answer is REDDO2D_READ or a refusal
static unsigned int unpack_page(AtlasUnpack *unpack, unsigned int at)
{
    const Reddo2dAtlasUnpackCfg *const args = unpack->args;
    char path[REDDO2D_ART_PATH];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    const embed_word folder = unpack_folder(args->path);
    if (args->pages != EMBED_NULL)
    {
        mmgr_line_put(&line, args->pages);
    }
    else
    {
        (void)mmgr_line_put_n(&line, (folder != 0u) ? args->path : ".", (folder != 0u) ? folder : 1u);
    }
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, unpack->atlas.pages[at].name);
    if (mmgr_line_finish(&line) == 0u)
    {
        return unpack_refused(args, unpack->atlas.pages[at].name, REDDO2D_TEXT_LONG);
    }
    unpack->page = (Raster){0};
    unsigned int answer =
        EMBED_CALL(reddo2d_image_file.sized, Reddo2dImageFileCfg, .path = path, .width_out = &unpack->page.width,
                   .height_out = &unpack->page.height, .owner = args->owner);
    if (answer != REDDO2D_READ)
    {
        return unpack_refused(args, path, answer);
    }
    // a side of a page is REDDO2D_PNG_SIDE at most, and its bytes fit a size
    unpack->page.pixels = g_platform_guard->temporary_buf_alloc(
        (embed_word)unpack->page.width * unpack->page.height * EMBED_SIZEOF(Color), args->owner);
    if (unpack->page.pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    answer = EMBED_CALL(reddo2d_image_file.read, Reddo2dImageFileCfg, .path = path, .raster = &unpack->page,
                        .owner = args->owner);
    answer = (answer == REDDO2D_READ) ? answer : unpack_refused(args, path, answer);
    for (unsigned int region = 0u; (answer == REDDO2D_READ) && (region < unpack->atlas.regions_count); region += 1u)
    {
        if (unpack->atlas.regions[region].page == at)
        {
            answer = unpack_region(unpack, region);
            const int named = (answer != REDDO2D_READ) && (args->refused_out[0] == '\0');
            *args->line_out = named ? unpack->atlas.regions[region].line : *args->line_out;
            answer = named ? unpack_refused(args, args->path, answer) : answer;
            *args->count_out += (answer == REDDO2D_READ) ? 1u : 0u;
        }
    }
    g_platform_guard->buf_release(unpack->page.pixels, args->owner);
    return answer;
}

// What the meshes of the skeletons show of each region read into a cell and into the triangles. The answer is
// REDDO2D_READ or a refusal
static unsigned int unpack_projects(AtlasUnpack *unpack)
{
    const Reddo2dAtlasUnpackCfg *const args = unpack->args;
    const unsigned int count = unpack->atlas.regions_count;
    if ((args->projects == 0u) || (count == 0u))
    {
        return REDDO2D_READ;
    }
    // the regions are no more than the bytes of the atlas, and the product fits a size
    const embed_word bytes = (embed_word)count * EMBED_SIZEOF(Reddo2dAtlasImage);
    unpack->images = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (unpack->images == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = unpack->images, .val = 0u, .bytes = bytes);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dAtlasRegion *const region = &unpack->atlas.regions[at];
        unpack->images[at].index = (region->index >= 0) ? region->index : REDDO2D_ATLAS_NO_INDEX;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = unpack->images[at].name, .src = region->name,
                   .bytes = REDDO2D_CHAIN_BYTES);
    }
    unsigned int step = 0u;
    const Reddo2dExportCfg call = {.projects_read = args->projects_read,
                                   .projects = args->projects,
                                   .refused_out = args->refused_out,
                                   .sheet = args->sheet,
                                   .owner = args->owner,
                                   .line_out = args->line_out,
                                   .step_out = &step};
    return export_projects_boxed(&call, unpack->images, count, &unpack->triangles);
}

// The `length` bytes at `text` read as the atlas of the unpack, and the images of each page written. The answer is
// REDDO2D_READ or a refusal
static unsigned int unpack_text(AtlasUnpack *unpack, const char *text, unsigned int length)
{
    const Reddo2dAtlasUnpackCfg *const args = unpack->args;
    unsigned int pages = 0u;
    unsigned int regions = 0u;
    unsigned int answer = EMBED_CALL(reddo2d_atlas.counted, Reddo2dAtlasCfg, .text = text, .length = length,
                                     .pages_out = &pages, .regions_out = &regions);
    if (answer != REDDO2D_READ)
    {
        return unpack_refused(args, args->path, answer);
    }
    // the records of an atlas are no more than its bytes, and their product fits a size
    const embed_word records = ((embed_word)regions + 1u) * EMBED_SIZEOF(Reddo2dAtlasRegion);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        records + (((embed_word)pages + 1u) * EMBED_SIZEOF(Reddo2dAtlasPage)), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unpack->atlas = (Reddo2dAtlas){.regions = (Reddo2dAtlasRegion *)(void *)cell,
                                   .regions_room = regions,
                                   .pages = (Reddo2dAtlasPage *)(void *)(cell + records),
                                   .pages_room = pages};
    answer = EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = text, .length = length, .atlas = &unpack->atlas,
                        .line_out = args->line_out, .owner = args->owner);
    answer = (answer == REDDO2D_READ) ? unpack_projects(unpack) : unpack_refused(args, args->path, answer);
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < unpack->atlas.pages_count); at += 1u)
    {
        answer = unpack_page(unpack, at);
    }
    if (unpack->images != EMBED_NULL)
    {
        g_platform_guard->buf_release(unpack->images, args->owner);
    }
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

unsigned int reddo2d_atlas_unpacked(const Reddo2dAtlasUnpackCfg *args)
{
    unsigned long long size = 0ULL;
    *args->count_out = 0u;
    *args->line_out = 0u;
    args->refused_out[0] = '\0';
    if (!platform_file_size(args->path, &size))
    {
        return unpack_refused(args, args->path, REDDO2D_NAME_UNKNOWN);
    }
    if (size > UNPACK_ATLAS_BYTES)
    {
        return unpack_refused(args, args->path, REDDO2D_TOO_LARGE);
    }
    // the atlas is under UNPACK_ATLAS_BYTES, which a size and an unsigned int hold
    char *const text = g_platform_guard->temporary_buf_alloc((embed_word)size + 1u, args->owner);
    if (text == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    AtlasUnpack unpack = {.args = args};
    const Reddo2dExportCfg call = {.owner = args->owner};
    export_triangles_begun(&call, &unpack.triangles);
    const unsigned int answer = platform_file_read(args->path, text, size, &got)
                                    ? unpack_text(&unpack, text, (unsigned int)got)
                                    : unpack_refused(args, args->path, REDDO2D_NAME_UNKNOWN);
    export_triangles_ended(&call, &unpack.triangles);
    g_platform_guard->buf_release(text, args->owner);
    return answer;
}
