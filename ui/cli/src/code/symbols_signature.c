// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_signature.c: the calls of symbols_signature.h, with the steps that only they take
#include "symbols_signature.h"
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
#include "symbols_effect.h"
#include "symbols_effect_walk.h"
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_tree.h"
#include "symbols_usages.h"

// how many lines above the cursor's the call can open on, and the max arguments read. Also the max bytes of an
// argument's written text
#define CLI_SYMBOLS_CALL_LINES 24u

EMBED_INLINE int cli_signature_language_is(const SymbolsSignatureCtx *args);
EMBED_INLINE void cli_signature_argument_append(const SymbolsSignatureCtx *args);

// whether the file at `path` opens in the language that the code reads the call in
EMBED_INLINE int cli_signature_language_is(const SymbolsSignatureCtx *args)
{
    const char *path = args->path;
    char id[NAME_MAX_LEN];
    return EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = id) &&
           cellul.eq(&(CatenaFinitaCfg){.src = id, .other = args->signature_read->language, .cap = POOL_BYTES});
}

// the byte of `size` bytes of `text` the place `line`, `col` is at, `size` where the text has no such line
unsigned long long cli_signature_cursor(const SymbolsSignatureCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int line = args->line;
    unsigned int col = args->col;
    unsigned long long start = 0ULL;
    for (unsigned int at = 0u; at < line; at += 1u)
    {
        const char *const newline = memor.chr(&(MemoriaCfg){.src = text + start, .val = '\n', .bytes = size - start});
        if ((newline == EMBED_NULL) || (start >= size))
        {
            return size;
        }
        // a newline found lies in the text, at or past `start`
        start = (unsigned long long)(newline - text) + 1ULL;
    }
    unsigned long long end = start;
    end = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = end,
                                   .size = size, .set = "\n\r");
    unsigned long long byte = 0ULL;
    unsigned int units = 0u;
    return start + EMBED_CALL(cli_symbols_size_internal.byte_at, CliSymbolsSizeCtx, .line = text + start,
                              .size = end - start, .col = col, .byte = &byte, .at = &units);
}

// the call that the cursor at byte `cursor` of line `line` is in, walked back over the leaves before it, each as its
// grammar names it. Its bracket is the first that opens at depth 0, with a name named a call right before it. The code
// counts the separators at that depth. 1, or 0 where it fails. It fails where a bracket opens at depth 0 with no call
// before it, a statement ends at depth 0, or the lines' reach comes first
int cli_signature_call(const SymbolsSignatureCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int leaf = 0u;
    while ((leaf < read->count) && (read->leaf[leaf].from < args->cursor))
    {
        leaf += 1u;
    }
    unsigned int depth = 0u;
    args->call->active = 0u;
    while (leaf > 0u)
    {
        leaf -= 1u;
        if ((read->leaf[leaf].line + CLI_SYMBOLS_CALL_LINES) <= args->line)
        {
            return 0;
        }
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_CLOSE))
        {
            depth += 1u;
        }
        else if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                            .roles = CLI_LEAF_OPEN) &&
                 (depth > 0u))
        {
            depth -= 1u;
        }
        else if ((depth == 0u) && EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                             .leaf = leaf, .roles = CLI_LEAF_STATEMENT))
        {
            return 0;
        }
        else if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                            .roles = CLI_LEAF_OPEN))
        {
            unsigned int name = leaf;
            while ((name > 0u) && ((read->leaf[name - 1u].is & CLI_LEAF_BLANK) != 0u))
            {
                name -= 1u;
            }
            if ((name == 0u) || !EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                            .leaf = name - 1u, .roles = CLI_LEAF_NAME | CLI_LEAF_CALL))
            {
                return 0;
            }
            args->call->name = name - 1u;
            args->call->open = leaf;
            return 1;
        }
        else if ((depth == 0u) && EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                             .leaf = leaf, .roles = CLI_LEAF_SEPARATOR))
        {
            args->call->active += 1u;
        }
    }
    return 0;
}

// the argument of the leaves from `first` to before `end` put after the call's others, the blank and comment leaves at
// either end of it left off
EMBED_INLINE void cli_signature_argument_append(const SymbolsSignatureCtx *args)
{
    unsigned int first = args->first;
    unsigned int end = args->end;
    const unsigned long long passed = CLI_LEAF_BLANK | CLI_LEAF_COMMENT;
    while ((first < end) && ((args->read->leaf[first].is & passed) != 0u))
    {
        first += 1u;
    }
    while ((end > first) && ((args->read->leaf[end - 1u].is & passed) != 0u))
    {
        end -= 1u;
    }
    if (args->call->arguments < CLI_SYMBOLS_ARGUMENTS)
    {
        args->call->first[args->call->arguments] = first;
        args->call->end[args->call->arguments] = end;
        args->call->arguments += 1u;
    }
}

// the call's arguments from its bracket on, each the leaves between separators at its depth. That goes to the bracket
// that closes it or the last leaf of the cursor's line
void cli_signature_arguments(const SymbolsSignatureCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int depth = 0u;
    unsigned int first = args->call->open + 1u;
    unsigned int leaf = args->call->open + 1u;
    args->call->arguments = 0u;
    for (; (leaf < read->count) && (read->leaf[leaf].line <= args->line); leaf += 1u)
    {
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_OPEN))
        {
            depth += 1u;
        }
        else if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                            .roles = CLI_LEAF_CLOSE) &&
                 (depth == 0u))
        {
            break;
        }
        else if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                            .roles = CLI_LEAF_CLOSE))
        {
            depth -= 1u;
        }
        else if ((depth == 0u) && EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                             .leaf = leaf, .roles = CLI_LEAF_SEPARATOR))
        {
            EMBED_CALL(cli_signature_argument_append, SymbolsSignatureCtx, .read = read, .call = args->call,
                       .first = first, .end = leaf);
            first = leaf + 1u;
        }
    }
    EMBED_CALL(cli_signature_argument_append, SymbolsSignatureCtx, .read = read, .call = args->call, .first = first,
               .end = leaf);
}

// whether a stored file is one of the call's language, its cell copied into `scratch` where it is
int cli_signature_file_read(const SymbolsSignatureCtx *args)
{
    const CliTreeBranch *branch = args->branch;
    char *scratch = args->scratch;
    if (!branch->used)
    {
        return 0;
    }
    char path[PATH_MAX_LEN];
    EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = branch,
               .path_out = path);
    const int spoken =
        EMBED_CALL(cli_signature_language_is, SymbolsSignatureCtx, .signature_read = args->signature, .path = path);
    if (spoken)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = branch->cell, .dst = scratch, .bytes = branch->bytes});
    }
    return spoken;
}

// the first declaration that the call can be of, written into `store` as a panel, with the call's parameter and those
// that the arguments differ from. The code cuts the parameters to the store's. 1, or 0 where the code knows no
// declaration
int cli_signature_store_written(const SymbolsSignatureCtx *args)
{
    if (args->signature_read->ordered == 0u)
    {
        return 0;
    }
    const CliSymbolHead *const head = &args->signature_read->head[args->signature_read->order[0]];
    SignatureStore *const store = args->store;
    const unsigned long long length =
        cellul.len(&(CatenaFinitaCfg){.src = head->label, .cap = EMBED_SIZEOF(head->label)});
    const unsigned long long retained = (length < SIGNATURE_LABEL) ? length : SIGNATURE_LABEL - 1ULL;
    const unsigned int params = (head->params <= SIGNATURE_PARAMETERS) ? head->params : SIGNATURE_PARAMETERS;
    const unsigned int differing = (head->differing <= SIGNATURE_PARAMETERS) ? head->differing : SIGNATURE_PARAMETERS;
    SignaturePanel *const panel = &store->panel;
    memor.set(&(MemoriaCfg){.dst = panel, .val = 0, .bytes = EMBED_SIZEOF(*panel)});
    if (retained != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = store->label, .src = head->label, .bytes = retained});
    }
    store->label[retained] = '\0';
    store->doc[0] = '\0';
    panel->label = store->label;
    panel->length = retained;
    panel->doc = store->doc;
    panel->parameter = store->parameter;
    panel->parameters = params;
    for (unsigned int param = 0u; param < params; param += 1u)
    {
        store->parameter[param] = (SignatureParameter){head->span[param][0], head->span[param][1]};
    }
    panel->differs = store->differs;
    panel->differing = differing;
    for (unsigned int differs = 0u; differs < differing; differs += 1u)
    {
        store->differs[differs] = head->differs[differs];
    }
    const unsigned int active = args->signature_read->call.active;
    // a parameter's place is far inside what an int represents
    panel->active = (active < params) ? (int)active : -1;
    return 1;
}
