// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// place.c: the window's place for each tree: where it was, how large it was, and whether it filled its monitor. The
// call saves it in the file `places` in orior's home as the window closes, one record for each tree. It puts it back as
// the tree opens, fitted to the monitors there are now. A place on no monitor that is there goes onto the first, in its
// middle. The call cuts a place larger than its monitor to it
#include "thread.h"

#include "../../../includes/base/pool/pool.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/text/text.h"

// how much of a window's top edge must be on a monitor for its place there to count, in pixels. That is enough to take
// it by its title and move it
#define CLI_PLACE_STRIP 64LL

// One record of the file: the place and the bytes of the tree's folder after it, its `\` each a `/`
typedef struct
{
    WindowPosition place;
    unsigned int tree_length;
} CliPlaceRecord;

typedef struct
{
    const WindowPosition *place;
    const WindowArea *area;
    int at;
    unsigned int size;
    int start;
    unsigned int span;
    WindowPosition *position_out;
    const WindowArea *areas;
    unsigned int count;
    const char *root;
    char *key;
    char *path;
    unsigned long long *length;
} CliPlaceCtx;

// the part of `place`'s top side_menu, CLI_PLACE_STRIP high, that is on `area`, in pixels
EMBED_INLINE long long place_existing(const CliPlaceCtx *args)
{
    const long long left = (args->place->x > args->area->x) ? args->place->x : args->area->x;
    const long long position_right = (long long)args->place->x + args->place->width;
    const long long area_right = (long long)args->area->x + args->area->width;
    const long long right = (position_right < area_right) ? position_right : area_right;
    const long long top = (args->place->y > args->area->y) ? args->place->y : args->area->y;
    const long long position_bottom = (long long)args->place->y + CLI_PLACE_STRIP;
    const long long area_bottom = (long long)args->area->y + args->area->height;
    const long long bottom = (position_bottom < area_bottom) ? position_bottom : area_bottom;
    const long long pixel_width = (right > left) ? right - left : 0LL;
    const long long high = (bottom > top) ? bottom - top : 0LL;
    return pixel_width * high;
}

// `at` moved in to be between `start` and `start + span - size`
EMBED_INLINE int place_inside(const CliPlaceCtx *args)
{
    // a monitor's span and a size cut to it are below what an int counts, and the size is at max the span
    const int last = args->start + (int)(args->span - args->size);
    if (args->at < args->start)
    {
        return args->start;
    }
    if (args->at > last)
    {
        return last;
    }
    return args->at;
}

// `place` fitted to the monitors `areas`, `count` of them, the first the system's main one. The call puts it on the
// monitor that its top edge is on most, the last of those that it is on as much. It cuts it to that monitor's size, and
// moves it in to be wholly on it. Where it is on none enough, it goes in the middle of the first. 1, or 0 where there
// is no monitor
EMBED_INLINE int place_fit(const CliPlaceCtx *args)
{
    if (args->count == 0u)
    {
        return 0;
    }
    unsigned int max = 0u;
    long long exists = EMBED_CALL(place_existing, CliPlaceCtx, .place = args->position_out, .area = &args->areas[0]);
    for (unsigned int at = 1u; at < args->count; at += 1u)
    {
        const long long existing =
            EMBED_CALL(place_existing, CliPlaceCtx, .place = args->position_out, .area = &args->areas[at]);
        if (existing >= exists)
        {
            max = at;
            exists = existing;
        }
    }
    const long long width_strip =
        (args->position_out->width < CLI_PLACE_STRIP) ? (long long)args->position_out->width : CLI_PLACE_STRIP;
    const int is = exists >= CLI_PLACE_STRIP * width_strip;
    const WindowArea *const area = is ? &args->areas[max] : &args->areas[0];
    const unsigned int width = (args->position_out->width < area->width) ? args->position_out->width : area->width;
    const unsigned int height = (args->position_out->height < area->height) ? args->position_out->height : area->height;
    if (is)
    {
        args->position_out->x = EMBED_CALL(place_inside, CliPlaceCtx, .at = args->position_out->x, .size = width,
                                           .start = area->x, .span = area->width);
        args->position_out->y = EMBED_CALL(place_inside, CliPlaceCtx, .at = args->position_out->y, .size = height,
                                           .start = area->y, .span = area->height);
    }
    else
    {
        // half a monitor's span less a size cut to it is below what an int counts
        args->position_out->x = area->x + (int)((area->width - width) / 2u);
        args->position_out->y = area->y + (int)((area->height - height) / 2u);
    }
    args->position_out->width = width;
    args->position_out->height = height;
    return 1;
}

// the tree `root`, its folder as written with every `\` a `/`, into `key`, with its bytes in `length`. Also the file in
// orior's home into `path`, each sized for PATH_MAX_LEN. 1, or 0 where no tree is open or orior has no home
EMBED_INLINE int place_paths(const CliPlaceCtx *args)
{
    char home[PATH_MAX_LEN];
    if ((args->root == EMBED_NULL) || !EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return 0;
    }
    *args->length = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = PATH_MAX_LEN});
    memor.cpy(&(MemoriaCfg){.dst = args->key, .src = args->root, .bytes = *args->length + 1ULL});
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = args->key, .size = *args->length, .from = '\\',
               .to = '/');
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = home, .relative = "places", .joined = args->path);
    return 1;
}

int cli_view_place_saved(const CliViewThreadCfg *args)
{
    char key[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned long long key_length = 0ULL;
    if (!EMBED_CALL(place_paths, CliPlaceCtx, .root = args->root, .key = key, .path = path, .length = &key_length))
    {
        return 0;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_view_owner);
    int found = 0;
    unsigned long long at = 0ULL;
    while ((bytes != EMBED_NULL) && !found && ((at + EMBED_SIZEOF(CliPlaceRecord)) <= size))
    {
        CliPlaceRecord record;
        memor.cpy(&(MemoriaCfg){.dst = &record, .src = bytes + at, .bytes = EMBED_SIZEOF(record)});
        at += EMBED_SIZEOF(record);
        if ((at + record.tree_length) > size)
        {
            break;
        }
        found = (record.tree_length == key_length) &&
                (memor.cmp(&(MemoriaCfg){.src = bytes + at, .other = key, .bytes = key_length}) == 0);
        at += record.tree_length;
        if (found)
        {
            *args->place = record.place;
        }
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_view_owner);
    return found && (args->place->width >= POSITION_MIN_WIDTH) && (args->place->height >= POSITION_MIN_HEIGHT) &&
           EMBED_CALL(place_fit, CliPlaceCtx, .position_out = args->place, .areas = args->areas, .count = args->count);
}

void cli_view_place_store(const CliViewThreadCfg *args)
{
    char key[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned long long key_length = 0ULL;
    if (!EMBED_CALL(place_paths, CliPlaceCtx, .root = args->root, .key = key, .path = path, .length = &key_length))
    {
        return;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_view_owner);
    const unsigned long long max = ((bytes != EMBED_NULL) ? size : 0ULL) + EMBED_SIZEOF(CliPlaceRecord) + key_length;
    unsigned char *const written = g_platform_guard->temporary_buf_alloc(max, g_view_owner);
    if (written != EMBED_NULL)
    {
        // a key's bytes are below what a record's length counts
        const CliPlaceRecord own = {*args->place, (unsigned int)key_length};
        memor.cpy(&(MemoriaCfg){.dst = written, .src = &own, .bytes = EMBED_SIZEOF(own)});
        memor.cpy(&(MemoriaCfg){.dst = written + EMBED_SIZEOF(own), .src = key, .bytes = key_length});
        unsigned long long used = EMBED_SIZEOF(own) + key_length;
        unsigned long long at = 0ULL;
        while ((bytes != EMBED_NULL) && ((at + EMBED_SIZEOF(CliPlaceRecord)) <= size))
        {
            CliPlaceRecord record;
            memor.cpy(&(MemoriaCfg){.dst = &record, .src = bytes + at, .bytes = EMBED_SIZEOF(record)});
            const unsigned long long whole = EMBED_SIZEOF(record) + record.tree_length;
            if ((at + whole) > size)
            {
                break;
            }
            const int same = (record.tree_length == key_length) &&
                             (memor.cmp(&(MemoriaCfg){
                                  .src = bytes + at + EMBED_SIZEOF(record), .other = key, .bytes = key_length}) == 0);
            if (!same)
            {
                memor.cpy(&(MemoriaCfg){.dst = written + used, .src = bytes + at, .bytes = whole});
                used += whole;
            }
            at += whole;
        }
        (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                         .bytes = written, .size = used);
        g_platform_guard->buf_release(written, g_view_owner);
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_view_owner);
}
