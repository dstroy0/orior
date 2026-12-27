// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_calls.c: the calls of symbols_calls.h, with the steps that only they take
#include "symbols_calls.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/sift.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../editor/files.h"
#include "embed_dispatch_layout.h"
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_tree.h"

EMBED_INLINE void calls_found_append(const SymbolsCallsCtx *args);

// the column of the leaf `leaf` of `read` on its line, in UTF-16 units
unsigned int symbols_calls_col(const SymbolsCallsCtx *args)
{
    unsigned long long start = args->read->leaf[args->leaf].from;
    start = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->read->text, .at = start,
                       .set = "\n");
    // a line's units are below 2^32
    return (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = args->read->text + start,
                                    .size = args->read->leaf[args->leaf].from - start);
}

// whether the leaf `leaf` of `read` is a call: a name its grammar names a call
int symbols_calls_is_call(const SymbolsCallsCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int leaf = args->leaf;
    return EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                      .roles = CLI_LEAF_NAME | CLI_LEAF_CALL);
}

// the function at `at` of the file's
CliCallsFunction symbols_calls_function_at(const SymbolsCallsCtx *args)
{
    CliCallsFunction one;
    memor.cpy(&(MemoriaCfg){.dst = &one,
                            .src = args->file->functions.cell + ((embed_word)args->at * EMBED_SIZEOF(one)),
                            .bytes = EMBED_SIZEOF(one)});
    return one;
}

// the functions of the file's leaves, read. Each is a region that its grammar's opening bracket opens at no depth,
// whose head holds the leaf that declares a function. Its head goes after the last statement's end, or region at no
// depth, or the last directive's line
void symbols_calls_functions_read(const SymbolsCallsCtx *args)
{
    const CliLeafRead *const read = &args->file_out->read;
    unsigned int depth = 0u;
    unsigned int statement = 0u;
    unsigned int open = 0u;
    unsigned int directive_line = SLICE_NOWHERE;
    for (unsigned int leaf = 0u; leaf < read->count; leaf += 1u)
    {
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_REGION | CLI_LEAF_OPEN))
        {
            open = (depth == 0u) ? leaf : open;
            depth += 1u;
            continue;
        }
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_REGION | CLI_LEAF_CLOSE) &&
            (depth > 0u))
        {
            depth -= 1u;
            if (depth > 0u)
            {
                continue;
            }
            unsigned int name = JSON_NONE;
            unsigned int head = statement;
            while ((name == JSON_NONE) && (head < open))
            {
                name = EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                  .leaf = head, .roles = CLI_LEAF_DECLARES | CLI_LEAF_FUNCTION)
                           ? head
                           : JSON_NONE;
                head += 1u;
            }
            const CliCallsFunction one = {statement, open, leaf + 1u, name};
            if (name != JSON_NONE)
            {
                mmgr_line_put_n(&args->file_out->functions.line, (const char *)&one, EMBED_SIZEOF(one));
                args->file_out->count += 1u;
            }
            statement = leaf + 1u;
            continue;
        }
        directive_line = ((read->leaf[leaf].is & CLI_LEAF_DIRECTIVE) != 0u) ? read->leaf[leaf].line : directive_line;
        if ((depth == 0u) && ((read->leaf[leaf].line == directive_line) ||
                              EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                         .leaf = leaf, .roles = CLI_LEAF_STATEMENT)))
        {
            statement = leaf + 1u;
        }
    }
}

// the place among the file's functions of the one whose name is on `line`, else where `body` is 1 whose head or
// body does: JSON_NONE where none does
unsigned int symbols_calls_function_on(const SymbolsCallsCtx *args)
{
    for (unsigned int at = 0u; at < args->file->count; at += 1u)
    {
        const CliCallsFunction one =
            EMBED_CALL(symbols_calls_function_at, SymbolsCallsCtx, .file = args->file, .at = at);
        if (args->file->read.leaf[one.name].line == args->line)
        {
            return at;
        }
    }
    for (unsigned int at = 0u; args->body && (at < args->file->count); at += 1u)
    {
        const CliCallsFunction one =
            EMBED_CALL(symbols_calls_function_at, SymbolsCallsCtx, .file = args->file, .at = at);
        if ((args->file->read.leaf[one.head].line <= args->line) &&
            (args->file->read.leaf[one.end - 1u].line >= args->line))
        {
            return at;
        }
    }
    return JSON_NONE;
}

// the function `one` of the file at `path` passed to `each` with the calls `sites`, `count` of them
void symbols_calls_dispatch(const SymbolsCallsCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const name =
        EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx, .read_read = &args->file->read,
                   .leaf = args->one.name, .length_pointer = &length);
    const unsigned int from =
        EMBED_CALL(symbols_calls_col, SymbolsCallsCtx, .read = &args->file->read, .leaf = args->one.name);
    const unsigned int width =
        (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = name, .size = length);
    EMBED_CALL(args->each, CallReachedCfg, .context = args->context, .path = args->path,
               .line = args->file->read.leaf[args->one.name].line, .from = from, .to = from + width, .name = name,
               .length = length, .sites = args->sites, .count = args->count);
}

// the file's cells given back: its functions, its leaves where it read them and its text, mapped or
// read
void symbols_calls_file_released(const SymbolsCallsCtx *args)
{
    platform_text_ended(&args->file_out->functions);
    if (args->file_out->leaved)
    {
        g_platform_guard->buf_release(args->file_out->read.leaf, g_leaves_owner);
        args->file_out->read.leaf = EMBED_NULL;
        args->file_out->read.count = 0u;
        args->file_out->read.capacity = 0u;
    }
    if (args->file_out->mapped && (args->file_out->text != EMBED_NULL))
    {
        g_platform_guard->buf_release((void *)(embed_word)((const unsigned char *)args->file_out->text), g_code_owner);
    }
    else
    {
        g_platform_guard->buf_release(args->file_out->text, g_code_owner);
    }
}

// the call at `at` of those found
CliCallFound symbols_calls_found_at(const SymbolsCallsCtx *args)
{
    CliCallFound one;
    memor.cpy(&(MemoriaCfg){.dst = &one,
                            .src = args->calls_read->found.cell + ((embed_word)args->at * EMBED_SIZEOF(one)),
                            .bytes = EMBED_SIZEOF(one)});
    return one;
}

// a call put after the found ones: the file and span that key its group, and where it is
EMBED_INLINE void calls_found_append(const SymbolsCallsCtx *args)
{
    const CliCallFound one = {platform_text_size(&args->calls->paths), args->line, args->from, args->to, args->site};
    mmgr_line_put(&args->calls->paths.line, args->path);
    mmgr_line_ch(&args->calls->paths.line, '\0');
    mmgr_line_put_n(&args->calls->found.line, (const char *)&one, EMBED_SIZEOF(one));
    args->calls->count += 1u;
}

// a usage of the function's name put among those found as its path, its line and its span
void symbols_calls_usage_append(const UsageCfg *args)
{
    const char *path = args->path;
    unsigned int line = args->line;
    unsigned int from = args->from;
    unsigned int to = args->to;
    EMBED_CALL(calls_found_append, SymbolsCallsCtx, .calls = (CliCallsFound *)args->context, .path = path, .line = line,
               .from = from, .to = to, .site = (SymbolPosition){line, from});
}

// the calls found begun, 1, or 0 where the cells cannot meet them; and given back
int symbols_calls_found_begin(const SymbolsCallsCtx *args)
{
    CliCallsFound *calls = args->calls;
    platform_text_begun(&calls->found, CLI_CALLS_CAPACITY, platform_place_g_code_owner, PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&calls->paths, CLI_CALLS_CAPACITY, platform_place_g_code_owner, PLATFORM_TIER_TEMPORARY);
    calls->count = 0u;
    return (calls->found.cell != EMBED_NULL) && (calls->paths.cell != EMBED_NULL);
}

// the leaf of `file` at `line`, `col` in UTF-16 units, `file->read.count` where none starts there
unsigned int symbols_calls_leaf_at(const SymbolsCallsCtx *args)
{
    for (unsigned int leaf = 0u; leaf < args->file->read.count; leaf += 1u)
    {
        if ((args->file->read.leaf[leaf].line == args->line) &&
            (EMBED_CALL(symbols_calls_col, SymbolsCallsCtx, .read = &args->file->read, .leaf = leaf) == args->col))
        {
            return leaf;
        }
    }
    return args->file->read.count;
}

// a call's definition in effect put among the calls found, keyed by its file and line
void symbols_calls_defined_append(const UsageCfg *args)
{
    const char *path = args->path;
    unsigned int line = args->line;
    unsigned int from = args->from;
    unsigned int to = args->to;
    const CliCallsDefined *const defined = (const CliCallsDefined *)args->context;
    EMBED_CALL(calls_found_append, SymbolsCallsCtx, .calls = defined->calls, .path = path, .line = line, .from = from,
               .to = to, .site = defined->site);
}

// the calls found passed to `each` grouped by their definitions, each definition once with its calls' places, in the
// order each was first called
void symbols_calls_callees_dispatch(const SymbolsCallsCtx *args)
{
    for (unsigned int at = 0u; at < args->calls_read->count; at += 1u)
    {
        const CliCallFound one =
            EMBED_CALL(symbols_calls_found_at, SymbolsCallsCtx, .calls_read = args->calls_read, .at = at);
        const char *const path = args->calls_read->paths.cell + one.path;
        int earlier = 0;
        SymbolPosition sites[CLI_SYMBOLS_PARAMS];
        unsigned int count = 0u;
        for (unsigned int other = 0u; other < args->calls_read->count; other += 1u)
        {
            const CliCallFound same =
                EMBED_CALL(symbols_calls_found_at, SymbolsCallsCtx, .calls_read = args->calls_read, .at = other);
            const int matches = (same.line == one.line) &&
                                cellul.eq(&(CatenaFinitaCfg){
                                    .src = args->calls_read->paths.cell + same.path, .other = path, .cap = POOL_BYTES});
            earlier |= matches && (other < at);
            if (matches && (count < CLI_SYMBOLS_PARAMS))
            {
                sites[count] = same.site;
                count += 1u;
            }
        }
        if (!earlier)
        {
            unsigned long long length = 0ULL;
            const unsigned int leaf = EMBED_CALL(symbols_calls_leaf_at, SymbolsCallsCtx, .file = args->file,
                                                 .line = one.site.line, .col = one.site.col);
            const char *const name =
                (leaf < args->file->read.count)
                    ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                 .read_read = &args->file->read, .leaf = leaf, .length_pointer = &length)
                    : "";
            EMBED_CALL(args->each, CallReachedCfg, .context = args->context, .path = path, .line = one.line,
                       .from = one.from, .to = one.to, .name = name, .length = length, .sites = sites, .count = count);
        }
    }
}
