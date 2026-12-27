// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// media_files.c: a folder walks twice through the same listing, as the art of a skeleton does (art.c). The first walk
// counts the files up to the most. One cell at that count takes the names, and the second walk fills it. The names then
// sort once, and each find is a binary search
#include "media_files.h"

#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "art.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the ends of the files of each kind, in the order of a find, and the bytes of an end
#define MEDIA_ENDS 3u
#define MEDIA_END_BYTES 4u
static const char *const s_ends[REDDO2D_MEDIA_KINDS][MEDIA_ENDS] = {{".png", EMBED_NULL, EMBED_NULL},
                                                                    {".wav", ".mp3", ".ogg"}};

// The walk. It holds the path of the entry at hand with its bytes. Then come the bytes of the folder of the media with
// the slash after it. Then come the kind, the most files and the files so far. `names` is EMBED_NULL in the walk that
// counts. Last are 1 for files past the most, and 1 for a folder that does not list
typedef struct
{
    char path[REDDO2D_ART_PATH];
    unsigned int length;
    unsigned int base;
    unsigned int kind;
    unsigned int most;
    unsigned int count;
    char (*names)[REDDO2D_CHAIN_BYTES];
    unsigned int more;
    unsigned int refused;
} MediaWalk;

// the bytes of a terminated text, a path at most
static unsigned int media_length(const char *text)
{
    // a path is far shorter than an unsigned int counts
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = REDDO2D_ART_PATH);
}

// 1 where the `length` bytes at `name` end in an end of the kind `kind`, in any case
static int media_ends(unsigned int kind, const char *name, unsigned int length)
{
    int own = 0;
    for (unsigned int end = 0u; (length > MEDIA_END_BYTES) && (end < MEDIA_ENDS); end += 1u)
    {
        own |= (s_ends[kind][end] != EMBED_NULL) &&
               EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name + length - MEDIA_END_BYTES,
                          .cap = MEDIA_END_BYTES, .other = s_ends[kind][end], .ci = 1);
    }
    return own;
}

// An entry of a folder of the walk. A folder lists in turn, and a file of the kind counts, or puts its name where the
// walk fills. An entry whose path passes the bounds stays out
static void media_entry(void *context, const char *name, int folder)
{
    MediaWalk *const walk = (MediaWalk *)context;
    const unsigned int length = media_length(name);
    const unsigned int was = walk->length;
    const unsigned int whole = was + 1u + length;
    if ((walk->more != 0u) || (name[0] == '.') || (whole >= REDDO2D_ART_PATH) ||
        (!folder && (!media_ends(walk->kind, name, length) || ((whole - walk->base) >= REDDO2D_CHAIN_BYTES))))
    {
        return;
    }
    walk->path[was] = '/';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->path + was + 1u, .src = name, .bytes = (embed_word)length + 1u);
    walk->length = whole;
    if (folder)
    {
        // a folder below that does not list has no files to show
        (void)platform_folder_listed(walk->path, media_entry, walk);
    }
    else if (walk->count >= walk->most)
    {
        walk->more = 1u;
    }
    else
    {
        if (walk->names != EMBED_NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->names[walk->count], .src = walk->path + walk->base,
                       .bytes = (embed_word)(whole - walk->base) + 1u);
        }
        walk->count += 1u;
    }
    walk->length = was;
    walk->path[was] = '\0';
}

// the order of two names by their bytes
static int media_order(const void *left, const void *right)
{
    // the difference of two bytes fits an int
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = REDDO2D_CHAIN_BYTES);
}

// The folder of the media put on the walk. The answer is REDDO2D_READ, or REDDO2D_TEXT_LONG
static unsigned int media_begun(MediaWalk *walk, const Reddo2dMediaFilesCfg *args)
{
    // a path from the root of a drive or of the file system needs no folder before it
    const char *const path = args->path;
    const int rooted = EMBED_CALL(reddo2d_art.rooted, Reddo2dArtCfg, .images = path);
    VerbaLinea line = mmgr_line_over(walk->path, REDDO2D_ART_PATH);
    mmgr_line_put(&line, rooted ? "" : args->folder);
    mmgr_line_put(&line, rooted ? "" : "/");
    mmgr_line_put(&line, path);
    // a path is far shorter than an unsigned int counts
    unsigned int length = (unsigned int)mmgr_line_finish(&line);
    const int slashed = (length > 1u) && ((walk->path[length - 1u] == '/') || (walk->path[length - 1u] == '\\'));
    length -= slashed ? 1u : 0u;
    walk->path[length] = '\0';
    walk->length = length;
    walk->base = length + 1u;
    walk->count = 0u;
    walk->more = 0u;
    walk->kind = args->kind;
    walk->most = (args->most < REDDO2D_MEDIA_MOST) ? args->most : REDDO2D_MEDIA_MOST;
    return (length != 0u) ? REDDO2D_READ : REDDO2D_TEXT_LONG;
}

// A cell of the names of `count` files for `files`, each byte 0, and a cell of the same size for the sort in
// `spare_out`. 1, or 0 where the pool has no cell
static int media_cells_taken(const Reddo2dMediaFilesCfg *args, unsigned int count, void **spare_out)
{
    const embed_word bytes = (embed_word)count * REDDO2D_CHAIN_BYTES;
    void *const cell = g_platform_guard->persistent_buf_alloc(bytes, args->owner);
    void *const spare = (cell != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(bytes, args->owner) : EMBED_NULL;
    if (spare == EMBED_NULL)
    {
        if (cell != EMBED_NULL)
        {
            g_platform_guard->buf_release(cell, args->owner);
        }
        return 0;
    }
    // the order of the names reads each byte of a row, and so each byte past an end is 0
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .val = 0u, .bytes = bytes);
    // Explicit cast reads the cell as the rows of names that it holds
    args->files->names = (char (*)[REDDO2D_CHAIN_BYTES])cell;
    *spare_out = spare;
    return 1;
}

// the names of `files` sorted once through `spare`, which goes back to the pool
static void media_sorted(const Reddo2dMediaFilesCfg *args, void *spare)
{
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = args->files->names, .bytes = REDDO2D_CHAIN_BYTES, .scratch = spare,
                     .count = args->files->count, .order = media_order);
    g_platform_guard->buf_release(spare, args->owner);
}

// 1 where the name of the group `group` of an SVG file names an image
static int media_grouped(const char *group)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = group, .cap = REDDO2D_CHAIN_BYTES);
    return (length != 0u) && (length < REDDO2D_CHAIN_BYTES);
}

// The groups of the SVG file that the path names, as the files of the node. The answer is REDDO2D_READ or a refusal of
// the read of the art
static unsigned int media_groups_read(const Reddo2dMediaFilesCfg *args)
{
    Reddo2dMediaFiles *const files = args->files;
    Reddo2dArt art = {0};
    unsigned int line = 0u;
    const Reddo2dArtCfg read = {
        .folder = args->folder, .images = args->path, .art = &art, .owner = args->owner, .line_out = &line};
    const unsigned int answer = reddo2d_art.read(&read);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < art.svg.document.groups_count; at += 1u)
    {
        count += media_grouped(art.svg.document.groups[at].name) ? 1u : 0u;
    }
    const unsigned int most = (args->most < REDDO2D_MEDIA_MOST) ? args->most : REDDO2D_MEDIA_MOST;
    const unsigned int room = (count < most) ? count : most;
    void *spare = EMBED_NULL;
    const int taken = (room == 0u) || media_cells_taken(args, room, &spare);
    for (unsigned int at = 0u; taken && (files->count < room) && (at < art.svg.document.groups_count); at += 1u)
    {
        const char *const name = art.svg.document.groups[at].name;
        if (media_grouped(name))
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = files->names[files->count], .src = name,
                       .cap = REDDO2D_CHAIN_BYTES);
            files->count += 1u;
        }
    }
    files->more = (taken && (count > room)) ? 1u : 0u;
    if (spare != EMBED_NULL)
    {
        media_sorted(args, spare);
    }
    reddo2d_art.ended(&read);
    return taken ? REDDO2D_READ : REDDO2D_NO_CELL;
}

unsigned int reddo2d_media_files_read(const Reddo2dMediaFilesCfg *args)
{
    Reddo2dMediaFiles *const files = args->files;
    *files = (Reddo2dMediaFiles){0};
    const unsigned int named = media_length(args->path);
    if (named == 0u)
    {
        return REDDO2D_READ;
    }
    if ((args->kind == REDDO2D_MEDIA_IMAGES) && (named > MEDIA_END_BYTES) &&
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = args->path + named - MEDIA_END_BYTES, .cap = MEDIA_END_BYTES,
                   .other = ".svg", .ci = 1))
    {
        return media_groups_read(args);
    }
    MediaWalk walk = {.names = EMBED_NULL};
    const unsigned int begun = media_begun(&walk, args);
    if (begun != REDDO2D_READ)
    {
        return begun;
    }
    if (!platform_folder_listed(walk.path, media_entry, &walk))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    const unsigned int count = walk.count;
    const unsigned int more = walk.more;
    if (count == 0u)
    {
        return REDDO2D_READ;
    }
    void *spare = EMBED_NULL;
    if (!media_cells_taken(args, count, &spare))
    {
        return REDDO2D_NO_CELL;
    }
    walk.names = files->names;
    walk.count = 0u;
    walk.more = 0u;
    // the count bounds the walk that fills, as a new file can come between the two
    walk.most = count;
    (void)platform_folder_listed(walk.path, media_entry, &walk);
    files->count = walk.count;
    files->more = more;
    media_sorted(args, spare);
    return REDDO2D_READ;
}

void reddo2d_media_files_ended(const Reddo2dMediaFilesCfg *args)
{
    if (args->files->names != EMBED_NULL)
    {
        g_platform_guard->buf_release(args->files->names, args->owner);
    }
    *args->files = (Reddo2dMediaFiles){0};
}

// the place of the whole name `name`, of REDDO2D_CHAIN_BYTES bytes with zeros past its end, or REDDO2D_NONE
static unsigned int media_named(const Reddo2dMediaFiles *files, const char *name)
{
    unsigned int low = 0u;
    unsigned int high = files->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = media_order(files->names[middle], name);
        if (order == 0)
        {
            return middle;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}

unsigned int reddo2d_media_files_found(const Reddo2dMediaFilesCfg *args)
{
    unsigned int found = REDDO2D_NONE;
    // the last turn takes the name as it is
    for (unsigned int end = 0u; (found == REDDO2D_NONE) && (end <= MEDIA_ENDS); end += 1u)
    {
        const char *const last = (end < MEDIA_ENDS) ? s_ends[args->kind][end] : "";
        char name[REDDO2D_CHAIN_BYTES] = {0};
        VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
        (void)mmgr_line_put_n(&line, args->name, args->length);
        mmgr_line_put(&line, (last != EMBED_NULL) ? last : "");
        const int whole = (last != EMBED_NULL) && (mmgr_line_finish(&line) != 0u);
        found = whole ? media_named(args->files_read, name) : REDDO2D_NONE;
    }
    return found;
}

void reddo2d_media_files_sounded(const Reddo2dMediaFilesCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int words = (args->files_read->count + 63u) / 64u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->used_out, .val = 0u,
               .bytes = words * EMBED_SIZEOF(unsigned long long));
    if (args->missing_out != EMBED_NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->missing_out, .val = 0u,
                   .bytes = REDDO2D_MEDIA_EVENT_WORDS * EMBED_SIZEOF(unsigned long long));
    }
    for (unsigned int event = 0u; event < skeleton->count.events; event += 1u)
    {
        const unsigned int *const text = &skeleton->events[event].text[2u * REDDO2D_EVENT_AUDIO];
        const unsigned int place =
            (text[1] != 0u)
                ? EMBED_CALL(reddo2d_media_files.found, Reddo2dMediaFilesCfg, .kind = REDDO2D_MEDIA_AUDIO,
                             .files_read = args->files_read, .name = skeleton->strings + text[0], .length = text[1])
                : REDDO2D_NONE;
        if (place != REDDO2D_NONE)
        {
            args->used_out[place / 64u] |= 1ULL << (place % 64u);
        }
        else if ((args->missing_out != EMBED_NULL) && (text[1] != 0u))
        {
            args->missing_out[event / 64u] |= 1ULL << (event % 64u);
        }
    }
}
