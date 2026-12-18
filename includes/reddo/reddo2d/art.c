// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// art.c: the read of the art of a skeleton. An SVG file reads into one cell at the size that the disk gives, as each
// input reads once at its count. A folder walks twice through the same listing. The first walk counts the PNG files.
// The second walk names and reads each file into the one cell of the parts and the rasters. The parts then sort once
// (png_art.c)
#include "art.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the end of the name of an SVG file and of a PNG file, and their bytes
static const char s_svg_end[] = ".svg";
static const char s_png_end[] = ".png";
#define ART_END_BYTES 4u

// A walk of a folder of PNG files. It holds the path of the file at hand, its bytes, and the bytes of the path of the
// art with the slash after it. It holds the count of the PNG files, the bytes of the largest, and the newest time of
// change. It holds whether the walk fills, and the place in the cell for the bytes of one file. Last come the art, the
// owner, whether the cells go on the persistent tier, and the answer
typedef struct
{
    char path[REDDO2D_ART_PATH];
    unsigned int length;
    unsigned int base;
    unsigned int count;
    unsigned long long largest;
    unsigned long long newest;
    unsigned int filling;
    unsigned char *bytes;
    Reddo2dArt *art;
    const CellOwner *owner;
    unsigned int persistent;
    unsigned int answer;
} ArtWalk;

// a cell of `bytes` from the owner of the walk, on the persistent tier where the walk asks for it, else temporary
static void *art_cell_taken(const ArtWalk *walk, size_t bytes)
{
    return (walk->persistent != 0u) ? g_platform_guard->persistent_buf_alloc(bytes, walk->owner)
                                    : g_platform_guard->temporary_buf_alloc(bytes, walk->owner);
}

// the bytes of a terminated text, a path at most
static unsigned int art_length(const char *text)
{
    // a path is far shorter than an unsigned int counts
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = REDDO2D_ART_PATH);
}

// whether the `length` bytes at `name` end in `end`, in any case
static int art_ends(const char *name, unsigned int length, const char *end)
{
    return (length > ART_END_BYTES) && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name + length - ART_END_BYTES,
                                                  .cap = ART_END_BYTES, .other = end, .ci = 1);
}

// `name` put on the path of the walk after a slash. 1, or 0 where the path passes REDDO2D_ART_PATH
static int art_joined(ArtWalk *walk, const char *name)
{
    const unsigned int length = art_length(name);
    if ((walk->length + 1u + length + 1u) > REDDO2D_ART_PATH)
    {
        return 0;
    }
    walk->path[walk->length] = '/';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->path + walk->length + 1u, .src = name, .bytes = (size_t)length + 1u);
    walk->length += 1u + length;
    return 1;
}

// The PNG file at the path of the walk counted, with its size and its time of change kept where each is the largest.
// The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN where the disk gives no size or no time
static unsigned int art_png_counted(ArtWalk *walk)
{
    unsigned long long size = 0ULL;
    unsigned long long changed = 0ULL;
    if (!platform_file_size(walk->path, &size) || !platform_file_modified(walk->path, &changed))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    walk->largest = (size > walk->largest) ? size : walk->largest;
    walk->newest = (changed > walk->newest) ? changed : walk->newest;
    return REDDO2D_READ;
}

// The PNG file at the path of the walk named into its part. It reads through the place for the bytes of one file into
// the raster of its place. The read refuses a file past the largest size of the count. The answer is REDDO2D_READ, or
// the refusal of the name or of the read
static unsigned int art_png_read(ArtWalk *walk)
{
    Reddo2dArt *const art = walk->art;
    const unsigned int file = walk->count;
    const unsigned int named =
        EMBED_CALL(reddo2d_png_art.named, Reddo2dPngArtCfg, .path = walk->path + walk->base,
                   .length = walk->length - walk->base, .file = file, .part_out = &art->parts[file]);
    unsigned long long got = 0ULL;
    if (named != REDDO2D_READ)
    {
        return named;
    }
    if (!platform_file_read(walk->path, walk->bytes, walk->largest, &got))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    art->raster_list[file] = &art->rasters[file];
    return EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = walk->bytes, .size = got,
                      .raster_out = &art->rasters[file], .owner = walk->owner, .persistent = walk->persistent);
}

static void art_entry(void *context, const char *name, int folder);

// each entry of the folder at the path of the walk, the path as it was after
static void art_listed(ArtWalk *walk)
{
    if (!platform_folder_listed(walk->path, art_entry, walk))
    {
        walk->answer = (walk->answer == REDDO2D_READ) ? REDDO2D_NAME_UNKNOWN : walk->answer;
    }
}

// An entry of a folder of the walk. A folder lists in turn, and a PNG file counts, or names and reads where the walk
// fills. The walk stops at its first refusal
static void art_entry(void *context, const char *name, int folder)
{
    ArtWalk *const walk = (ArtWalk *)context;
    const unsigned int length = art_length(name);
    const int dots = (name[0] == '.');
    if ((walk->answer != REDDO2D_READ) || dots || (!folder && !art_ends(name, length, s_png_end)))
    {
        return;
    }
    const unsigned int was = walk->length;
    if (!art_joined(walk, name))
    {
        walk->answer = REDDO2D_TEXT_LONG;
        return;
    }
    if (folder)
    {
        art_listed(walk);
    }
    else
    {
        walk->answer = (walk->filling != 0u) ? art_png_read(walk) : art_png_counted(walk);
        walk->count += 1u;
    }
    walk->length = was;
    walk->path[was] = '\0';
}

// The folder of PNG files at the path of the walk read. The first walk counts the files and finds the largest. One
// cell then holds the parts, the rasters, their list, and the bytes of one file, under the rasters that the reads
// take. The second walk names and reads each file, and the parts sort. The answer is REDDO2D_READ or a refusal
static unsigned int art_folder_read(ArtWalk *walk, unsigned int *line_out)
{
    Reddo2dArt *const art = walk->art;
    const unsigned int base = walk->length;
    art_listed(walk);
    const unsigned int count = walk->count;
    if (walk->answer != REDDO2D_READ)
    {
        return walk->answer;
    }
    if (walk->largest > ((unsigned long long)REDDO2D_PNG_PIXELS * sizeof(GuiColor)))
    {
        return REDDO2D_BUDGET;
    }
    const size_t parts = (((size_t)count * sizeof(Reddo2dPngPart)) + 7u) & ~(size_t)7u;
    const size_t rasters = (((size_t)count * sizeof(GuiRaster)) + 7u) & ~(size_t)7u;
    const size_t list = (((size_t)count * sizeof(GuiRaster *)) + 7u) & ~(size_t)7u;
    // the largest file is under the bound of the pixels of a PNG, as checked, and fits a size
    const size_t bytes = (size_t)walk->largest + 1u;
    unsigned char *const cell = art_cell_taken(walk, parts + rasters + list + bytes);
    if (cell == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .val = 0u, .bytes = parts + rasters + list);
    art->cell = cell;
    art->parts = (Reddo2dPngPart *)(void *)cell;
    art->rasters = (GuiRaster *)(void *)(cell + parts);
    art->raster_list = (const GuiRaster **)(void *)(cell + parts + rasters);
    art->parts_count = count;
    walk->bytes = cell + parts + rasters + list;
    walk->count = 0u;
    walk->filling = 1u;
    walk->length = base;
    walk->path[base] = '\0';
    art_listed(walk);
    if (walk->answer != REDDO2D_READ)
    {
        return walk->answer;
    }
    return EMBED_CALL(reddo2d_png_art.sorted, Reddo2dPngArtCfg, .parts = art->parts, .count = count,
                      .owner = walk->owner, .refused_out = line_out);
}

// The SVG file at the path of the walk read into one cell at its size, then through svg_file. The answer is
// REDDO2D_READ, REDDO2D_NAME_UNKNOWN, REDDO2D_NO_CELL, or the refusal of the read of the SVG
static unsigned int art_svg_read(ArtWalk *walk, unsigned int *line_out)
{
    Reddo2dArt *const art = walk->art;
    unsigned long long size = 0ULL;
    if (!platform_file_size(walk->path, &size) || (size >= (1ULL << 32u)))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    art->text = art_cell_taken(walk, (size_t)size + 1u);
    if (art->text == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    if (!platform_file_read(walk->path, art->text, size, &got))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    art->text[got] = '\0';
    // a file under 4 GiB fits an unsigned int, as checked
    return EMBED_CALL(reddo2d_svg_file.read, Reddo2dSvgFileCfg, .text = art->text, .length = (unsigned int)got,
                      .file = &art->svg, .owner = walk->owner, .persistent = walk->persistent, .line_out = line_out);
}

void reddo2d_art_ended(const Reddo2dArtCfg *args)
{
    Reddo2dArt *const art = args->art;
    for (unsigned int file = art->parts_count; file > 0u; file -= 1u)
    {
        if (art->rasters[file - 1u].pixels != NULL)
        {
            g_platform_guard->buf_release(art->rasters[file - 1u].pixels, args->owner);
        }
    }
    if (art->cell != NULL)
    {
        g_platform_guard->buf_release(art->cell, args->owner);
    }
    EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = &art->svg, .owner = args->owner);
    if (art->text != NULL)
    {
        g_platform_guard->buf_release(art->text, args->owner);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = art, .val = 0u, .bytes = sizeof(Reddo2dArt));
}

// The path of the art that `images` names, from `folder`, put on the walk. 1, or 0 where it passes REDDO2D_ART_PATH
static int art_path_put(ArtWalk *walk, const Reddo2dArtCfg *args)
{
    walk->length = art_length(args->folder);
    if ((walk->length + 1u) > REDDO2D_ART_PATH)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->path, .src = args->folder, .bytes = (size_t)walk->length + 1u);
    if (!art_joined(walk, args->images))
    {
        return 0;
    }
    walk->base = walk->length + 1u;
    return 1;
}

unsigned int reddo2d_art_stamp(const Reddo2dArtCfg *args)
{
    *args->stamp_out = (Reddo2dArtStamp){0};
    const unsigned int images = art_length(args->images);
    if (images == 0u)
    {
        return REDDO2D_READ;
    }
    ArtWalk stamped = {.answer = REDDO2D_READ};
    ArtWalk *const walk = &stamped;
    if (!art_path_put(walk, args))
    {
        return REDDO2D_TEXT_LONG;
    }
    if (art_ends(args->images, images, s_svg_end))
    {
        walk->count = 1u;
        walk->answer = platform_file_modified(walk->path, &walk->newest) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    }
    else
    {
        art_listed(walk);
    }
    *args->stamp_out = (Reddo2dArtStamp){walk->newest, walk->count};
    return walk->answer;
}

unsigned int reddo2d_art_read(const Reddo2dArtCfg *args)
{
    Reddo2dArt *const art = args->art;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = art, .val = 0u, .bytes = sizeof(Reddo2dArt));
    *args->line_out = 0u;
    const unsigned int images = art_length(args->images);
    if (images == 0u)
    {
        return REDDO2D_READ;
    }
    ArtWalk walk = {.art = art, .owner = args->owner, .persistent = args->persistent, .answer = REDDO2D_READ};
    if (!art_path_put(&walk, args))
    {
        return REDDO2D_TEXT_LONG;
    }
    const int svg = art_ends(args->images, images, s_svg_end);
    art->kind = svg ? REDDO2D_ART_SVG : REDDO2D_ART_PNG;
    const unsigned int answer = svg ? art_svg_read(&walk, args->line_out) : art_folder_read(&walk, args->line_out);
    if (answer != REDDO2D_READ)
    {
        reddo2d_art_ended(args);
    }
    return answer;
}
