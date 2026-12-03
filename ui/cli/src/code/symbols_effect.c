// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_effect.c: the definition of a name in effect at a line of a branch, by a walk from the branch's first line to
// that line. It walks each include of a file of the tree, its own or a mount's, where it is, and each branch once. It
// reads each condition off its leaves. It puts in the walk's cells every define, undefine and declaration of the name
// that it meets in an active region. The roles that their grammar's tokens name tell the directives, a define's
// parameters and the file that an include names. Nothing here reads a language's text
#include "../builds/compile_db.h"
#include "../command_line/callback_cfg.h"
#include "../command_line/pool.h"
#include "../messages/messages.h"
#include "../text/json_tree.h"
#include "../text/sift.h"
#include "../text/text.h"
#include "symbols_internal.h"
#include "symbols_tree.h"

// One condition open: whether its region is active, whether the walk took one of its arms, and whether the region it
// opens in is active
typedef struct
{
    int active;
    int reserved;
    int outer;
} CliEffectCondition;
// One declaration that the leaves of a branch name, in a slice's walk. That is its line, the name it declares and its
// type, places among the walk's texts, and the name's length
typedef struct
{
    unsigned int line;
    unsigned int name;
    unsigned int length;
    unsigned int type;
} CliEffectDeclared;
// A branch that the walk is in: its leaves, and its open conditions and how many. Also the lines of the declarations of
// the name sought in it, and how many. For a slice's walk, each declaration of its leaves, as the code reads them, in a
// cell at their max, how many and the capacity. Also its place among the branches read whole
typedef struct
{
    CliLeafRead read;
    CliEffectCondition condition[CLI_EFFECT_DEPTH];
    unsigned int open;
    unsigned int needle[CLI_EFFECT_NEEDLE];
    unsigned int needles;
    CliEffectDeclared *declared;
    unsigned int declareds;
    unsigned int declared_capacity;
    unsigned int read_at;
} CliEffectBranch;
// A macro that the walk met: its name and its value's text, each a text and its length. Also its value's leaves, those
// of `read` from `first` to before `end`. Also whether it takes arguments like a call. If so, its parameters' names,
// each a text and its length, how many, and whether it takes the arguments past them. Also the branch that the walk met
// it in, a place among the walk's texts, its line, and whether it met it at an undefine. Also its directive among what
// a slice's walk met
typedef struct
{
    unsigned int seen;
    const char *name;
    unsigned long long name_length;
    const char *value;
    unsigned long long value_length;
    const CliLeafRead *read;
    unsigned int first;
    unsigned int end;
    int called;
    const char *param[CLI_DEFINE_PARAMS];
    unsigned long long param_length[CLI_DEFINE_PARAMS];
    unsigned int params;
    int rest;
    unsigned int path;
    unsigned int line;
    int undefined;
} CliEffectMet;
// the bytes of the walk's texts at the max scale
#define CLI_EFFECT_TEXT_CAPACITY (8ULL << 20u)

// A branch a slice's walk reads: the walk and the branch
typedef struct
{
    CliEffect *effect;
    CliEffectBranch *branch;
} CliEffectDeclaring;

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
    return mmgr_line_ok(&args->effect->text) ? at : CLI_JSON_NONE;
}

typedef struct
{
    CliEffect *effect;
    const CliEffectSeen *seen;
    const CliLeafRead *read;
    unsigned int leaf;
    const CliEffectMet *met;
    const CliEffect *effect_read;
    const char *whole;
    char *out;
    const char *path;
    const char *folder;
    unsigned long long folder_length;
    const char *named;
    unsigned long long length;
    int angled;
    unsigned int upto;
    unsigned int depth;
    CliEffectBranch *branch;
    unsigned int role;
    unsigned int from;
    unsigned int to;
    unsigned int path_u32;
    unsigned int read_at;
    unsigned int named_u32;
    unsigned int end;
    const unsigned char *bytes;
    unsigned long long size;
    int from_disk;
    unsigned int first;
    unsigned int *declared_at;
} SymbolsEffectCtx;
// what a slice's walk met, put in the walk's cell after what it met before. Returns its place among them. Else
// CLI_JSON_NONE where the walk is no slice's, or where the cells cannot meet it and refuse the walk
EMBED_INLINE unsigned int cli_effect_visit(const SymbolsEffectCtx *args)
{
    if (!args->effect->slicing)
    {
        return CLI_JSON_NONE;
    }
    if (args->effect->seens >= args->effect->seen_capacity)
    {
        args->effect->refused = 1;
        return CLI_JSON_NONE;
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
        if ((cellul.len(&(CatenaFinitaCfg){.src = named, .cap = CLI_POOL_BYTES}) == args->length) &&
            EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = named, .other_pointer = args->name,
                       .size = args->length))
        {
            return args->effect_read->macro[at - 1u].undefined ? CLI_JSON_NONE : (at - 1u);
        }
    }
    return CLI_JSON_NONE;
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
                                 : CLI_JSON_NONE;
    if (put == CLI_JSON_NONE)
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
            : CLI_JSON_NONE;
    const unsigned int valued =
        (named != CLI_JSON_NONE)
            ? EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                         .text = args->met->value, .length = args->met->value_length)
            : CLI_JSON_NONE;
    if (valued == CLI_JSON_NONE)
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

// the path `path` made whole into `out`, sized for CLI_PATH_MAX_LEN. Each `.` goes, and each `..` takes the folder
// before it away. Returns 0 where a `..` leaves the tree's top
EMBED_INLINE int cli_effect_path_init(const SymbolsEffectCtx *args)
{
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_PATH_MAX_LEN});
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    while (at < whole)
    {
        const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                  .text = args->path, .at = at, .size = whole, .set = "/");
        const unsigned long long size = end - at;
        if ((size == 2ULL) && (memor.cmp(&(MemoriaCfg){.src = args->path + at, .other = "..", .bytes = 2u}) == 0))
        {
            if (length == 0ULL)
            {
                return 0;
            }
            length = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->out,
                                .at = length, .set = "/");
            length -= (length > 0ULL) ? 1ULL : 0ULL;
        }
        else if ((size != 0ULL) && !((size == 1ULL) && (args->path[at] == '.')) &&
                 ((length + size + 2ULL) < CLI_PATH_MAX_LEN))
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
    char joined[CLI_PATH_MAX_LEN];
    VerbaLinea line = {joined, sizeof(joined), 0ULL, NULL, NULL, 0ULL};
    mmgr_line_put_n(&line, args->folder, args->folder_length);
    mmgr_line_put(&line, ((args->folder_length != 0ULL) && (args->folder[args->folder_length - 1u] != '/')) ? "/" : "");
    mmgr_line_put_n(&line, args->named, args->length);
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(cli_effect_path_init, SymbolsEffectCtx, .path = joined, .out = args->out) &&
           (EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = args->out) != CLI_BRANCHES_MAX);
}

// One call of cli_effect_tree_file as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsEffectCtx *args;
    int result;
} CliTreeJobEffectTreeFile;

// the job of cli_effect_tree_file, run by the thread that holds the claim of the tree
static void cli_effect_tree_file_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobEffectTreeFile *const call = (CliTreeJobEffectTreeFile *)context;
    call->result = cli_effect_tree_file_run(call->args);
}

EMBED_INLINE int cli_effect_tree_file(const SymbolsEffectCtx *args)
{
    CliTreeJobEffectTreeFile call = {args, 0};
    cli_tree_run(cli_effect_tree_file_job, &call);
    return call.result;
}

// the file of the tree that an include of `named`, `length` bytes, in the branch at `path` reaches, into `out`, sized
// for CLI_PATH_MAX_LEN. Each is a file that the tree holds, its own or a mount's. The code looks beside the branch
// where the include names it in quotes, then from the tree's top. Else it takes the first of the tree's files whose
// path ends with it. Returns 1, or 0 where none does
EMBED_INLINE int cli_effect_include_run(const SymbolsEffectCtx *args)
{
    const char *path = args->path;
    unsigned long long length = args->length;
    const char *const slash =
        EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}), .byte = '/');
    // the branch's folder runs to its last slash, at or past its start
    int found =
        !args->angled && EMBED_CALL(cli_effect_tree_file, SymbolsEffectCtx, .folder = path,
                                    .folder_length = (slash != NULL) ? (unsigned long long)(slash - path) : 0ULL,
                                    .named = args->named, .length = length, .out = args->out);
    found = found || EMBED_CALL(cli_effect_tree_file, SymbolsEffectCtx, .folder = "", .folder_length = 0ULL,
                                .named = args->named, .length = length, .out = args->out);
    unsigned int file = 0u;
    while (!found && (file < g_cli_branch_count))
    {
        CliTreeBranch read;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &read);
        const CliTreeBranch *const branch = &read;
        char stored_path[CLI_PATH_MAX_LEN] = {'\0'};
        if (branch->used)
        {
            EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = branch,
                       .path_out = stored_path);
        }
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = stored_path, .cap = CLI_POOL_BYTES});
        const int ends = (size > length) && (stored_path[size - length - 1u] == '/') &&
                         EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = stored_path + size - length,
                                    .other_pointer = args->named, .size = length);
        if (ends && (size < CLI_PATH_MAX_LEN))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->out, .src = stored_path, .bytes = (embed_word)size + 1u});
            found = 1;
        }
        file += 1u;
    }
    return found;
}

// One call of cli_effect_include as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsEffectCtx *args;
    int result;
} CliTreeJobEffectInclude;

// the job of cli_effect_include, run by the thread that holds the claim of the tree
static void cli_effect_include_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobEffectInclude *const call = (CliTreeJobEffectInclude *)context;
    call->result = cli_effect_include_run(call->args);
}

EMBED_INLINE int cli_effect_include(const SymbolsEffectCtx *args)
{
    CliTreeJobEffectInclude call = {args, 0};
    cli_tree_run(cli_effect_include_job, &call);
    return call.result;
}

// A branch that a sifted walk reads: its bytes and how many. Also the byte that each line starts at, with a last entry
// one past the end. Also how many lines, and for each line whether the read lexes it and whether it declares a name
// that the walk sifts for
typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned long long *start;
    unsigned int lines;
    unsigned char *taken;
    unsigned char *declares;
    unsigned char *named;
} CliEffectSifted;

// A sift's hits that the code takes: the branch, the needle's length, and whether the needle is the grammar's directive
// mark. Also the line from which the code takes no hits of a name, and the view's lines, whose hits the code always
// takes. Also the mark at the end of a directive's line that carries it on, and its length, 0 for none
typedef struct
{
    CliEffectSifted *sifted;
    unsigned long long length;
    int directive;
    unsigned int before;
    unsigned int view_from;
    unsigned int view_to;
    const char *continued;
    unsigned long long continued_length;
} CliEffectSiftHit;

// The declarations of a sifted read, passed on: where they go and its context. Also the line of the branch that each
// lexed line is, and how many. Also the walk, and the branch whose lines that declare a name that the walk sifts for
// get a mark
typedef struct
{
    CliDeclared each;
    void *context;
    const unsigned int *origin;
    unsigned int origins;
    const CliEffect *effect;
    CliEffectSifted *sifted;
} CliEffectSiftDeclaring;

typedef struct
{
    CliEffect *effect;
    const char *path;
    CliEffectSifted *sifted;
    const unsigned char *mask;
    CliLeafRead *read;
    CliDeclared each;
    void *context;
    unsigned long long at;
    unsigned int line;
    unsigned int upto;
    int starting;
    const char *name;
    unsigned long long length;
    const char *bytes;
    unsigned long long size;
} EffectSiftCtx;

// the line of the branch the byte `at` is on
EMBED_INLINE unsigned int effect_sift_line(const EffectSiftCtx *args)
{
    const CliEffectSifted *const sifted = args->sifted;
    unsigned int low = 0u;
    unsigned int high = sifted->lines;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (sifted->start[middle] <= args->at)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// whether the name `name`, `length` bytes, is one the walk sifts for
EMBED_INLINE int effect_sift_named(const EffectSiftCtx *args)
{
    for (unsigned int at = 0u; at < args->effect->sift_names; at += 1u)
    {
        if ((args->effect->sift_length[at] == args->length) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = args->effect->sift_name[at], .other = args->name, .bytes = (embed_word)args->length}) == 0))
        {
            return 1;
        }
    }
    return 0;
}

// one place where the sift found its needle. The grammar's directive mark marks its line, and each line that it carries
// on to, where a line ends with the grammar's mark for that. The lex of the lines decides by their roles which are
// directives. A name marks its line
static void effect_sift_hit(const CliEachAtCfg *args)
{
    CliEffectSiftHit *const hit = (CliEffectSiftHit *)args->context;
    CliEffectSifted *const sifted = hit->sifted;
    const unsigned long long at = args->at;
    const unsigned int line = EMBED_CALL(effect_sift_line, EffectSiftCtx, .sifted = sifted, .at = at);
    if (hit->directive)
    {
        for (unsigned int each = line; each < sifted->lines; each += 1u)
        {
            sifted->taken[each] = 1u;
            // the line's end before its newline, a carriage return passed over
            unsigned long long last = sifted->start[each + 1u] - 1ULL;
            last -= ((last > sifted->start[each]) && (sifted->text[last - 1ULL] == '\r')) ? 1ULL : 0ULL;
            const int carries = (hit->continued_length != 0ULL) &&
                                ((last - sifted->start[each]) >= hit->continued_length) &&
                                (memor.cmp(&(MemoriaCfg){.src = sifted->text + last - hit->continued_length,
                                                         .other = hit->continued,
                                                         .bytes = (embed_word)hit->continued_length}) == 0);
            if (!carries)
            {
                break;
            }
        }
        return;
    }
    // the lex of the line decides by its grammar's roles whether the hit is the name
    const int viewed = (line >= hit->view_from) && (line < hit->view_to);
    if ((line < hit->before) || viewed)
    {
        sifted->taken[line] = 1u;
        sifted->named[line] = 1u;
    }
}

// one declaration that a sifted read's lexed lines name, passed on at the branch's line it is on. That line gets a mark
// where it declares a name that the walk sifts for
static void effect_sift_declaring(const CliDeclaredCfg *args)
{
    const CliEffectSiftDeclaring *const declaring = (const CliEffectSiftDeclaring *)args->context;
    const unsigned int line = (args->line < declaring->origins) ? declaring->origin[args->line] : args->line;
    if ((declaring->sifted != NULL) && (declaring->sifted->declares != NULL) && (line < declaring->sifted->lines) &&
        EMBED_CALL(effect_sift_named, EffectSiftCtx, .effect = (CliEffect *)declaring->effect, .name = args->name,
                   .length = args->length))
    {
        declaring->sifted->declares[line] = 1u;
    }
    if (declaring->each != NULL)
    {
        EMBED_CALL(declaring->each, CliDeclaredCfg, .context = declaring->context, .name = args->name,
                   .length = args->length, .type = args->type, .line = line);
    }
}

// the lines of the branch that `mask` marks, lexed alone and joined in one copy, into `read`. Each leaf's bytes and
// line are those of the branch it is in, and the code passes each declaration to `each` at its line. With
// `sifted->declares` set, each line that declares a name that the walk sifts for gets a mark. Returns 1, or 0 where the
// cells or the grammar refused them
EMBED_INLINE int effect_sift_lex(const EffectSiftCtx *args)
{
    const CliEffectSifted *const sifted = args->sifted;
    unsigned int count = 0u;
    unsigned long long bytes = 1ULL;
    for (unsigned int line = 0u; line < sifted->lines; line += 1u)
    {
        if (args->mask[line] != 0u)
        {
            count += 1u;
            bytes += sifted->start[line + 1u] - sifted->start[line];
        }
    }
    *args->read = (CliLeafRead){sifted->text, NULL, 0u, 0u, sifted->lines, NULL, 0, NULL, NULL, 0};
    args->read->size = sifted->size;
    if (count == 0u)
    {
        return 1;
    }
    char *const joined = g_platform_guard->temporary_buf_alloc(bytes, g_cli_code_owner);
    unsigned int *const origin =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(unsigned int), g_cli_code_owner);
    unsigned long long *const joined_at =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(unsigned long long), g_cli_code_owner);
    int leaved = (joined != NULL) && (origin != NULL) && (joined_at != NULL);
    unsigned long long used = 0ULL;
    unsigned int placed = 0u;
    for (unsigned int line = 0u; leaved && (line < sifted->lines); line += 1u)
    {
        if (args->mask[line] == 0u)
        {
            continue;
        }
        // the line's bytes to before its newline, and a newline after them
        const unsigned long long from = sifted->start[line];
        const unsigned long long to = sifted->start[line + 1u] - 1ULL;
        origin[placed] = line;
        joined_at[placed] = used;
        memor.cpy(&(MemoriaCfg){.dst = joined + used, .src = sifted->text + from, .bytes = (embed_word)(to - from)});
        used += to - from;
        joined[used] = '\n';
        used += 1ULL;
        placed += 1u;
    }
    CliEffectSiftDeclaring declaring = {args->each, args->context, origin,
                                        placed,     args->effect,  (CliEffectSifted *)sifted};
    leaved = leaved && EMBED_CALL(cli_symbols_path_internal.leaves_declare, CliSymbolsPathCtx, .path = args->path,
                                  .state = "root", .text = joined, .size = used, .read = args->read,
                                  .each = effect_sift_declaring, .context = &declaring);
    // each leaf moved to the bytes and the line of the branch its lexed line came from
    for (unsigned int at = 0u; leaved && (at < args->read->count); at += 1u)
    {
        CliLeaf *const leaf = &args->read->leaf[at];
        const unsigned int lexed = (leaf->line < placed) ? leaf->line : (placed - 1u);
        const unsigned long long base = sifted->start[origin[lexed]];
        leaf->from = base + (leaf->from - joined_at[lexed]);
        leaf->to = base + (leaf->to - joined_at[lexed]);
        leaf->line = origin[lexed];
    }
    args->read->text = sifted->text;
    args->read->size = sifted->size;
    args->read->lines = sifted->lines;
    args->read->first = NULL;
    g_platform_guard->persistent_buf_release(joined_at, g_cli_code_owner);
    g_platform_guard->persistent_buf_release(origin, g_cli_code_owner);
    g_platform_guard->persistent_buf_release(joined, g_cli_code_owner);
    return leaved;
}

// the last line of the statement whose name the line `line` declares: the line it ends on at the depth it starts at. A
// body after its head goes to the bracket that closes it. The code lexes a window of lines at a time, and the window
// doubles while the statement runs past it, CLI_EFFECT_STATEMENT_LINES lines at max
EMBED_INLINE unsigned int effect_sift_statement_end(const EffectSiftCtx *args)
{
    CliEffectSifted *const sifted = args->sifted;
    unsigned char *const window = g_platform_guard->temporary_buf_alloc(sifted->lines, g_cli_code_owner);
    if (window == NULL)
    {
        return args->line;
    }
    unsigned int end = args->line;
    for (unsigned int span = 64u; span <= CLI_EFFECT_STATEMENT_LINES; span *= 2u)
    {
        const unsigned int last = ((sifted->lines - args->line) < span) ? sifted->lines : (args->line + span);
        mmgr_zero_buf(window, sifted->lines);
        memor.set(&(MemoriaCfg){.dst = window + args->line, .val = 1, .bytes = (embed_word)(last - args->line)});
        CliLeafRead read;
        unsigned char *const declares = sifted->declares;
        sifted->declares = NULL;
        const int lexed = EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = args->effect, .path = args->path,
                                     .sifted = sifted, .mask = window, .read = &read, .each = NULL, .context = NULL);
        sifted->declares = declares;
        unsigned int depth = 0u;
        int body = 0;
        int ended = 0;
        for (unsigned int leaf = 0u; lexed && !ended && (leaf < read.count); leaf += 1u)
        {
            const CliLeaf *const one = &read.leaf[leaf];
            if ((one->is & (CLI_LEAF_STRING | CLI_LEAF_COMMENT)) != 0u)
            {
                continue;
            }
            if ((depth == 0u) && ((one->is & CLI_LEAF_DIRECTIVE) != 0u) && (one->line != args->line))
            {
                end = (one->line > args->line) ? (one->line - 1u) : args->line;
                ended = 1;
                continue;
            }
            body |=
                (depth == 0u) && ((one->is & (CLI_LEAF_REGION | CLI_LEAF_OPEN)) == (CLI_LEAF_REGION | CLI_LEAF_OPEN));
            const int opens = (one->is & CLI_LEAF_OPEN) != 0u;
            const int closes = (one->is & CLI_LEAF_CLOSE) != 0u;
            depth += opens ? 1u : 0u;
            depth -= (closes && (depth > 0u)) ? 1u : 0u;
            if ((depth == 0u) && ((body && closes) || (!body && ((one->is & CLI_LEAF_STATEMENT) != 0u))))
            {
                end = one->line;
                ended = 1;
            }
        }
        g_platform_guard->persistent_buf_release(read.leaf, g_cli_leaves_owner);
        if (ended || (last == sifted->lines))
        {
            end = ended ? end : (last - 1u);
            break;
        }
    }
    g_platform_guard->persistent_buf_release(window, g_cli_code_owner);
    return end;
}

// the branch, `size` bytes of `text`, indexed into `sifted`: each line's first byte, one past the end after the last,
// and every line without a mark. Each is in a cell of its own, which effect_sift_index_free gives back. Returns 1, or 0
// where the cells cannot meet them
EMBED_INLINE int effect_sift_index(const EffectSiftCtx *args)
{
    CliEffectSifted *const sifted = args->sifted;
    const char *const text = args->bytes;
    const unsigned long long size = args->size;
    unsigned int lines = 1u;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        const char *const newline =
            memor.chr(&(MemoriaCfg){.src = text + at, .val = '\n', .bytes = (embed_word)(size - at)});
        if (newline == NULL)
        {
            break;
        }
        lines += 1u;
        // the newline is at or past `at`, inside the text
        at = (unsigned long long)(newline - text);
    }
    *sifted = (CliEffectSifted){text, size, NULL, lines, NULL, NULL, NULL};
    sifted->start = g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)lines + 1ULL) * sizeof(unsigned long long), g_cli_code_owner);
    sifted->taken = g_platform_guard->temporary_buf_alloc(lines, g_cli_code_owner);
    sifted->declares = g_platform_guard->temporary_buf_alloc(lines, g_cli_code_owner);
    sifted->named = g_platform_guard->temporary_buf_alloc(lines, g_cli_code_owner);
    if ((sifted->start == NULL) || (sifted->taken == NULL) || (sifted->declares == NULL) || (sifted->named == NULL))
    {
        return 0;
    }
    mmgr_zero_buf(sifted->taken, lines);
    mmgr_zero_buf(sifted->declares, lines);
    mmgr_zero_buf(sifted->named, lines);
    unsigned int line = 0u;
    sifted->start[0] = 0ULL;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        if (text[at] == '\n')
        {
            line += 1u;
            sifted->start[line] = at + 1ULL;
        }
    }
    // the line after the last starts one past the end, as though a newline ended the text
    sifted->start[lines] = size + 1ULL;
    return 1;
}

// the cells of the index `sifted` given back
EMBED_INLINE void effect_sift_index_free(const EffectSiftCtx *args)
{
    g_platform_guard->persistent_buf_release(args->sifted->named, g_cli_code_owner);
    g_platform_guard->persistent_buf_release(args->sifted->declares, g_cli_code_owner);
    g_platform_guard->persistent_buf_release(args->sifted->taken, g_cli_code_owner);
    g_platform_guard->persistent_buf_release(args->sifted->start, g_cli_code_owner);
}

// the branch at `path`, `size` bytes of `text`, read as a sifted walk reads it into `read`. The sift finds each mark of
// the grammar that opens a directive, and each place where a name that the walk sifts for is whole. The code lexes only
// those lines, and the view's lines where the walk starts from this branch. There it takes a name's hits only above
// `upto`. The code reads each line that declares a name that the walk sifts for on to the statement's end. Every
// declaration that the lines name goes to `each` at its line: 1, or 0 where the cells or the grammar refused it
EMBED_INLINE int effect_sift_read(const EffectSiftCtx *args)
{
    CliEffect *const effect = args->effect;
    const char *const text = args->bytes;
    const unsigned long long size = args->size;
    // the read holds no leaves until a lex fills it, so a read the cells refuse gives back nothing
    *args->read = (CliLeafRead){text, NULL, 0u, 0u, 0u, NULL, 0, NULL, NULL, 0};
    args->read->size = size;
    CliEffectSifted sifted;
    int leaved = EMBED_CALL(effect_sift_index, EffectSiftCtx, .sifted = &sifted, .bytes = text, .size = size);
    const unsigned int lines = sifted.lines;
    unsigned char *const taken = sifted.taken;
    unsigned char *const declares = sifted.declares;
    // the directives by the marks of the branch's grammar, then the view's lines where the walk starts here, then each
    // name that it sifts for. The sift finds no directive where the grammar names no mark
    CliLanguageGrammar grammar = {0};
    (void)cli_symbols_grammar_read(&(CliSymbolsGrammarReadCtx){.path = args->path, .grammar_out = &grammar});
    const char *const mark = grammar.directive_mark;
    const char *const continued = grammar.directive_continued;
    const unsigned long long mark_length = cellul.len(&(CatenaFinitaCfg){.src = mark, .cap = CLI_LANGUAGE_MARK_MAX});
    CliEffectSiftHit hit = {&sifted,   mark_length,
                            1,         0u,
                            0u,        0u,
                            continued, cellul.len(&(CatenaFinitaCfg){.src = continued, .cap = CLI_LANGUAGE_MARK_MAX})};
    if (leaved && (mark_length != 0ULL))
    {
        (void)EMBED_CALL(cli_sift_length.find_all, CliSiftLengthCfg, .text = (const unsigned char *)text,
                         .length = size, .needle = (const unsigned char *)mark, .needle_length = mark_length, .fold = 0,
                         .found = effect_sift_hit, .context = &hit);
    }
    const unsigned int view_from = args->starting ? effect->view_from : 0u;
    const unsigned int view_to = args->starting ? ((effect->view_to < lines) ? effect->view_to : lines) : 0u;
    if (leaved && (view_from < view_to))
    {
        memor.set(&(MemoriaCfg){.dst = taken + view_from, .val = 1u, .bytes = view_to - view_from});
    }
    hit = (CliEffectSiftHit){&sifted, 0ULL, 0, args->starting ? args->upto : lines, view_from, view_to, NULL, 0ULL};
    for (unsigned int name = 0u; leaved && (name < effect->sift_names); name += 1u)
    {
        hit.length = effect->sift_length[name];
        (void)EMBED_CALL(cli_sift_length.find_all, CliSiftLengthCfg, .text = (const unsigned char *)text,
                         .length = size, .needle = (const unsigned char *)effect->sift_name[name],
                         .needle_length = effect->sift_length[name], .fold = 0, .found = effect_sift_hit,
                         .context = &hit);
    }
    // the code lexes the lines that a name is on once, to learn which declare it, and reads each of those to its
    // statement's end
    CliLeafRead found;
    leaved =
        leaved && EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = effect, .path = args->path, .sifted = &sifted,
                             .mask = sifted.named, .read = &found, .each = NULL, .context = NULL);
    if (leaved)
    {
        g_platform_guard->persistent_buf_release(found.leaf, g_cli_leaves_owner);
    }
    unsigned int reached = 0u;
    for (unsigned int line = 0u; leaved && (line < lines); line += 1u)
    {
        if ((declares[line] == 0u) || (line < reached))
        {
            continue;
        }
        const unsigned int end = EMBED_CALL(effect_sift_statement_end, EffectSiftCtx, .effect = effect,
                                            .path = args->path, .sifted = &sifted, .line = line);
        memor.set(&(MemoriaCfg){.dst = taken + line, .val = 1u, .bytes = (end >= line) ? ((end - line) + 1u) : 0u});
        reached = end + 1u;
    }
    sifted.declares = NULL;
    leaved =
        leaved && EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = effect, .path = args->path, .sifted = &sifted,
                             .mask = taken, .read = args->read, .each = args->each, .context = args->context);
    sifted.declares = declares;
    EMBED_CALL(effect_sift_index_free, EffectSiftCtx, .sifted = &sifted);
    return leaved;
}

// the names that the view's lines of the branch that the walk starts from hold, put among those that the walk sifts
// for. That is each leaf that its grammar names a name or a type, but not one that declares, and not a string's or a
// comment's. The code lexes the lines alone and lets them go
EMBED_INLINE void effect_sift_view_names(const EffectSiftCtx *args)
{
    CliEffect *const effect = args->effect;
    CliEffectSifted sifted;
    if (!EMBED_CALL(effect_sift_index, EffectSiftCtx, .sifted = &sifted, .bytes = effect->start_text,
                    .size = effect->start_size))
    {
        EMBED_CALL(effect_sift_index_free, EffectSiftCtx, .sifted = &sifted);
        effect->refused = 1;
        return;
    }
    const unsigned int to = (effect->view_to < sifted.lines) ? effect->view_to : sifted.lines;
    memor.set(&(MemoriaCfg){.dst = sifted.taken + effect->view_from,
                            .val = 1u,
                            .bytes = (to > effect->view_from) ? (to - effect->view_from) : 0u});
    unsigned char *const declares = sifted.declares;
    sifted.declares = NULL;
    CliLeafRead read;
    const int lexed = EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = effect, .path = args->path,
                                 .sifted = &sifted, .mask = sifted.taken, .read = &read, .each = NULL, .context = NULL);
    sifted.declares = declares;
    const unsigned long long named = CLI_LEAF_NAME | CLI_LEAF_TYPE;
    const unsigned long long passed = CLI_LEAF_DECLARES | CLI_LEAF_STRING | CLI_LEAF_COMMENT;
    for (unsigned int leaf = 0u; lexed && (leaf < read.count); leaf += 1u)
    {
        const CliLeaf *const one = &read.leaf[leaf];
        if (((one->is & named) == 0u) || ((one->is & passed) != 0u))
        {
            continue;
        }
        const char *const text = effect->start_text + one->from;
        const unsigned long long length = one->to - one->from;
        if (EMBED_CALL(effect_sift_named, EffectSiftCtx, .effect = effect, .name = text, .length = length))
        {
            continue;
        }
        if (effect->sift_names >= effect->sift_capacity)
        {
            break;
        }
        effect->sift_name[effect->sift_names] = text;
        effect->sift_length[effect->sift_names] = length;
        effect->sift_names += 1u;
    }
    g_platform_guard->persistent_buf_release(read.leaf, g_cli_leaves_owner);
    EMBED_CALL(effect_sift_index_free, EffectSiftCtx, .sifted = &sifted);
}

static void cli_effect_walk(const SymbolsEffectCtx *args);

// whether the walk walked the branch at `path` already. Where it did not, the code puts it among those walked
EMBED_INLINE int cli_effect_on_walk(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    for (unsigned int at = 0u; at < effect->walks; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx,
                                                           .effect_read = effect, .at_value = effect->walked[at]),
                                         .other = args->path,
                                         .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    const unsigned int put =
        (effect->walks < effect->walk_capacity)
            ? EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                         .text = args->path,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}))
            : CLI_JSON_NONE;
    if (put == CLI_JSON_NONE)
    {
        effect->refused = 1;
        return 1;
    }
    effect->walked[effect->walks] = put;
    effect->walks += 1u;
    return 0;
}

// the lines of the declarations of the name sought that the tree holds in the branch at `path`, in the order of their
// lines. A walk that notes the name's leaves reads them off the branch's own leaves when it reads them
EMBED_INLINE void cli_effect_find_run(const SymbolsEffectCtx *args)
{
    const char *path = args->path;
    CliEffectBranch *branch = args->branch;
    branch->needles = 0u;
    branch->declared = args->effect->slicing
                           ? g_platform_guard->temporary_buf_alloc(CLI_EFFECT_DECLARED_MAX * sizeof(CliEffectDeclared),
                                                                   g_cli_code_owner)
                           : NULL;
    branch->declareds = 0u;
    branch->declared_capacity = (branch->declared != NULL) ? CLI_EFFECT_DECLARED_MAX : 0u;
    if (args->effect->noted != NULL)
    {
        return;
    }
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = path);
    CliTreeBranch read = {0};
    if (file != CLI_BRANCHES_MAX)
    {
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &read);
    }
    const CliTreeBranch *const stored = (file != CLI_BRANCHES_MAX) ? &read : NULL;
    char *const scratch = (stored != NULL) ? cli_branch_copy_alloc() : NULL;
    if (scratch != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = stored->cell, .dst = scratch, .bytes = stored->bytes});
    }
    const unsigned int count = (scratch != NULL) ? stored->count : 0u;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        const CliDeclaration *const symbol = &EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_declarations,
                                                         CliSymbolsTreeBranchScratchCfg, .scratch_read = scratch)[each];
        if ((symbol->length == args->effect->length) && (branch->needles < CLI_EFFECT_NEEDLE) &&
            EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = scratch + symbol->name,
                       .other_pointer = args->effect->name, .size = args->effect->length))
        {
            branch->needle[branch->needles] = symbol->line;
            branch->needles += 1u;
        }
    }
    g_platform_guard->persistent_buf_release(scratch, g_cli_code_owner);
}

// One call of cli_effect_find as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsEffectCtx *args;
} CliTreeJobEffectFind;

// the job of cli_effect_find, run by the thread that holds the claim of the tree
static void cli_effect_find_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobEffectFind *const call = (CliTreeJobEffectFind *)context;
    cli_effect_find_run(call->args);
}

EMBED_INLINE void cli_effect_find(const SymbolsEffectCtx *args)
{
    CliTreeJobEffectFind call = {args};
    cli_tree_run(cli_effect_find_job, &call);
}

// a declaration that the leaves of a branch name, when a slice's walk or a walk that notes reads the leaves. A branch's
// own text, the editor's or one that the tree did not read yet, declares what its leaves name. For a walk that notes,
// its line goes among those of the name sought. For a slice's walk, it goes after those before it
static void cli_effect_declaring(const CliDeclaredCfg *args)
{
    unsigned long long length = args->length;
    CliEffectDeclaring *const declaring = (CliEffectDeclaring *)args->context;
    CliEffect *const effect = declaring->effect;
    CliEffectBranch *const branch = declaring->branch;
    if ((effect->length != 0ULL) && (length == effect->length) && (branch->needles < CLI_EFFECT_NEEDLE) &&
        EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = args->name, .other_pointer = effect->name,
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
    const unsigned int typed = EMBED_CALL(
        cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect, .text = args->type,
        .length = cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = CLI_POOL_BYTES}));
    if ((named != CLI_JSON_NONE) && (typed != CLI_JSON_NONE))
    {
        // a name a grammar's token covers is below 2^32 bytes
        branch->declared[branch->declareds] = (CliEffectDeclared){args->line, named, (unsigned int)length, typed};
        branch->declareds += 1u;
    }
}

// the leaf after the last of the directive whose role is the leaf `role`. That is the end of its line, and of each next
// line while the line before it ends with a leaf that its grammar names `continued`
EMBED_INLINE unsigned int cli_effect_directive_end(const SymbolsEffectCtx *args)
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
EMBED_INLINE unsigned int cli_effect_next(const SymbolsEffectCtx *args)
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
        (unsigned long long)((args->to - args->from) + 1u) * sizeof(CliEffectToken), g_cli_code_owner);
    if (token == NULL)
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
    g_platform_guard->persistent_buf_release(token, g_cli_code_owner);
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
EMBED_INLINE void cli_effect_define(const SymbolsEffectCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int path = args->path_u32;
    unsigned int end = args->end;
    const CliEffectSeen seen = {
        CLI_SEEN_MACRO, args->read_at, read->leaf[args->role].line, args->from, end, CLI_JSON_NONE, 0u, CLI_JSON_NONE};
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
EMBED_INLINE void cli_effect_condition_open(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    CliEffectBranch *const branch = args->branch;
    const unsigned long long is = branch->read.leaf[args->role].is;
    const int active = (branch->open == 0u) || branch->condition[branch->open - 1u].active;
    const int defined = (args->length != 0ULL) &&
                        (EMBED_CALL(cli_symbols_name_internal.effect_macro, CliSymbolsNameCtx, .effect_read = effect,
                                    .name = args->named, .length = args->length) != CLI_JSON_NONE);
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
EMBED_INLINE int cli_effect_condition_turn(const SymbolsEffectCtx *args)
{
    CliEffectBranch *const branch = args->branch;
    const unsigned long long is = branch->read.leaf[args->role].is;
    CliEffectCondition *const open = (branch->open > 0u) ? &branch->condition[branch->open - 1u] : NULL;
    if (((is & CLI_LEAF_ELIF) != 0u) && (open != NULL))
    {
        const int holds =
            !open->reserved && (EMBED_CALL(cli_effect_judged, SymbolsEffectCtx, .effect = args->effect,
                                           .read = &branch->read, .from = args->role + 1u, .to = args->end) != 0LL);
        open->active = open->outer && holds;
        open->reserved |= holds;
        return 1;
    }
    if (((is & CLI_LEAF_ELSE) != 0u) && (open != NULL))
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

// the include whose role is the leaf `role`, with its first leaf after that at `named_u32`. The walk walks the file of
// the tree that it reaches. Else, for a slice's walk, the walk meets it as an include of no file of the tree. Its file
// is the leaf that its grammar names the included file. The code looks for it beside the branch where the grammar names
// it so
EMBED_INLINE void cli_effect_directive_include(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *const read = &args->branch->read;
    unsigned int included = args->named_u32;
    while ((included < args->end) && ((read->leaf[included].is & CLI_LEAF_INCLUDED) == 0u))
    {
        included += 1u;
    }
    if (((read->leaf[args->role].is & CLI_LEAF_INCLUDE) == 0u) || (included >= args->end) ||
        (args->depth >= CLI_EFFECT_DEPTH))
    {
        return;
    }
    unsigned long long size = 0ULL;
    const char *const file = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                        .read_read = read, .leaf = included, .length_pointer = &size);
    const int angled = (read->leaf[included].is & CLI_LEAF_ADJACENT) == 0u;
    char reached[CLI_PATH_MAX_LEN];
    // a sifted walk reads no header: each include goes to the server as its line, and the server reads the file
    if (!effect->sifting && EMBED_CALL(cli_effect_include, SymbolsEffectCtx, .effect_read = effect,
                                       .path = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx,
                                                          .effect_read = effect, .at_value = args->path_u32),
                                       .named = file, .length = size, .angled = angled, .out = reached))
    {
        EMBED_CALL(cli_effect_walk, SymbolsEffectCtx, .effect = effect, .path = reached, .upto = CLI_EFFECT_INPUT,
                   .depth = args->depth + 1u);
        return;
    }
    const CliEffectSeen seen = {
        CLI_SEEN_INCLUDE, args->branch->read_at, read->leaf[args->role].line, args->from, args->end, CLI_JSON_NONE, 0u,
        CLI_JSON_NONE};
    (void)EMBED_CALL(cli_effect_visit, SymbolsEffectCtx, .effect = effect, .seen = &seen);
}

// the directive whose role is the leaf `role`, with its leaves from its line's first, `from`, to before `end`, in the
// branch at `path`, a place among the texts. The walk opens, turns and closes its conditions. In an active region it
// meets its defines and undefines, and walks its includes of the tree's files. For a slice's walk, it also meets an
// include of no file of the tree
static void cli_effect_directive(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *const read = &args->branch->read;
    const unsigned long long is = read->leaf[args->role].is;
    const int active = (args->branch->open == 0u) || args->branch->condition[args->branch->open - 1u].active;
    const unsigned int named =
        EMBED_CALL(cli_effect_next, SymbolsEffectCtx, .read = read, .from = args->role + 1u, .to = args->end);
    unsigned long long length = 0ULL;
    const char *const name = (named < args->end)
                                 ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                              .read_read = read, .leaf = named, .length_pointer = &length)
                                 : "";
    if ((is & (CLI_LEAF_IF | CLI_LEAF_IFDEF | CLI_LEAF_IFNDEF)) != 0u)
    {
        EMBED_CALL(cli_effect_condition_open, SymbolsEffectCtx, .effect = effect, .branch = args->branch,
                   .role = args->role, .end = args->end, .named = name, .length = length);
        return;
    }
    if (EMBED_CALL(cli_effect_condition_turn, SymbolsEffectCtx, .effect = effect, .branch = args->branch,
                   .role = args->role, .end = args->end) ||
        !active || (named >= args->end))
    {
        return;
    }
    if ((is & (CLI_LEAF_DEFINE | CLI_LEAF_UNDEF)) != 0u)
    {
        EMBED_CALL(cli_effect_define, SymbolsEffectCtx, .effect = effect, .read = read, .path_u32 = args->path_u32,
                   .read_at = args->branch->read_at, .role = args->role, .from = args->from, .named_u32 = named,
                   .end = args->end);
        return;
    }
    EMBED_CALL(cli_effect_directive_include, SymbolsEffectCtx, .effect = effect, .branch = args->branch,
               .path_u32 = args->path_u32, .role = args->role, .from = args->from, .named_u32 = named, .end = args->end,
               .depth = args->depth);
}

// a branch that a slice's walk read whole, its bytes and its leaves, put in the walk's cell after those read before.
// Returns its place among them, or CLI_JSON_NONE, with the walk refused, where the cells cannot meet it
EMBED_INLINE unsigned int cli_effect_branch_read_append(const SymbolsEffectCtx *args)
{
    if (args->effect->branches_read >= args->effect->branch_read_capacity)
    {
        args->effect->refused = 1;
        return CLI_JSON_NONE;
    }
    args->effect->branch_read[args->effect->branches_read] =
        (CliEffectBranchRead){args->path_u32, args->bytes, args->size, args->from_disk, *args->read};
    args->effect->branches_read += 1u;
    return args->effect->branches_read - 1u;
}

// each leaf from `first` to before `end` of the branch that the walk starts from that names the name sought, neither a
// comment's nor a string's. The code passes it on with the definition of the name in effect there, as a usage knows it.
// That is the define in effect, else the first declaration of it that the walk met, else none
EMBED_INLINE void cli_effect_noted_line(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *read = args->read;
    for (unsigned int leaf = args->first; (effect->noted != NULL) && (effect->length != 0ULL) && (leaf < args->end);
         leaf += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                            .read_read = read, .leaf = leaf, .length_pointer = &length);
        if (((read->leaf[leaf].is & CLI_LEAF_NAME) == 0u) ||
            ((read->leaf[leaf].is & (CLI_LEAF_COMMENT | CLI_LEAF_STRING)) != 0u) || (length != effect->length) ||
            !EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = text, .other_pointer = effect->name,
                        .size = length))
        {
            continue;
        }
        const unsigned int macro = EMBED_CALL(cli_symbols_name_internal.effect_macro, CliSymbolsNameCtx,
                                              .effect_read = effect, .name = effect->name, .length = effect->length);
        const char *defined;
        if (macro != CLI_JSON_NONE)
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
            defined = NULL;
        }
        const unsigned int line = (macro != CLI_JSON_NONE) ? effect->macro[macro].line : effect->first_line;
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
    effect->found = output != CLI_JSON_NONE;
    effect->first_path = effect->first_found ? effect->first_path : args->path_u32;
    effect->first_line = effect->first_found ? effect->first_line : line;
    effect->first_found = 1;
}

// the line of the branch's leaf `from`, which is no directive's, read. In an active region, the walk meets each
// declaration on it. Whatever the region, `declared_at` moves past them. The code puts the line among the walk's texts
// for each needle that names it
EMBED_INLINE void cli_effect_line_met(const SymbolsEffectCtx *args)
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

// the leaves of the branch, read in order to before line `upto`. A directive's line counts as one, and the code reads
// every other line. It passes each line first to where its lines go, and the walk ends there where that refuses it
EMBED_INLINE void cli_effect_leaves_walk(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    CliEffectBranch *const branch = args->branch;
    const CliLeafRead *const read = &branch->read;
    unsigned int leaf = 0u;
    unsigned int declared = 0u;
    while ((leaf < read->count) && (read->leaf[leaf].line < args->upto) && !effect->refused)
    {
        const unsigned int line = read->leaf[leaf].line;
        const unsigned int line_first = leaf;
        const int active_here = (branch->open == 0u) || branch->condition[branch->open - 1u].active;
        if ((args->depth == 0u) && (effect->reached != NULL) &&
            !EMBED_CALL(effect->reached, CliEffectReachedCfg, .context = effect->reached_context, .read = read,
                        .leaf = leaf, .active = active_here))
        {
            break;
        }
        unsigned int role = leaf;
        while ((role < read->count) && (read->leaf[role].line == line) &&
               ((read->leaf[role].is & CLI_LEAF_DIRECTIVE) == 0u) &&
               ((read->leaf[role].is & (CLI_LEAF_BLANK | CLI_LEAF_KEYWORD)) != 0u))
        {
            role += 1u;
        }
        // a declaration on a line the walk passed over, or on a directive's, is none the walk meets
        while ((declared < branch->declareds) && (branch->declared[declared].line < line))
        {
            declared += 1u;
        }
        if ((role < read->count) && (read->leaf[role].line == line) &&
            ((read->leaf[role].is & CLI_LEAF_DIRECTIVE) != 0u))
        {
            leaf = EMBED_CALL(cli_effect_directive_end, SymbolsEffectCtx, .read = read, .role = role);
            EMBED_CALL(cli_effect_directive, SymbolsEffectCtx, .effect = effect, .branch = branch,
                       .path_u32 = args->path_u32, .role = role, .from = line_first, .end = leaf, .depth = args->depth);
        }
        else
        {
            EMBED_CALL(cli_effect_line_met, SymbolsEffectCtx, .effect = effect, .branch = branch, .read = read,
                       .from = leaf, .bytes = args->bytes, .path_u32 = args->path_u32, .declared_at = &declared);
            while ((leaf < read->count) && (read->leaf[leaf].line == line))
            {
                leaf += 1u;
            }
        }
        if ((args->depth == 0u) && active_here)
        {
            EMBED_CALL(cli_effect_noted_line, SymbolsEffectCtx, .effect = effect, .read = read, .first = line_first,
                       .end = leaf);
        }
    }
}

// the branch at `path`, walked from its first line to before line `upto`, CLI_EFFECT_INPUT for all of it. The walk
// takes it once, with its includes `depth` deep. For a slice's walk, its bytes and leaves stay in the walk's cell until
// the code gives the walk back. The walk also meets each declaration that its leaves name on a line of an active region
//
// For a walk that notes, the code passes on each leaf of the name in the branch it starts from when it passes its line.
// The code passes each line of that branch to where its lines go before the walk reads it. The walk ends there where
// that refuses it
static void cli_effect_walk(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const char *path = args->path;
    if (effect->refused || EMBED_CALL(cli_effect_on_walk, SymbolsEffectCtx, .effect = effect, .path = path))
    {
        return;
    }
    const unsigned int path_at = effect->walked[effect->walks - 1u];
    CliEffectBranch *const branch = g_platform_guard->temporary_buf_alloc(sizeof(CliEffectBranch), g_cli_code_owner);
    char full[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = effect->root, .relative = path, .joined = full);
    // the branch the walk starts from is the editor's text where the caller gives one, else every branch is the disk's
    const int from_disk = (effect->start_text == NULL) ||
                          !cellul.eq(&(CatenaFinitaCfg){.src = path, .other = effect->start, .cap = CLI_POOL_BYTES});
    unsigned long long size = from_disk ? 0ULL : effect->start_size;
    const unsigned char *bytes;
    if (branch == NULL)
    {
        bytes = NULL;
    }
    else if (from_disk)
    {
        bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = full, .size_pointer = &size,
                           .owner = g_cli_code_owner);
    }
    else
    {
        bytes = (const unsigned char *)effect->start_text;
    }
    if (bytes == NULL)
    {
        effect->refused |= branch == NULL;
        g_platform_guard->persistent_buf_release(branch, g_cli_code_owner);
        return;
    }
    branch->open = 0u;
    branch->read_at = CLI_JSON_NONE;
    EMBED_CALL(cli_effect_find, SymbolsEffectCtx, .effect = effect, .path = path, .branch = branch);
    const char *const text = (const char *)bytes;
    CliEffectDeclaring declaring = {effect, branch};
    const int declares = effect->slicing || (effect->noted != NULL);
    // a sifted walk lexes only the lines the sift finds; every other walk lexes the branch whole
    const int leaved =
        effect->sifting
            ? EMBED_CALL(effect_sift_read, EffectSiftCtx, .effect = effect, .path = path, .bytes = text, .size = size,
                         .read = &branch->read, .each = declares ? cli_effect_declaring : NULL,
                         .context = declares ? &declaring : NULL, .starting = !from_disk, .upto = args->upto)
            : EMBED_CALL(cli_symbols_path_internal.leaves_declare, CliSymbolsPathCtx, .path = path, .state = "root",
                         .text = text, .size = size, .read = &branch->read,
                         .each = declares ? cli_effect_declaring : NULL, .context = declares ? &declaring : NULL);
    branch->read_at =
        (leaved && effect->slicing)
            ? EMBED_CALL(cli_effect_branch_read_append, SymbolsEffectCtx, .effect = effect, .path_u32 = path_at,
                         .bytes = bytes, .size = size, .from_disk = from_disk, .read = &branch->read)
            : CLI_JSON_NONE;
    if (leaved)
    {
        EMBED_CALL(cli_effect_leaves_walk, SymbolsEffectCtx, .effect = effect, .branch = branch, .path_u32 = path_at,
                   .bytes = bytes, .upto = args->upto, .depth = args->depth);
    }
    // a branch that a slice's walk read whole stays in the walk's cell until the code gives the walk back
    if (branch->read_at == CLI_JSON_NONE)
    {
        g_platform_guard->persistent_buf_release(branch->read.leaf, g_cli_leaves_owner);
        branch->read.leaf = NULL;
        branch->read.count = 0u;
        branch->read.capacity = 0u;
        if (from_disk)
        {
            g_platform_guard->persistent_buf_release((void *)(embed_word)bytes, g_cli_code_owner);
        }
    }
    g_platform_guard->persistent_buf_release(branch->declared, g_cli_code_owner);
    g_platform_guard->persistent_buf_release(branch, g_cli_code_owner);
}

// the least scale that fit the last walk taken whole, where the next walk starts
static embed_atomic_u32 s_effect_scale = EMBED_ATOMIC_INIT(0u);

unsigned int cli_effect_scale_first(void)
{
    return EMBED_ATOMIC_LOAD(&s_effect_scale);
}

// the least scale whose lists and texts fit what `effect` put in them
static unsigned int effect_scale_held(const CliEffect *effect)
{
    unsigned int scale = 0u;
    for (; scale < (CLI_EFFECT_SCALES - 1u); scale += 1u)
    {
        const unsigned int down = (CLI_EFFECT_SCALES - 1u) - scale;
        const unsigned int list = CLI_EFFECT_LIST_MAX >> down;
        if ((effect->branches_read <= list) && (effect->macros <= list) && (effect->seens <= list) &&
            (effect->walks <= list) && (effect->value_leaves <= (CLI_EFFECT_VALUES_MAX >> down)) &&
            (effect->text.at < (CLI_EFFECT_TEXT_CAPACITY >> down)))
        {
            break;
        }
    }
    return scale;
}

int cli_effect_scale_again(const CliEffect *effect)
{
    if (!effect->refused)
    {
        EMBED_ATOMIC_STORE(&s_effect_scale, effect_scale_held(effect));
        return 0;
    }
    const int again = effect->scale < (CLI_EFFECT_SCALES - 1u);
    if (again)
    {
        EMBED_ATOMIC_STORE(&s_effect_scale, effect->scale + 1u);
    }
    return again;
}

static CliEffect *cli_effect_init_run(const CliSymbolsPathNameCtx *args)
{
    const char *name = args->name;
    int slicing = args->slicing;
    const unsigned int scale = (args->scale < CLI_EFFECT_SCALES) ? args->scale : (CLI_EFFECT_SCALES - 1u);
    const unsigned int down = (CLI_EFFECT_SCALES - 1u) - scale;
    const unsigned int list = CLI_EFFECT_LIST_MAX >> down;
    const unsigned int values = CLI_EFFECT_VALUES_MAX >> down;
    const unsigned long long texts = CLI_EFFECT_TEXT_CAPACITY >> down;
    // the effect lives for the one walk that takes it: a cell of the temporary tier
    CliEffect *const effect = g_platform_guard->temporary_buf_alloc(sizeof(CliEffect), g_cli_code_owner);
    // the walk's lists and texts in one cell, each at the scale's size
    const unsigned long long branch_bytes = list * sizeof(CliEffectBranchRead);
    const unsigned long long macro_bytes = list * sizeof(CliEffectMacro);
    const unsigned long long seen_bytes = list * sizeof(CliEffectSeen);
    const unsigned long long leaf_bytes = values * sizeof(CliEffectValueLeaf);
    const unsigned long long walked_bytes = list * sizeof(unsigned int);
    const unsigned long long list_bytes = branch_bytes + macro_bytes + seen_bytes + leaf_bytes + walked_bytes;
    char *const cell =
        (effect != NULL) ? g_platform_guard->temporary_buf_alloc(list_bytes + texts, g_cli_code_owner) : NULL;
    if (cell == NULL)
    {
        g_platform_guard->persistent_buf_release(effect, g_cli_code_owner);
        mmgr_line_put(args->err_msg, cli_message("symbols-effect.not-enough-memory-analysis"));
        return NULL;
    }
    effect->scale = scale;
    effect->text = (VerbaLinea){cell + list_bytes, texts, 0ULL};
    memor.cpy(&(MemoriaCfg){.dst = effect->root, .src = g_cli_tree_root, .bytes = CLI_PATH_MAX_LEN});
    effect->start = args->path;
    effect->start_text = NULL;
    effect->start_size = 0ULL;
    effect->branch_read = (CliEffectBranchRead *)(void *)cell;
    effect->branches_read = 0u;
    effect->branch_read_capacity = list;
    effect->macro = (CliEffectMacro *)(void *)(cell + branch_bytes);
    effect->macros = 0u;
    effect->macro_capacity = list;
    effect->seen = (CliEffectSeen *)(void *)(cell + branch_bytes + macro_bytes);
    effect->seens = 0u;
    effect->seen_capacity = list;
    effect->value_leaf = (CliEffectValueLeaf *)(void *)(cell + branch_bytes + macro_bytes + seen_bytes);
    effect->value_leaves = 0u;
    effect->value_leaf_capacity = values;
    effect->walked = (unsigned int *)(void *)(cell + branch_bytes + macro_bytes + seen_bytes + leaf_bytes);
    effect->walks = 0u;
    effect->walk_capacity = list;
    effect->name = name;
    effect->length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES});
    effect->found = 0;
    effect->first_path = CLI_JSON_NONE;
    effect->first_line = 0u;
    effect->first_found = 0;
    effect->slicing = slicing;
    effect->noted = NULL;
    effect->noted_context = NULL;
    effect->reached = NULL;
    effect->reached_context = NULL;
    effect->refused = 0;
    effect->sifting = 0;
    effect->view_from = 0u;
    effect->view_to = 0u;
    effect->sift_name = NULL;
    effect->sift_length = NULL;
    effect->sift_names = 0u;
    effect->sift_capacity = 0u;
    return effect;
}

// One call of cli_effect_init as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const CliSymbolsPathNameCtx *args;
    CliEffect *result;
} CliTreeJobEffectInit;

// the job of cli_effect_init, run by the thread that holds the claim of the tree
static void cli_effect_init_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobEffectInit *const call = (CliTreeJobEffectInit *)context;
    call->result = cli_effect_init_run(call->args);
}

CliEffect *cli_effect_init(const CliSymbolsPathNameCtx *args)
{
    CliTreeJobEffectInit call = {args, NULL};
    cli_tree_run(cli_effect_init_job, &call);
    return call.result;
}

void cli_effect_alloc(const CliSymbolsPathEffectCtx *args)
{
    const char *path = args->path;
    // a sifted walk sifts for the names the view's lines hold, and for those the slice asked it to besides
    if (args->effect->sifting && (args->effect->start_text != NULL))
    {
        EMBED_CALL(effect_sift_view_names, EffectSiftCtx, .effect = args->effect, .path = path);
    }
    EMBED_CALL(cli_effect_walk, SymbolsEffectCtx, .effect = args->effect, .path = path, .upto = args->line_u32,
               .depth = 0u);
}

void cli_effect_input_back(const CliSymbolsTextLengthCtx *args)
{
    for (unsigned int at = 0u; at < args->effect->branches_read; at += 1u)
    {
        g_platform_guard->persistent_buf_release((&args->effect->branch_read[at].read)->leaf, g_cli_leaves_owner);
        (&args->effect->branch_read[at].read)->leaf = NULL;
        (&args->effect->branch_read[at].read)->count = 0u;
        (&args->effect->branch_read[at].read)->capacity = 0u;
        if (args->effect->branch_read[at].from_disk)
        {
            g_platform_guard->persistent_buf_release((void *)(embed_word)(args->effect->branch_read[at].bytes),
                                                     g_cli_code_owner);
        }
    }
    g_platform_guard->persistent_buf_release(args->effect->branch_read, g_cli_code_owner);
    g_platform_guard->persistent_buf_release(args->effect, g_cli_code_owner);
}
