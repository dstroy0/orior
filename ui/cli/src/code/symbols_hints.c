// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_hints.c: the calls of symbols_hints.h, with the steps that only they take
#include "symbols_hints.h"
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
#include "symbols_internal.h"
#include "symbols_tree.h"

EMBED_INLINE unsigned int hints_col(const SymbolsHintsCtx *args);
EMBED_INLINE unsigned int hints_next(const SymbolsHintsCtx *args);
EMBED_INLINE const char *hints_parameter_name(const SymbolsHintsCtx *args);
EMBED_INLINE int hints_heads_agree(const SymbolsHintsCtx *args);

// the column of the leaf `leaf` of `read` on its line, in UTF-16 units
EMBED_INLINE unsigned int hints_col(const SymbolsHintsCtx *args)
{
    unsigned long long start = args->read->leaf[args->leaf].from;
    start = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->read->text, .at = start,
                       .set = "\n");
    // a line's units are below 2^32
    return (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = args->read->text + start,
                                    .size = args->read->leaf[args->leaf].from - start);
}

// the leaf past the blanks from `leaf` of `read` on, `read->count` where none is
EMBED_INLINE unsigned int hints_next(const SymbolsHintsCtx *args)
{
    unsigned int leaf = args->leaf;
    while ((leaf < args->read->count) && ((args->read->leaf[leaf].is & (CLI_LEAF_BLANK | CLI_LEAF_COMMENT)) != 0u))
    {
        leaf += 1u;
    }
    return leaf;
}

// each argument of the call whose opening bracket is the leaf `open` of `read`, given the name of its parameter in
// `head`. Its first leaf past the blanks goes to `each` with the name, where the parameter has one and the argument is
// not that name alone
void symbols_hints_arguments(const SymbolsHintsCtx *args)
{
    const CliLeafRead *read = args->read;
    const unsigned long long label_size = cellul.len(&(CatenaFinitaCfg){.src = args->head->label, .cap = POOL_BYTES});
    unsigned int depth = 0u;
    unsigned int argument = 0u;
    unsigned int first = EMBED_CALL(hints_next, SymbolsHintsCtx, .read = read, .leaf = args->open + 1u);
    for (unsigned int leaf = args->open + 1u; leaf < read->count; leaf += 1u)
    {
        const int opens = EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                     .leaf = leaf, .roles = CLI_LEAF_OPEN);
        const int closes = EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                      .leaf = leaf, .roles = CLI_LEAF_CLOSE);
        if (opens || (closes && (depth > 0u)))
        {
            depth = opens ? (depth + 1u) : (depth - 1u);
            continue;
        }
        const int ends =
            closes || ((depth == 0u) && EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx,
                                                   .read_read = read, .leaf = leaf, .roles = CLI_LEAF_SEPARATOR));
        if (!ends)
        {
            continue;
        }
        const unsigned long long name_from =
            EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = args->head->label, .size = label_size,
                       .col = args->head->named[argument][0]);
        const unsigned long long name_to = EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = args->head->label,
                                                      .size = label_size, .col = args->head->named[argument][1]);
        const unsigned int last = EMBED_CALL(hints_next, SymbolsHintsCtx, .read = read, .leaf = first + 1u);
        unsigned long long length = 0ULL;
        const char *const text = (first < leaf)
                                     ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                  .read_read = read, .leaf = first, .length_pointer = &length)
                                     : "";
        const int alone = (last >= leaf) && (length == (name_to - name_from)) &&
                          EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = text,
                                     .other_pointer = args->head->label + name_from, .size = length);
        if ((argument < args->head->params) && (first < leaf) && (name_to > name_from) && !alone)
        {
            EMBED_CALL(args->each, HintedCfg, .context = args->context, .line = read->leaf[first].line,
                       .col = EMBED_CALL(hints_col, SymbolsHintsCtx, .read = read, .leaf = first),
                       .name = args->head->label + name_from, .length = name_to - name_from);
        }
        if (closes)
        {
            return;
        }
        argument += 1u;
        first = EMBED_CALL(hints_next, SymbolsHintsCtx, .read = read, .leaf = leaf + 1u);
    }
}

// the bracket that opens the call whose name is the leaf `leaf` of `read`. It is `read->count` where the leaf is not a
// call's name on the lines from `from` to `to`, or no bracket opens past it
unsigned int symbols_hints_call_open(const SymbolsHintsCtx *args)
{
    const CliLeafRead *read = args->read;
    const unsigned int open = EMBED_CALL(hints_next, SymbolsHintsCtx, .read = read, .leaf = args->leaf + 1u);
    const int called = (read->leaf[args->leaf].line >= args->from) && (read->leaf[args->leaf].line <= args->to) &&
                       EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                  .leaf = args->leaf, .roles = CLI_LEAF_NAME | CLI_LEAF_CALL) &&
                       (open < read->count) &&
                       EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                  .leaf = open, .roles = CLI_LEAF_OPEN);
    return called ? open : read->count;
}

// two names in order: the shorter first, then by their bytes
int symbols_hints_name_order(const void *one, const void *other)
{
    const HintsName *const left = one;
    const HintsName *const right = other;
    if (left->length != right->length)
    {
        return (left->length < right->length) ? -1 : 1;
    }
    // a name's bytes fit an embed_word
    return (int)memor.cmp(&(MemoriaCfg){.src = left->name, .other = right->name, .bytes = (embed_word)left->length});
}

// the place of `name`, `length` bytes, among the `count` sorted names of `names`, `count` where it is not among them
unsigned int symbols_hints_name_find(const SymbolsHintsCtx *args)
{
    const HintsName sought = {.name = args->name, .length = args->length};
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = symbols_hints_name_order(&sought, &args->names[middle]);
        if (order == 0)
        {
            return middle;
        }
        low = (order > 0) ? (middle + 1u) : low;
        high = (order > 0) ? high : middle;
    }
    return args->count;
}

// the name of the parameter at `param` of `head`, and its bytes in `length_out`
EMBED_INLINE const char *hints_parameter_name(const SymbolsHintsCtx *args)
{
    const unsigned long long label_size = cellul.len(&(CatenaFinitaCfg){.src = args->head->label, .cap = POOL_BYTES});
    const unsigned long long from = EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = args->head->label,
                                               .size = label_size, .col = args->head->named[args->param][0]);
    const unsigned long long to = EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = args->head->label,
                                             .size = label_size, .col = args->head->named[args->param][1]);
    *args->length_out = (to > from) ? (to - from) : 0ULL;
    return args->head->label + from;
}

// whether the heads `head` and `heads` name their parameters alike: as many, and each by the same name
EMBED_INLINE int hints_heads_agree(const SymbolsHintsCtx *args)
{
    if (args->head->params != args->heads->params)
    {
        return 0;
    }
    for (unsigned int param = 0u; param < args->head->params; param += 1u)
    {
        unsigned long long one_length = 0ULL;
        unsigned long long other_length = 0ULL;
        const char *const one = EMBED_CALL(hints_parameter_name, SymbolsHintsCtx, .head = args->head, .param = param,
                                           .length_out = &one_length);
        const char *const other = EMBED_CALL(hints_parameter_name, SymbolsHintsCtx, .head = args->heads, .param = param,
                                             .length_out = &other_length);
        if ((one_length != other_length) ||
            !EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = one, .other_pointer = other, .size = one_length))
        {
            return 0;
        }
    }
    return 1;
}

// the head of each of the `count` names of `names`, read at each of its declarations into the heads `heads`. A name
// whose read heads all agree gets the first. A name with none read, or with two that differ, gets none
void symbols_hints_heads(const SymbolsHintsCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        HintsName *const named = &args->names[at];
        CliSymbolHead *const kept = &args->heads[at];
        int read = 0;
        int agree = 1;
        for (unsigned int each = 0u; agree && (each < named->declared); each += 1u)
        {
            CliSymbolHead *const head = read ? &args->heads[args->count] : kept;
            CliTreeBranch branch;
            EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = named->file[each],
                       .branch_out = &branch);
            EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = &branch,
                       .path_out = head->path);
            head->line = named->line[each];
            if (!EMBED_CALL(cli_symbols_languages_internal.head_read, CliSymbolsLanguagesCtx, .root = args->root,
                            .name = named->name, .length = named->length, .head = head))
            {
                continue;
            }
            agree = !read || EMBED_CALL(hints_heads_agree, SymbolsHintsCtx, .head = kept, .heads = head);
            read = 1;
        }
        named->head = (read && agree) ? at : CLI_HINTS_NO_HEAD;
    }
}
