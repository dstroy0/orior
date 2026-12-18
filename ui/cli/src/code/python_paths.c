// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// python_paths.c: a Python script read line by line for what it puts on `sys.path`
// name in the tree counted, the max used first
#include "../editor/files_internal.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "purpose_lines.h"
#include "python_paths_internal.h"

typedef struct
{
    CliSpan span;
    char character;
    const char *text;
    unsigned int *line_start;
    unsigned long long size;
    const char *name;
    unsigned long long length;
    CliValues values;
    unsigned int expr;
    CliSpan rest;
    CliSpan code;
    CliSpan value;
    CliSpan target;
    CliPy *py;
} PythonPathsCtx;

// the span with every `character` at its end left off
EMBED_INLINE CliSpan cli_trimmed_get(const PythonPathsCtx *args)
{
    CliSpan span = args->span;
    while ((span.length > 0ULL) && (span.at[span.length - 1ULL] == args->character))
    {
        span.length -= 1ULL;
    }
    return span;
}

// the first place `text` is in the span, or the span's length where it is nowhere; and the last
EMBED_INLINE unsigned long long cli_on_find(const PythonPathsCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES});
    for (unsigned long long at = 0ULL; (at + length) <= args->span.length; at += 1ULL)
    {
        if (memor.cmp(&(MemoriaCfg){.src = args->span.at + at, .other = args->text, .bytes = length}) == 0)
        {
            return at;
        }
    }
    return args->span.length;
}

EMBED_INLINE unsigned long long cli_found_last(const PythonPathsCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES});
    for (unsigned long long at = args->span.length + 1ULL; at > length; at -= 1ULL)
    {
        if (memor.cmp(
                &(MemoriaCfg){.src = args->span.at + (at - 1ULL - length), .other = args->text, .bytes = length}) == 0)
        {
            return at - 1ULL - length;
        }
    }
    return args->span.length;
}

// whether the span starts with `text`, and whether each of its characters joins a word
EMBED_INLINE int cli_starts(const PythonPathsCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES});
    return (args->span.length >= length) &&
           (memor.cmp(&(MemoriaCfg){.src = args->span.at, .other = args->text, .bytes = length}) == 0);
}

EMBED_INLINE int cli_wordy_all(const PythonPathsCtx *args)
{
    unsigned long long at = 0ULL;
    while (at < args->span.length)
    {
        unsigned int character = 0u;
        at += EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                         .text_bytes = (const unsigned char *)args->span.at, .length = args->span.length, .at = at,
                         .character = &character);
        if (!EMBED_CALL(cli_files_character_internal.hit_wordy, CliFilesLetterCtx, .character = character))
        {
            return 0;
        }
    }
    return 1;
}

void cli_py_lines_position(const CliPythonPathsTextTextMaxCtx *args)
{
    args->py->lines =
        (CliPyLines){args->text_out, 0u, args->text_max, args->start, args->length_u32s, 0u, args->lines_max};
}

// the line that the call makes, ended, as one of the logical lines
EMBED_INLINE void cli_line_end(const PythonPathsCtx *args)
{
    unsigned int *line_start = args->line_start;
    if (args->py->lines.count < args->py->lines.lines_max)
    {
        args->py->lines.start[args->py->lines.count] = *line_start;
        args->py->lines.length[args->py->lines.count] = args->py->lines.used - *line_start;
        args->py->lines.count += 1u;
    }
    *line_start = args->py->lines.used;
}

// `size` bytes of a script read as its logical lines
EMBED_INLINE void cli_logical_lines(const PythonPathsCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    args->py->lines.used = 0u;
    args->py->lines.count = 0u;
    unsigned int line_start = 0u;
    long long open = 0LL;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const CliTextLine bounds = EMBED_CALL(cli_text_at.line_at, CliTextAtCfg, .text = text, .at = at, .size = size);
        const unsigned long long end = bounds.stop;
        CliSpan raw = {text + at, end - at};
        raw.length -= bounds.stop - bounds.cut;
        at = end + 1ULL;
        const CliSpan code = {raw.at,
                              EMBED_CALL(cli_on_find, PythonPathsCtx, .py = args->py, .span = raw, .text = " #")};
        const CliSpan trimmed_line =
            EMBED_CALL(cli_trimmed_get, PythonPathsCtx, .py = args->py, .span = code, .character = '\\');
        if ((args->py->lines.used + trimmed_line.length + 1ULL) > args->py->lines.text_max)
        {
            return;
        }
        if (args->py->lines.used != line_start)
        {
            args->py->lines.text[args->py->lines.used] = ' ';
            args->py->lines.used += 1u;
        }
        memor.cpy(&(MemoriaCfg){
            .dst = args->py->lines.text + args->py->lines.used, .src = trimmed_line.at, .bytes = trimmed_line.length});
        // a line is below the lines' capacity, which an unsigned int stores
        args->py->lines.used += (unsigned int)trimmed_line.length;
        for (unsigned long long place = 0ULL; place < code.length; place += 1ULL)
        {
            const char character = code.at[place];
            open += ((character == '(') || (character == '[') || (character == '{')) ? 1LL : 0LL;
            open -= ((character == ')') || (character == ']') || (character == '}')) ? 1LL : 0LL;
        }
        const CliSpan trimmed = EMBED_CALL(cli_purpose_lines_span.purpose_trim, CliPurposeLinesSpanCfg, .span = code);
        const int joined = (trimmed.length > 0ULL) && (trimmed.at[trimmed.length - 1ULL] == '\\');
        if ((open <= 0LL) && !joined)
        {
            EMBED_CALL(cli_line_end, PythonPathsCtx, .py = args->py, .line_start = &line_start);
            open = 0LL;
        }
    }
    if (args->py->lines.used != line_start)
    {
        EMBED_CALL(cli_line_end, PythonPathsCtx, .py = args->py, .line_start = &line_start);
    }
}

// the expression the span denotes: its place, or CLI_PY_NONE
EMBED_INLINE unsigned int cli_span_parse(const PythonPathsCtx *args)
{
    return EMBED_CALL(cli_python_paths_text_internal.py_parse, CliPythonPathsTextCtx, .py = args->py,
                      .text = args->span.at, .length = args->span.length);
}

// `values` set as what the name of `length` bytes of `name` may be
EMBED_INLINE void cli_name_set(const PythonPathsCtx *args)
{
    unsigned long long length = args->length;
    CliValues values = args->values;
    for (unsigned int at = 0u; at < args->py->names; at += 1u)
    {
        const char *const name_at = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx,
                                               .py = args->py, .at = args->py->name[at].name);
        if ((cellul.len(&(CatenaFinitaCfg){.src = name_at, .cap = CLI_POOL_BYTES}) == length) &&
            (memor.cmp(&(MemoriaCfg){.src = name_at, .other = args->name, .bytes = length}) == 0))
        {
            args->py->name[at].values = values;
            return;
        }
    }
    const unsigned int text = EMBED_CALL(cli_python_paths_text_internal.py_text_append, CliPythonPathsTextCtx,
                                         .py = args->py, .text = args->name, .length = length);
    if ((text != CLI_PY_NONE) && (args->py->names < CLI_PY_NAMES))
    {
        args->py->name[args->py->names] = (CliPyName){text, values};
        args->py->names += 1u;
    }
}

// what a `for` takes its name from may be: each folder in a folder `os.scandir`, `os.listdir` or `iterdir` lists, or
// what its expression may be
EMBED_INLINE CliValues cli_loop(const PythonPathsCtx *args)
{
    unsigned int expr = args->expr;
    const CliExpr *const one = &args->py->expr[expr];
    if (one->type != CLI_EXPR_CALL)
    {
        return EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py, .expr = expr);
    }
    char dotted[CLI_NAME_MAX_LEN];
    VerbaLinea line = {dotted, sizeof(dotted), 0ULL};
    const int named = EMBED_CALL(cli_python_paths_expr_internal.py_dot, CliPythonPathsExprCtx, .py = args->py,
                                 .expr = one->left, .out = &line);
    mmgr_line_finish(&line);
    const CliExpr *const callee = &args->py->expr[one->left];
    const int scans =
        named && ((cellul.eq(&(CatenaFinitaCfg){.src = dotted, .other = "os.scandir", .cap = CLI_POOL_BYTES})) ||
                  (cellul.eq(&(CatenaFinitaCfg){.src = dotted, .other = "os.listdir", .cap = CLI_POOL_BYTES})));
    const int iterates =
        (callee->type == CLI_EXPR_ATTR) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx,
                                                        .py = args->py, .at = callee->text),
                                      .other = "iterdir",
                                      .cap = CLI_POOL_BYTES}));
    if (!scans && !iterates)
    {
        return EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py, .expr = expr);
    }
    CliValues folders = {args->py->values, 0u};
    if (scans && (one->count > 0u))
    {
        folders = EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py,
                             .expr = args->py->item[one->first]);
    }
    else if (iterates)
    {
        folders = EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py,
                             .expr = callee->left);
    }
    const unsigned int mark = args->py->values;
    for (unsigned int at = 0u; at < folders.count; at += 1u)
    {
        EMBED_CALL(cli_python_paths_internal.py_folders_in, CliPythonPathsCtx, .py = args->py,
                   .folder = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx, .py = args->py,
                                        .at = args->py->value[folders.first + at]));
    }
    return EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                      .first = mark);
}

// a `for` line read: the name it sets and what it may be
EMBED_INLINE void cli_for_read(const PythonPathsCtx *args)
{
    const unsigned long long in =
        EMBED_CALL(cli_on_find, PythonPathsCtx, .py = args->py, .span = args->rest, .text = " in ");
    if (in == args->rest.length)
    {
        return;
    }
    const CliSpan name =
        EMBED_CALL(cli_purpose_lines_span.purpose_trim, CliPurposeLinesSpanCfg, .span = (CliSpan){args->rest.at, in});
    const CliSpan iterable =
        EMBED_CALL(cli_purpose_lines_span.purpose_trim, CliPurposeLinesSpanCfg,
                   .span = EMBED_CALL(
                       cli_trimmed_get, PythonPathsCtx, .py = args->py,
                       .span = EMBED_CALL(cli_purpose_lines_span.purpose_trim, CliPurposeLinesSpanCfg,
                                          .span = (CliSpan){args->rest.at + in + 4u, args->rest.length - in - 4ULL}),
                       .character = ':'));
    const unsigned int expr = EMBED_CALL(cli_span_parse, PythonPathsCtx, .py = args->py, .span = iterable);
    if (expr == CLI_PY_NONE)
    {
        return;
    }
    const CliValues values = EMBED_CALL(cli_loop, PythonPathsCtx, .py = args->py, .expr = expr);
    if (EMBED_CALL(cli_wordy_all, PythonPathsCtx, .py = args->py, .span = name))
    {
        EMBED_CALL(cli_name_set, PythonPathsCtx, .py = args->py, .name = name.at, .length = name.length,
                   .values = values);
    }
}

// the call adds a value of an expression to those found
EMBED_INLINE void cli_found_append(const PythonPathsCtx *args)
{
    const unsigned int expr = cli_span_parse(args);
    if (expr == CLI_PY_NONE)
    {
        return;
    }
    const CliValues values =
        EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py, .expr = expr);
    for (unsigned int at = 0u; (at < values.count) && (args->py->founds < CLI_PY_VALUES); at += 1u)
    {
        args->py->found[args->py->founds] = args->py->value[values.first + at];
        args->py->founds += 1u;
    }
}

// a line's calls of `sys.path.insert`, `append` and `extend` read
EMBED_INLINE void cli_calls_read(const PythonPathsCtx *args)
{
    static const char *const s_leads[3] = {"sys.path.insert(", "sys.path.append(", "sys.path.extend("};
    for (unsigned int lead = 0u; lead < 3u; lead += 1u)
    {
        const unsigned long long at =
            EMBED_CALL(cli_on_find, PythonPathsCtx, .py = args->py, .span = args->code, .text = s_leads[lead]);
        if (at == args->code.length)
        {
            continue;
        }
        const unsigned long long skip =
            at + cellul.len(&(CatenaFinitaCfg){.src = s_leads[lead], .cap = CLI_POOL_BYTES});
        const CliSpan inner = {args->code.at + skip, args->code.length - skip};
        const unsigned long long end =
            EMBED_CALL(cli_found_last, PythonPathsCtx, .py = args->py, .span = inner, .text = ")");
        if (end == inner.length)
        {
            continue;
        }
        CliSpan supplied = {inner.at, end};
        if (lead == 0u)
        {
            const unsigned long long comma =
                EMBED_CALL(cli_on_find, PythonPathsCtx, .py = args->py, .span = supplied, .text = ",");
            supplied = (comma < supplied.length) ? (CliSpan){supplied.at + comma + 1u, supplied.length - comma - 1ULL}
                                                 : (CliSpan){supplied.at, 0ULL};
        }
        EMBED_CALL(cli_found_append, PythonPathsCtx, .py = args->py,
                   .span = EMBED_CALL(cli_purpose_lines_span.purpose_trim, CliPurposeLinesSpanCfg,
                                      .span = EMBED_CALL(cli_trimmed_get, PythonPathsCtx, .py = args->py,
                                                         .span = EMBED_CALL(cli_purpose_lines_span.purpose_trim,
                                                                            CliPurposeLinesSpanCfg, .span = supplied),
                                                         .character = ',')));
    }
}

// whether `value` holds `target` as a word
EMBED_INLINE int cli_reads_itself(const PythonPathsCtx *args)
{
    unsigned long long start = 0ULL;
    unsigned long long at = 0ULL;
    while (at <= args->value.length)
    {
        unsigned int character = ' ';
        const unsigned long long step =
            (at < args->value.length) ? EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                                                   .text_bytes = (const unsigned char *)args->value.at,
                                                   .length = args->value.length, .at = at, .character = &character)
                                      : 1ULL;
        if (!EMBED_CALL(cli_files_character_internal.hit_wordy, CliFilesLetterCtx, .character = character))
        {
            if (((at - start) == args->target.length) &&
                (memor.cmp(&(MemoriaCfg){
                     .src = args->value.at + start, .other = args->target.at, .bytes = args->target.length}) == 0))
            {
                return 1;
            }
            start = at + step;
        }
        at += step;
    }
    return 0;
}

// a line that sets a name, read: what the name can be. Where the line sets the name from itself, each folder above the
// name's values
EMBED_INLINE void cli_set_read(const PythonPathsCtx *args)
{
    const unsigned long long equals =
        EMBED_CALL(cli_on_find, PythonPathsCtx, .py = args->py, .span = args->code, .text = "=");
    if (equals == args->code.length)
    {
        return;
    }
    const CliSpan whole = {args->code.at, equals};
    const CliSpan target =
        EMBED_CALL(cli_purpose_lines_span.purpose_trim, CliPurposeLinesSpanCfg,
                   .span = (CliSpan){
                       whole.at, EMBED_CALL(cli_on_find, PythonPathsCtx, .py = args->py, .span = whole, .text = ":")});
    const CliSpan value = {args->code.at + equals + 1u, args->code.length - equals - 1ULL};
    if (EMBED_CALL(cli_starts, PythonPathsCtx, .py = args->py, .span = value, .text = "=") || (target.length == 0ULL) ||
        !EMBED_CALL(cli_wordy_all, PythonPathsCtx, .py = args->py, .span = target))
    {
        return;
    }
    const unsigned int expr =
        EMBED_CALL(cli_span_parse, PythonPathsCtx, .py = args->py,
                   .span = EMBED_CALL(cli_purpose_lines_span.purpose_trim, CliPurposeLinesSpanCfg, .span = value));
    if (expr == CLI_PY_NONE)
    {
        return;
    }
    CliValues values = {args->py->values, 0u};
    if (EMBED_CALL(cli_reads_itself, PythonPathsCtx, .py = args->py, .value = value, .target = target))
    {
        for (unsigned int at = 0u; at < args->py->names; at += 1u)
        {
            const char *const name_at = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx,
                                                   .py = args->py, .at = args->py->name[at].name);
            if ((cellul.len(&(CatenaFinitaCfg){.src = name_at, .cap = CLI_POOL_BYTES}) != target.length) ||
                (memor.cmp(&(MemoriaCfg){.src = name_at, .other = target.at, .bytes = target.length}) != 0))
            {
                continue;
            }
            const CliValues was = args->py->name[at].values;
            const unsigned int mark = args->py->values;
            for (unsigned int one = 0u; one < was.count; one += 1u)
            {
                EMBED_CALL(cli_python_paths_out_internal.py_upward, CliPythonPathsOutCtx, .py = args->py,
                           .path = EMBED_CALL(cli_python_paths_at_internal.py_text, CliPythonPathsAtCtx, .py = args->py,
                                              .at = args->py->value[was.first + one]));
            }
            values = EMBED_CALL(cli_python_paths_first_internal.py_values_from, CliPythonPathsFirstCtx, .py = args->py,
                                .first = mark);
        }
    }
    else
    {
        values =
            EMBED_CALL(cli_python_paths_expr_internal.py_eval, CliPythonPathsExprCtx, .py = args->py, .expr = expr);
    }
    if (values.count != 0u)
    {
        EMBED_CALL(cli_name_set, PythonPathsCtx, .py = args->py, .name = target.at, .length = target.length,
                   .values = values);
    }
}

// the folders the script at `file`, `size` bytes of `text`, puts on `sys.path`, as it may write them, into the found
void cli_py_paths_in(const CliPythonPathsSizeCtx *args)
{
    if (!cli_python_paths_size_internal.py_read_state_alloc(args))
    {
        return;
    }
    // the call writes `__file__` with the system's separator, as Python gives it
    memor.cpy(&(MemoriaCfg){.dst = args->py->file,
                            .src = args->file,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = CLI_POOL_BYTES}) + 1u});
    EMBED_CALL(cli_text_size_from.swap, CliTextSizeFromCfg, .text_out = args->py->file,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->py->file, .cap = CLI_POOL_BYTES}), .from = '/',
               .to = g_cli_system_facts.path_separator);
    EMBED_CALL(cli_logical_lines, PythonPathsCtx, .py = args->py, .text = args->text, .size = args->size);
    for (unsigned int index = 0u; index < args->py->lines.count; index += 1u)
    {
        const CliSpan code = EMBED_CALL(
            cli_purpose_lines_span.purpose_trim, CliPurposeLinesSpanCfg,
            .span = (CliSpan){args->py->lines.text + args->py->lines.start[index], args->py->lines.length[index]});
        if (EMBED_CALL(cli_starts, PythonPathsCtx, .py = args->py, .span = code, .text = "for "))
        {
            EMBED_CALL(cli_for_read, PythonPathsCtx, .py = args->py,
                       .rest = (CliSpan){code.at + 4u, code.length - 4ULL});
            continue;
        }
        EMBED_CALL(cli_calls_read, PythonPathsCtx, .py = args->py, .code = code);
        if (EMBED_CALL(cli_starts, PythonPathsCtx, .py = args->py, .span = code, .text = "sys.path["))
        {
            const CliSpan rest = {code.at + 9u, code.length - 9ULL};
            const unsigned long long set =
                EMBED_CALL(cli_on_find, PythonPathsCtx, .py = args->py, .span = rest, .text = "] =");
            if (set < rest.length)
            {
                EMBED_CALL(cli_found_append, PythonPathsCtx, .py = args->py,
                           .span = EMBED_CALL(cli_purpose_lines_span.purpose_trim, CliPurposeLinesSpanCfg,
                                              .span = (CliSpan){rest.at + set + 3u, rest.length - set - 3ULL}));
            }
        }
        EMBED_CALL(cli_set_read, PythonPathsCtx, .py = args->py, .code = code);
    }
}
