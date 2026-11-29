// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_tree.c: the far host's tree in the remote mode. The far end lists and sends it, and the near end keeps it and
// gives the children of a folder from it (remote_tree.h)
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

// The head of a tree's cell: the count of its paths, and the bytes after the head
typedef struct
{
    unsigned long long count;
    unsigned long long bytes;
} RemoteTreeHead;

// The token of the tree that came last, 0 for none. Its movable cell holds its head, then the offset of each path in
// eight bytes, then the paths, each with its 0. The atomic word holds the integer of the token's address. A reader
// copies the tree out inside a pass of these turnstiles, and no call writes a tree after its swap
static embed_atomic_word s_tree;
static EmbedTurnstiles s_tree_turnstiles;

// the tree `cell` put in place of the one before it, the passes drained, and the one before given back
static void tree_placed(const CarcerMovableEntry *cell)
{
    // the atomic word holds the integer of the token's address
    const CarcerMovableEntry *const before = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
        embed_atomic_word_table.exchange, EmbedAtomicWordExchangeCfg, .word = &s_tree,
        .value = (embed_atomic_word_value)(embed_word)cell);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_tree_turnstiles);
    (void)g_platform_guard->movable_buf_release(before, g_cli_remote_owner);
}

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
    tree_placed(NULL);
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
    const RemoteTreeHead head = {count, index + text};
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(sizeof(head) + index + text, g_cli_remote_owner);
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
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell,
                                                                      .offset = sizeof(head) +
                                                                                ((unsigned long long)found * sizeof(at)),
                                                                      .src = &at,
                                                                      .bytes = sizeof(at)});
        at += cellul.len(&(CatenaFinitaCfg){.src = paths + at, .cap = text - at}) + 1ULL;
        found += 1u;
    }
    if ((found != count) || (at > text))
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_remote_owner);
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &head, .bytes = sizeof(head)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = sizeof(head) + index, .src = paths, .bytes = text});
    tree_placed(cell);
    cli_files_explorer_stale();
}

int cli_remote_tree_children(const char *dir, CliRemoteTreeEach each, void *context)
{
    // the tree copied out after its head into a cell of the call's own, with a 0 after it, inside one pass
    RemoteTreeHead head = {0ULL, 0ULL};
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_tree_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&head);
    // the atomic word holds the integer of the token's address
    const CarcerMovableEntry *const tree = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
        embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_tree);
    if (tree != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = tree, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
    }
    unsigned char *const copy =
        (head.bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(head.bytes + 1ULL, g_cli_remote_owner) : NULL;
    if (copy != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = tree, .offset = sizeof(head), .dst = copy, .bytes = head.bytes});
        copy[head.bytes] = 0u;
    }
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_tree_turnstiles, place);
    // a count of four bytes fits an unsigned int
    const unsigned int count = (unsigned int)head.count;
    if (copy == NULL)
    {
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
