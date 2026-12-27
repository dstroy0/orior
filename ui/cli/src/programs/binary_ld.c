// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// binary_ld.c: the folders that the Linux loader looks in after a program's own run paths. That is those that
// /etc/ld.so.conf names and the files it includes, then the system's own library folders
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/text/text.h"
#include "binary.h"

// the max bytes of a file of the loader's settings
#define CLI_LD_CONF_BYTES (1u << 16u)

// The files of a folder whose names start with `head` and end with `tail`, in order, read in turn
typedef struct
{
    const char *head;
    const char *tail;
    char names[64][NAME_MAX_LEN];
    unsigned int count;
} CliIncluded;

static void cli_included_each(const EachNameIsFolderCfg *args)
{
    CliIncluded *const included = (CliIncluded *)args->context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    const unsigned long long head = cellul.len(&(CatenaFinitaCfg){.src = included->head, .cap = POOL_BYTES});
    const unsigned long long tail = cellul.len(&(CatenaFinitaCfg){.src = included->tail, .cap = POOL_BYTES});
    if (args->is_folder || (included->count >= 64u) || (length < (head + tail)) || (length >= NAME_MAX_LEN) ||
        (!EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->name, .other_pointer = included->head,
                     .size = head)) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = args->name + length - tail, .other = included->tail, .cap = POOL_BYTES})))
    {
        return;
    }
    unsigned int place = included->count;
    while ((place > 0u) && (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = included->names[place - 1u],
                                       .other_pointer = args->name) > 0))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = included->names[place],
            .src = included->names[place - 1u],
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = included->names[place - 1u], .cap = POOL_BYTES}) + 1u});
        place -= 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = included->names[place],
                            .src = args->name,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) + 1u});
    included->count += 1u;
}

typedef struct
{
    const char *path;
    char (*folders)[PATH_MAX_LEN];
    unsigned int count;
    unsigned int depth;
} BinaryLdCtx;
// What one call of cli_ld_conf works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char text[5][CLI_LD_CONF_BYTES];
    CliIncluded included[5];
} CliLdConfCell;

// the conf file read, its includes read in turn, each in a cell of its own read
static unsigned int cli_ld_conf(const BinaryLdCtx *args);

// cli_ld_conf, working in `cell`
static unsigned int cli_ld_conf_with(const BinaryLdCtx *args, CliLdConfCell *cell)
{
    unsigned int count = args->count;
    char *const text = cell->text[args->depth];
    const unsigned long long size = qry_member_file_read(args->path, (unsigned char *)text, CLI_LD_CONF_BYTES - 1u);
    // QRY_MEMBER_UNREAD is above every size
    if (size >= CLI_LD_CONF_BYTES)
    {
        return count;
    }
    text[size] = '\0';
    char *line = text;
    while (line[0] != '\0')
    {
        char *end = line;
        end += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = end, .at = 0ULL,
                          .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = POOL_BYTES}), .set = "\n");
        char *const next = (end[0] != '\0') ? (end + 1) : end;
        end[0] = '\0';
        char *const hash = cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = POOL_BYTES, .byte = '#'});
        if (hash != EMBED_NULL)
        {
            hash[0] = '\0';
        }
        char *from = line;
        char *to = line + cellul.len(&(CatenaFinitaCfg){.src = line, .cap = POOL_BYTES});
        from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                           .size = (unsigned long long)(to - from), .set = " \t\r");
        to = from + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = from,
                               .at = (unsigned long long)(to - from), .set = " \t\r");
        to[0] = '\0';
        line = next;
        if (from[0] == '\0')
        {
            continue;
        }
        if (!cellul.starts(&(CatenaFinitaCfg){.src = from, .other = "include", .cap = POOL_BYTES}))
        {
            // a folder cut short would name another. The read skips one past a path's room
            const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = PATH_MAX_LEN});
            if ((count < CLI_BINARY_LINUX_FOLDERS) && (length < PATH_MAX_LEN))
            {
                memor.cpy(&(MemoriaCfg){.dst = args->folders[count], .src = from, .bytes = length + 1u});
                count += 1u;
            }
            continue;
        }
        from += 7;
        from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES}), .set = " \t");
        char folder[PATH_MAX_LEN];
        const embed_word included_length = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = EMBED_SIZEOF(folder)});
        if (included_length == EMBED_SIZEOF(folder))
        {
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = folder, .src = from, .bytes = included_length + 1u});
        char *const slash =
            EMBED_CALL(text_byte.last, TextByteCfg, .text = folder,
                       .length_value = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES}), .byte = '/');
        if ((slash == EMBED_NULL) || (slash[1] == '\0'))
        {
            continue;
        }
        slash[0] = '\0';
        char name[NAME_MAX_LEN];
        const embed_word name_length = cellul.len(&(CatenaFinitaCfg){.src = slash + 1, .cap = EMBED_SIZEOF(name)});
        if (name_length == EMBED_SIZEOF(name))
        {
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = name, .src = slash + 1, .bytes = name_length + 1u});
        char *const star = cellul.chr(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES, .byte = '*'});
        CliIncluded *const included = &cell->included[args->depth];
        included->tail = (star != EMBED_NULL) ? (star + 1) : "";
        if (star != EMBED_NULL)
        {
            star[0] = '\0';
        }
        included->head = name;
        included->count = 0u;
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx,
                   .folder = (folder[0] != '\0') ? folder : "/", .each = cli_included_each, .context_bytess = included);
        for (unsigned int at = 0u; (args->depth < 4u) && (at < included->count); at += 1u)
        {
            char file[PATH_MAX_LEN];
            VerbaLinea joined = {file, EMBED_SIZEOF(file), 0ULL};
            mmgr_line_put(&joined, folder);
            mmgr_line_ch(&joined, '/');
            mmgr_line_put(&joined, included->names[at]);
            if (mmgr_line_finish(&joined) != 0ULL)
            {
                count = EMBED_CALL(cli_ld_conf, BinaryLdCtx, .path = file, .folders = args->folders, .count = count,
                                   .depth = args->depth + 1u);
            }
        }
    }
    return count;
}

// The folders that a file of the loader's settings names, with those of the files it includes among them, four includes
// deep at max. The call puts them into `folders` after `count`, and returns the count after
static unsigned int cli_ld_conf(const BinaryLdCtx *args)
{
    CliLdConfCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_executables_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const unsigned int done = cli_ld_conf_with(args, cell);
    g_platform_guard->buf_release(cell, g_executables_owner);
    return done;
}

unsigned int cli_binary_linux_folders(const CliBinaryCfg *args)
{
    char (*folders)[PATH_MAX_LEN] = args->folders;
    static const char *const s_system[8] = {"/lib64",
                                            "/usr/lib64",
                                            "/lib",
                                            "/usr/lib",
                                            "/lib/x86_64-linux-gnu",
                                            "/usr/lib/x86_64-linux-gnu",
                                            "/lib/aarch64-linux-gnu",
                                            "/usr/lib/aarch64-linux-gnu"};
    unsigned int count =
        EMBED_CALL(cli_ld_conf, BinaryLdCtx, .path = "/etc/ld.so.conf", .folders = folders, .count = 0u, .depth = 0u);
    unsigned int at = 0u;
    while ((at < 8u) && (count < CLI_BINARY_LINUX_FOLDERS))
    {
        memor.cpy(&(MemoriaCfg){.dst = folders[count],
                                .src = s_system[at],
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_system[at], .cap = POOL_BYTES}) + 1u});
        count += 1u;
        at += 1u;
    }
    return count;
}
