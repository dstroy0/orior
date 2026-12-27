// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// folder_images.c: the read of a folder of images for a pack. The first walk counts the folders and the image files.
// The second walk reads each `pack.json` over the settings of the folder above it, and it names and measures each
// image. The images sort once, by the path of their group and then by their names. Thus the order of the file system
// changes nothing
#include "folder_images.h"
#include "../../graphics/raster/raster_resampled.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "art.h"
#include "atlas.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "export_settings.h"
#include "image_file.h"
#include "memoria_operor/memoria_operor.h"
#include "ninepatch.h"
#include "statement.h"
#include "verba_scribo/verba_linea.h"

_Static_assert((REDDO2D_RESAMPLING_AUTO == RASTER_RESAMPLED_AUTO) &&
                   (REDDO2D_RESAMPLING_BICUBIC == RASTER_RESAMPLED_BICUBIC),
               "folder_images.c: the words of scaleResampling must be the ways of raster_resampled.h");

// the file of the settings of a folder, and the bytes of it at most
#define FOLDER_SETTINGS "pack.json"
#define FOLDER_SETTINGS_BYTES (1ULL << 20u)
// the end of the name of a ninepatch, after the end of its file
#define FOLDER_PATCH ".9"
#define FOLDER_PATCH_BYTES 2u
// the digits of an index at most, which an int holds
#define FOLDER_DIGITS 9u

struct FolderRecord
{
    Reddo2dPackSettings settings;
    char path[REDDO2D_CHAIN_BYTES];
    unsigned int group;
};

// An image in the order of the pack: the image, its file, and its group with the path of that folder
typedef struct
{
    Reddo2dAtlasImage image;
    char file[REDDO2D_CHAIN_BYTES];
    const char *group_path;
    unsigned int group;
} FolderEntry;

// A walk: its call, the path at hand with its bytes, and the bytes of the path of the folder with the slash after it.
// Then come the counts of the folders and of the images, and the folder at hand. The first walk has no table. `rooms`
// is the room of the table of the folders and that of the images. Last is the answer
typedef struct
{
    const Reddo2dFolderImagesCfg *args;
    char path[REDDO2D_ART_PATH];
    unsigned int length;
    unsigned int base;
    unsigned int folders;
    unsigned int images;
    unsigned int at;
    FolderRecord *records;
    FolderEntry *entries;
    unsigned int rooms[2];
    unsigned int answer;
} FolderWalk;

// the refusal `answer` of the path at hand put on the walk, with that path for the caller
static void folder_refused(FolderWalk *walk, unsigned int answer)
{
    walk->answer = answer;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->args->refused_out, .src = walk->path,
               .bytes = (embed_word)walk->length + 1u);
}

// `name` put on the path of the walk after a slash. 1, or 0 with a refusal where the path does not fit
static int folder_joined(FolderWalk *walk, const char *name)
{
    // a name of a file is far shorter than an unsigned int counts
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_ART_PATH);
    const unsigned int whole = walk->length + 1u + length;
    if ((whole >= REDDO2D_ART_PATH) || ((whole - walk->base) >= REDDO2D_CHAIN_BYTES))
    {
        folder_refused(walk, REDDO2D_TEXT_LONG);
        return 0;
    }
    walk->path[walk->length] = '/';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->path + walk->length + 1u, .src = name,
               .bytes = (embed_word)length + 1u);
    walk->length = whole;
    return 1;
}

// the path of the walk cut back to `length` bytes
static void folder_cut(FolderWalk *walk, unsigned int length)
{
    walk->length = length;
    walk->path[length] = '\0';
}

// The `pack.json` at the path of the walk read over the settings `settings`. The answer is REDDO2D_READ or a refusal
static unsigned int folder_settings_file(FolderWalk *walk, unsigned long long size, Reddo2dPackSettings *settings)
{
    const CellOwner *const owner = walk->args->owner;
    if (size > FOLDER_SETTINGS_BYTES)
    {
        return REDDO2D_TOO_LARGE;
    }
    // the file is under FOLDER_SETTINGS_BYTES, which a size and an unsigned int hold
    char *const text = g_platform_guard->temporary_buf_alloc((embed_word)size + 1u, owner);
    if (text == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    const unsigned int answer = platform_file_read(walk->path, text, size, &got)
                                    ? EMBED_CALL(reddo2d_export_settings.packer_read, Reddo2dExportSettingsCfg,
                                                 .text = text, .length = (unsigned int)got, .packer = settings,
                                                 .owner = owner, .line_out = walk->args->line_out)
                                    : REDDO2D_NAME_UNKNOWN;
    g_platform_guard->buf_release(text, owner);
    return answer;
}

// The record of the folder at the path of the walk, under the folder `above`. The folder has the settings of `above`,
// with its own `pack.json` over them. It is in the group of `above` with Combine subdirectories and no file of its own
static void folder_recorded(FolderWalk *walk, unsigned int above)
{
    FolderRecord *const record = &walk->records[walk->folders];
    const int first = walk->folders == 0u;
    record->settings = first ? *walk->args->settings_read : walk->records[above].settings;
    record->group = walk->folders;
    // the path in the folder is under REDDO2D_CHAIN_BYTES, and that of the first folder is empty
    const unsigned int length = first ? 0u : (walk->length - walk->base);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record->path, .val = 0u, .bytes = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record->path, .src = walk->path + walk->base, .bytes = length);
    const unsigned int was = walk->length;
    if (!folder_joined(walk, FOLDER_SETTINGS))
    {
        return;
    }
    unsigned long long size = 0ULL;
    if (platform_file_size(walk->path, &size))
    {
        const unsigned int answer = folder_settings_file(walk, size, &record->settings);
        if (answer != REDDO2D_READ)
        {
            folder_refused(walk, answer);
        }
    }
    else if (!first && (record->settings.combine_folders != 0u))
    {
        record->group = walk->records[above].group;
    }
    folder_cut(walk, was);
}

embed_word reddo2d_folder_image_index(const char *name, embed_word length, embed_i32 *index)
{
    static const char s_digits[] = "0123456789";
    const char *const line = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = length, .byte = '_');
    if ((line == EMBED_NULL) || (line == name))
    {
        return length;
    }
    // the `_` lies inside the name
    const embed_word before = (embed_word)(line - name);
    const embed_word digits = length - before - 1u;
    if ((digits == 0u) || (digits > FOLDER_DIGITS) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line + 1, .cap = digits, .other = s_digits) != digits))
    {
        return length;
    }
    char number[FOLDER_DIGITS + 1u] = {0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = number, .src = line + 1, .bytes = digits);
    // FOLDER_DIGITS digits lie inside an int
    *index = (embed_i32)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = number, .end = EMBED_NULL, .base = 10u);
    return before;
}

// The name, the index and the kind of the image at the path of the walk into `image`, by the settings of its folder.
// `end` is the bytes of the end of its file
static void folder_image_named(const FolderWalk *walk, const Reddo2dPackSettings *settings, unsigned int end,
                               Reddo2dAtlasImage *image)
{
    const char *name = walk->path + walk->base;
    embed_word length = walk->length - walk->base - end;
    *image = (Reddo2dAtlasImage){.index = REDDO2D_ATLAS_NO_INDEX, .covered = 1u};
    if ((length > FOLDER_PATCH_BYTES) &&
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name + length - FOLDER_PATCH_BYTES, .cap = FOLDER_PATCH_BYTES,
                   .other = FOLDER_PATCH))
    {
        image->patch = 1u;
        length -= FOLDER_PATCH_BYTES;
    }
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = length, .byte = '/');
    if ((settings->flatten_paths != 0u) && (slash != EMBED_NULL))
    {
        // the slash lies inside the name
        length -= (embed_word)(slash + 1 - name);
        name = slash + 1;
    }
    length = (settings->use_indexes != 0u) ? reddo2d_folder_image_index(name, length, &image->index) : length;
    // the name is under REDDO2D_CHAIN_BYTES, as the path in the folder is
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = image->name, .src = name, .bytes = length);
    const char *dot = walk->args->chained ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = image->name,
                                                       .cap = REDDO2D_CHAIN_BYTES, .byte = '.')
                                          : EMBED_NULL;
    while (dot != EMBED_NULL)
    {
        // the dot lies inside the name
        const embed_word at = (embed_word)(dot - image->name);
        image->name[at] = '/';
        dot = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = image->name + at, .cap = REDDO2D_CHAIN_BYTES - at,
                         .byte = '.');
    }
}

// The image file at `path`, of `width` by `height` pixels, read into `raster`, whose pixels lie in a cell from `owner`.
// The colors carry their alpha where `premultiplied` is 1. The answer is REDDO2D_READ, or a refusal with no cell
static unsigned int folder_file_read(const char *path, unsigned int width, unsigned int height,
                                     unsigned int premultiplied, const CellOwner *owner, Raster *raster)
{
    // a side of an image is REDDO2D_PNG_SIDE at most, and its bytes fit a size
    *raster = (Raster){.width = width, .height = height};
    raster->pixels = g_platform_guard->temporary_buf_alloc((embed_word)width * height * EMBED_SIZEOF(Color), owner);
    if (raster->pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int answer = EMBED_CALL(reddo2d_image_file.read, Reddo2dImageFileCfg, .path = path, .raster = raster,
                                           .premultiplied = premultiplied, .owner = owner);
    if (answer != REDDO2D_READ)
    {
        g_platform_guard->buf_release(raster->pixels, owner);
    }
    return answer;
}

// The size of the image at the path of the walk into `image`, with the lines of a ninepatch. The answer is REDDO2D_READ
// or a refusal
static unsigned int folder_image_sized(const FolderWalk *walk, Reddo2dAtlasImage *image)
{
    const CellOwner *const owner = walk->args->owner;
    unsigned int answer = EMBED_CALL(reddo2d_image_file.sized, Reddo2dImageFileCfg, .path = walk->path,
                                     .width_out = &image->width, .height_out = &image->height, .owner = owner);
    if ((answer != REDDO2D_READ) || (image->patch == 0u))
    {
        return answer;
    }
    Raster raster;
    answer = folder_file_read(walk->path, image->width, image->height, 0u, owner, &raster);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    answer = EMBED_CALL(reddo2d_ninepatch.read, Reddo2dNinepatchCfg, .raster_read = &raster, .image = image);
    g_platform_guard->buf_release(raster.pixels, owner);
    // a ninepatch has 3 by 3 pixels at least, as the read checks
    image->width -= (answer == REDDO2D_READ) ? 2u : 0u;
    image->height -= (answer == REDDO2D_READ) ? 2u : 0u;
    return answer;
}

// the image file at the path of the walk put into the table, with `end` bytes in the end of its name
static void folder_image_put(FolderWalk *walk, unsigned int end)
{
    const FolderRecord *const record = &walk->records[walk->at];
    if (record->settings.ignore != 0u)
    {
        return;
    }
    if (walk->images >= walk->rooms[1])
    {
        folder_refused(walk, REDDO2D_TABLE_FULL);
        return;
    }
    FolderEntry *const entry = &walk->entries[walk->images];
    folder_image_named(walk, &record->settings, end, &entry->image);
    const unsigned int answer = folder_image_sized(walk, &entry->image);
    if (answer != REDDO2D_READ)
    {
        folder_refused(walk, answer);
        return;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = entry->file, .val = 0u, .bytes = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->file, .src = walk->path + walk->base,
               .bytes = walk->length - walk->base);
    entry->group = record->group;
    entry->group_path = walk->records[record->group].path;
    walk->images += 1u;
}

static void folder_entry(void *context, const char *name, int folder);

// The folder at the path of the walk entered: its record in the second walk, and then each of its entries
static void folder_entered(FolderWalk *walk)
{
    const unsigned int above = walk->at;
    if ((walk->records != EMBED_NULL) && (walk->folders >= walk->rooms[0]))
    {
        folder_refused(walk, REDDO2D_TABLE_FULL);
        return;
    }
    if (walk->records != EMBED_NULL)
    {
        folder_recorded(walk, above);
    }
    walk->at = walk->folders;
    walk->folders += 1u;
    if ((walk->answer == REDDO2D_READ) && !platform_folder_listed(walk->path, folder_entry, walk) &&
        (walk->answer == REDDO2D_READ))
    {
        folder_refused(walk, REDDO2D_NAME_UNKNOWN);
    }
    walk->at = above;
}

// An entry of a folder of the walk. A name that begins with a dot is no image and no folder of images
static void folder_entry(void *context, const char *name, int folder)
{
    FolderWalk *const walk = (FolderWalk *)context;
    const unsigned int end = EMBED_CALL(reddo2d_image_file.end, Reddo2dImageFileCfg, .path = name);
    if ((walk->answer != REDDO2D_READ) || (name[0] == '.') || (!folder && (end == 0u)))
    {
        return;
    }
    const unsigned int was = walk->length;
    if (!folder_joined(walk, name))
    {
        return;
    }
    if (folder)
    {
        folder_entered(walk);
    }
    else if (walk->records != EMBED_NULL)
    {
        folder_image_put(walk, end);
    }
    else
    {
        walk->images += 1u;
    }
    folder_cut(walk, was);
}

// the order of two texts of REDDO2D_CHAIN_BYTES bytes, each 0 after its end
static int folder_text_order(const char *one, const char *other)
{
    // the difference of two bytes fits an int
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = REDDO2D_CHAIN_BYTES);
}

// the order of two images: by the paths of their groups, then by their names and their indexes, then by their files
static int folder_order(const void *left, const void *right)
{
    const FolderEntry *const one = (const FolderEntry *)left;
    const FolderEntry *const other = (const FolderEntry *)right;
    int order = folder_text_order(one->group_path, other->group_path);
    order = (order == 0) ? folder_text_order(one->image.name, other->image.name) : order;
    if ((order == 0) && (one->image.index != other->image.index))
    {
        order = (one->image.index < other->image.index) ? -1 : 1;
    }
    return (order != 0) ? order : folder_text_order(one->file, other->file);
}

// The entries of the walk, sorted, put into the images and the groups of `images`
static void folder_tables_put(const FolderWalk *walk, Reddo2dFolderImages *images)
{
    for (unsigned int at = 0u; at < walk->images; at += 1u)
    {
        const FolderEntry *const entry = &walk->entries[at];
        images->images[at] = entry->image;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = images->files[at], .src = entry->file, .bytes = REDDO2D_CHAIN_BYTES);
        if ((at == 0u) || (entry->group != walk->entries[at - 1u].group))
        {
            images->groups[images->groups_count] =
                (Reddo2dAtlasGroup){.settings_read = &walk->records[entry->group].settings, .first = at};
            images->groups_count += 1u;
        }
        images->groups[images->groups_count - 1u].count += 1u;
    }
    images->count = walk->images;
}

// The cell of the tables of `images` for the counts of the first walk. 1, or 0 with no cell
static int folder_tables_taken(const FolderWalk *walk, Reddo2dFolderImages *images)
{
    // the folders and the images of a tree on a disk are far below what the products of a size hold
    const embed_word folders = (((embed_word)walk->folders * EMBED_SIZEOF(FolderRecord)) + 7u) & ~(embed_word)7u;
    const embed_word groups = ((embed_word)walk->folders + 1u) * EMBED_SIZEOF(Reddo2dAtlasGroup);
    const embed_word records = ((embed_word)walk->images + walk->args->spare) * EMBED_SIZEOF(Reddo2dAtlasImage);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        folders + groups + records + ((embed_word)walk->images * REDDO2D_CHAIN_BYTES), walk->args->owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    images->cell = cell;
    images->owner = walk->args->owner;
    images->folder = walk->args->folder;
    images->folders = (FolderRecord *)(void *)cell;
    images->groups = (Reddo2dAtlasGroup *)(void *)(cell + folders);
    images->images = (Reddo2dAtlasImage *)(void *)(cell + folders + groups);
    images->files = (char (*)[REDDO2D_CHAIN_BYTES])(void *)(cell + folders + groups + records);
    return 1;
}

unsigned int reddo2d_folder_images_read(const Reddo2dFolderImagesCfg *args)
{
    *args->images = (Reddo2dFolderImages){0};
    *args->line_out = 0u;
    args->refused_out[0] = '\0';
    FolderWalk walk = {.args = args, .answer = REDDO2D_READ};
    VerbaLinea line = mmgr_line_over(walk.path, EMBED_SIZEOF(walk.path));
    mmgr_line_put(&line, args->folder);
    // a path is under REDDO2D_ART_PATH, as the finish checks
    walk.length = (unsigned int)mmgr_line_finish(&line);
    walk.base = walk.length + 1u;
    if (walk.length == 0u)
    {
        return REDDO2D_TEXT_LONG;
    }
    folder_entered(&walk);
    if (walk.answer != REDDO2D_READ)
    {
        return walk.answer;
    }
    if (!folder_tables_taken(&walk, args->images))
    {
        return REDDO2D_NO_CELL;
    }
    FolderEntry *const entries =
        g_platform_guard->temporary_buf_alloc(((embed_word)walk.images + 1u) * EMBED_SIZEOF(FolderEntry), args->owner);
    if (entries == EMBED_NULL)
    {
        reddo2d_folder_images_ended(args);
        return REDDO2D_NO_CELL;
    }
    // a file or a folder that comes between the two walks can have no room, and the second walk then refuses it
    walk.rooms[0] = walk.folders;
    walk.rooms[1] = walk.images;
    walk.entries = entries;
    walk.records = args->images->folders;
    walk.folders = 0u;
    walk.images = 0u;
    folder_entered(&walk);
    // no two images have the same file, and thus none comes twice
    if ((walk.answer == REDDO2D_READ) &&
        (statement_sorted(entries, walk.images, EMBED_SIZEOF(FolderEntry), folder_order, args->owner) == REDDO2D_NONE))
    {
        walk.answer = REDDO2D_NO_CELL;
    }
    if (walk.answer == REDDO2D_READ)
    {
        folder_tables_put(&walk, args->images);
    }
    g_platform_guard->buf_release(entries, args->owner);
    if (walk.answer != REDDO2D_READ)
    {
        reddo2d_folder_images_ended(args);
    }
    return walk.answer;
}

unsigned int reddo2d_folder_images_drawn(void *context, unsigned int at, float scale, unsigned int way, Raster *raster)
{
    // the size of the raster gives the scale
    (void)scale;
    const Reddo2dFolderImages *const images = (const Reddo2dFolderImages *)context;
    const Reddo2dAtlasImage *const image = &images->images[at];
    char path[REDDO2D_ART_PATH + REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, images->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, images->files[at]);
    (void)mmgr_line_finish(&line);
    const int whole = (raster->width == image->width) && (raster->height == image->height);
    if (whole && (image->patch == 0u))
    {
        return EMBED_CALL(reddo2d_image_file.read, Reddo2dImageFileCfg, .path = path, .raster = raster,
                          .premultiplied = 1u, .owner = images->owner);
    }
    Raster file;
    const unsigned int edge = (image->patch != 0u) ? 2u : 0u;
    const unsigned int answer =
        folder_file_read(path, image->width + edge, image->height + edge, 1u, images->owner, &file);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (image->patch != 0u)
    {
        EMBED_CALL(reddo2d_ninepatch.stripped, Reddo2dNinepatchCfg, .raster = &file);
    }
    unsigned int put = 1u;
    if (whole)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = raster->pixels, .src = file.pixels,
                   .bytes = (embed_word)file.width * file.height * EMBED_SIZEOF(Color));
    }
    else
    {
        put = EMBED_CALL(raster_resample.put, RasterResampledCfg, .target = raster, .source = &file, .way = way);
    }
    g_platform_guard->buf_release(file.pixels, images->owner);
    return (put != 0u) ? REDDO2D_READ : REDDO2D_RANGE;
}

void reddo2d_folder_images_ended(const Reddo2dFolderImagesCfg *args)
{
    Reddo2dFolderImages *const images = args->images;
    if (images->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(images->cell, images->owner);
    }
    *images = (Reddo2dFolderImages){0};
}
