// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// root.c: the orior tree that the app works on, and the rule that confines every path inside it. A window can contain
// folders from other places, or single files from them, beside its tree. Each goes under a name of its own as a mount.
// A path that starts `@name/` is under that folder, or `@name` is that file. The rule that confines a path to the tree
// confines one under a mount inside the mount
#include "../../base/system_calls/command_line_base.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"

// the file whose presence marks the top of the engine's tree. The command line finds it by a walk up, where the caller
// names no tree
#define TREE_MARKER "src/cu/engine/engine_config.h"

// the folders and files mounted beside the tree, each under its name, in the order of their mounts. They are records in
// a movable cell that the process holds, grown as mounts fill it, with its token handed to readers
#define MOUNTS_FIRST (4ULL * EMBED_SIZEOF(Mount))

static const CarcerMovableEntry *s_mounts_cell;
static unsigned long long s_mounts_bytes;
static unsigned int s_mounts;

int command_line_is_tree_root(const WordsErrMsgCtx *args)
{
    char marker[PATH_MAX_LEN];
    VerbaLinea line = {marker, EMBED_SIZEOF(marker), 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, TREE_MARKER);
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = marker);
}

int command_line_tree_at(const PathErrMsgFullCtx *args)
{
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->path,
                    .full = args->full, .capacity = PATH_MAX_LEN))
    {
        command_line_message_put(&(MessageCfg){.id = "root.cannot-make-full-path",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    if (!EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->full))
    {
        command_line_message_put(&(MessageCfg){.id = "root.not-folder",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"full"},
                                               .values = (const char *const[]){args->full},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

typedef struct
{
    const char *start;
    char *tree;
    const char *path;
    const char *base;
    unsigned int at;
    Mount *mount;
    unsigned long long needed;
} RootCtx;

// the mounts' cell grown to `needed` bytes where it is less, doubled from its size. The call copies the mounts over and
// gives the cell before back. 1, or 0 where the cells cannot meet it
EMBED_INLINE int mounts_grown(const RootCtx *args)
{
    if (args->needed <= s_mounts_bytes)
    {
        return 1;
    }
    const unsigned long long doubled = (s_mounts_bytes != 0ULL) ? (s_mounts_bytes * 2ULL) : MOUNTS_FIRST;
    const unsigned long long bytes = (doubled < args->needed) ? args->needed : doubled;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_machine_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < s_mounts_bytes; at += EMBED_SIZEOF(Mount))
    {
        Mount mount;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_mounts_cell, .offset = (embed_word)at, .dst = &mount, .bytes = EMBED_SIZEOF(mount)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = (embed_word)at, .src = &mount, .bytes = EMBED_SIZEOF(mount)});
    }
    if (s_mounts_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_mounts_cell, g_machine_owner);
    }
    s_mounts_cell = cell;
    s_mounts_bytes = bytes;
    return 1;
}
// the first folder from `start` up that contains the tree, into `tree`. 1, or 0 where none does
EMBED_INLINE int tree_above(const RootCtx *args)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->start, .full = folder,
                    .capacity = EMBED_SIZEOF(folder)))
    {
        return 0;
    }
    for (;;)
    {
        if (EMBED_CALL(words_err_msg_internal.is_tree_root, WordsErrMsgCtx, .folder = folder))
        {
            return EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = folder,
                              .full = args->tree, .capacity = PATH_MAX_LEN);
        }
        char *slash = EMBED_NULL;
        const unsigned long long slash_end =
            EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = folder,
                       .at = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES}), .set = "/\\");
        slash = (slash_end != 0ULL) ? (folder + (slash_end - 1ULL)) : slash;
        // a root is where the path keeps no separator past the separator that ends its top
        const unsigned long long top = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = folder);
        if ((slash == EMBED_NULL) || (slash == folder) || ((top != 0ULL) && (slash == (folder + top - 1ULL))))
        {
            if ((slash != EMBED_NULL) && (slash[1] != '\0'))
            {
                slash[1] = '\0';
                continue;
            }
            return 0;
        }
        *slash = '\0';
    }
}

int tree_on_find(const TreeCtx *args)
{
    char named[PATH_MAX_LEN];
    char err_buf[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_ROOT",
                   .value_out = named, .capacity = EMBED_SIZEOF(named)) &&
        EMBED_CALL(path_err_msg_full_internal.tree_at, PathErrMsgFullCtx, .path = named, .full = args->tree,
                   .err_msg = &err_msg))
    {
        return 1;
    }
    char here[PATH_MAX_LEN];
    if (EMBED_CALL(path_capacity_internal.folder_current, PathCapacityCtx, .path_out = here,
                   .capacity_bytes = EMBED_SIZEOF(here)) &&
        EMBED_CALL(tree_above, RootCtx, .start = here, .tree = args->tree))
    {
        return 1;
    }
    char program[PATH_MAX_LEN];
    if (EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                   .capacity_bytes = EMBED_SIZEOF(program)))
    {
        char *slash = EMBED_NULL;
        const unsigned long long slash_end =
            EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = program,
                       .at = cellul.len(&(CatenaFinitaCfg){.src = program, .cap = POOL_BYTES}), .set = "/\\");
        slash = (slash_end != 0ULL) ? (program + (slash_end - 1ULL)) : slash;
        if (slash != EMBED_NULL)
        {
            *slash = '\0';
            return EMBED_CALL(tree_above, RootCtx, .start = program, .tree = args->tree);
        }
    }
    return 0;
}

int command_line_mount(const PathErrMsgNameCtx *args)
{
    char full[PATH_MAX_LEN];
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->path, .full = full,
                    .capacity = EMBED_SIZEOF(full)) ||
        (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = full) &&
         !EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = full)))
    {
        command_line_message_put(&(MessageCfg){.id = "root.not",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    Mount mount;
    for (unsigned int at = 0u; at < s_mounts; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_mounts_cell,
                                                                     .offset = (embed_word)(at)*EMBED_SIZEOF(Mount),
                                                                     .dst = &mount,
                                                                     .bytes = EMBED_SIZEOF(Mount)});
        if (cellul.eq(&(CatenaFinitaCfg){.src = mount.path, .other = full, .cap = PATH_MAX_LEN}))
        {
            memor.cpy(
                &(MemoriaCfg){.dst = args->name_out,
                              .src = mount.name,
                              .bytes = cellul.len(&(CatenaFinitaCfg){.src = mount.name, .cap = NAME_MAX_LEN}) + 1u});
            return args->name_out[0] != '\0';
        }
    }
    if (!EMBED_CALL(mounts_grown, RootCtx, .needed = ((unsigned long long)s_mounts + 1ULL) * EMBED_SIZEOF(Mount)))
    {
        mmgr_line_put(args->err_msg, command_line_message("root.window-no-room-another"));
        return 0;
    }
    // the last part of the path, each separator in it made `_`
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = POOL_BYTES});
    const unsigned long long saved =
        ((whole != 0ULL) && ((full[whole - 1ULL] == '/') || (full[whole - 1ULL] == '\\'))) ? (whole - 1ULL) : whole;
    const char *const base =
        full + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = full, .at = saved, .set = "/\\");
    char stem[NAME_MAX_LEN];
    VerbaLinea stem_line = {stem, EMBED_SIZEOF(stem), 0ULL};
    EMBED_CALL(text_set_table.append_replace, TextSetCfg, .out = &stem_line, .text = base, .set = "/\\", .with = "_");
    if ((mmgr_line_finish(&stem_line) == 0ULL) || (stem[0] == '\0'))
    {
        memor.cpy(&(MemoriaCfg){.dst = stem,
                                .src = "folder",
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = "folder", .cap = POOL_BYTES}) + 1u});
    }
    VerbaLinea name_line = {args->name_out, NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&name_line, stem);
    mmgr_line_finish(&name_line);
    for (unsigned long long count = 2ULL;; count += 1ULL)
    {
        int reserved = 0;
        for (unsigned int at = 0u; !reserved && (at < s_mounts); at += 1u)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_mounts_cell,
                                                                         .offset = (embed_word)(at)*EMBED_SIZEOF(Mount),
                                                                         .dst = &mount,
                                                                         .bytes = EMBED_SIZEOF(Mount)});
            reserved = cellul.eq(&(CatenaFinitaCfg){.src = mount.name, .other = args->name_out, .cap = NAME_MAX_LEN});
        }
        if (!reserved)
        {
            break;
        }
        name_line.at = 0ULL;
        mmgr_line_put(&name_line, stem);
        mmgr_line_ch(&name_line, '-');
        mmgr_line_decimal(&name_line, count, 0u);
        mmgr_line_finish(&name_line);
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = mount.name, .src = args->name_out, .cap = NAME_MAX_LEN});
    memor.cpy(&(MemoriaCfg){.dst = mount.path, .src = full, .bytes = PATH_MAX_LEN});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_mounts_cell,
                                                                  .offset = (embed_word)(s_mounts)*EMBED_SIZEOF(Mount),
                                                                  .src = &mount,
                                                                  .bytes = EMBED_SIZEOF(Mount)});
    s_mounts += 1u;
    return 1;
}

void command_line_unmount(const ErrMsgNameCtx *args)
{
    // the mounts kept close up over the one taken out
    unsigned int remaining = 0u;
    for (unsigned int at = 0u; at < s_mounts; at += 1u)
    {
        Mount mount;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_mounts_cell,
                                                                     .offset = (embed_word)(at)*EMBED_SIZEOF(Mount),
                                                                     .dst = &mount,
                                                                     .bytes = EMBED_SIZEOF(Mount)});
        if (!cellul.eq(&(CatenaFinitaCfg){.src = mount.name, .other = args->name, .cap = NAME_MAX_LEN}))
        {
            if (remaining != at)
            {
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = s_mounts_cell,
                                        .offset = (embed_word)(remaining)*EMBED_SIZEOF(Mount),
                                        .src = &mount,
                                        .bytes = EMBED_SIZEOF(Mount)});
            }
            remaining += 1u;
        }
    }
    s_mounts = remaining;
}

void unmounted_all(void)
{
    s_mounts = 0u;
}

Mounts command_line_mounts(void)
{
    const Mounts mounts = {s_mounts_cell, s_mounts};
    return mounts;
}

int machine_inside(const JupyterRootCtx *args)
{
    VerbaLinea line = {args->joined, PATH_MAX_LEN, 0ULL};
    const char *rest = args->relative;
    if (args->relative[0] == '@')
    {
        const char *const slash =
            cellul.chr(&(CatenaFinitaCfg){.src = args->relative + 1, .cap = POOL_BYTES, .byte = '/'});
        const embed_word length = (slash != EMBED_NULL)
                                      ? (embed_word)(slash - args->relative - 1)
                                      : cellul.len(&(CatenaFinitaCfg){.src = args->relative + 1, .cap = POOL_BYTES});
        int found = 0;
        for (unsigned int at = 0u; !found && (at < s_mounts); at += 1u)
        {
            Mount mount;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_mounts_cell,
                                                                         .offset = (embed_word)(at)*EMBED_SIZEOF(Mount),
                                                                         .dst = &mount,
                                                                         .bytes = EMBED_SIZEOF(Mount)});
            if ((cellul.len(&(CatenaFinitaCfg){.src = mount.name, .cap = NAME_MAX_LEN}) == length) &&
                EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = mount.name, .other_pointer = args->relative + 1,
                           .size = length))
            {
                mmgr_line_put(&line, mount.path);
                found = 1;
            }
        }
        if (!found)
        {
            command_line_message_put(&(MessageCfg){.id = "root.no-folder-window",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"relative"},
                                                   .values = (const char *const[]){args->relative},
                                                   .count = 1u});
            return 0;
        }
        rest = (slash != EMBED_NULL) ? (slash + 1) : "";
    }
    else if (args->root != EMBED_NULL)
    {
        mmgr_line_put(&line, args->root);
    }
    else
    {
        // no folder is open. Thus a path in the tree has no place
        mmgr_line_put(args->err_msg, command_line_message("root.no-folder-open"));
        return 0;
    }
    // each part a name or `.`. The call refuses one that climbs out, or a root of its own, before anything touches the
    // disk
    const int rooted = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = rest) != 0ULL;
    const char *part = rest;
    while (!rooted && (*part != '\0'))
    {
        const embed_word length = EMBED_CALL(text_set_table.upto, TextSetCfg, .text = part, .set = "/\\");
        if ((length == 2u) && (part[0] == '.') && (part[1] == '.'))
        {
            break;
        }
        if ((length != 0u) && !((length == 1u) && (part[0] == '.')))
        {
            mmgr_line_ch(&line, '/');
            mmgr_line_put_n(&line, part, length);
        }
        part += length;
        part += (*part != '\0') ? 1 : 0;
    }
    if (rooted || (*part != '\0'))
    {
        command_line_message_put(&(MessageCfg){.id = "root.outside-project",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"relative"},
                                               .values = (const char *const[]){args->relative},
                                               .count = 1u});
        return 0;
    }
    return mmgr_line_finish(&line) != 0ULL;
}

void machine_full(const JupyterRootCtx *args)
{
    char err_buf[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = args->relative,
                    .joined = args->joined, .err_msg = &err_msg))
    {
        // a whole path is the path that it names, and the call writes any other under the tree
        const int whole = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = args->relative) != 0ULL;
        VerbaLinea line = {args->joined, PATH_MAX_LEN, 0ULL};
        // with no tree open, a path under the tree has no place, and the empty path names nothing to open
        if (whole || (args->root != EMBED_NULL))
        {
            mmgr_line_put(&line, whole ? "" : args->root);
            mmgr_line_put(&line, whole ? "" : "/");
            mmgr_line_put(&line, args->relative);
        }
        mmgr_line_finish(&line);
    }
}

// 1 where `path` is `base` or is under it
EMBED_INLINE int machine_starts_with(const RootCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->base, .cap = POOL_BYTES});
    return EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->path, .other_pointer = args->base,
                      .size = length) &&
           ((args->path[length] == '\0') || (args->path[length] == '/') || (args->path[length] == '\\'));
}

void command_line_relative(const PathRootCtx *args)
{
    VerbaLinea line = {args->relative_out, PATH_MAX_LEN, 0ULL};
    const char *rest = args->path;
    if (!EMBED_CALL(machine_starts_with, RootCtx, .path = args->path, .base = args->root))
    {
        // the mount whose folder is the longest that contains the path
        unsigned int found = s_mounts;
        embed_word longest = 0u;
        Mount mount;
        for (unsigned int at = 0u; at < s_mounts; at += 1u)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_mounts_cell,
                                                                         .offset = (embed_word)(at)*EMBED_SIZEOF(Mount),
                                                                         .dst = &mount,
                                                                         .bytes = EMBED_SIZEOF(Mount)});
            const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = mount.path, .cap = PATH_MAX_LEN});
            if (EMBED_CALL(machine_starts_with, RootCtx, .path = args->path, .base = mount.path) && (length >= longest))
            {
                found = at;
                longest = length;
            }
        }
        if (found < s_mounts)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_mounts_cell,
                                    .offset = (embed_word)(found)*EMBED_SIZEOF(Mount),
                                    .dst = &mount,
                                    .bytes = EMBED_SIZEOF(Mount)});
            mmgr_line_ch(&line, '@');
            mmgr_line_put(&line, mount.name);
            rest = args->path + longest;
            if (*rest != '\0')
            {
                mmgr_line_ch(&line, '/');
                rest += 1;
            }
            (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &line, .text = rest, .from = '\\',
                             .to = '/');
            mmgr_line_finish(&line);
            return;
        }
    }
    else
    {
        rest = args->path + cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES});
        rest += ((*rest == '/') || (*rest == '\\')) ? 1 : 0;
    }
    (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &line, .text = rest, .from = '\\',
                     .to = '/');
    mmgr_line_finish(&line);
}

int command_line_path_parent(const PathOutTypeCtx *args)
{
    unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES});
    // the path's top stays whole, and a path with no top keeps its first byte
    const unsigned long long top = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = args->path);
    const unsigned long long retained = (top != 0ULL) ? top : 1ULL;
    const unsigned long long root = (retained > length) ? length : retained;
    length = (root + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = args->path + root,
                                .at = length - root, .set = "/\\"));
    const unsigned long long slash_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path, .at = length, .set = "/\\");
    const unsigned long long slash = (slash_end != 0ULL) ? (slash_end - 1ULL) : length;
    if ((slash == length) || ((slash + 1ULL) == length))
    {
        return 0;
    }
    const unsigned long long cut = (slash < root) ? root : slash;
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&line, args->path, (cut > length) ? length : cut);
    return mmgr_line_finish(&line) != 0ULL;
}
