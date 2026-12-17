// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// binary_ld.c: the folders that the Linux loader looks in after a program's own run paths. That is those that
// /etc/ld.so.conf names and the files it includes, then the system's own library folders
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/text/text.h"
#include "binary.h"

// the max bytes of a file of the loader's settings
#define CLI_LD_CONF_BYTES (1u << 16u)

// The files of a folder whose names start with `head` and end with `tail`, in order, read in turn
typedef struct
{
    const char *head;
    const char *tail;
    char names[64][CLI_NAME_MAX_LEN];
    unsigned int count;
} CliIncluded;

static void cli_included_each(const CliEachNameIsFolderCfg *args)
{
    CliIncluded *const included = (CliIncluded *)args->context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES});
    const unsigned long long head = cellul.len(&(CatenaFinitaCfg){.src = included->head, .cap = CLI_POOL_BYTES});
    const unsigned long long tail = cellul.len(&(CatenaFinitaCfg){.src = included->tail, .cap = CLI_POOL_BYTES});
    if (args->is_folder || (included->count >= 64u) || (length < (head + tail)) || (length >= CLI_NAME_MAX_LEN) ||
        (!EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = args->name, .other_pointer = included->head,
                     .size = head)) ||
        (!cellul.eq(
            &(CatenaFinitaCfg){.src = args->name + length - tail, .other = included->tail, .cap = CLI_POOL_BYTES})))
    {
        return;
    }
    unsigned int place = included->count;
    while ((place > 0u) && (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = included->names[place - 1u],
                                       .other_pointer = args->name) > 0))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = included->names[place],
            .src = included->names[place - 1u],
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = included->names[place - 1u], .cap = CLI_POOL_BYTES}) + 1u});
        place -= 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = included->names[place],
                            .src = args->name,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES}) + 1u});
    included->count += 1u;
}

typedef struct
{
    const char *path;
    char (*folders)[CLI_PATH_MAX_LEN];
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
        end += EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = end, .at = 0ULL,
                          .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = CLI_POOL_BYTES}), .set = "\n");
        char *const next = (end[0] != '\0') ? (end + 1) : end;
        end[0] = '\0';
        char *const hash = cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = CLI_POOL_BYTES, .byte = '#'});
        if (hash != NULL)
        {
            hash[0] = '\0';
        }
        char *from = line;
        char *to = line + cellul.len(&(CatenaFinitaCfg){.src = line, .cap = CLI_POOL_BYTES});
        from += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = from, .at = 0ULL,
                           .size = (unsigned long long)(to - from), .set = " \t\r");
        to = from + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = from,
                               .at = (unsigned long long)(to - from), .set = " \t\r");
        to[0] = '\0';
        line = next;
        if (from[0] == '\0')
        {
            continue;
        }
        if (!cellul.starts(&(CatenaFinitaCfg){.src = from, .other = "include", .cap = CLI_POOL_BYTES}))
        {
            // a folder cut short would name another. The read skips one past a path's room
            const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = CLI_PATH_MAX_LEN});
            if ((count < CLI_BINARY_LINUX_FOLDERS) && (length < CLI_PATH_MAX_LEN))
            {
                memor.cpy(&(MemoriaCfg){.dst = args->folders[count], .src = from, .bytes = length + 1u});
                count += 1u;
            }
            continue;
        }
        from += 7;
        from += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = from, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = CLI_POOL_BYTES}), .set = " \t");
        char folder[CLI_PATH_MAX_LEN];
        const embed_word included_length = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = sizeof(folder)});
        if (included_length == sizeof(folder))
        {
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = folder, .src = from, .bytes = included_length + 1u});
        char *const slash = EMBED_CALL(
            cli_text_byte.last, CliTextByteCfg, .text = folder,
            .length_value = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = CLI_POOL_BYTES}), .byte = '/');
        if ((slash == NULL) || (slash[1] == '\0'))
        {
            continue;
        }
        slash[0] = '\0';
        char name[CLI_NAME_MAX_LEN];
        const embed_word name_length = cellul.len(&(CatenaFinitaCfg){.src = slash + 1, .cap = sizeof(name)});
        if (name_length == sizeof(name))
        {
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = name, .src = slash + 1, .bytes = name_length + 1u});
        char *const star = cellul.chr(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES, .byte = '*'});
        CliIncluded *const included = &cell->included[args->depth];
        included->tail = (star != NULL) ? (star + 1) : "";
        if (star != NULL)
        {
            star[0] = '\0';
        }
        included->head = name;
        included->count = 0u;
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx,
                   .folder = (folder[0] != '\0') ? folder : "/", .each = cli_included_each, .context_bytess = included);
        for (unsigned int at = 0u; (args->depth < 4u) && (at < included->count); at += 1u)
        {
            char file[CLI_PATH_MAX_LEN];
            VerbaLinea joined = {file, sizeof(file), 0ULL};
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
    CliLdConfCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_executables_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const unsigned int done = cli_ld_conf_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_executables_owner);
    return done;
}

unsigned int cli_binary_linux_folders(const CliBinaryCfg *args)
{
    char (*folders)[CLI_PATH_MAX_LEN] = args->folders;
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
        memor.cpy(
            &(MemoriaCfg){.dst = folders[count],
                          .src = s_system[at],
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_system[at], .cap = CLI_POOL_BYTES}) + 1u});
        count += 1u;
        at += 1u;
    }
    return count;
}
