// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_cut.c: the names of the images of an import of Spine, and the cut of its atlas into the PNG files of the art.
// The cut reads the atlas into one cell at its size, and its regions into one cell at their count (atlas.h). Each page
// then reads once into a raster (png_art.h). Each region of the page goes into a raster of its frame. That raster goes
// to its file as a PNG, as a page of a sheet does (sheet_write.c). Each cell goes back in the reverse order of its take
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "art.h"
#include "atlas.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "png_art.h"
#include "png_write.h"
#include "spine.h"

// the digits that can follow the last `_` of a name, the end of the name of an atlas, and the end of a PNG
static const char s_decimal[] = "0123456789";
static const char s_atlas_end[] = ".atlas";
static const char s_png_end[] = ".png";
#define SPINE_CUT_ATLAS_END_BYTES 6u
_Static_assert((sizeof(s_atlas_end) - 1u) == SPINE_CUT_ATLAS_END_BYTES,
               "SPINE_CUT_ATLAS_END_BYTES must be the bytes of s_atlas_end without its zero");

// the permission bits of each folder that the cut makes
#define SPINE_CUT_FOLDER_MODE 0755u

// A cut: its call, the folder of the JSON and the folder of the art, each terminated, and the atlas
typedef struct
{
    const Reddo2dSpineCfg *args;
    char folder[REDDO2D_ART_PATH];
    char images[REDDO2D_ART_PATH];
    Reddo2dAtlas atlas;
} SpineCut;

// A find of the atlases of a folder: their count, and the name of the last
typedef struct
{
    unsigned int count;
    char name[REDDO2D_ART_PATH];
} SpineAtlasFind;

unsigned int reddo2d_spine_image_named(const Reddo2dSpineCfg *args)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    if (length >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    char *const file = args->file_out;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file, .src = args->name, .bytes = length + 1u);
    const char *const mark = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = file, .cap = length, .byte = '_');
    // the mark lies inside the name
    const size_t mark_at = (mark != NULL) ? (size_t)(mark - file) : length;
    const size_t digits = (mark != NULL) ? (length - mark_at - 1u) : 0u;
    if ((digits != 0u) &&
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = file + mark_at + 1u, .cap = digits, .other = s_decimal) ==
         digits))
    {
        file[mark_at] = '-';
    }
    return REDDO2D_READ;
}

// `folder`, a slash where `folder` holds bytes and ends in none, `name` and `end` put into `path` of REDDO2D_ART_PATH
// bytes. 1, or 0 where the path does not fit
static int spine_cut_joined(char *path, const char *folder, const char *name, const char *end)
{
    VerbaLinea line = {path, REDDO2D_ART_PATH, 0ULL};
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = folder, .cap = REDDO2D_ART_PATH);
    const embed_bool slashed = (length == 0u) || (folder[length - 1u] == '/') || (folder[length - 1u] == '\\');
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, slashed ? "" : "/");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, end);
    return mmgr_line_finish(&line) ? 1 : 0;
}

// The place of the last slash of either kind among the `length` bytes at `path`, or `length` where it holds none
static size_t spine_cut_slash(const char *path, size_t length)
{
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
    const char *const last = ((back != NULL) && ((slash == NULL) || (back > slash))) ? back : slash;
    // the slash lies inside the path
    return (last != NULL) ? (size_t)(last - path) : length;
}

// An entry of the folder of the JSON, counted and kept where it is an atlas
static void spine_atlas_entry(void *context, const char *name, int folder)
{
    SpineAtlasFind *const find = (SpineAtlasFind *)context;
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_ART_PATH);
    const embed_bool atlas = !folder && (length > SPINE_CUT_ATLAS_END_BYTES) && (length < REDDO2D_ART_PATH) &&
                             EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name + length - SPINE_CUT_ATLAS_END_BYTES,
                                        .cap = SPINE_CUT_ATLAS_END_BYTES, .other = s_atlas_end, .ci = 1);
    if (atlas)
    {
        find->count += 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = find->name, .src = name, .bytes = length + 1u);
    }
}

// The folder of the JSON into the cut, and the path of its atlas into `path_out`. The atlas is the file of the name of
// the JSON with `.atlas` in place of its end, else the one atlas of the folder. The answer is REDDO2D_READ,
// REDDO2D_NONE where the folder holds no such atlas, or REDDO2D_TEXT_LONG
static unsigned int spine_atlas_found(SpineCut *cut)
{
    const Reddo2dSpineCfg *const args = cut->args;
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->path, .cap = REDDO2D_ART_PATH);
    const size_t slash = spine_cut_slash(args->path, length);
    const size_t start = (slash == length) ? 0u : (slash + 1u);
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = args->path + start, .cap = length - start, .byte = '.');
    // the dot lies inside the name of the JSON
    const size_t stem = (dot != NULL) ? (size_t)(dot - args->path - start) : (length - start);
    // the stem is at most the length, and so this one test bounds both
    if (length >= REDDO2D_ART_PATH)
    {
        return REDDO2D_TEXT_LONG;
    }
    const size_t folder_bytes = (slash == length) ? 0u : slash;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cut->folder, .src = args->path, .bytes = folder_bytes);
    cut->folder[folder_bytes] = '\0';
    char name[REDDO2D_ART_PATH];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = args->path + start, .bytes = stem);
    name[stem] = '\0';
    if (!spine_cut_joined(args->path_out, cut->folder, name, s_atlas_end))
    {
        return REDDO2D_TEXT_LONG;
    }
    unsigned long long size = 0ULL;
    if (platform_file_size(args->path_out, &size))
    {
        return REDDO2D_READ;
    }
    SpineAtlasFind find = {0u, {'\0'}};
    const int listed = platform_folder_listed((folder_bytes != 0u) ? cut->folder : ".", spine_atlas_entry, &find);
    if (!listed || (find.count != 1u))
    {
        return REDDO2D_NONE;
    }
    return spine_cut_joined(args->path_out, cut->folder, find.name, "") ? REDDO2D_READ : REDDO2D_TEXT_LONG;
}

// The answer for the region `region` of the raster `page`. It is REDDO2D_READ where the region fits its page and its
// frame. It is REDDO2D_UNKNOWN for a turn other than 0, 90, 180 or 270 degrees, else REDDO2D_RANGE. A frame past
// REDDO2D_PNG_PIXELS or past REDDO2D_PNG_SIDE on a side does not fit
static unsigned int spine_cut_fits(const Reddo2dAtlasRegion *region, const Raster *page)
{
    if ((region->rotate % 90u) != 0u)
    {
        return REDDO2D_UNKNOWN;
    }
    // each unsigned int and each embed_i32 widens whole into an embed_i64, and so no sum or difference here wraps
    const embed_i64 region_width = region->width;
    const embed_i64 region_height = region->height;
    const embed_bool turned = (region->rotate == 90u) || (region->rotate == 270u);
    const embed_i64 across = turned ? region_height : region_width;
    const embed_i64 down = turned ? region_width : region_height;
    const embed_i64 width = region->original_width;
    const embed_i64 height = region->original_height;
    const embed_i64 left = region->offset_x;
    // the top of the region in its frame, from the bottom that the atlas measures its offset from
    const embed_i64 top = height - region->offset_y - region_height;
    const embed_bool on_page = ((region->x + across) <= page->width) && ((region->y + down) <= page->height);
    const embed_bool in_frame = (left >= 0LL) && (top >= 0LL) && ((left + region_width) <= width) &&
                                ((top + region_height) <= height);
    const embed_bool sized = (width != 0LL) && (height != 0LL) && (width <= REDDO2D_PNG_SIDE) &&
                             (height <= REDDO2D_PNG_SIDE) && ((width * height) <= REDDO2D_PNG_PIXELS);
    return (on_page && in_frame && sized) ? REDDO2D_READ : REDDO2D_RANGE;
}

// The color `color` of a page with `pma` with its alpha taken out of each channel, as straight 0xAARRGGBB
static Color spine_cut_straight(Color color)
{
    const unsigned int alpha = color >> 24u;
    Color straight = color & 0xff000000u;
    for (unsigned int shift = 0u; (alpha != 0u) && (shift < 24u); shift += 8u)
    {
        const unsigned int channel = (((color >> shift) & 0xffu) * 255u + (alpha / 2u)) / alpha;
        straight |= ((channel > 255u) ? 255u : channel) << shift;
    }
    return straight;
}

// The place on `page` of the pixel at `column` and `row` of the region `region`, which its page turns 90, 180 or 270
// degrees, as the meshes of Spine read it. The size of the region is its size before the turn
static size_t spine_cut_turned(const Reddo2dAtlasRegion *region, const Raster *page, unsigned int column,
                               unsigned int row)
{
    const unsigned int width = region->width;
    const unsigned int height = region->height;
    const unsigned int across = (region->rotate == 90u)    ? row
                                : (region->rotate == 180u) ? (width - 1u - column)
                                                           : (height - 1u - row);
    const unsigned int down = (region->rotate == 90u)    ? (width - 1u - column)
                              : (region->rotate == 180u) ? (height - 1u - row)
                                                         : column;
    // the region lies inside its page, as spine_cut_fits holds, and so its place widens whole into a size
    return ((size_t)(region->y + down) * page->width) + region->x + across;
}

// The pixels of the region `region` of `page` put into `frame` at their offsets in the frame, each row in turn. A
// region that its page turns turns back. Where `pma` is 1, each color loses its alpha
static void spine_cut_copied(const Reddo2dAtlasRegion *region, const Raster *page, unsigned int pma, Raster *frame)
{
    // the offsets are at 0 or above, as spine_cut_fits holds, and so each turns whole into an unsigned int
    const unsigned int left = (unsigned int)region->offset_x;
    const unsigned int top = region->original_height - (unsigned int)region->offset_y - region->height;
    // the region lies inside its page and its frame, as spine_cut_fits holds, and each width widens whole into a size
    const size_t frame_width = frame->width;
    const size_t page_width = page->width;
    const size_t row_bytes = region->width * sizeof(Color);
    for (unsigned int row = 0u; row < region->height; row += 1u)
    {
        Color *const into = frame->pixels + ((top + row) * frame_width) + left;
        if (region->rotate == 0u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into,
                       .src = page->pixels + ((region->y + row) * page_width) + region->x, .bytes = row_bytes);
        }
        for (unsigned int column = 0u; (region->rotate != 0u) && (column < region->width); column += 1u)
        {
            into[column] = page->pixels[spine_cut_turned(region, page, column, row)];
        }
        for (unsigned int column = 0u; (pma != 0u) && (column < region->width); column += 1u)
        {
            into[column] = spine_cut_straight(into[column]);
        }
    }
}

// The raster `frame` written as a PNG to the file at `path_out` of the call. The answer is REDDO2D_READ, a refusal of
// reddo2d_png_written, REDDO2D_NO_CELL, or REDDO2D_UNWRITTEN
static unsigned int spine_cut_written(const Reddo2dSpineCfg *args, const Raster *frame)
{
    const unsigned long long bound =
        EMBED_CALL(reddo2d_png.bound, Reddo2dPngCfg, .width = frame->width, .height = frame->height);
    // the bound of a frame of REDDO2D_PNG_PIXELS at most fits a size
    unsigned char *const file =
        (bound != 0ULL) ? g_platform_guard->temporary_buf_alloc((size_t)bound, args->owner) : NULL;
    if (file == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long size = 0ULL;
    unsigned int answer =
        EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = frame->width, .height = frame->height, .raster = frame,
                   .out = file, .room = bound, .size_out = &size, .owner = args->owner);
    if ((answer == REDDO2D_READ) && !platform_file_written(args->path_out, file, size))
    {
        answer = REDDO2D_UNWRITTEN;
    }
    g_platform_guard->buf_release(file, args->owner);
    return answer;
}

// The region `region` of the raster `page` cut into its file in the folder of the art, its folders made first. A file
// that is there stays. The answer is REDDO2D_READ, or a refusal of reddo2d_spine_cut
static unsigned int spine_cut_region(const SpineCut *cut, const Reddo2dAtlasRegion *region, const Raster *page)
{
    const Reddo2dSpineCfg *const args = cut->args;
    char file[REDDO2D_CHAIN_BYTES];
    unsigned int answer =
        EMBED_CALL(reddo2d_spine.image_named, Reddo2dSpineCfg, .name = region->name, .file_out = file);
    answer = ((answer == REDDO2D_READ) && !spine_cut_joined(args->path_out, cut->images, file, s_png_end))
                 ? REDDO2D_TEXT_LONG
                 : answer;
    unsigned long long size = 0ULL;
    if ((answer != REDDO2D_READ) || platform_file_size(args->path_out, &size))
    {
        return answer;
    }
    answer = spine_cut_fits(region, page);
    char folder[REDDO2D_ART_PATH];
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->path_out, .cap = REDDO2D_ART_PATH);
    const size_t slash = spine_cut_slash(args->path_out, length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder, .src = args->path_out, .bytes = slash);
    folder[slash] = '\0';
    answer = ((answer == REDDO2D_READ) && (slash != length) && !platform_folders_made(folder, SPINE_CUT_FOLDER_MODE))
                 ? REDDO2D_UNWRITTEN
                 : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the frame fits REDDO2D_PNG_PIXELS, as spine_cut_fits holds, and its bytes fit a size
    const size_t bytes = (size_t)region->original_width * region->original_height * sizeof(Color);
    Raster frame = {.width = region->original_width,
                    .height = region->original_height,
                    .pixels = g_platform_guard->temporary_buf_alloc(bytes, args->owner)};
    if (frame.pixels == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame.pixels, .val = 0u, .bytes = bytes);
    spine_cut_copied(region, page, cut->atlas.pages[region->page].pma, &frame);
    answer = spine_cut_written(args, &frame);
    g_platform_guard->buf_release(frame.pixels, args->owner);
    return answer;
}

// The page `page` of the atlas read into a raster, and each region of it cut. A name with frames of an index cuts its
// first frame alone, the first in the order of the sort. The answer is REDDO2D_READ, or a refusal of reddo2d_spine_cut
static unsigned int spine_cut_page(const SpineCut *cut, unsigned int page)
{
    const Reddo2dSpineCfg *const args = cut->args;
    if (!spine_cut_joined(args->path_out, cut->folder, cut->atlas.pages[page].name, ""))
    {
        return REDDO2D_TEXT_LONG;
    }
    unsigned long long size = 0ULL;
    const int sized = platform_file_size(args->path_out, &size);
    if (!sized || (size >= REDDO2D_FILE_BYTES))
    {
        return sized ? REDDO2D_TOO_LARGE : REDDO2D_NAME_UNKNOWN;
    }
    // the page is below REDDO2D_FILE_BYTES, and its bytes fit a size
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc((size_t)size + 1u, args->owner);
    if (bytes == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Raster raster = {.pixels = NULL};
    unsigned long long got = 0ULL;
    unsigned int answer = platform_file_read(args->path_out, bytes, size, &got)
                              ? EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = bytes, .size = got,
                                           .raster_out = &raster, .owner = args->owner, .persistent = 0u)
                              : REDDO2D_NAME_UNKNOWN;
    const Reddo2dAtlasRegion *const regions = cut->atlas.regions;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < cut->atlas.regions_count); at += 1u)
    {
        const embed_bool later = (at != 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = regions[at - 1u].name,
                                                           .other = regions[at].name, .bytes = REDDO2D_CHAIN_BYTES) == 0);
        answer = ((regions[at].page == page) && !later) ? spine_cut_region(cut, &regions[at], &raster) : answer;
    }
    if (raster.pixels != NULL)
    {
        g_platform_guard->buf_release(raster.pixels, args->owner);
    }
    g_platform_guard->buf_release(bytes, args->owner);
    return answer;
}

// The `length` bytes at `text`, the atlas, read into the cut at the count of its names, and each page cut. The answer
// is REDDO2D_READ, or a refusal of reddo2d_spine_cut
static unsigned int spine_cut_atlas(SpineCut *cut, const char *text, unsigned int length)
{
    const Reddo2dSpineCfg *const args = cut->args;
    unsigned int names = 0u;
    unsigned int answer =
        EMBED_CALL(reddo2d_atlas.counted, Reddo2dAtlasCfg, .text = text, .length = length, .regions_out = &names);
    // the names are below REDDO2D_REGIONS and REDDO2D_PAGES together, as the count checks, and their bytes fit a size
    void *const cell = (answer == REDDO2D_READ) ? g_platform_guard->temporary_buf_alloc(
                                                      ((size_t)names * sizeof(Reddo2dAtlasRegion)) + 8u, args->owner)
                                                : NULL;
    if (cell == NULL)
    {
        return (answer == REDDO2D_READ) ? REDDO2D_NO_CELL : answer;
    }
    cut->atlas.regions = (Reddo2dAtlasRegion *)cell;
    cut->atlas.regions_room = names;
    answer = EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = text, .length = length, .atlas = &cut->atlas,
                        .line_out = args->line_out, .owner = args->owner);
    for (unsigned int page = 0u; (answer == REDDO2D_READ) && (page < cut->atlas.pages_count); page += 1u)
    {
        answer = spine_cut_page(cut, page);
    }
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

// The atlas beside the JSON of the cut `cut` found, read, and cut into the folder of the art. The answer is as
// reddo2d_spine_cut gives it
static unsigned int spine_cut_read(SpineCut *cut)
{
    const Reddo2dSpineCfg *const args = cut->args;
    const unsigned int found = spine_atlas_found(cut);
    if (found != REDDO2D_READ)
    {
        return (found == REDDO2D_NONE) ? REDDO2D_READ : found;
    }
    if (!spine_cut_joined(cut->images, cut->folder, args->images, ""))
    {
        return REDDO2D_TEXT_LONG;
    }
    unsigned long long size = 0ULL;
    const int sized = platform_file_size(args->path_out, &size);
    if (!sized || (size >= REDDO2D_FILE_BYTES))
    {
        return sized ? REDDO2D_TOO_LARGE : REDDO2D_NAME_UNKNOWN;
    }
    // the atlas is below REDDO2D_FILE_BYTES, and its bytes fit a size
    char *const text = g_platform_guard->temporary_buf_alloc((size_t)size + 1u, args->owner);
    if (text == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    const int filled = platform_file_read(args->path_out, text, size, &got);
    text[filled ? got : 0ULL] = '\0';
    // the atlas is below REDDO2D_FILE_BYTES, which an unsigned int holds
    const unsigned int answer = filled ? spine_cut_atlas(cut, text, (unsigned int)got) : REDDO2D_NAME_UNKNOWN;
    g_platform_guard->buf_release(text, args->owner);
    return answer;
}

unsigned int reddo2d_spine_cut(const Reddo2dSpineCfg *args)
{
    *args->line_out = 0u;
    args->path_out[0u] = '\0';
    if (args->images[0u] == '\0')
    {
        return REDDO2D_READ;
    }
    // the atlas of a cut holds REDDO2D_PAGES pages inline, too large for the stack, and the cut gives it back
    SpineCut *const cut = g_platform_guard->temporary_buf_alloc(sizeof(SpineCut), args->owner);
    if (cut == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cut, .val = 0u, .bytes = sizeof(SpineCut));
    cut->args = args;
    const unsigned int answer = spine_cut_read(cut);
    g_platform_guard->buf_release(cut, args->owner);
    return answer;
}
