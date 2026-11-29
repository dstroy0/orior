// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_tree.c: the far host's tree in the remote mode. The far end lists and sends it, and the near end keeps it and
// gives the children of a folder from it (remote_tree.h)
#include "../command_line/serial.h"
#include "remote_tree.h"
#include "../code/symbols.h"
#include "../editor/files.h"
#include "../text/sort.h"
#include "../text/text.h"
#include "remote_internal.h"
#include "remote_programs.h"

// the kinds of a message of the tree: an ask, and the paths of a tree
#define TREE_ASK 1u
#define TREE_PATHS 2u
// the bytes before the paths of a tree: its kind and its count
#define TREE_HEAD 5ULL

// The tree that came last. Its movable cell holds the offset of each path in eight bytes, then the paths, each with its
// 0. Then come the count of the paths and the bytes of the cell. Each read and write runs on the owner of the mode
static struct
{
    const CarcerMovableEntry *cell;
    unsigned int count;
    unsigned long long bytes;
} s_tree;

int cli_remote_tree_asked(CliRemoteLink *link)
{
    const unsigned char ask = (unsigned char)TREE_ASK;
    char why[128];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = link, .channel = CLI_REMOTE_TREE, .bytes = &ask,
                      .size = 1ULL, .err_msg = &err_msg) == CLI_REMOTE_QUEUED;
}

void cli_remote_tree_ended(void)
{
    if (s_tree.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_tree.cell, g_cli_remote_owner);
    }
    memor.set(&(MemoriaCfg){.dst = &s_tree, .val = 0, .bytes = sizeof(s_tree)});
}

void cli_remote_tree_taken(const unsigned char *bytes, unsigned long long size)
{
    if ((size < TREE_HEAD) || (bytes[0] != TREE_PATHS))
    {
        return;
    }
    // a count of four bytes fits an unsigned int
    const unsigned int count = (unsigned int)remote_number_read(&bytes[1], 4u);
    const unsigned long long text = size - TREE_HEAD;
    const unsigned long long index = (unsigned long long)count * sizeof(unsigned long long);
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(index + text, g_cli_remote_owner);
    if (cell == NULL)
    {
        return;
    }
    // Each path starts past the 0 of the path before it, and the last path's 0 is inside the body
    const char *const paths = (const char *)&bytes[TREE_HEAD];
    unsigned long long at = 0ULL;
    unsigned int found = 0u;
    while ((found < count) && (at < text))
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = cell, .offset = (unsigned long long)found * sizeof(at), .src = &at, .bytes = sizeof(at)});
        at += cellul.len(&(CatenaFinitaCfg){.src = paths + at, .cap = text - at}) + 1ULL;
        found += 1u;
    }
    if ((found != count) || (at > text))
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_remote_owner);
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = index, .src = paths, .bytes = text});
    cli_remote_tree_ended();
    s_tree.cell = cell;
    s_tree.count = count;
    s_tree.bytes = index + text;
    cli_files_explorer_stale();
}

// One read of the tree, given to the owner: its count and its bytes as the owner holds them. Then the copy of the
// caller, which the owner fills where the tree still holds that many bytes
typedef struct
{
    unsigned int count;
    unsigned long long bytes;
    unsigned char *copy;
    int whole;
} RemoteTreeRead;

// The count and the bytes of the tree, on the thread of the owner. The owner reads the tree into the caller's copy
// where it holds the bytes that the copy has room for
static void tree_read_owned(void *context)
{
    // Explicit cast reads the context as the read that the caller gave
    RemoteTreeRead *const read = (RemoteTreeRead *)context;
    read->whole = (read->copy != NULL) && (s_tree.cell != NULL) && (s_tree.bytes == read->bytes) &&
                  (s_tree.count == read->count);
    if (read->whole)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_tree.cell, .offset = 0ULL, .dst = read->copy, .bytes = s_tree.bytes});
        read->copy[s_tree.bytes] = 0u;
    }
    read->count = s_tree.count;
    read->bytes = (s_tree.cell != NULL) ? s_tree.bytes : 0ULL;
}

int cli_remote_tree_children(const char *dir, CliRemoteTreeEach each, void *context)
{
    // The copy is the call's own, taken on its own thread at the size that the owner gives. The owner fills it where
    // the tree still has that size, and a tree that changed between the two reads takes a new copy
    RemoteTreeRead read = {0u, 0ULL, NULL, 0};
    cli_serial_run(cli_remote_owner(), tree_read_owned, &read);
    unsigned char *copy = NULL;
    while (read.bytes != 0ULL)
    {
        copy = g_platform_guard->temporary_buf_alloc(read.bytes + 1ULL, g_cli_remote_owner);
        read.copy = copy;
        cli_serial_run(cli_remote_owner(), tree_read_owned, &read);
        if (read.whole || (copy == NULL))
        {
            break;
        }
        g_platform_guard->persistent_buf_release(copy, g_cli_remote_owner);
        copy = NULL;
    }
    const unsigned int count = read.count;
    if ((copy == NULL) || !read.whole)
    {
        g_platform_guard->persistent_buf_release(copy, g_cli_remote_owner);
        return 0;
    }
    const unsigned long long *const offsets = (const unsigned long long *)(void *)copy;
    const char *const text = (const char *)(copy + ((unsigned long long)count * sizeof(offsets[0])));
    char prefix[CLI_PATH_MAX_LEN];
    VerbaLinea line = {prefix, sizeof(prefix), 0ULL};
    mmgr_line_put(&line, dir);
    if (dir[0] != '\0')
    {
        mmgr_line_ch(&line, '/');
    }
    const size_t prefix_length = mmgr_line_finish(&line);
    // The first path at or past the prefix, by a binary search of the paths in their order. Each path under the folder
    // comes after it, one after another
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = text + offsets[middle],
                                      .other_pointer = prefix) < 0;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    char folder[CLI_PATH_MAX_LEN];
    char child[CLI_PATH_MAX_LEN];
    folder[0] = '\0';
    for (unsigned int at = low; at < count; at += 1u)
    {
        const char *const path = text + offsets[at];
        if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = path, .cap = CLI_PATH_MAX_LEN, .other = prefix,
                        .other_cap = prefix_length))
        {
            break;
        }
        const char *const rest = path + prefix_length;
        const char *const slash = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = rest, .cap = CLI_PATH_MAX_LEN,
                                             .byte = (uint8_t)'/');
        if (slash == NULL)
        {
            each(context, rest, path, 0);
            continue;
        }
        // A folder's name ends at its '/'. Its paths come one after another, and the call passes on a name once
        VerbaLinea name = {child, sizeof(child), 0ULL};
        mmgr_line_put_n(&name, rest, (unsigned long long)(slash - rest));
        (void)mmgr_line_finish(&name);
        if (cellul.eq(&(CatenaFinitaCfg){.src = child, .other = folder, .cap = sizeof(child)}))
        {
            continue;
        }
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = folder, .src = child, .cap = sizeof(folder)});
        VerbaLinea joined = {child, sizeof(child), 0ULL};
        mmgr_line_put_n(&joined, path, (unsigned long long)(slash - path));
        (void)mmgr_line_finish(&joined);
        each(context, folder, child, 1);
    }
    g_platform_guard->persistent_buf_release(copy, g_cli_remote_owner);
    return 1;
}

// two paths of the far tree in the order of their bytes
static int tree_path_order(const void *one, const void *other)
{
    return EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = *(const char *const *)one,
                      .other_pointer = *(const char *const *)other);
}

void cli_remote_tree_far_taken(CliRemoteLink *link, const char *root, const unsigned char *bytes,
                               unsigned long long size)
{
    if ((size < 1ULL) || (bytes[0] != TREE_ASK))
    {
        return;
    }
    unsigned int count = 0u;
    unsigned long long text = 0ULL;
    if (root != NULL)
    {
        EMBED_CALL(cli_symbols_context.tree_list, CliSymbolsContextCfg, .root = root);
        EMBED_CALL(cli_symbols_count.tree_files_count, CliSymbolsCountCfg, .count_pointer = &count, .bytes = &text);
    }
    // The cell of the call: the list of the paths, then their texts, then the message. The message's paths go in the
    // order of their bytes
    const unsigned long long list = (unsigned long long)count * sizeof(const char *);
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc(list + text + TREE_HEAD + text + 1ULL, g_cli_remote_owner);
    if (cell == NULL)
    {
        return;
    }
    const char **const paths = (const char **)(void *)cell;
    char *const texts = (char *)(cell + list);
    unsigned char *const message = cell + list + text;
    unsigned long long used = 0ULL;
    unsigned int at = 0u;
    unsigned int listed = 0u;
    char path[CLI_PATH_MAX_LEN];
    while ((listed < count) &&
           EMBED_CALL(cli_symbols_at.tree_next_file, CliSymbolsAtCfg, .at = &at, .path_out = path))
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}) + 1ULL;
        if ((used + length) > text)
        {
            break;
        }
        memor.cpy(&(MemoriaCfg){.dst = texts + used, .src = path, .bytes = length});
        paths[listed] = texts + used;
        used += length;
        listed += 1u;
    }
    EMBED_CALL(cli_sort, CliSortCfg, .base = (void *)paths, .count = listed, .size = sizeof(paths[0]),
               .order = tree_path_order);
    message[0] = (unsigned char)TREE_PATHS;
    remote_number_put(&message[1], listed, 4u);
    unsigned long long put = TREE_HEAD;
    for (unsigned int one = 0u; one < listed; one += 1u)
    {
        const unsigned long long length =
            cellul.len(&(CatenaFinitaCfg){.src = paths[one], .cap = CLI_PATH_MAX_LEN}) + 1ULL;
        memor.cpy(&(MemoriaCfg){.dst = message + put, .src = paths[one], .bytes = length});
        put += length;
    }
    char why[128];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = link, .channel = CLI_REMOTE_TREE, .bytes = message,
                     .size = put, .err_msg = &err_msg);
    g_platform_guard->persistent_buf_release(cell, g_cli_remote_owner);
}
