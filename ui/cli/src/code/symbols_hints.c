// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_hints.c: the names of the parameters that a call's arguments go to, read off the tree by the roles that its
// grammar names. A call is a leaf named a call, with its arguments in the bracket that opens past it.
//
// The names of the calls on the lines asked for go into one table, sorted once. One pass over the tree's stored
// declarations finds those of each name in files of the text's language, as the signature finds them
// (symbols_signature.c). The code reads each declaration's head (symbols_heads.c). A name whose declarations name
// their parameters alike gets their head. A name whose declarations differ gets none.
//
// Each argument is the leaves between separators at the bracket's depth. It gets the name of the parameter at its
// place, where that parameter has a name, and the argument is not that name alone
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/text/edits.h"
#include "../text/sort.h"
#include "../../../../includes/text/text.h"
#include "symbols_internal.h"
#include "symbols_tree.h"

// the place of no head among the heads
#define CLI_HINTS_NO_HEAD 0xffffffffu

// One name that a call on the lines names: its text among the leaves' text, and its bytes. Then its declarations in
// files of the text's language, each the file's place among the branches and its line, CLI_SYMBOLS_HEADS at max. Last,
// the place of its head among the heads, CLI_HINTS_NO_HEAD where it has none
typedef struct
{
    const char *name;
    unsigned long long length;
    unsigned int declared;
    unsigned int file[CLI_SYMBOLS_HEADS];
    unsigned int line[CLI_SYMBOLS_HEADS];
    unsigned int head;
} HintsName;

typedef struct
{
    const CliLeafRead *read;
    unsigned int leaf;
    unsigned int open;
    const CliSymbolHead *head;
    CliHinted each;
    void *context;
    HintsName *names;
    unsigned int count;
    const char *name;
    unsigned long long length;
    unsigned long long *length_out;
    unsigned int param;
    CliSymbolHead *heads;
    const char *root;
    const char *language;
    unsigned long long from;
    unsigned long long to;
} SymbolsHintsCtx;
// the column of the leaf `leaf` of `read` on its line, in UTF-16 units
EMBED_INLINE unsigned int hints_col(const SymbolsHintsCtx *args)
{
    unsigned long long start = args->read->leaf[args->leaf].from;
    start = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->read->text,
                       .at = start, .set = "\n");
    // a line's units are below 2^32
    return (unsigned int)EMBED_CALL(cli_text_size_byte.units, CliTextSizeByteCfg, .text = args->read->text + start,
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
EMBED_INLINE void hints_arguments(const SymbolsHintsCtx *args)
{
    const CliLeafRead *read = args->read;
    const unsigned long long label_size =
        cellul.len(&(CatenaFinitaCfg){.src = args->head->label, .cap = CLI_POOL_BYTES});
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
            EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = args->head->label, .size = label_size,
                       .col = args->head->named[argument][0]);
        const unsigned long long name_to =
            EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = args->head->label, .size = label_size,
                       .col = args->head->named[argument][1]);
        const unsigned int last = EMBED_CALL(hints_next, SymbolsHintsCtx, .read = read, .leaf = first + 1u);
        unsigned long long length = 0ULL;
        const char *const text = (first < leaf)
                                     ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                  .read_read = read, .leaf = first, .length_pointer = &length)
                                     : "";
        const int alone = (last >= leaf) && (length == (name_to - name_from)) &&
                          EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = text,
                                     .other_pointer = args->head->label + name_from, .size = length);
        if ((argument < args->head->params) && (first < leaf) && (name_to > name_from) && !alone)
        {
            EMBED_CALL(args->each, CliHintedCfg, .context = args->context, .line = read->leaf[first].line,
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
EMBED_INLINE unsigned int hints_call_open(const SymbolsHintsCtx *args)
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
static int hints_name_order(const void *one, const void *other)
{
    const HintsName *const left = one;
    const HintsName *const right = other;
    if (left->length != right->length)
    {
        return (left->length < right->length) ? -1 : 1;
    }
    // a name's bytes fit a embed_word
    return (int)memor.cmp(&(MemoriaCfg){.src = left->name, .other = right->name, .bytes = (embed_word)left->length});
}

// the place of `name`, `length` bytes, among the `count` sorted names of `names`, `count` where it is not among them
EMBED_INLINE unsigned int hints_name_find(const SymbolsHintsCtx *args)
{
    const HintsName sought = {.name = args->name, .length = args->length};
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = hints_name_order(&sought, &args->names[middle]);
        if (order == 0)
        {
            return middle;
        }
        low = (order > 0) ? (middle + 1u) : low;
        high = (order > 0) ? high : middle;
    }
    return args->count;
}

// each declaration of the tree, in a file of the language `language`, whose name is among the `count` sorted names of
// `names`, put with its name. A name keeps CLI_SYMBOLS_HEADS declarations at max
EMBED_INLINE void hints_declarations(const SymbolsHintsCtx *args)
{
    char *const scratch = cli_branch_copy_alloc();
    for (unsigned int file = 0u; (scratch != NULL) && (file < g_cli_branch_count); file += 1u)
    {
        CliTreeBranch branch;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
        char path[CLI_PATH_MAX_LEN];
        char id[CLI_NAME_MAX_LEN];
        if (!branch.used || (branch.count == 0u))
        {
            continue;
        }
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = branch.cell, .dst = scratch, .bytes = branch.bytes});
        const CliDeclaration *const declared = EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_declarations,
                                                          CliSymbolsTreeBranchScratchCfg, .scratch_read = scratch);
        // the file's language read only where the file declares a name that the code seeks
        unsigned int sought = 0u;
        while ((sought < branch.count) &&
               (EMBED_CALL(hints_name_find, SymbolsHintsCtx, .names = args->names, .count = args->count,
                           .name = scratch + declared[sought].name, .length = declared[sought].length) == args->count))
        {
            sought += 1u;
        }
        if (sought == branch.count)
        {
            continue;
        }
        EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = &branch,
                   .path_out = path);
        if (!EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = path,
                        .id_out = id) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = id, .other = args->language, .cap = CLI_POOL_BYTES}))
        {
            continue;
        }
        for (unsigned int each = sought; each < branch.count; each += 1u)
        {
            const unsigned int at =
                EMBED_CALL(hints_name_find, SymbolsHintsCtx, .names = args->names, .count = args->count,
                           .name = scratch + declared[each].name, .length = declared[each].length);
            HintsName *const named = (at < args->count) ? &args->names[at] : NULL;
            if ((named != NULL) && (named->declared < CLI_SYMBOLS_HEADS))
            {
                named->file[named->declared] = file;
                named->line[named->declared] = declared[each].line;
                named->declared += 1u;
            }
        }
    }
    g_platform_guard->buf_release(scratch, g_cli_code_owner);
}

// the name of the parameter at `param` of `head`, and its bytes in `length_out`
EMBED_INLINE const char *hints_parameter_name(const SymbolsHintsCtx *args)
{
    const unsigned long long label_size =
        cellul.len(&(CatenaFinitaCfg){.src = args->head->label, .cap = CLI_POOL_BYTES});
    const unsigned long long from = EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = args->head->label,
                                               .size = label_size, .col = args->head->named[args->param][0]);
    const unsigned long long to = EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = args->head->label,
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
        if ((one_length != other_length) || !EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = one,
                                                        .other_pointer = other, .size = one_length))
        {
            return 0;
        }
    }
    return 1;
}

// the head of each of the `count` names of `names`, read at each of its declarations into the heads `heads`. A name
// whose read heads all agree gets the first. A name with none read, or with two that differ, gets none
EMBED_INLINE void hints_heads(const SymbolsHintsCtx *args)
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

static int cli_symbols_hints_run(const CliSymbolsPathTextSizeContextCfg *args)
{
    CliLeafRead read;
    if (!EMBED_CALL(cli_symbols_path_internal.leaves_save, CliSymbolsPathCtx, .path = args->path, .state = "root",
                    .text = args->text, .size = args->size, .read = &read))
    {
        return 1;
    }
    // the calls on the lines counted, then their names taken into one cell at that count
    unsigned int calls = 0u;
    for (unsigned int leaf = 0u; (leaf < read.count) && (read.leaf[leaf].line <= args->to); leaf += 1u)
    {
        calls += (EMBED_CALL(hints_call_open, SymbolsHintsCtx, .read = &read, .leaf = leaf, .from = args->from,
                             .to = args->to) < read.count)
                     ? 1u
                     : 0u;
    }
    HintsName *const names =
        (calls != 0u) ? g_platform_guard->temporary_buf_alloc(calls * sizeof(HintsName), g_cli_code_owner) : NULL;
    unsigned int count = 0u;
    for (unsigned int leaf = 0u; (names != NULL) && (leaf < read.count) && (read.leaf[leaf].line <= args->to);
         leaf += 1u)
    {
        if (EMBED_CALL(hints_call_open, SymbolsHintsCtx, .read = &read, .leaf = leaf, .from = args->from,
                       .to = args->to) < read.count)
        {
            names[count] = (HintsName){.head = CLI_HINTS_NO_HEAD};
            names[count].name = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                           .read_read = &read, .leaf = leaf, .length_pointer = &names[count].length);
            count += 1u;
        }
    }
    // the names sorted once, and each name kept once
    EMBED_CALL(cli_sort, CliSortCfg, .base = names, .count = count, .size = sizeof(HintsName),
               .order = hints_name_order);
    unsigned int distinct = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((distinct == 0u) || (hints_name_order(&names[distinct - 1u], &names[at]) != 0))
        {
            names[distinct] = names[at];
            distinct += 1u;
        }
    }
    // the heads, one for each name and one more that the code reads each other declaration into
    CliSymbolHead *const heads =
        (distinct != 0u)
            ? g_platform_guard->temporary_buf_alloc((distinct + 1u) * sizeof(CliSymbolHead), g_cli_code_owner)
            : NULL;
    char root[CLI_PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = root, .src = g_cli_tree_root, .bytes = sizeof(root)});
    char language[CLI_NAME_MAX_LEN];
    language[0] = '\0';
    (void)EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = args->path,
                     .id_out = language);
    if (heads != NULL)
    {
        EMBED_CALL(hints_declarations, SymbolsHintsCtx, .names = names, .count = distinct, .language = language);
        EMBED_CALL(hints_heads, SymbolsHintsCtx, .names = names, .count = distinct, .heads = heads, .root = root);
    }
    for (unsigned int leaf = 0u; (heads != NULL) && (leaf < read.count) && (read.leaf[leaf].line <= args->to);
         leaf += 1u)
    {
        const unsigned int open = EMBED_CALL(hints_call_open, SymbolsHintsCtx, .read = &read, .leaf = leaf,
                                             .from = args->from, .to = args->to);
        unsigned long long length = 0ULL;
        const char *const name = (open < read.count)
                                     ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                  .read_read = &read, .leaf = leaf, .length_pointer = &length)
                                     : NULL;
        const unsigned int at = (name != NULL) ? EMBED_CALL(hints_name_find, SymbolsHintsCtx, .names = names,
                                                            .count = distinct, .name = name, .length = length)
                                               : distinct;
        if ((at < distinct) && (names[at].head != CLI_HINTS_NO_HEAD))
        {
            EMBED_CALL(hints_arguments, SymbolsHintsCtx, .read = &read, .open = open, .head = &heads[names[at].head],
                       .each = args->each_hinted, .context = args->context);
        }
    }
    g_platform_guard->buf_release(heads, g_cli_code_owner);
    g_platform_guard->buf_release(names, g_cli_code_owner);
    g_platform_guard->buf_release(read.leaf, g_cli_leaves_owner);
    return 1;
}

// One call of cli_symbols_hints as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const CliSymbolsPathTextSizeContextCfg *args;
    int result;
} CliTreeJobSymbolsHints;

// the job of cli_symbols_hints, run by the thread that holds the claim of the tree
static void cli_symbols_hints_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobSymbolsHints *const call = (CliTreeJobSymbolsHints *)context;
    call->result = cli_symbols_hints_run(call->args);
}

int cli_symbols_hints(const CliSymbolsPathTextSizeContextCfg *args)
{
    CliTreeJobSymbolsHints call = {args, 0};
    cli_tree_run(cli_symbols_hints_job, &call);
    return call.result;
}
