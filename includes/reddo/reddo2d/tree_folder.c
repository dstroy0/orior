// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tree_folder.c: the folders in the names of a skeleton. The names go into groups one depth of the folders at a time.
// At each depth, the first name of a folder takes each other name of the folder to its side. A skeleton with no folder
// takes one look at each name.
#include "tree_folder.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define FOLDER_WORDS ((REDDO2D_TREE_FOLDER_NAMES + 63u) / 64u)

unsigned int reddo2d_tree_folder_next(const Reddo2dTreeFolderCfg *args)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    // a folder has one byte at the least before its slash
    embed_word at = (embed_word)args->from + 1u;
    while (at < length)
    {
        const char *const slash =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = args->name + at, .cap = length - at, .byte = '/');
        if (slash == EMBED_NULL)
        {
            return 0u;
        }
        // the slash stands in the name after `at`
        const embed_word place = (embed_word)(slash - args->name);
        const int before = (place > (embed_word)args->from) && (args->name[place - 1u] != '/');
        if (before && ((place + 1u) < length) && (args->name[place + 1u] != '/'))
        {
            // a name under REDDO2D_CHAIN_BYTES fits an unsigned int
            return (unsigned int)place + 1u;
        }
        at = place + 1u;
    }
    return 0u;
}

unsigned int reddo2d_tree_folder_path(const Reddo2dTreeFolderCfg *args)
{
    unsigned int path = 0u;
    unsigned int end = EMBED_CALL(reddo2d_tree_folder_next, Reddo2dTreeFolderCfg, .name = args->name);
    while (end != 0u)
    {
        path = end;
        end = EMBED_CALL(reddo2d_tree_folder_next, Reddo2dTreeFolderCfg, .name = args->name, .from = path);
    }
    return path;
}

unsigned int reddo2d_tree_folder_depth(const Reddo2dTreeFolderCfg *args)
{
    unsigned int depth = 0u;
    unsigned int end = EMBED_CALL(reddo2d_tree_folder_next, Reddo2dTreeFolderCfg, .name = args->name);
    while (end != 0u)
    {
        depth += 1u;
        end = EMBED_CALL(reddo2d_tree_folder_next, Reddo2dTreeFolderCfg, .name = args->name, .from = end);
    }
    return depth;
}

// 1 where the first `bytes` bytes of `name` and `other` are the same
static int folder_same(const char *name, const char *other, unsigned int bytes)
{
    return EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = name, .other = other, .cap = bytes) >= (embed_word)bytes;
}

unsigned int reddo2d_tree_folder_shared(const Reddo2dTreeFolderCfg *args)
{
    unsigned int shared = 0u;
    unsigned int end = EMBED_CALL(reddo2d_tree_folder_next, Reddo2dTreeFolderCfg, .name = args->name);
    while ((end != 0u) && folder_same(args->name, args->other, end) &&
           // the folder of the other name ends there too
           (EMBED_CALL(reddo2d_tree_folder_next, Reddo2dTreeFolderCfg, .name = args->other, .from = shared) == end))
    {
        shared = end;
        end = EMBED_CALL(reddo2d_tree_folder_next, Reddo2dTreeFolderCfg, .name = args->name, .from = shared);
    }
    return shared;
}

// The names while they go into groups. First come their places in their order. Then come the bytes of the folders of
// each name that the groups hold already. REDDO2D_NONE says that the name has no folder after them
typedef struct
{
    const char *const *names;
    unsigned int count;
    unsigned int order[REDDO2D_TREE_FOLDER_NAMES];
    unsigned int reach[REDDO2D_TREE_FOLDER_NAMES];
} FolderGroups;

// One depth of the folders into the groups. 1 where a name has a folder at this depth
static int folder_depth_grouped(FolderGroups *groups)
{
    unsigned long long taken[FOLDER_WORDS] = {0ULL};
    unsigned int order[REDDO2D_TREE_FOLDER_NAMES];
    unsigned int put = 0u;
    int deeper = 0;
    for (unsigned int at = 0u; at < groups->count; at += 1u)
    {
        if (((taken[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL)
        {
            continue;
        }
        const unsigned int first = groups->order[at];
        const char *const name = groups->names[first];
        const unsigned int from = groups->reach[first];
        const unsigned int end = (from != REDDO2D_NONE) ? EMBED_CALL(reddo2d_tree_folder_next, Reddo2dTreeFolderCfg,
                                                                     .name = name, .from = from)
                                                        : 0u;
        order[put] = first;
        put += 1u;
        groups->reach[first] = (end != 0u) ? end : REDDO2D_NONE;
        deeper |= (end != 0u);
        // the names of the folder before this depth stand together, and the first other name ends them
        for (unsigned int next = at + 1u;
             (end != 0u) && (next < groups->count) && folder_same(groups->names[groups->order[next]], name, from);
             next += 1u)
        {
            const unsigned int other = groups->order[next];
            const int same = (((taken[next / 64u] >> (next % 64u)) & 1ULL) == 0ULL) && (groups->reach[other] == from) &&
                             folder_same(groups->names[other], name, end);
            if (same)
            {
                taken[next / 64u] |= 1ULL << (next % 64u);
                order[put] = other;
                put += 1u;
                groups->reach[other] = end;
            }
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = groups->order, .src = order, .bytes = put * EMBED_SIZEOF(*order));
    return deeper;
}

void reddo2d_tree_folder_grouped(const Reddo2dTreeFolderCfg *args)
{
    FolderGroups groups;
    groups.names = args->names_read;
    groups.count = (args->count < REDDO2D_TREE_FOLDER_NAMES) ? args->count : REDDO2D_TREE_FOLDER_NAMES;
    for (unsigned int at = 0u; at < groups.count; at += 1u)
    {
        groups.order[at] = at;
        groups.reach[at] = 0u;
    }
    // each depth takes a byte and a slash of a name at the least, and thus the walk ends
    while (folder_depth_grouped(&groups))
    {
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->order_out, .src = groups.order,
               .bytes = groups.count * EMBED_SIZEOF(*groups.order));
}
