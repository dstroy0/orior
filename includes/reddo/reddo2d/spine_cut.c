// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_cut.c: the cut of one atlas into the PNG files of the art. The cut reads the atlas into one cell at its size.
// Its regions, pages and pairs go into one cell at their counts (atlas.h), with a byte for each region and each page.
//
// The regions with no index go first, then the first frame of each name, then each frame. A cut puts each file once.
// Thus a region with no index goes before a frame of the same file.
//
// Each page that gives an image reads into a raster (png_art.h). Each region of the page goes into a raster of its
// frame, and that raster goes to its file (spine_cut_file.c). Each cell goes back in the reverse order of its take
#include "memoria_operor/memoria_operor.h"
#include "png_write.h"
#include "spine_cut_internal.h"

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
static embed_word spine_cut_turned(const Reddo2dAtlasRegion *region, const Raster *page, unsigned int column,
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
    return ((embed_word)(region->y + down) * page->width) + region->x + across;
}

// The pixels of the region `region` of `page` put into `frame` at their offsets in the frame, each row in turn. A
// region that its page turns turns back. Where `pma` is 1, each color loses its alpha
static void spine_cut_copied(const Reddo2dAtlasRegion *region, const Raster *page, unsigned int pma, Raster *frame)
{
    // the offsets are at 0 or above, as spine_cut_fits holds, and so each turns whole into an unsigned int
    const unsigned int left = (unsigned int)region->offset_x;
    const unsigned int top = region->original_height - (unsigned int)region->offset_y - region->height;
    // the region lies inside its page and its frame, as spine_cut_fits holds, and each width widens whole into a size
    const embed_word frame_width = frame->width;
    const embed_word page_width = page->width;
    const embed_word row_bytes = region->width * EMBED_SIZEOF(Color);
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

// The refusal `answer` of the region at the place `at` put, at its line of the atlas where `path` is EMBED_NULL. No
// later stage takes that region again
static void spine_cut_region_refused(SpineCut *cut, unsigned int answer, const char *path, unsigned int at)
{
    cut->failed[at] = 1u;
    spine_cut_refused(cut, answer, (path != EMBED_NULL) ? path : cut->file,
                      (path != EMBED_NULL) ? 0u : cut->atlas.regions[at].line);
}

// The region `region` of the raster `page`, which spine_cut_fits takes, cut into the file that the last find put into
// the cut. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or a refusal of spine_cut_file_put
static unsigned int spine_cut_region(SpineCut *cut, const Reddo2dAtlasRegion *region, const Raster *page)
{
    // the frame fits REDDO2D_PNG_PIXELS, as spine_cut_fits holds, and its bytes fit a size
    const embed_word bytes = (embed_word)region->original_width * region->original_height * EMBED_SIZEOF(Color);
    Raster frame = {.width = region->original_width,
                    .height = region->original_height,
                    .pixels = g_platform_guard->temporary_buf_alloc(bytes, cut->args->owner)};
    if (frame.pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame.pixels, .val = 0u, .bytes = bytes);
    spine_cut_copied(region, page, cut->atlas.pages[region->page].pma, &frame);
    const unsigned int answer = spine_cut_file_put(cut, &frame);
    g_platform_guard->buf_release(frame.pixels, cut->args->owner);
    return answer;
}

// The place of the first region, from the place `at` on, that the page `page` cuts in the stage of the cut. Its file
// goes into the cut. The answer is the count of the regions where there is none. A region whose path does not fit is a
// refusal of that region alone
static unsigned int spine_cut_region_next(SpineCut *cut, unsigned int page, unsigned int at)
{
    unsigned int next = at;
    unsigned int found = REDDO2D_NONE;
    for (; next < cut->atlas.regions_count; next += 1u)
    {
        const embed_bool taken = (cut->atlas.regions[next].page == page) && (cut->failed[next] == 0u);
        found = taken ? spine_cut_file_found(cut, next) : REDDO2D_NONE;
        if (found == REDDO2D_READ)
        {
            break;
        }
        if (found != REDDO2D_NONE)
        {
            spine_cut_region_refused(cut, found, EMBED_NULL, next);
        }
    }
    return next;
}

// The file at `page` of the cut read into `raster`. Its bytes go into a cell that goes back before the call returns.
// The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN for a file that is not there, or a refusal of the read
static unsigned int spine_cut_page_read(const SpineCut *cut, Raster *raster)
{
    const CellOwner *const owner = cut->args->owner;
    unsigned long long size = 0ULL;
    const int sized = platform_file_size(cut->page, &size);
    if (!sized || (size >= REDDO2D_FILE_BYTES))
    {
        return sized ? REDDO2D_TOO_LARGE : REDDO2D_NAME_UNKNOWN;
    }
    // the page is below REDDO2D_FILE_BYTES, and its bytes fit a size
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc((embed_word)size + 1u, owner);
    if (bytes == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    const unsigned int answer = platform_file_read(cut->page, bytes, size, &got)
                                    ? EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = bytes, .size = got,
                                                 .raster_out = raster, .owner = owner, .persistent = 0u)
                                    : REDDO2D_NAME_UNKNOWN;
    g_platform_guard->buf_release(bytes, owner);
    return answer;
}

// The page `page` of the atlas read into a raster. The stage of the cut then cuts each region of it that has no file
// yet. A page with no such region does not read in a cut of named images, or after the first stage. A page that does
// not read is one refusal, and no later stage takes it again. A region that does not cut does not stop the others
static void spine_cut_page(SpineCut *cut, unsigned int page)
{
    unsigned char *const failed = &cut->failed[cut->atlas.regions_count + page];
    unsigned int at = (*failed == 0u) ? spine_cut_region_next(cut, page, 0u) : cut->atlas.regions_count;
    // each page of an atlas that gives all its regions is there, and a page that is not there is a refusal
    const embed_bool whole = (cut->named == 0u) && (cut->stage == SPINE_CUT_PLAIN);
    if ((*failed != 0u) || (!whole && (at == cut->atlas.regions_count)))
    {
        return;
    }
    Raster raster = {.pixels = EMBED_NULL};
    const embed_bool fits = spine_cut_joined(cut->page, cut->folder, cut->atlas.pages[page].name, "");
    const unsigned int answer = fits ? spine_cut_page_read(cut, &raster) : REDDO2D_TEXT_LONG;
    if (answer != REDDO2D_READ)
    {
        *failed = 1u;
        spine_cut_refused(cut, answer, fits ? cut->page : cut->file, 0u);
    }
    while ((answer == REDDO2D_READ) && (at < cut->atlas.regions_count))
    {
        const Reddo2dAtlasRegion *const region = &cut->atlas.regions[at];
        const unsigned int in_page = spine_cut_fits(region, &raster);
        const unsigned int put = (in_page == REDDO2D_READ) ? spine_cut_region(cut, region, &raster) : in_page;
        if (put != REDDO2D_READ)
        {
            spine_cut_region_refused(cut, put, (in_page == REDDO2D_READ) ? cut->target : EMBED_NULL, at);
        }
        at = spine_cut_region_next(cut, page, at + 1u);
    }
    if (raster.pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(raster.pixels, cut->args->owner);
    }
}

// Each stage of the cut of each page that the cut takes
static void spine_cut_stages(SpineCut *cut)
{
    const unsigned int count = cut->atlas.pages_count;
    for (unsigned int turn = 0u; turn < (SPINE_CUT_STAGES * count); turn += 1u)
    {
        const unsigned int page = turn % count;
        cut->stage = turn / count;
        if ((cut->pages == SPINE_CUT_PAGES) ||
            ((cut->pages == SPINE_CUT_PAGES_PMA) == (cut->atlas.pages[page].pma != 0u)))
        {
            spine_cut_page(cut, page);
        }
    }
}

// The atlas of the cut with each file that its regions give. The names of the files go into one cell at their count, as
// a file of one stage can be that of another one. The answer is REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int spine_cut_whole(SpineCut *cut)
{
    const unsigned int count = spine_cut_files_walked(cut, EMBED_NULL);
    if (count == 0u)
    {
        // a page with no region is still read, as each page of the atlas must be there
        spine_cut_stages(cut);
        return REDDO2D_READ;
    }
    // the files are two for each region at most, and the bytes of their names fit a size
    const embed_word names = (embed_word)count * EMBED_SIZEOF(Reddo2dNameKey);
    unsigned char *const cell = (unsigned char *)g_platform_guard->temporary_buf_alloc(names + count, cut->args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Reddo2dNameKey *const keys = (Reddo2dNameKey *)(void *)cell;
    (void)spine_cut_files_walked(cut, keys);
    const unsigned int answer = spine_cut_parts_laid(cut, keys, cell + names, count);
    if (answer == REDDO2D_READ)
    {
        spine_cut_stages(cut);
    }
    cut->parts = EMBED_NULL;
    cut->parts_count = 0u;
    g_platform_guard->buf_release(cell, cut->args->owner);
    return answer;
}

// The `length` bytes at `text`, the atlas, read into the cut at the counts of its records. Its notes go once, as the
// cut of the pages with `pma` follows that of the others. The pages then cut. The answer is REDDO2D_READ, or the
// refusal of the atlas at the line in `line`
static unsigned int spine_cut_pages(SpineCut *cut, const char *text, unsigned int length, unsigned int *line)
{
    const Reddo2dSpineCfg *const args = cut->args;
    unsigned int pages = 0u;
    unsigned int regions = 0u;
    unsigned int pairs = 0u;
    unsigned int answer = EMBED_CALL(reddo2d_atlas.counted, Reddo2dAtlasCfg, .text = text, .length = length,
                                     .pages_out = &pages, .regions_out = &regions, .pairs_out = &pairs);
    // each region, page and pair is a line of a text below REDDO2D_FILE_BYTES. Thus the bytes of all of them fit a size
    const embed_word regions_bytes = (embed_word)regions * EMBED_SIZEOF(Reddo2dAtlasRegion);
    const embed_word pages_bytes = (embed_word)pages * EMBED_SIZEOF(Reddo2dAtlasPage);
    const embed_word pairs_bytes = (embed_word)pairs * EMBED_SIZEOF(Reddo2dAtlasPair);
    const embed_word failed_bytes = (embed_word)regions + pages;
    unsigned char *const cell = (answer == REDDO2D_READ)
                                    ? (unsigned char *)g_platform_guard->temporary_buf_alloc(
                                          regions_bytes + pages_bytes + pairs_bytes + failed_bytes + 8u, args->owner)
                                    : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        return (answer == REDDO2D_READ) ? REDDO2D_NO_CELL : answer;
    }
    cut->atlas.regions = (Reddo2dAtlasRegion *)(void *)cell;
    cut->atlas.regions_room = regions;
    // each record holds numbers of 32 bits at most, and so the pages and the pairs follow the regions in line
    cut->atlas.pages = (Reddo2dAtlasPage *)(void *)(cell + regions_bytes);
    cut->atlas.pages_room = pages;
    cut->atlas.pairs = (Reddo2dAtlasPair *)(void *)(cell + regions_bytes + pages_bytes);
    cut->atlas.pairs_room = pairs;
    cut->failed = cell + regions_bytes + pages_bytes + pairs_bytes;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cut->failed, .val = 0u, .bytes = failed_bytes);
    answer = EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = text, .length = length, .atlas = &cut->atlas,
                        .line_out = line, .owner = args->owner);
    answer = ((answer == REDDO2D_READ) && (cut->pages != SPINE_CUT_PAGES_PMA)) ? spine_cut_noted(cut, text) : answer;
    if ((answer == REDDO2D_READ) && (cut->named != 0u))
    {
        spine_cut_stages(cut);
    }
    else if (answer == REDDO2D_READ)
    {
        answer = spine_cut_whole(cut);
    }
    cut->atlas = (Reddo2dAtlas){0};
    cut->failed = EMBED_NULL;
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

unsigned int spine_cut_atlas(SpineCut *cut)
{
    const CellOwner *const owner = cut->args->owner;
    unsigned long long size = 0ULL;
    const int sized = platform_file_size(cut->file, &size);
    unsigned int answer = !sized                         ? REDDO2D_NAME_UNKNOWN
                          : (size >= REDDO2D_FILE_BYTES) ? REDDO2D_TOO_LARGE
                                                         : REDDO2D_READ;
    // the atlas is below REDDO2D_FILE_BYTES, and its bytes fit a size
    char *const text = (answer == REDDO2D_READ)
                           ? (char *)g_platform_guard->temporary_buf_alloc((embed_word)size + 1u, owner)
                           : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (text == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    unsigned int line = 0u;
    if (text != EMBED_NULL)
    {
        unsigned long long got = 0ULL;
        const int filled = platform_file_read(cut->file, text, size, &got);
        text[filled ? got : 0ULL] = '\0';
        // the atlas is below REDDO2D_FILE_BYTES, which an unsigned int holds
        answer = filled ? spine_cut_pages(cut, text, (unsigned int)got, &line) : REDDO2D_NAME_UNKNOWN;
        g_platform_guard->buf_release(text, owner);
    }
    if (answer != REDDO2D_READ)
    {
        spine_cut_refused(cut, answer, cut->file, line);
    }
    return answer;
}
