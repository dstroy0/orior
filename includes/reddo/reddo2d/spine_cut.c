// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_cut.c: the names of the images of an import of Spine, and the cut of one atlas into the PNG files of the art.
// The cut reads the atlas into one cell at its size. Its regions, pages and pairs go into one cell at their counts
// (atlas.h).
//
// The regions with no index go first, then the first frame of each name, then each frame. A file that is there stays.
// Thus a region with no index goes before a frame of the same file.
//
// Each page that gives an image reads into a raster (png_art.h). Each region of the page goes into a raster
// of its frame. That raster goes to its file as a PNG, as a page of a sheet does (sheet_write.c). Each cell goes back
// in the reverse order of its take
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "png_write.h"
#include "spine_cut_internal.h"

// the digits that can follow the last `_` of a name, and the end of a PNG
static const char s_decimal[] = "0123456789";
static const char s_png_end[] = ".png";

// the permission bits of each folder that the cut makes
#define SPINE_CUT_FOLDER_MODE 0755u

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
    if ((digits != 0u) && (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = file + mark_at + 1u, .cap = digits,
                                      .other = s_decimal) == digits))
    {
        file[mark_at] = '-';
    }
    return REDDO2D_READ;
}

unsigned int spine_file_part(const char *file, Reddo2dPngPart *part_out)
{
    // the name of the file is below REDDO2D_CHAIN_BYTES bytes, and the room after it holds the end of a PNG
    char path[REDDO2D_CHAIN_BYTES + sizeof(s_png_end)];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, file);
    mmgr_line_put(&line, s_png_end);
    // the length of the path is far inside an unsigned int
    const unsigned int length = (unsigned int)mmgr_line_finish(&line);
    return EMBED_CALL(reddo2d_png_art.named, Reddo2dPngArtCfg, .path = path, .length = length, .part_out = part_out);
}

int spine_cut_joined(char *path, const char *folder, const char *name, const char *end)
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

size_t spine_cut_slash(const char *path, size_t length)
{
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
    const char *const last = ((back != NULL) && ((slash == NULL) || (back > slash))) ? back : slash;
    // the slash lies inside the path
    return (last != NULL) ? (size_t)(last - path) : length;
}

// the turns of a region that the cut takes back, in degrees
#define SPINE_CUT_QUARTER 90.0f
#define SPINE_CUT_HALF 180.0f
#define SPINE_CUT_THREE 270.0f

// The answer for the region `region` of the raster `page`. It is REDDO2D_READ where the region fits its page and its
// frame. It is REDDO2D_UNKNOWN for a turn other than 0, 90, 180 or 270 degrees, else REDDO2D_RANGE. A frame past
// REDDO2D_PNG_PIXELS or past REDDO2D_PNG_SIDE on a side does not fit
static unsigned int spine_cut_fits(const Reddo2dAtlasRegion *region, const Raster *page)
{
    const embed_bool turned = (region->rotate == SPINE_CUT_QUARTER) || (region->rotate == SPINE_CUT_THREE);
    if (!turned && (region->rotate != 0.0f) && (region->rotate != SPINE_CUT_HALF))
    {
        return REDDO2D_UNKNOWN;
    }
    // each unsigned int and each embed_i32 widens whole into an embed_i64, and so no sum or difference here wraps
    const embed_i64 region_width = region->width;
    const embed_i64 region_height = region->height;
    const embed_i64 across = turned ? region_height : region_width;
    const embed_i64 down = turned ? region_width : region_height;
    const embed_i64 width = region->original_width;
    const embed_i64 height = region->original_height;
    const embed_i64 left = region->offset_x;
    // the top of the region in its frame, from the bottom that the atlas measures its offset from
    const embed_i64 top = height - region->offset_y - region_height;
    const embed_bool on_page = ((region->x + across) <= page->width) && ((region->y + down) <= page->height);
    const embed_bool in_frame =
        (left >= 0LL) && (top >= 0LL) && ((left + region_width) <= width) && ((top + region_height) <= height);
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
    const unsigned int across = (region->rotate == SPINE_CUT_QUARTER) ? row
                                : (region->rotate == SPINE_CUT_HALF)  ? (width - 1u - column)
                                                                      : (height - 1u - row);
    const unsigned int down = (region->rotate == SPINE_CUT_QUARTER) ? (width - 1u - column)
                              : (region->rotate == SPINE_CUT_HALF)  ? (height - 1u - row)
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
        if (region->rotate == 0.0f)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into,
                       .src = page->pixels + ((region->y + row) * page_width) + region->x, .bytes = row_bytes);
        }
        for (unsigned int column = 0u; (region->rotate != 0.0f) && (column < region->width); column += 1u)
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

// Whether the cut takes the file `file` of the folder of the art. A cut of named images takes a file only where its
// part is one of them
static int spine_cut_named(const SpineCut *cut, const char *file)
{
    if (cut->named == 0u)
    {
        return 1;
    }
    Reddo2dPngPart part;
    return (spine_file_part(file, &part) == REDDO2D_READ) &&
           (EMBED_CALL(reddo2d_chain.found, Reddo2dChainCfg, .names = cut->parts, .names_count = cut->parts_count,
                       .name = part.name) != REDDO2D_NONE);
}

// Whether the stage of the cut makes a file of the region at the place `at`. The regions go in the order of their names
// and indexes. Thus the region before the first frame of a name has another name, or no index
static int spine_cut_staged(const SpineCut *cut, unsigned int at)
{
    const Reddo2dAtlasRegion *const region = &cut->atlas.regions[at];
    const embed_bool plain = region->index == REDDO2D_ATLAS_NO_INDEX;
    if (cut->stage != SPINE_CUT_FIRST)
    {
        return plain == (cut->stage == SPINE_CUT_PLAIN);
    }
    const Reddo2dAtlasRegion *const before = (at != 0u) ? &cut->atlas.regions[at - 1u] : NULL;
    const embed_bool later = (before != NULL) && (before->index != REDDO2D_ATLAS_NO_INDEX) &&
                             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = before->name, .other = region->name,
                                         .bytes = REDDO2D_CHAIN_BYTES) == 0);
    return !plain && !later;
}

// The path of the file of the region at the place `at`, into `path_out` of the call. The page `page` cuts that region
// in the stage of the cut. The file of a frame by its index is that of the image `<name>_<index>`. The answer is
// REDDO2D_READ, REDDO2D_NONE where the page has nothing to cut there, or REDDO2D_TEXT_LONG
static unsigned int spine_cut_region_named(SpineCut *cut, unsigned int page, unsigned int at)
{
    const Reddo2dSpineCfg *const args = cut->args;
    const Reddo2dAtlasRegion *const region = &cut->atlas.regions[at];
    if ((region->page != page) || spine_cut_unsized(region) || !spine_cut_staged(cut, at))
    {
        return REDDO2D_NONE;
    }
    char frame[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(frame, sizeof(frame));
    mmgr_line_put(&line, region->name);
    mmgr_line_ch(&line, '_');
    mmgr_line_decimal_signed(&line, region->index);
    const embed_bool whole = mmgr_line_finish(&line) != 0u;
    const embed_bool framed = cut->stage == SPINE_CUT_FRAMES;
    char file[REDDO2D_CHAIN_BYTES];
    const unsigned int answer = (framed && !whole)
                                    ? REDDO2D_TEXT_LONG
                                    : EMBED_CALL(reddo2d_spine.image_named, Reddo2dSpineCfg,
                                                 .name = framed ? frame : region->name, .file_out = file);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (!spine_cut_named(cut, file))
    {
        return REDDO2D_NONE;
    }
    if (!spine_cut_joined(args->path_out, cut->images, file, s_png_end))
    {
        return REDDO2D_TEXT_LONG;
    }
    unsigned long long size = 0ULL;
    const int filed = platform_file_size(args->path_out, &size);
    cut->filed = filed ? 1u : cut->filed;
    return filed ? REDDO2D_NONE : REDDO2D_READ;
}

// The refusal `answer` of the region at the line `line` of the atlas kept in the cut, where it is the first one
static void spine_cut_refused(SpineCut *cut, unsigned int answer, unsigned int line)
{
    if (cut->refused == REDDO2D_READ)
    {
        cut->refused = answer;
        cut->refused_line = line;
    }
}

// The region `region` of the raster `page`, which spine_cut_fits takes, cut into the file at `path_out` of the call,
// its folders made first. The answer is REDDO2D_READ, or a refusal of reddo2d_spine_cut
static unsigned int spine_cut_region(SpineCut *cut, const Reddo2dAtlasRegion *region, const Raster *page)
{
    const Reddo2dSpineCfg *const args = cut->args;
    char folder[REDDO2D_ART_PATH];
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->path_out, .cap = REDDO2D_ART_PATH);
    const size_t slash = spine_cut_slash(args->path_out, length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder, .src = args->path_out, .bytes = slash);
    folder[slash] = '\0';
    if ((slash != length) && !platform_folders_made(folder, SPINE_CUT_FOLDER_MODE))
    {
        return REDDO2D_UNWRITTEN;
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
    const unsigned int answer = spine_cut_written(args, &frame);
    cut->filed = (answer == REDDO2D_READ) ? 1u : cut->filed;
    g_platform_guard->buf_release(frame.pixels, args->owner);
    return answer;
}

// The place of the first region from the place `at` on that the page `page` cuts in the stage of the cut. The path of
// its file goes into `path_out` of the call. The answer is the count of the regions where there is none. A region whose
// path does not fit is a refusal of that region alone
static unsigned int spine_cut_region_next(SpineCut *cut, unsigned int page, unsigned int at)
{
    unsigned int next = at;
    unsigned int named = REDDO2D_NONE;
    for (; next < cut->atlas.regions_count; next += 1u)
    {
        named = spine_cut_region_named(cut, page, next);
        if (named == REDDO2D_READ)
        {
            break;
        }
        if (named != REDDO2D_NONE)
        {
            spine_cut_refused(cut, named, cut->atlas.regions[next].line);
        }
    }
    return next;
}

// The page `page` of the atlas read into a raster. The stage of the cut then cuts each region of it that has no file
// yet. A page with no such region does not read in a cut of named images, or after the first stage. A region that does
// not fit its page does not stop the others. The answer is REDDO2D_READ, or a refusal of reddo2d_spine_cut
static unsigned int spine_cut_page(SpineCut *cut, unsigned int page)
{
    const Reddo2dSpineCfg *const args = cut->args;
    const unsigned int first = spine_cut_region_next(cut, page, 0u);
    // each page of an atlas that gives all its regions is there, and a page that is not there is a refusal
    const embed_bool whole = (cut->named == 0u) && (cut->stage == SPINE_CUT_PLAIN);
    if (!whole && (first == cut->atlas.regions_count))
    {
        return REDDO2D_READ;
    }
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
    // the path of the file of the page went over the path of the first region, and so the find begins at it again
    unsigned int at = first;
    while (answer == REDDO2D_READ)
    {
        at = spine_cut_region_next(cut, page, at);
        if (at == cut->atlas.regions_count)
        {
            break;
        }
        const Reddo2dAtlasRegion *const region = &cut->atlas.regions[at];
        const unsigned int fits = spine_cut_fits(region, &raster);
        if (fits == REDDO2D_READ)
        {
            answer = spine_cut_region(cut, region, &raster);
        }
        else
        {
            spine_cut_refused(cut, fits, region->line);
        }
        at += 1u;
    }
    if (raster.pixels != NULL)
    {
        g_platform_guard->buf_release(raster.pixels, args->owner);
    }
    g_platform_guard->buf_release(bytes, args->owner);
    return answer;
}

// The `length` bytes at `text`, the atlas, read into the cut at the counts of its records. Its notes go once, as the
// cut of the pages with `pma` follows that of the others. Each stage then cuts the pages that the cut takes. The answer
// is REDDO2D_READ, or a refusal of reddo2d_spine_cut
static unsigned int spine_cut_pages(SpineCut *cut, const char *text, unsigned int length)
{
    const Reddo2dSpineCfg *const args = cut->args;
    unsigned int pages = 0u;
    unsigned int regions = 0u;
    unsigned int pairs = 0u;
    unsigned int answer = EMBED_CALL(reddo2d_atlas.counted, Reddo2dAtlasCfg, .text = text, .length = length,
                                     .pages_out = &pages, .regions_out = &regions, .pairs_out = &pairs);
    // each region, page and pair is a line of a text below REDDO2D_FILE_BYTES. Thus the bytes of all of them fit a size
    const size_t regions_bytes = (size_t)regions * sizeof(Reddo2dAtlasRegion);
    const size_t pages_bytes = (size_t)pages * sizeof(Reddo2dAtlasPage);
    void *const cell =
        (answer == REDDO2D_READ)
            ? g_platform_guard->temporary_buf_alloc(
                  regions_bytes + pages_bytes + ((size_t)pairs * sizeof(Reddo2dAtlasPair)) + 8u, args->owner)
            : NULL;
    if (cell == NULL)
    {
        return (answer == REDDO2D_READ) ? REDDO2D_NO_CELL : answer;
    }
    cut->atlas.regions = (Reddo2dAtlasRegion *)cell;
    cut->atlas.regions_room = regions;
    // each record holds numbers of 32 bits at most, and so the pages and the pairs follow the regions in line
    cut->atlas.pages = (Reddo2dAtlasPage *)(void *)((unsigned char *)cell + regions_bytes);
    cut->atlas.pages_room = pages;
    cut->atlas.pairs = (Reddo2dAtlasPair *)(void *)((unsigned char *)cell + regions_bytes + pages_bytes);
    cut->atlas.pairs_room = pairs;
    answer = EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = text, .length = length, .atlas = &cut->atlas,
                        .line_out = args->line_out, .owner = args->owner);
    answer = ((answer == REDDO2D_READ) && (cut->pages != SPINE_CUT_PAGES_PMA)) ? spine_cut_noted(cut, text) : answer;
    const unsigned int count = cut->atlas.pages_count;
    for (unsigned int turn = 0u; (answer == REDDO2D_READ) && (turn < (SPINE_CUT_STAGES * count)); turn += 1u)
    {
        const unsigned int page = turn % count;
        cut->stage = turn / count;
        const embed_bool taken = (cut->pages == SPINE_CUT_PAGES) ||
                                 ((cut->pages == SPINE_CUT_PAGES_PMA) == (cut->atlas.pages[page].pma != 0u));
        answer = taken ? spine_cut_page(cut, page) : REDDO2D_READ;
    }
    cut->atlas = (Reddo2dAtlas){0};
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

unsigned int spine_cut_atlas(SpineCut *cut)
{
    const Reddo2dSpineCfg *const args = cut->args;
    cut->refused = REDDO2D_READ;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cut->file, .src = args->path_out, .bytes = REDDO2D_ART_PATH);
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
    const unsigned int answer = filled ? spine_cut_pages(cut, text, (unsigned int)got) : REDDO2D_NAME_UNKNOWN;
    g_platform_guard->buf_release(text, args->owner);
    if (cut->refused == REDDO2D_READ)
    {
        return answer;
    }
    // the refusal of a region goes before one that stops the cut after it
    *args->line_out = cut->refused_line;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->path_out, .src = cut->file, .bytes = REDDO2D_ART_PATH);
    return cut->refused;
}
