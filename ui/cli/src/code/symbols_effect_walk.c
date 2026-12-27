// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_effect_walk.c: the calls of symbols_effect_walk.h, with the steps that only they take
#include "symbols_effect_walk.h"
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
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_tree.h"
#include "symbols_usages.h"

// none: a type not read before in the file
#define CLI_SYMBOLS_TYPE_NEW 0xffffffffu

EMBED_INLINE int cli_effect_value_leaf_append(const SymbolsEffectCtx *args);
static void cli_effect_intersect(const SymbolsEffectCtx *args);
EMBED_INLINE int cli_effect_path_init(const SymbolsEffectCtx *args);
EMBED_INLINE int cli_effect_tree_file_run(const SymbolsEffectCtx *args);
EMBED_INLINE long long cli_effect_judged(const SymbolsEffectCtx *args);
EMBED_INLINE void cli_effect_line_found(const SymbolsEffectCtx *args);

// A declaration read: its name, and its type's text where the file's declarations have not read it before, after the
// name with its NUL
void cli_leaf_declare(const DeclaredCfg *args)
{
    CliTreeWalk *const read_state = (CliTreeWalk *)args->context;
    unsigned int type_at = CLI_SYMBOLS_TYPE_NEW;
    for (unsigned int at = 0u; (type_at == CLI_SYMBOLS_TYPE_NEW) && (at < read_state->types); at += 1u)
    {
        type_at = cellul.eq(&(CatenaFinitaCfg){
                      .src = read_state->read_text + read_state->type[at], .other = args->type, .cap = POOL_BYTES})
                      ? read_state->type[at]
                      : CLI_SYMBOLS_TYPE_NEW;
    }
    const unsigned long long type_length =
        (type_at == CLI_SYMBOLS_TYPE_NEW) ? cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = POOL_BYTES}) + 1ULL
                                          : 0ULL;
    if ((read_state->read_count >= (CLI_SYMBOLS_LARGEST / 4u)) ||
        ((read_state->read_used + args->length + type_length) > CLI_SYMBOLS_LARGEST))
    {
        return;
    }
    if (read_state->symbol_capacity == 0u)
    {
        read_state->read_symbols = g_platform_guard->temporary_buf_alloc(
            (unsigned long long)(CLI_SYMBOLS_LARGEST / 4u) * EMBED_SIZEOF(CliDeclaration), g_code_owner);
        read_state->read_text = g_platform_guard->temporary_buf_alloc(CLI_SYMBOLS_LARGEST, g_code_owner);
        read_state->symbol_capacity = CLI_SYMBOLS_LARGEST / 4u;
        read_state->text_capacity = CLI_SYMBOLS_LARGEST;
    }
    if ((read_state->read_symbols == EMBED_NULL) || (read_state->read_text == EMBED_NULL))
    {
        return;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = read_state->read_text + read_state->read_used, .src = args->name, .bytes = args->length});
    if (type_at == CLI_SYMBOLS_TYPE_NEW)
    {
        // a name and a type are below a file's largest size, which an unsigned int counts
        type_at = read_state->read_used + (unsigned int)args->length;
        memor.cpy(
            &(MemoriaCfg){.dst = read_state->read_text + type_at, .src = args->type, .bytes = (embed_word)type_length});
        read_state->type[read_state->types] = type_at;
        read_state->types += (read_state->types < (CLI_SYMBOLS_TYPES - 1u)) ? 1u : 0u;
    }
    const CliDeclaration symbol = {read_state->read_used, (unsigned int)args->length, type_at, args->line};
    read_state->read_symbols[read_state->read_count] = symbol;
    read_state->read_count += 1u;
    read_state->read_used += (unsigned int)(args->length + type_length);
}

const char *cli_effect_text(const CliSymbolsCtx *args)
{
    return args->effect_read->text.out + args->at_value;
}

unsigned int cli_effect_append(const CliSymbolsTextLengthCtx *args)
{
    // a walk's texts are far under 4 GiB
    const unsigned int at = (unsigned int)args->effect->text.at;
    mmgr_line_put_n(&args->effect->text, args->text, args->length);
    mmgr_line_ch(&args->effect->text, '\0');
    args->effect->refused |= !mmgr_line_ok(&args->effect->text);
    return mmgr_line_ok(&args->effect->text) ? at : JSON_NONE;
}

// what a slice's walk met, put in the walk's cell after what it met before. Returns its place among them. Else
// JSON_NONE where the walk is no slice's, or where the cells cannot meet it and refuse the walk
unsigned int cli_effect_visit(const SymbolsEffectCtx *args)
{
    if (!args->effect->slicing)
    {
        return JSON_NONE;
    }
    if (args->effect->seens >= args->effect->seen_capacity)
    {
        args->effect->refused = 1;
        return JSON_NONE;
    }
    args->effect->seen[args->effect->seens] = *args->seen;
    args->effect->seens += 1u;
    return args->effect->seens - 1u;
}

unsigned int cli_effect_macro(const CliSymbolsNameCtx *args)
{
    for (unsigned int at = args->effect_read->macros; at > 0u; at -= 1u)
    {
        const char *const named =
            EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx, .effect_read = args->effect_read,
                       .at_value = args->effect_read->macro[at - 1u].name);
        if ((cellul.len(&(CatenaFinitaCfg){.src = named, .cap = POOL_BYTES}) == args->length) &&
            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = named, .other_pointer = args->name,
                       .size = args->length))
        {
            return args->effect_read->macro[at - 1u].undefined ? JSON_NONE : (at - 1u);
        }
    }
    return JSON_NONE;
}

// the leaf `leaf` of `read`, put in the walk's cell of value leaves after those before it, with its text among the
// walk's texts. Returns 1, or 0 with the walk refused where the cells cannot meet it
EMBED_INLINE int cli_effect_value_leaf_append(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *read = args->read;
    unsigned int leaf = args->leaf;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                        .read_read = read, .leaf = leaf, .length_pointer = &length);
    const unsigned int put = (effect->value_leaves < effect->value_leaf_capacity)
                                 ? EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx,
                                              .effect = effect, .text = text, .length = length)
                                 : JSON_NONE;
    if (put == JSON_NONE)
    {
        effect->refused = 1;
        return 0;
    }
    const CliLeaf *const one = &read->leaf[leaf];
    // a leaf's text is far under 4 GiB
    effect->value_leaf[effect->value_leaves] =
        (CliEffectValueLeaf){one->is, put, (unsigned int)length, one->binds, one->base, one->does};
    effect->value_leaves += 1u;
    return 1;
}

// a macro that the walk met, put after those it met before. Its value's leaves go in the cell of value leaves, but not
// its blanks, comments and leaves that carry its line on to the next
static void cli_effect_intersect(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const unsigned int named =
        (effect->macros < effect->macro_capacity)
            ? EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                         .text = args->met->name, .length = args->met->name_length)
            : JSON_NONE;
    const unsigned int valued =
        (named != JSON_NONE) ? EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx,
                                          .effect = effect, .text = args->met->value, .length = args->met->value_length)
                             : JSON_NONE;
    if (valued == JSON_NONE)
    {
        effect->refused = 1;
        return;
    }
    // the parameters' names put one after another, each ended by its zero, the first's place theirs
    unsigned int params = valued;
    for (unsigned int at = 0u; at < args->met->params; at += 1u)
    {
        const unsigned int put =
            EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                       .text = args->met->param[at], .length = args->met->param_length[at]);
        params = (at == 0u) ? put : params;
    }
    const unsigned int first = effect->value_leaves;
    const unsigned long long passed = CLI_LEAF_BLANK | CLI_LEAF_COMMENT | CLI_LEAF_CONTINUED;
    for (unsigned int leaf = args->met->first; !effect->refused && (leaf < args->met->end); leaf += 1u)
    {
        if ((args->met->read->leaf[leaf].is & passed) == 0u)
        {
            (void)EMBED_CALL(cli_effect_value_leaf_append, SymbolsEffectCtx, .effect = effect, .read = args->met->read,
                             .leaf = leaf);
        }
    }
    if (effect->refused)
    {
        return;
    }
    effect->macro[effect->macros] = (CliEffectMacro){named,
                                                     valued,
                                                     args->met->path,
                                                     args->met->line,
                                                     args->met->undefined,
                                                     args->met->called,
                                                     params,
                                                     args->met->params,
                                                     args->met->rest,
                                                     first,
                                                     effect->value_leaves - first,
                                                     args->met->seen};
    effect->macros += 1u;
}

// the path `path` made whole into `out`, sized for PATH_MAX_LEN. Each `.` goes, and each `..` takes the folder
// before it away. Returns 0 where a `..` leaves the tree's top
EMBED_INLINE int cli_effect_path_init(const SymbolsEffectCtx *args)
{
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    while (at < whole)
    {
        const unsigned long long end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->path,
                                                  .at = at, .size = whole, .set = "/");
        const unsigned long long size = end - at;
        if ((size == 2ULL) && (memor.cmp(&(MemoriaCfg){.src = args->path + at, .other = "..", .bytes = 2u}) == 0))
        {
            if (length == 0ULL)
            {
                return 0;
            }
            length = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->out, .at = length,
                                .set = "/");
            length -= (length > 0ULL) ? 1ULL : 0ULL;
        }
        else if ((size != 0ULL) && !((size == 1ULL) && (args->path[at] == '.')) &&
                 ((length + size + 2ULL) < PATH_MAX_LEN))
        {
            if (length > 0ULL)
            {
                args->out[length] = '/';
                length += 1ULL;
            }
            memor.cpy(&(MemoriaCfg){.dst = args->out + length, .src = args->path + at, .bytes = (embed_word)size});
            length += size;
        }
        // past the slash that ended the piece, or past the end where none did
        at = end + 1ULL;
    }
    args->out[length] = '\0';
    return 1;
}

// whether `folder`, the tree's path of a folder, and `named`, `length` bytes, joined and made whole into `out` are a
// file of the tree. The call runs as a job of the tree
EMBED_INLINE int cli_effect_tree_file_run(const SymbolsEffectCtx *args)
{
    char joined[PATH_MAX_LEN];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL, EMBED_NULL, EMBED_NULL, 0ULL};
    mmgr_line_put_n(&line, args->folder, args->folder_length);
    mmgr_line_put(&line, ((args->folder_length != 0ULL) && (args->folder[args->folder_length - 1u] != '/')) ? "/" : "");
    mmgr_line_put_n(&line, args->named, args->length);
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(cli_effect_path_init, SymbolsEffectCtx, .path = joined, .out = args->out) &&
           (EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = args->out) != BRANCHES_MAX);
}

// the job of cli_effect_tree_file, run by the thread that holds the claim of the tree
void cli_effect_tree_file_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobEffectTreeFile *const call = (CliTreeJobEffectTreeFile *)context;
    call->result = cli_effect_tree_file_run(call->args);
}

// whether the walk walked the branch at `path` already. Where it did not, the code puts it among those walked
int cli_effect_on_walk(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    for (unsigned int at = 0u; at < effect->walks; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx,
                                                           .effect_read = effect, .at_value = effect->walked[at]),
                                         .other = args->path,
                                         .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    const unsigned int put =
        (effect->walks < effect->walk_capacity)
            ? EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                         .text = args->path,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}))
            : JSON_NONE;
    if (put == JSON_NONE)
    {
        effect->refused = 1;
        return 1;
    }
    effect->walked[effect->walks] = put;
    effect->walks += 1u;
    return 0;
}

// a declaration that the leaves of a branch name, when a slice's walk or a walk that notes reads the leaves. A branch's
// own text, the editor's or one that the tree did not read yet, declares what its leaves name. For a walk that notes,
// its line goes among those of the name sought. For a slice's walk, it goes after those before it
void cli_effect_declaring(const DeclaredCfg *args)
{
    unsigned long long length = args->length;
    CliEffectDeclaring *const declaring = (CliEffectDeclaring *)args->context;
    CliEffect *const effect = declaring->effect;
    CliEffectBranch *const branch = declaring->branch;
    if ((effect->length != 0ULL) && (length == effect->length) && (branch->needles < CLI_EFFECT_NEEDLE) &&
        EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->name, .other_pointer = effect->name,
                   .size = length))
    {
        branch->needle[branch->needles] = args->line;
        branch->needles += 1u;
    }
    if (!effect->slicing)
    {
        return;
    }
    if (branch->declareds >= branch->declared_capacity)
    {
        effect->refused = 1;
        return;
    }
    const unsigned int named = EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx,
                                          .effect = effect, .text = args->name, .length = length);
    const unsigned int typed =
        EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                   .text = args->type, .length = cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = POOL_BYTES}));
    if ((named != JSON_NONE) && (typed != JSON_NONE))
    {
        // a name a grammar's token covers is below 2^32 bytes
        branch->declared[branch->declareds] = (CliEffectDeclared){args->line, named, (unsigned int)length, typed};
        branch->declareds += 1u;
    }
}

// the leaf after the last of the directive whose role is the leaf `role`. That is the end of its line, and of each next
// line while the line before it ends with a leaf that its grammar names `continued`
unsigned int cli_effect_directive_end(const SymbolsEffectCtx *args)
{
    unsigned int leaf = args->role;
    for (unsigned int lines = 0u; lines < CLI_EFFECT_DIRECTIVE_LINES; lines += 1u)
    {
        const unsigned int line = args->read->leaf[leaf].line;
        unsigned int last = leaf;
        while (((leaf + 1u) < args->read->count) && (args->read->leaf[leaf + 1u].line == line))
        {
            leaf += 1u;
            last = ((args->read->leaf[leaf].is & CLI_LEAF_BLANK) == 0u) ? leaf : last;
        }
        const int continued = (args->read->leaf[last].is & CLI_LEAF_CONTINUED) != 0u;
        if (!continued || ((leaf + 1u) >= args->read->count))
        {
            break;
        }
        leaf += 1u;
    }
    return leaf + 1u;
}

// the first leaf from `from` to before `to` none of whose blank or comment it is, `to` where all are
unsigned int cli_effect_next(const SymbolsEffectCtx *args)
{
    unsigned int from = args->from;
    while ((from < args->to) && ((args->read->leaf[from].is & (CLI_LEAF_BLANK | CLI_LEAF_COMMENT)) != 0u))
    {
        from += 1u;
    }
    return from;
}

// the integer that the leaves from `from` to before `to` give as a condition. The code passes over its blanks, comments
// and the leaves that carry its line on to the next
EMBED_INLINE long long cli_effect_judged(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *read = args->read;
    CliEffectToken *const token = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)((args->to - args->from) + 1u) * EMBED_SIZEOF(CliEffectToken), g_code_owner);
    if (token == EMBED_NULL)
    {
        effect->refused = 1;
        return 0LL;
    }
    unsigned int count = 0u;
    for (unsigned int leaf = args->from; leaf < args->to; leaf += 1u)
    {
        const CliLeaf *const one = &read->leaf[leaf];
        if ((one->is & (CLI_LEAF_BLANK | CLI_LEAF_COMMENT | CLI_LEAF_CONTINUED)) == 0u)
        {
            unsigned long long length = 0ULL;
            const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                .read_read = read, .leaf = leaf, .length_pointer = &length);
            token[count] = (CliEffectToken){text, length, one->is, one->binds, one->base, one->does};
            count += 1u;
        }
    }
    const long long value = EMBED_CALL(cli_symbols_effect_internal.effect_value, CliSymbolsEffectCtx, .effect = effect,
                                       .token = token, .count = count, .through = 0u);
    g_platform_guard->buf_release(token, g_code_owner);
    return value;
}

// the define or undefine whose role is the leaf `role` and whose name is the leaf `named`. Its leaves go from its
// line's first, `from`, to before `end`. The walk met it in the branch at `path`, a place among the texts, `read_at`
// among the branches that a slice's walk read whole
//
// Where the leaf right after the name is a parameter's leaf but no name, the macro takes arguments like a call. That
// leaf opens its parameters, and the next such leaf closes them. Each leaf between them that its grammar names a
// parameter and a name is one parameter. A leaf named `rest` among them takes the arguments past them. Its value is the
// leaves after, and its text is the define's from the leaf after its name, without white space at either end
void cli_effect_define(const SymbolsEffectCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int path = args->path_u32;
    unsigned int end = args->end;
    const CliEffectSeen seen = {
        CLI_SEEN_MACRO, args->read_at, read->leaf[args->role].line, args->from, end, JSON_NONE, 0u, JSON_NONE};
    CliEffectMet met = {.seen = EMBED_CALL(cli_effect_visit, SymbolsEffectCtx, .effect = args->effect, .seen = &seen),
                        .read = read,
                        .path = path,
                        .line = read->leaf[args->role].line,
                        .undefined = (read->leaf[args->role].is & CLI_LEAF_UNDEF) != 0u};
    met.name = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx, .read_read = read,
                          .leaf = args->named_u32, .length_pointer = &met.name_length);
    // a leaf of the parameters' brackets is a parameter's and no name's nor the rest's
    const unsigned long long roles = CLI_LEAF_PARAMETER | CLI_LEAF_NAME | CLI_LEAF_REMAINDER;
    unsigned int leaf = args->named_u32 + 1u;
    met.called = (leaf < end) && ((read->leaf[leaf].is & roles) == CLI_LEAF_PARAMETER);
    if (met.called)
    {
        leaf += 1u;
        while ((leaf < end) && ((read->leaf[leaf].is & roles) != CLI_LEAF_PARAMETER))
        {
            const unsigned long long is = read->leaf[leaf].is;
            met.rest |= (is & CLI_LEAF_REMAINDER) != 0u;
            if (((is & roles) == (CLI_LEAF_PARAMETER | CLI_LEAF_NAME)) && (met.params < CLI_DEFINE_PARAMS))
            {
                met.param[met.params] =
                    EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx, .read_read = read,
                               .leaf = leaf, .length_pointer = &met.param_length[met.params]);
                met.params += 1u;
            }
            leaf += 1u;
        }
        leaf += (leaf < end) ? 1u : 0u;
    }
    met.first = leaf;
    met.end = met.undefined ? leaf : end;
    const unsigned long long passed = CLI_LEAF_BLANK | CLI_LEAF_COMMENT | CLI_LEAF_CONTINUED;
    const unsigned int first =
        EMBED_CALL(cli_effect_next, SymbolsEffectCtx, .read = read, .from = args->named_u32 + 1u, .to = end);
    unsigned int last = end;
    while ((last > first) && ((read->leaf[last - 1u].is & passed) != 0u))
    {
        last -= 1u;
    }
    const unsigned long long text_from = (first < last) ? read->leaf[first].from : 0ULL;
    met.value = read->text + text_from;
    met.value_length = (first < last) ? (read->leaf[last - 1u].to - text_from) : 0ULL;
    EMBED_CALL(cli_effect_intersect, SymbolsEffectCtx, .effect = args->effect, .met = &met);
}

// the condition that the directive whose role is the leaf `role` opens, put last among those of the branch. The
// condition asks whether the name `named`, `length` bytes, has a definition, or whether its leaves to before `end` give
// a value that is not 0
void cli_effect_condition_open(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    CliEffectBranch *const branch = args->branch;
    const unsigned long long is = branch->read.leaf[args->role].is;
    const int active = (branch->open == 0u) || branch->condition[branch->open - 1u].active;
    const int defined = (args->length != 0ULL) &&
                        (EMBED_CALL(cli_symbols_name_internal.effect_macro, CliSymbolsNameCtx, .effect_read = effect,
                                    .name = args->named, .length = args->length) != JSON_NONE);
    int holds;
    if ((is & CLI_LEAF_IF) != 0u)
    {
        holds = EMBED_CALL(cli_effect_judged, SymbolsEffectCtx, .effect = effect, .read = &branch->read,
                           .from = args->role + 1u, .to = args->end) != 0LL;
    }
    else if ((is & CLI_LEAF_IFDEF) != 0u)
    {
        holds = defined;
    }
    else
    {
        holds = !defined;
    }
    if (branch->open < CLI_EFFECT_DEPTH)
    {
        branch->condition[branch->open] = (CliEffectCondition){active && holds, holds, active};
        branch->open += 1u;
    }
}

// the branch's last open condition turned or closed by the directive whose role is the leaf `role`: 1, or 0 where the
// directive does neither
int cli_effect_condition_turn(const SymbolsEffectCtx *args)
{
    CliEffectBranch *const branch = args->branch;
    const unsigned long long is = branch->read.leaf[args->role].is;
    CliEffectCondition *const open = (branch->open > 0u) ? &branch->condition[branch->open - 1u] : EMBED_NULL;
    if (((is & CLI_LEAF_ELIF) != 0u) && (open != EMBED_NULL))
    {
        const int holds =
            !open->reserved && (EMBED_CALL(cli_effect_judged, SymbolsEffectCtx, .effect = args->effect,
                                           .read = &branch->read, .from = args->role + 1u, .to = args->end) != 0LL);
        open->active = open->outer && holds;
        open->reserved |= holds;
        return 1;
    }
    if (((is & CLI_LEAF_ELSE) != 0u) && (open != EMBED_NULL))
    {
        open->active = open->outer && !open->reserved;
        open->reserved = 1;
        return 1;
    }
    if ((is & CLI_LEAF_ENDIF) != 0u)
    {
        branch->open -= (branch->open > 0u) ? 1u : 0u;
        return 1;
    }
    return 0;
}

// a branch that a slice's walk read whole, its bytes and its leaves, put in the walk's cell after those read before.
// Returns its place among them, or JSON_NONE, with the walk refused, where the cells cannot meet it
unsigned int cli_effect_branch_read_append(const SymbolsEffectCtx *args)
{
    if (args->effect->branches_read >= args->effect->branch_read_capacity)
    {
        args->effect->refused = 1;
        return JSON_NONE;
    }
    args->effect->branch_read[args->effect->branches_read] =
        (CliEffectBranchRead){args->path_u32, args->bytes, args->size, args->from_disk, *args->read};
    args->effect->branches_read += 1u;
    return args->effect->branches_read - 1u;
}

// each leaf from `first` to before `end` of the branch that the walk starts from that names the name sought, neither a
// comment's nor a string's. The code passes it on with the definition of the name in effect there, as a usage knows it.
// That is the define in effect, else the first declaration of it that the walk met, else none
void cli_effect_noted_line(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *read = args->read;
    for (unsigned int leaf = args->first;
         (effect->noted != EMBED_NULL) && (effect->length != 0ULL) && (leaf < args->end); leaf += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                            .read_read = read, .leaf = leaf, .length_pointer = &length);
        if (((read->leaf[leaf].is & CLI_LEAF_NAME) == 0u) ||
            ((read->leaf[leaf].is & (CLI_LEAF_COMMENT | CLI_LEAF_STRING)) != 0u) || (length != effect->length) ||
            !EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = text, .other_pointer = effect->name, .size = length))
        {
            continue;
        }
        const unsigned int macro = EMBED_CALL(cli_symbols_name_internal.effect_macro, CliSymbolsNameCtx,
                                              .effect_read = effect, .name = effect->name, .length = effect->length);
        const char *defined;
        if (macro != JSON_NONE)
        {
            defined = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx, .effect_read = effect,
                                 .at_value = effect->macro[macro].path);
        }
        else if (effect->first_found)
        {
            defined = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx, .effect_read = effect,
                                 .at_value = effect->first_path);
        }
        else
        {
            defined = EMBED_NULL;
        }
        const unsigned int line = (macro != JSON_NONE) ? effect->macro[macro].line : effect->first_line;
        EMBED_CALL(effect->noted, CliEffectNotedCfg, .context = effect->noted_context, .read = read, .leaf = leaf,
                   .path = defined, .line = line);
    }
}

// the line of the branch's leaf `from` that a needle of the walk names, from its first leaf to its last. The code puts
// it among the walk's texts with where it is. The first such line that the walk found counts as the name's first
// declaration. The branch's bytes are `bytes`
EMBED_INLINE void cli_effect_line_found(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *read = args->read;
    const unsigned int line = read->leaf[args->from].line;
    unsigned int last = args->from;
    while (((last + 1u) < read->count) && (read->leaf[last + 1u].line == line))
    {
        last += 1u;
    }
    const unsigned int first =
        EMBED_CALL(cli_effect_next, SymbolsEffectCtx, .read = read, .from = args->from, .to = last + 1u);
    const unsigned long long from = (first <= last) ? read->leaf[first].from : 0ULL;
    const unsigned int output =
        EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                   .text = (const char *)args->bytes + from, .length = read->leaf[last].to - from);
    effect->found_path = args->path_u32;
    effect->found_text = output;
    effect->found_line = line;
    effect->found = output != JSON_NONE;
    effect->first_path = effect->first_found ? effect->first_path : args->path_u32;
    effect->first_line = effect->first_found ? effect->first_line : line;
    effect->first_found = 1;
}

// the line of the branch's leaf `from`, which is no directive's, read. In an active region, the walk meets each
// declaration on it. Whatever the region, `declared_at` moves past them. The code puts the line among the walk's texts
// for each needle that names it
void cli_effect_line_met(const SymbolsEffectCtx *args)
{
    const CliEffectBranch *const branch = args->branch;
    const unsigned int line = args->read->leaf[args->from].line;
    const int active = (branch->open == 0u) || branch->condition[branch->open - 1u].active;
    unsigned int declared = *args->declared_at;
    for (; (declared < branch->declareds) && (branch->declared[declared].line == line); declared += 1u)
    {
        const CliEffectDeclared *const one = &branch->declared[declared];
        const CliEffectSeen seen = {CLI_SEEN_DECLARED, branch->read_at, line,     args->from, 0u,
                                    one->name,         one->length,     one->type};
        if (active)
        {
            (void)EMBED_CALL(cli_effect_visit, SymbolsEffectCtx, .effect = args->effect, .seen = &seen);
        }
    }
    *args->declared_at = declared;
    for (unsigned int at = 0u; active && (at < branch->needles); at += 1u)
    {
        if (branch->needle[at] == line)
        {
            EMBED_CALL(cli_effect_line_found, SymbolsEffectCtx, .effect = args->effect, .read = args->read,
                       .from = args->from, .bytes = args->bytes, .path_u32 = args->path_u32);
        }
    }
}

void cli_effect_input_back(const CliSymbolsTextLengthCtx *args)
{
    for (unsigned int at = 0u; at < args->effect->branches_read; at += 1u)
    {
        g_platform_guard->buf_release((&args->effect->branch_read[at].read)->leaf, g_leaves_owner);
        (&args->effect->branch_read[at].read)->leaf = EMBED_NULL;
        (&args->effect->branch_read[at].read)->count = 0u;
        (&args->effect->branch_read[at].read)->capacity = 0u;
        if (args->effect->branch_read[at].from_disk)
        {
            g_platform_guard->buf_release((void *)(embed_word)(args->effect->branch_read[at].bytes), g_code_owner);
        }
    }
    g_platform_guard->buf_release(args->effect->branch_read, g_code_owner);
    g_platform_guard->buf_release(args->effect, g_code_owner);
}
