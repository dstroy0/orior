// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// python_paths_eval.c: what an expression read from a script can be, as lists of paths. That is `__file__`, strings,
// the names set before it, and the folder above. Also a join, and the calls of `os.path` and `pathlib` that give a path
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../text/sort.h"
#include "../../../../includes/text/text.h"
#include "python_paths_internal.h"

// the max folders one folder contains that a loop over its entries takes
#define CLI_PY_FOLDERS 4096u
#define CLI_PY_FOLDER_TEXT (1u << 20u)

void cli_py_value_append(const CliPythonPathsTextTypeCtx *args)
{
    if ((args->text_u32 != CLI_PY_NONE) && (args->py->values < CLI_PY_VALUES))
    {
        args->py->value[args->py->values] = args->text_u32;
        args->py->values += 1u;
    }
}

CliValues cli_py_values_from(const CliPythonPathsFirstCtx *args)
{
    return (CliValues){args->first, args->py->values - args->first};
}

// no values
static CliValues cli_none(const CliPy *py)
{
    return (CliValues){py->values, 0u};
}

typedef struct
{
    const VerbaLinea *line;
    char character;
    const char *part;
    const char *base;
    VerbaLinea *out;
    CliValues one;
    CliValues other;
    int join;
    CliValues values;
    long long steps;
    const CliExpr *call;
    unsigned int at;
    CliValues all;
    unsigned int from;
    const CliExpr *index;
    const CliExpr *many;
    CliPy *py;
} PythonPathsEvalCtx;
// a text written into `line` put as a value
EMBED_INLINE void cli_line_append(const PythonPathsEvalCtx *args)
{
    if (mmgr_line_ok(args->line))
    {
        EMBED_CALL(cli_python_paths_text_type_internal.py_value_append, CliPythonPathsTextTypeCtx, .py = args->py,
                   .text_u32 = EMBED_CALL(cli_python_paths_text_internal.py_text_append, CliPythonPathsTextCtx,
                                          .py = args->py, .text = args->line->out, .length = args->line->at));
    }
}

// whether a byte parts a path
EMBED_INLINE int cli_parts(const PythonPathsEvalCtx *args)
{
    return (args->character == '/') || (args->character == '\\');
}

void cli_py_parent(const CliPythonPathsOutCtx *args)
{
    const unsigned long long last_end =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}), .set = "/\\");
    const char *const last = (last_end != 0ULL) ? (args->path + last_end - 1ULL) : NULL;
    if (last == NULL)
    {
        return;
    }
    // the slash lies in the path, at or past its start
    const unsigned long long at = (unsigned long long)(last - args->path);
    unsigned long long length;
    if (at == 0ULL)
    {
        length = 1ULL;
    }
    else if ((at == 2ULL) && (EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = args->path) == 3ULL))
    {
        length = 3ULL;
    }
    else
    {
        length = at;
    }
    mmgr_line_put_n(args->out, args->path, length);
}

// whether a path is alone when the call joins it onto another
EMBED_INLINE int cli_absolute(const PythonPathsEvalCtx *args)
{
    return EMBED_CALL(cli_path_internal.absolute, CliPathCtx, .path = args->part);
}

// `part` joined onto `base` as `os.path.join` joins them, written into `out`
EMBED_INLINE void cli_join(const PythonPathsEvalCtx *args)
{
    if (cli_absolute(args) || (args->base[0] == '\0'))
    {
        mmgr_line_put(args->out, args->part);
        return;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->base, .cap = CLI_POOL_BYTES});
    mmgr_line_put(args->out, args->base);
    if (!EMBED_CALL(cli_parts, PythonPathsEvalCtx, .py = args->py, .character = args->base[length - 1ULL]))
    {
        mmgr_line_ch(args->out, g_cli_system_facts.path_separator);
    }
    mmgr_line_put(args->out, args->part);
}

// every pair of the values of `one` and `other`, joined, or added where `join` is 0, at max CLI_PY_PAIRS of them
EMBED_INLINE CliValues cli_pairs(const PythonPathsEvalCtx *args)
{
    char created_text[CLI_PATH_MAX_LEN * 2u];
    const unsigned int mark = args->py->values;
    unsigned int made = 0u;
    for (unsigned int left = 0u; (left < args->one.count) && (made < CLI_PY_PAIRS); left += 1u)
    {
        for (unsigned int right = 0u; (right < args->other.count) && (made < CLI_PY_PAIRS); right += 1u)
        {
            const char *const base = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx,
                                                .py = args->py, .at = args->py->value[args->one.first + left]);
            const char *const part = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx,
                                                .py = args->py, .at = args->py->value[args->other.first + right]);
            VerbaLinea line = {created_text, sizeof(created_text), 0ULL};
            if (args->join)
            {
                EMBED_CALL(cli_join, PythonPathsEvalCtx, .py = args->py, .base = base, .part = part, .out = &line);
            }
            else
            {
                mmgr_line_put(&line, base);
                mmgr_line_put(&line, part);
            }
            EMBED_CALL(cli_line_append, PythonPathsEvalCtx, .py = args->py, .line = &line);
            made += 1u;
        }
    }
    return EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                      .first = mark);
}

// each value's folder above, `steps` times over
EMBED_INLINE CliValues cli_parents(const PythonPathsEvalCtx *args)
{
    char at_text[CLI_PATH_MAX_LEN];
    char up_text[CLI_PATH_MAX_LEN];
    const unsigned int mark = args->py->values;
    for (unsigned int index = 0u; index < args->values.count; index += 1u)
    {
        const char *const value = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx, .py = args->py,
                                             .at = args->py->value[args->values.first + index]);
        // the script writes its own texts, and one past the room of a path names no folder to climb from
        const unsigned long long value_length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = CLI_PATH_MAX_LEN});
        if (value_length == CLI_PATH_MAX_LEN)
        {
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = at_text, .src = value, .bytes = value_length + 1u});
        for (long long step = 0LL; step < args->steps; step += 1LL)
        {
            VerbaLinea up = {up_text, sizeof(up_text), 0ULL};
            EMBED_CALL(cli_python_paths_out_internal.py_parent, CliPythonPathsOutCtx, .py = args->py, .path = at_text,
                       .out = &up);
            const unsigned long long length = up.at;
            mmgr_line_finish(&up);
            memor.cpy(&(MemoriaCfg){
                .dst = at_text,
                .src = (length == 0ULL) ? "" : up_text,
                .bytes = cellul.len(&(CatenaFinitaCfg){.src = (length == 0ULL) ? "" : up_text, .cap = CLI_POOL_BYTES}) +
                         1u});
        }
        EMBED_CALL(cli_python_paths_text_type_internal.py_value_append, CliPythonPathsTextTypeCtx, .py = args->py,
                   .text_u32 =
                       EMBED_CALL(cli_python_paths_text_internal.py_text_append, CliPythonPathsTextCtx, .py = args->py,
                                  .text = at_text,
                                  .length = cellul.len(&(CatenaFinitaCfg){.src = at_text, .cap = CLI_POOL_BYTES})));
    }
    return EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                      .first = mark);
}

int cli_py_dot(const CliPythonPathsExprCtx *args)
{
    const CliExpr *const one = &args->py->expr[args->expr];
    if (one->type == CLI_EXPR_NAME)
    {
        mmgr_line_put(args->out, EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx, .py = args->py,
                                            .at = one->text));
        return 1;
    }
    if ((one->type == CLI_EXPR_ATTR) && EMBED_CALL(cli_python_paths_expr_internal.py_dot, CliPythonPathsExprCtx,
                                                   .py = args->py, .expr = one->left, .out = args->out))
    {
        mmgr_line_ch(args->out, '.');
        mmgr_line_put(args->out, EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx, .py = args->py,
                                            .at = one->text));
        return 1;
    }
    return 0;
}

// what the argument `at` of a call may be, none where it has no such argument
EMBED_INLINE CliValues cli_argument(const PythonPathsEvalCtx *args)
{
    return (args->at < args->call->count)
               ? EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py,
                            .expr = args->py->item[args->call->first + args->at])
               : cli_none(args->py);
}

// a list of joined paths: `all` joined with each of the call's arguments from `from` on
EMBED_INLINE CliValues cli_joined_all(const PythonPathsEvalCtx *args)
{
    CliValues all = args->all;
    for (unsigned int at = args->from; at < args->call->count; at += 1u)
    {
        all = EMBED_CALL(cli_pairs, PythonPathsEvalCtx, .py = args->py, .one = all,
                         .other =
                             EMBED_CALL(cli_argument, PythonPathsEvalCtx, .py = args->py, .call = args->call, .at = at),
                         .join = 1);
    }
    return all;
}

// what a call may be: the calls of `os.path` and `pathlib` that give a path
EMBED_INLINE CliValues cli_call(const PythonPathsEvalCtx *args)
{
    char dotted[CLI_NAME_MAX_LEN];
    VerbaLinea line = {dotted, sizeof(dotted), 0ULL};
    const int named = EMBED_CALL(cli_python_paths_expr_internal.py_dot, CliPythonPathsExprCtx, .py = args->py,
                                 .expr = args->call->left, .out = &line);
    mmgr_line_finish(&line);
    const char *const name = named ? dotted : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "os.path.dirname", .cap = CLI_POOL_BYTES}))
    {
        return EMBED_CALL(
            cli_parents, PythonPathsEvalCtx, .py = args->py,
            .values = EMBED_CALL(cli_argument, PythonPathsEvalCtx, .py = args->py, .call = args->call, .at = 0u),
            .steps = 1LL);
    }
    static const char *const s_same[5] = {"os.path.abspath", "os.path.realpath", "os.path.normpath", "str",
                                          "os.fspath"};
    static const char *const s_join[5] = {"os.path.join", "Path", "pathlib.Path", "PurePath", "pathlib.PurePath"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_same[at], .cap = CLI_POOL_BYTES}))
        {
            return EMBED_CALL(cli_argument, PythonPathsEvalCtx, .py = args->py, .call = args->call, .at = 0u);
        }
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_join[at], .cap = CLI_POOL_BYTES}))
        {
            return EMBED_CALL(
                cli_joined_all, PythonPathsEvalCtx, .py = args->py,
                .all = EMBED_CALL(cli_argument, PythonPathsEvalCtx, .py = args->py, .call = args->call, .at = 0u),
                .call = args->call, .from = 1u);
        }
    }
    const CliExpr *const callee = &args->py->expr[args->call->left];
    if (callee->type != CLI_EXPR_ATTR)
    {
        return cli_none(args->py);
    }
    const char *const method =
        EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx, .py = args->py, .at = callee->text);
    if ((cellul.eq(&(CatenaFinitaCfg){.src = method, .other = "resolve", .cap = CLI_POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = method, .other = "absolute", .cap = CLI_POOL_BYTES})))
    {
        return EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py,
                          .expr = callee->left);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = method, .other = "joinpath", .cap = CLI_POOL_BYTES}))
    {
        return EMBED_CALL(cli_joined_all, PythonPathsEvalCtx, .py = args->py,
                          .all = EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx,
                                            .py = args->py, .expr = callee->left),
                          .call = args->call, .from = 0u);
    }
    return cli_none(args->py);
}

// what an index may be: `parents[n]` of a path, and `rsplit(sep, ...)[0]` of a string
EMBED_INLINE CliValues cli_index(const PythonPathsEvalCtx *args)
{
    const CliExpr *const of = &args->py->expr[args->index->left];
    const CliExpr *const at = &args->py->expr[args->index->right];
    if (at->type != CLI_EXPR_NUMBER)
    {
        return cli_none(args->py);
    }
    if ((of->type == CLI_EXPR_ATTR) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx,
                                                        .py = args->py, .at = of->text),
                                      .other = "parents",
                                      .cap = CLI_POOL_BYTES})))
    {
        return EMBED_CALL(cli_parents, PythonPathsEvalCtx, .py = args->py,
                          .values = EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx,
                                               .py = args->py, .expr = of->left),
                          .steps = at->number + 1LL);
    }
    if ((of->type != CLI_EXPR_CALL) || (at->number != 0LL) || (of->count == 0u))
    {
        return cli_none(args->py);
    }
    const CliExpr *const callee = &args->py->expr[of->left];
    const CliExpr *const sep = &args->py->expr[args->py->item[of->first]];
    if ((callee->type != CLI_EXPR_ATTR) || (sep->type != CLI_EXPR_TEXT) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx,
                                                         .py = args->py, .at = callee->text),
                                       .other = "rsplit",
                                       .cap = CLI_POOL_BYTES})))
    {
        return cli_none(args->py);
    }
    const CliValues values =
        EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py, .expr = callee->left);
    const char *const parting =
        EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx, .py = args->py, .at = sep->text);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = parting, .cap = CLI_POOL_BYTES});
    const unsigned int mark = args->py->values;
    for (unsigned int one = 0u; one < values.count; one += 1u)
    {
        const char *const text = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx, .py = args->py,
                                            .at = args->py->value[values.first + one]);
        const char *last = NULL;
        for (const char *found =
                 (length != 0ULL)
                     ? cellul.find(&(CatenaFinitaCfg){
                           .src = text, .cap = CLI_POOL_BYTES, .other = parting, .other_cap = CLI_POOL_BYTES})
                     : NULL;
             found != NULL;
             found = cellul.find(&(CatenaFinitaCfg){
                 .src = found + 1, .cap = CLI_POOL_BYTES, .other = parting, .other_cap = CLI_POOL_BYTES}))
        {
            last = found;
        }
        // the last `parting` found lies in the text, at or past its start
        EMBED_CALL(cli_python_paths_text_type_internal.py_value_append, CliPythonPathsTextTypeCtx, .py = args->py,
                   .text_u32 = (last != NULL) ? EMBED_CALL(cli_python_paths_text_internal.py_text_append,
                                                           CliPythonPathsTextCtx, .py = args->py, .text = text,
                                                           .length = (unsigned long long)(last - text))
                                              : args->py->value[values.first + one]);
    }
    return EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                      .first = mark);
}

// the lists of a tuple or list put one after another
EMBED_INLINE CliValues cli_many(const PythonPathsEvalCtx *args)
{
    const unsigned int base = args->py->ranged;
    for (unsigned int at = 0u; at < args->many->count; at += 1u)
    {
        const CliValues one = EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py,
                                         .expr = args->py->item[args->many->first + at]);
        if (args->py->ranged < args->py->items_max)
        {
            args->py->range[args->py->ranged] = one;
            args->py->ranged += 1u;
        }
    }
    const unsigned int mark = args->py->values;
    for (unsigned int at = base; at < args->py->ranged; at += 1u)
    {
        const CliValues one = args->py->range[at];
        for (unsigned int place = 0u; place < one.count; place += 1u)
        {
            EMBED_CALL(cli_python_paths_text_type_internal.py_value_append, CliPythonPathsTextTypeCtx, .py = args->py,
                       .text_u32 = args->py->value[one.first + place]);
        }
    }
    args->py->ranged = base;
    return EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                      .first = mark);
}

CliValues cli_py_eval(const CliPythonPathsExprCtx *args)
{
    const CliExpr *const one = &args->py->expr[args->expr];
    const unsigned int mark = args->py->values;
    switch (one->type)
    {
    case CLI_EXPR_NAME: {
        const char *const name =
            EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx, .py = args->py, .at = one->text);
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "__file__", .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(cli_python_paths_text_type_internal.py_value_append, CliPythonPathsTextTypeCtx, .py = args->py,
                       .text_u32 = EMBED_CALL(
                           cli_python_paths_text_internal.py_text_append, CliPythonPathsTextCtx, .py = args->py,
                           .text = args->py->file,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = args->py->file, .cap = CLI_POOL_BYTES})));
            return EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                              .first = mark);
        }
        for (unsigned int at = 0u; at < args->py->names; at += 1u)
        {
            if (cellul.eq(
                    &(CatenaFinitaCfg){.src = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx,
                                                         .py = args->py, .at = args->py->name[at].name),
                                       .other = name,
                                       .cap = CLI_POOL_BYTES}))
            {
                return args->py->name[at].values;
            }
        }
        return cli_none(args->py);
    }
    case CLI_EXPR_TEXT:
        EMBED_CALL(cli_python_paths_text_type_internal.py_value_append, CliPythonPathsTextTypeCtx, .py = args->py,
                   .text_u32 = one->text);
        return EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                          .first = mark);
    case CLI_EXPR_MANY:
        return EMBED_CALL(cli_many, PythonPathsEvalCtx, .py = args->py, .many = one);
    case CLI_EXPR_JOIN:
    case CLI_EXPR_ADD: {
        const CliValues left = EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py,
                                          .expr = one->left);
        const CliValues right = EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx,
                                           .py = args->py, .expr = one->right);
        return EMBED_CALL(cli_pairs, PythonPathsEvalCtx, .py = args->py, .one = left, .other = right,
                          .join = one->type == CLI_EXPR_JOIN);
    }
    case CLI_EXPR_ATTR: {
        const char *const name =
            EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx, .py = args->py, .at = one->text);
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "parent", .cap = CLI_POOL_BYTES}))
        {
            return EMBED_CALL(cli_parents, PythonPathsEvalCtx, .py = args->py,
                              .values = EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx,
                                                   .py = args->py, .expr = one->left),
                              .steps = 1LL);
        }
        return (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "path", .cap = CLI_POOL_BYTES}))
                   ? EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py,
                                .expr = one->left)
                   : cli_none(args->py);
    }
    case CLI_EXPR_INDEX:
        return EMBED_CALL(cli_index, PythonPathsEvalCtx, .py = args->py, .index = one);
    case CLI_EXPR_CALL:
        return EMBED_CALL(cli_call, PythonPathsEvalCtx, .py = args->py, .call = one);
    default:
        return cli_none(args->py);
    }
}

// The names of a folder's folders as the call reads them
typedef struct
{
    char text[CLI_PY_FOLDER_TEXT];
    unsigned int used;
    const char *name[CLI_PY_FOLDERS];
    unsigned int count;
} CliPyFolders;

static void cli_folder_each(const CliEachNameIsFolderCfg *args)
{
    // Explicit cast reads the context as the folders of the call
    CliPyFolders *const folders = (CliPyFolders *)args->context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES}) + 1ULL;
    if (!args->is_folder || (folders->count >= CLI_PY_FOLDERS) || ((folders->used + length) > CLI_PY_FOLDER_TEXT))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = folders->text + folders->used, .src = args->name, .bytes = length});
    folders->name[folders->count] = folders->text + folders->used;
    folders->count += 1u;
    // the text is below CLI_PY_FOLDER_TEXT bytes, which an unsigned int stores
    folders->used += (unsigned int)length;
}

// the order of two names of folders, each a pointer to its text, as cli_text_size_one.order gives it
static int cli_folder_order(const void *one, const void *other)
{
    // Explicit casts read each record as the pointer to a name that the list holds
    return EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = *(const char *const *)one,
                      .other_pointer = *(const char *const *)other);
}

CliValues cli_py_folders_in(const CliPythonPathsCtx *args)
{
    char path_text[CLI_PATH_MAX_LEN];
    // the names of the folder's folders, a cell of this call
    CliPyFolders *const folders = g_platform_guard->temporary_buf_alloc(sizeof(*folders), g_cli_python_owner);
    if (folders == NULL)
    {
        return cli_none(args->py);
    }
    folders->used = 0u;
    folders->count = 0u;
    const unsigned int mark = args->py->values;
    if (!EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
                    .each = cli_folder_each, .context_bytess = folders))
    {
        g_platform_guard->buf_release(folders, g_cli_python_owner);
        return cli_none(args->py);
    }
    // the paths sort as their folder's names do, the folder before them the same, by one sort of the whole list
    EMBED_CALL(cli_sort, CliSortCfg, .base = folders->name, .count = folders->count, .size = sizeof(folders->name[0]),
               .order = cli_folder_order);
    for (unsigned int at = 0u; at < folders->count; at += 1u)
    {
        VerbaLinea line = {path_text, sizeof(path_text), 0ULL};
        EMBED_CALL(cli_join, PythonPathsEvalCtx, .py = args->py, .base = args->folder, .part = folders->name[at],
                   .out = &line);
        EMBED_CALL(cli_line_append, PythonPathsEvalCtx, .py = args->py, .line = &line);
    }
    g_platform_guard->buf_release(folders, g_cli_python_owner);
    return EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                      .first = mark);
}

CliValues cli_py_upward(const CliPythonPathsOutCtx *args)
{
    char at_text[CLI_PATH_MAX_LEN];
    char up_text[CLI_PATH_MAX_LEN];
    const unsigned int mark = args->py->values;
    // the script writes its own texts, and one past the room of a path names no folders above it
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_PATH_MAX_LEN});
    if (path_length == CLI_PATH_MAX_LEN)
    {
        return EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                          .first = mark);
    }
    memor.cpy(&(MemoriaCfg){.dst = at_text, .src = args->path, .bytes = path_length + 1u});
    EMBED_CALL(cli_python_paths_text_type_internal.py_value_append, CliPythonPathsTextTypeCtx, .py = args->py,
               .text_u32 = EMBED_CALL(cli_python_paths_text_internal.py_text_append, CliPythonPathsTextCtx,
                                      .py = args->py, .text = at_text,
                                      .length = cellul.len(&(CatenaFinitaCfg){.src = at_text, .cap = CLI_POOL_BYTES})));
    for (;;)
    {
        VerbaLinea up = {up_text, sizeof(up_text), 0ULL};
        EMBED_CALL(cli_python_paths_out_internal.py_parent, CliPythonPathsOutCtx, .py = args->py, .path = at_text,
                   .out = &up);
        const unsigned long long length = up.at;
        mmgr_line_finish(&up);
        if ((length == 0ULL) ||
            (cellul.eq(&(CatenaFinitaCfg){.src = up_text, .other = at_text, .cap = CLI_POOL_BYTES})))
        {
            return EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                              .first = mark);
        }
        EMBED_CALL(cli_python_paths_text_type_internal.py_value_append, CliPythonPathsTextTypeCtx, .py = args->py,
                   .text_u32 = EMBED_CALL(cli_python_paths_text_internal.py_text_append, CliPythonPathsTextCtx,
                                          .py = args->py, .text = up_text, .length = length));
        memor.cpy(&(MemoriaCfg){.dst = at_text,
                                .src = up_text,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = up_text, .cap = CLI_POOL_BYTES}) + 1u});
    }
}
