// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_usages.c: the calls of symbols_usages.h, with the steps that only they take
#include "symbols_usages.h"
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
#include "symbols_calls.h"
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_tree.h"

// One top-level region of a branch's leaves: the first leaf of the statement that its opening bracket closes over, and
// the bracket. Also the leaf after the bracket that closes it, and whether its head declares a function. Last, whether
// it declares the name a local or a parameter, -1 until the call reads it
typedef struct
{
    unsigned int head;
    unsigned int open;
    unsigned int end;
    int function;
    int declares;
} CliUsageRegion;

EMBED_INLINE CliUsageRegion *usages_region_at(const SymbolsUsagesCtx *args);
EMBED_INLINE void usages_regions_read(const SymbolsUsagesCtx *args);
EMBED_INLINE unsigned int usages_region_get(const SymbolsUsagesCtx *args);
EMBED_INLINE int usages_region_declares(const SymbolsUsagesCtx *args);
EMBED_INLINE int usages_same(const SymbolsUsagesCtx *args);

// the note at `at` of those read
CliUsageNoted symbols_usages_note_at(const SymbolsUsagesCtx *args)
{
    CliUsageNoted one;
    memor.cpy(&(MemoriaCfg){.dst = &one,
                            .src = args->usages->notes.cell + ((embed_word)args->at * EMBED_SIZEOF(one)),
                            .bytes = EMBED_SIZEOF(one)});
    return one;
}

// the region at `at` of the branch noted last
EMBED_INLINE CliUsageRegion *usages_region_at(const SymbolsUsagesCtx *args)
{
    // the call wrote the regions one after another into a cell taken for them, on its own boundary
    return (CliUsageRegion *)(void *)(args->usages->regions.cell +
                                      ((embed_word)args->at * EMBED_SIZEOF(CliUsageRegion)));
}

// the top-level regions of `read`. Each goes from a bracket that its grammar names a region's opening, at no depth, to
// the one that closes it. Its head is the statement before it: after the last statement's end or region at no depth, or
// the last directive's line. It is a function's where its head declares a function
EMBED_INLINE void usages_regions_read(const SymbolsUsagesCtx *args)
{
    const CliLeafRead *read = args->read;
    platform_text_reset(&args->usages_out->regions);
    args->usages_out->region_count = 0u;
    args->usages_out->read = read;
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
            if (depth != 0u)
            {
                continue;
            }
            int function = 0;
            unsigned int head = statement;
            while (!function && (head < open))
            {
                function = EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                      .leaf = head, .roles = CLI_LEAF_DECLARES | CLI_LEAF_FUNCTION);
                head += 1u;
            }
            const CliUsageRegion region = {statement, open, leaf + 1u, function, -1};
            mmgr_line_put_n(&args->usages_out->regions.line, (const char *)&region, EMBED_SIZEOF(region));
            args->usages_out->region_count += 1u;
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
    args->usages_out->refused |= !mmgr_line_ok(&args->usages_out->regions.line);
}

// the place among the regions of the one the leaf `leaf` is in, JSON_NONE where it is in none
EMBED_INLINE unsigned int usages_region_get(const SymbolsUsagesCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->usages->region_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(usages_region_at, SymbolsUsagesCtx, .usages = args->usages, .at = middle)->end <= args->leaf)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return ((low < args->usages->region_count) &&
            (EMBED_CALL(usages_region_at, SymbolsUsagesCtx, .usages = args->usages, .at = low)->head <= args->leaf))
               ? low
               : JSON_NONE;
}

// whether the function region at `at` declares the name a local or a parameter, read once
EMBED_INLINE int usages_region_declares(const SymbolsUsagesCtx *args)
{
    const CliLeafRead *read = args->read;
    CliUsageRegion *const region =
        EMBED_CALL(usages_region_at, SymbolsUsagesCtx, .usages = args->usages_out, .at = args->at);
    if (region->declares < 0)
    {
        region->declares = 0;
        for (unsigned int leaf = region->head; region->function && !region->declares && (leaf < region->end);
             leaf += 1u)
        {
            unsigned long long length = 0ULL;
            const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                .read_read = read, .leaf = leaf, .length_pointer = &length);
            region->declares = ((read->leaf[leaf].is & (CLI_LEAF_LOCAL | CLI_LEAF_PARAMETER)) != 0u) &&
                               ((read->leaf[leaf].is & CLI_LEAF_NAME) != 0u) && (length == args->usages_out->length) &&
                               EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = text,
                                          .other_pointer = args->usages_out->name, .size = length);
        }
    }
    return region->declares;
}

// a leaf of the name that a walk passes, noted with the definition in effect there, its line's text and its span. Also
// whether a local of the function region it is in shadows it
void symbols_usages_note(const CliEffectNotedCfg *args)
{
    const CliLeafRead *read = args->read;
    unsigned int leaf = args->leaf;
    CliUsages *const usages = (CliUsages *)args->context;
    if (usages->read != read)
    {
        EMBED_CALL(usages_regions_read, SymbolsUsagesCtx, .usages_out = usages, .read = read);
    }
    const unsigned int region = EMBED_CALL(usages_region_get, SymbolsUsagesCtx, .usages = usages, .leaf = leaf);
    const int local = (region != JSON_NONE) && EMBED_CALL(usages_region_declares, SymbolsUsagesCtx,
                                                          .usages_out = usages, .read = read, .at = region);
    // the line runs from its first leaf to its last, its "\r" left off
    const unsigned long long from = read->leaf[leaf].from;
    unsigned int first = leaf;
    while ((first > 0u) && (read->leaf[first - 1u].line == read->leaf[leaf].line))
    {
        first -= 1u;
    }
    unsigned int last = leaf;
    while (((last + 1u) < read->count) && (read->leaf[last + 1u].line == read->leaf[leaf].line))
    {
        last += 1u;
    }
    const unsigned long long start = read->leaf[first].from;
    unsigned long long end = read->leaf[last].to;
    end -= ((end > start) && (read->text[end - 1ULL] == '\r')) ? 1ULL : 0ULL;
    // a line's units are below 2^32
    const unsigned int units = (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg,
                                                        .text = read->text + start, .size = from - start);
    const unsigned int width = (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg,
                                                        .text = read->text + from, .size = read->leaf[leaf].to - from);
    const CliUsageNoted one = {
        read->leaf[leaf].line,
        units,
        units + width,
        (region != JSON_NONE) ? EMBED_CALL(usages_region_at, SymbolsUsagesCtx, .usages = usages, .at = region)->head
                              : JSON_NONE,
        platform_text_size(&usages->texts),
        end - start,
        (args->path != EMBED_NULL) ? (unsigned int)platform_text_size(&usages->paths) : JSON_NONE,
        args->line,
        local};
    mmgr_line_put_n(&usages->texts.line, read->text + start, (embed_word)(end - start));
    if (args->path != EMBED_NULL)
    {
        mmgr_line_put(&usages->paths.line, args->path);
        mmgr_line_ch(&usages->paths.line, '\0');
    }
    mmgr_line_put_n(&usages->notes.line, (const char *)&one, EMBED_SIZEOF(one));
    usages->noted += 1u;
    usages->refused |=
        !mmgr_line_ok(&usages->notes.line) || !mmgr_line_ok(&usages->texts.line) || !mmgr_line_ok(&usages->paths.line);
}

// whether the note `one` has the definition `defined`, a path, EMBED_NULL for none, at `line`
EMBED_INLINE int usages_same(const SymbolsUsagesCtx *args)
{
    if ((args->one->defined == JSON_NONE) || (args->defined == EMBED_NULL))
    {
        return 0;
    }
    return (args->one->defined_line == args->line) &&
           cellul.eq(&(CatenaFinitaCfg){
               .src = args->usages->paths.cell + args->one->defined, .other = args->defined, .cap = POOL_BYTES});
}

// each note of the branch at `path` passed on as a usage where it is in the region `region` of a local. Else the call
// passes it on where a local does not shadow it, and its definition is `defined` at `line`
void symbols_usages_dispatch(const SymbolsUsagesCtx *args)
{
    for (unsigned int at = 0u; at < args->usages->noted; at += 1u)
    {
        const CliUsageNoted one =
            EMBED_CALL(symbols_usages_note_at, SymbolsUsagesCtx, .usages = args->usages, .at = at);
        const int used = (args->region != JSON_NONE)
                             ? (one.local && (one.region == args->region))
                             : (!one.local && EMBED_CALL(usages_same, SymbolsUsagesCtx, .usages = args->usages,
                                                         .one = &one, .defined = args->defined, .line = args->line));
        if (used)
        {
            EMBED_CALL(args->each, UsageCfg, .context = args->context, .path = args->path, .line = one.line,
                       .from = one.from, .to = one.to, .text = args->usages->texts.cell + one.text,
                       .length = one.length);
        }
    }
}

// the first note of the branch at `path`, passed on as the definition. It is the first in the region `region` of a
// local, else the first on the line `line` whose definition is `defined` at `line`. The call returns whether one was
// there
int symbols_usages_first_dispatch(const SymbolsUsagesCtx *args)
{
    for (unsigned int at = 0u; at < args->usages->noted; at += 1u)
    {
        const CliUsageNoted one =
            EMBED_CALL(symbols_usages_note_at, SymbolsUsagesCtx, .usages = args->usages, .at = at);
        const int used = (args->region != JSON_NONE)
                             ? (one.local && (one.region == args->region))
                             : (!one.local && (one.line == args->line) &&
                                EMBED_CALL(usages_same, SymbolsUsagesCtx, .usages = args->usages, .one = &one,
                                           .defined = args->defined, .line = args->line));
        if (used)
        {
            EMBED_CALL(args->each, UsageCfg, .context = args->context, .path = args->path, .line = one.line,
                       .from = one.from, .to = one.to, .text = args->usages->texts.cell + one.text,
                       .length = one.length);
            return 1;
        }
    }
    return 0;
}

// the name that the leaf at `line`, `col` names in `size` bytes of `text`, read in the language of the file at `path`.
// It goes into `name`, sized for NAME_MAX_LEN. The call returns its length, 0 where the place names no name
unsigned long long symbols_usages_name_at(const SymbolsUsagesCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int line = args->line;
    unsigned int col = args->col;
    CliLeafRead read;
    const int leaved = EMBED_CALL(cli_symbols_path_internal.leaves_save, CliSymbolsPathCtx, .path = path,
                                  .state = "root", .text = text, .size = size, .read = &read);
    unsigned long long length = 0ULL;
    unsigned int leaf = 0u;
    while (leaved && (leaf < read.count) && (read.leaf[leaf].line < line))
    {
        leaf += 1u;
    }
    if (leaved && (leaf < read.count) && (read.leaf[leaf].line == line))
    {
        const unsigned long long start = read.leaf[leaf].from;
        unsigned long long end = start;
        end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = end, .size = size,
                         .set = "\n");
        unsigned long long byte = 0ULL;
        unsigned int units = 0u;
        const unsigned long long at =
            start + EMBED_CALL(cli_symbols_size_internal.byte_at, CliSymbolsSizeCtx, .line = text + start,
                               .size = end - start, .col = col, .byte = &byte, .at = &units);
        // the leaf the place is in, else the one it ends where that one is a name
        while ((leaf < read.count) && (read.leaf[leaf].line == line) && (read.leaf[leaf].to <= at))
        {
            leaf += 1u;
        }
        const unsigned long long names = CLI_LEAF_NAME;
        const unsigned long long words = CLI_LEAF_COMMENT | CLI_LEAF_STRING;
        const int in = (leaf < read.count) && (read.leaf[leaf].line == line) && (read.leaf[leaf].from <= at) &&
                       ((read.leaf[leaf].is & names) != 0u) && ((read.leaf[leaf].is & words) == 0u);
        const int after = !in && (leaf > 0u) && (read.leaf[leaf - 1u].line == line) &&
                          (read.leaf[leaf - 1u].to == at) && ((read.leaf[leaf - 1u].is & names) != 0u) &&
                          ((read.leaf[leaf - 1u].is & words) == 0u);
        leaf -= after ? 1u : 0u;
        const int named = in || after;
        const char *const word_text = named
                                          ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                       .read_read = &read, .leaf = leaf, .length_pointer = &length)
                                          : "";
        length = (length < NAME_MAX_LEN) ? length : 0ULL;
        // a name below NAME_MAX_LEN bytes
        memor.cpy(&(MemoriaCfg){.dst = args->name, .src = word_text, .bytes = (embed_word)length});
    }
    args->name[length] = '\0';
    if (leaved)
    {
        g_platform_guard->buf_release(read.leaf, g_leaves_owner);
        read.leaf = EMBED_NULL;
        read.count = 0u;
        read.capacity = 0u;
    }
    return length;
}
