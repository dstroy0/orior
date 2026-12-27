// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// defs.c: the oracle tables, the k-file head and the language tables read from the tree and written as the window
// reads them
#include "defs.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"

// A file read: its text, mapped, and its size. The text is EMBED_NULL where the call could not read it
typedef struct
{
    const char *text;
    unsigned long long size;
} CliDefsFile;
// The names a folder lists, its folders where `folders` is 1, else its files ending `.tsv`, in a cell of `capacity`
typedef struct
{
    char (*name)[NAME_MAX_LEN];
    unsigned int count;
    unsigned int capacity;
    int folders;
} CliDefsNames;
// the max folders or tables a listing contains
#define CLI_DEFS_NAMES 512u

typedef struct
{
    const char *path;
    CliDefsFile file;
    const char *at;
    const char *end;
    const char **stop;
    char character;
    const char *from;
    const char *to;
    VerbaLinea *out;
    const char *root;
    const char *name;
    CliDefsLine *line;
    unsigned long long *length;
    unsigned long long *number;
    const char *folder;
    int folders;
    CliDefsNames *names;
} DefsCtx;
// the file at `path` mapped whole, let go with cli_unmapped
EMBED_INLINE CliDefsFile cli_map(const DefsCtx *args)
{
    const char *path = args->path;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_defs_owner);
    // the call reads a file's bytes as its text
    return (CliDefsFile){(const char *)bytes, size};
}

EMBED_INLINE void cli_unmapped(const DefsCtx *args)
{
    if (args->file.text != EMBED_NULL)
    {
        // the text is the bytes of the file's mapping
        g_platform_guard->buf_release((void *)(embed_word)((const unsigned char *)args->file.text), g_defs_owner);
    }
}

// the line from `at` before `end`: where it ends, its `\r` before `\n` left off, into `stop`; where the next starts
EMBED_INLINE const char *cli_line(const DefsCtx *args)
{
    const char *at = args->at;
    const char **stop = args->stop;
    const char *next = at;
    next += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = next, .at = 0ULL,
                       .size = (unsigned long long)(args->end - next), .set = "\n");
    *stop = ((next > at) && (next[-1] == '\r')) ? (next - 1) : next;
    return (next < args->end) ? (next + 1) : next;
}

// whether a line contains no table: a comment, or blank
EMBED_INLINE int cli_skip(const DefsCtx *args)
{
    const char *const from = args->from;
    if ((from < args->to) && (from[0] == '#'))
    {
        return 1;
    }
    // the line lies at or before its end
    const embed_word length = (embed_word)(args->to - from);
    return cellul.span(&(CatenaFinitaCfg){.src = from, .cap = length, .other = TEXT_WHITE}) == length;
}

// a line's cells between tabs, from `from` before `to`, into `line`
EMBED_INLINE void cli_cells_get(const DefsCtx *args)
{
    args->line->count = 0u;
    const char *cell = args->from;
    for (const char *at = args->from;; at += 1)
    {
        if ((at == args->to) || (at[0] == '\t'))
        {
            if (args->line->count < CLI_DEFS_CELLS)
            {
                args->line->cell[args->line->count] = cell;
                // a cell lies within its line
                args->line->length[args->line->count] = (unsigned long long)(at - cell);
                args->line->count += 1u;
            }
            cell = at + 1;
            if (at == args->to)
            {
                break;
            }
        }
    }
}

int cli_defs_lines(const CliDefsPathCfg *args)
{
    const CliDefsFile file = EMBED_CALL(cli_map, DefsCtx, .path = args->path);
    if (file.text == EMBED_NULL)
    {
        return 0;
    }
    const char *const end = file.text + file.size;
    int named = 0;
    unsigned long long number = 0ULL;
    for (const char *at = file.text; at < end; number += 1ULL)
    {
        const char *stop = EMBED_NULL;
        const char *const next = EMBED_CALL(cli_line, DefsCtx, .at = at, .end = end, .stop = &stop);
        if (!EMBED_CALL(cli_skip, DefsCtx, .from = at, .to = stop))
        {
            CliDefsLine line;
            EMBED_CALL(cli_cells_get, DefsCtx, .from = at, .to = stop, .line = &line);
            EMBED_CALL(args->each, CliDefsLineEachCfg, .context = args->context, .line = &line, .named = !named,
                       .number = number);
            named = 1;
        }
        at = next;
    }
    EMBED_CALL(cli_unmapped, DefsCtx, .file = file);
    return named;
}
