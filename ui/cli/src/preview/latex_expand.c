// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_expand.c: a LaTeX text with its own macros expanded, before the layout reads it. A first walk reads each
// definition of the text into a table, sorted once by name. The later of two definitions of a name wins. A second walk
// writes the text with each use of a macro in its place, its arguments in the places of its parameters.
//
// The expansion keeps each newline of the text. A use of a macro whose arguments run over lines writes its newlines
// after its expansion. A newline inside a macro's body is a space. Thus a line of the expanded text is the line of the
// source. A comment goes, and its newline stays after LATEX_JOIN. The bodies of verbatim environments and of \verb stay
// as they are, and a comment environment keeps its newlines alone
#include "latex_internal.h"

#include "../text/sort.h"
#include "../text/text.h"

// the kinds of macro: a body that takes arguments, an operator's name, and an operator's name with limits. Then an
// environment with the code of its start and of its end
#define EXPAND_BODY 0u
#define EXPAND_OPERATOR 1u
#define EXPAND_OPERATOR_LIMITS 2u
#define EXPAND_ENVIRONMENT 3u

// One macro of the text: its name, and its bytes. An environment's name starts with a brace, which no command's name
// holds. Then its kind, its arguments, whether the first is optional, and the text of that one's default. Then its
// body, an environment's end code, and its place among the definitions. Each range is of the source's bytes
typedef struct
{
    char name[LATEX_NAME];
    unsigned int length;
    unsigned int kind;
    unsigned int args;
    int optional;
    unsigned int default_from;
    unsigned int default_to;
    unsigned int body_from;
    unsigned int body_to;
    unsigned int end_from;
    unsigned int end_to;
    unsigned int place;
} ExpandMacro;

static ExpandMacro s_macros[LATEX_MACROS];
static unsigned int s_macro_count;
// the source text that the definitions were read from, which the caller holds for the whole layout
static const char *s_source;

// The arguments of one use of a macro: each one's bytes, and how many. Also the arguments in force where they were
// read, which the parameters in them name
typedef struct ExpandArgs ExpandArgs;
struct ExpandArgs
{
    unsigned int from[LATEX_ARGS];
    unsigned int to[LATEX_ARGS];
    unsigned int count;
    const ExpandArgs *outer;
};

// the environments whose bodies the expansion keeps as they are, and the one whose body goes
static const char *const s_verbatims[6] = {"verbatim", "verbatim*", "lstlisting", "minted", "Verbatim", "comment"};

typedef struct
{
    char *out;
    unsigned long long *at;
    unsigned int from;
    unsigned int to;
    unsigned int name;
    unsigned int name_end;
    const ExpandArgs *outer;
    unsigned int depth;
    const char *bytes;
    unsigned long long length;
    int record;
    const ExpandMacro *macro;
    unsigned int *named_out;
} ExpandCtx;

// `length` bytes of `bytes` put after the expanded text, counted alone where `out` is NULL
EMBED_INLINE void expand_put(const ExpandCtx *args)
{
    if ((args->out != NULL) && (args->length != 0ULL))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->out + *args->at, .src = args->bytes, .bytes = (embed_word)args->length});
    }
    *args->at += args->length;
}

// the newlines of the source from `from` to before `to` put after the expanded text, at the top level alone
EMBED_INLINE void expand_newlines(const ExpandCtx *args)
{
    if (args->depth != 0u)
    {
        return;
    }
    const unsigned long long count =
        EMBED_CALL(cli_text_size_byte.count, CliTextSizeByteCfg, .text = g_cli_latex.text + args->from,
                   .size = args->to - args->from, .byte = '\n');
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = "\n", .length = 1ULL);
    }
}

// whether the name from `name` to before `name_end` is `bytes`
EMBED_INLINE int expand_named(const ExpandCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->bytes, .cap = LATEX_NAME});
    return ((args->name_end - args->name) == length) &&
           (memor.cmp(&(MemoriaCfg){
                .src = g_cli_latex.text + args->name, .other = args->bytes, .bytes = (embed_word)length}) == 0);
}

// the order of two macros: by name, then by place
static int expand_macro_order(const void *one, const void *other)
{
    const ExpandMacro *const left = (const ExpandMacro *)one;
    const ExpandMacro *const right = (const ExpandMacro *)other;
    const unsigned int shorter = (left->length < right->length) ? left->length : right->length;
    const int bytes = memor.cmp(&(MemoriaCfg){.src = left->name, .other = right->name, .bytes = shorter});
    if (bytes != 0)
    {
        return bytes;
    }
    if (left->length != right->length)
    {
        return (left->length < right->length) ? -1 : 1;
    }
    return (left->place < right->place) ? -1 : ((left->place > right->place) ? 1 : 0);
}

// the macro named by `bytes` of `length` bytes, NULL where the text defines none. A search by halves finds it
EMBED_INLINE const ExpandMacro *expand_macro_found(const ExpandCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = s_macro_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const ExpandMacro *const macro = &s_macros[middle];
        const unsigned int shorter = (macro->length < args->length) ? macro->length : (unsigned int)args->length;
        int order = memor.cmp(&(MemoriaCfg){.src = macro->name, .other = args->bytes, .bytes = shorter});
        order = (order != 0) ? order : ((macro->length < args->length) ? -1 : ((macro->length > args->length) ? 1 : 0));
        if (order == 0)
        {
            return macro;
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return NULL;
}

// the macro `macro` kept where the walk records and the table has room. Its name is `length` bytes of `bytes`, behind
// `name_end` bytes of a prefix of a brace for an environment
EMBED_INLINE void expand_recorded(const ExpandCtx *args)
{
    if (!args->record || (s_macro_count >= LATEX_MACROS) || (args->length + 1ULL >= LATEX_NAME))
    {
        return;
    }
    ExpandMacro *const kept = &s_macros[s_macro_count];
    *kept = *args->macro;
    const unsigned int prefix = (args->macro->kind == EXPAND_ENVIRONMENT) ? 1u : 0u;
    kept->name[0] = '{';
    memor.cpy(&(MemoriaCfg){.dst = kept->name + prefix, .src = args->bytes, .bytes = (embed_word)args->length});
    kept->length = prefix + (unsigned int)args->length;
    kept->place = s_macro_count;
    s_macro_count += 1u;
}

// the argument of one token or one group at `from`, its range into `range_out`: the place past it
static unsigned int expand_token(unsigned int from, unsigned int to, unsigned int range_out[2])
{
    const char *const text = g_cli_latex.text;
    const unsigned int at = latex_blank_end(from, to);
    if (at >= to)
    {
        range_out[0] = to;
        range_out[1] = to;
        return to;
    }
    if (text[at] == '{')
    {
        const unsigned int close = latex_group_end(at, to);
        range_out[0] = at + 1u;
        range_out[1] = close;
        return (close < to) ? close + 1u : to;
    }
    if (text[at] == '\\')
    {
        const unsigned int end = latex_name_end(at + 1u, to);
        range_out[0] = at;
        range_out[1] = end;
        return end;
    }
    unsigned long long bytes = 1ULL;
    (void)EMBED_CALL(utf8_at.character, Utf8AtCfg, .text = text, .at = at, .size = to, .length = &bytes);
    range_out[0] = at;
    // a character is at max four bytes
    range_out[1] = at + (unsigned int)bytes;
    return range_out[1];
}

// The definition whose command's name runs from `name` to before `name_end` read, and kept where `record`. The return
// is the place past it, LATEX_NONE where the command defines nothing. The name that it defines goes into `named_out`
// where that is not NULL
static unsigned int expand_definition(const ExpandCtx *args)
{
    const char *const text = g_cli_latex.text;
    const unsigned int to = args->to;
    unsigned int at = args->name_end;
    ExpandMacro macro = {.kind = EXPAND_BODY};
    unsigned int named[2] = {0u, 0u};
    if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "newcommand") ||
        EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "renewcommand") ||
        EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                   .bytes = "providecommand") ||
        EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                   .bytes = "DeclareRobustCommand"))
    {
        at = ((at < to) && (text[at] == '*')) ? at + 1u : at;
        unsigned int token[2] = {0u, 0u};
        at = expand_token(at, to, token);
        const unsigned int name_at = (text[token[0]] == '\\') ? token[0] : latex_blank_end(token[0], to);
        if ((name_at >= to) || (text[name_at] != '\\'))
        {
            return LATEX_NONE;
        }
        named[0] = name_at + 1u;
        named[1] = latex_name_end(named[0], to);
        unsigned int after = latex_blank_end(at, to);
        if ((after < to) && (text[after] == '['))
        {
            const unsigned int close = latex_bracket_end(after, to);
            const unsigned long long count = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = text,
                                                        .at = latex_blank_end(after + 1u, close), .size = close);
            macro.args = (count < LATEX_ARGS) ? (unsigned int)count : LATEX_ARGS;
            at = (close < to) ? close + 1u : to;
            after = latex_blank_end(at, to);
            if ((after < to) && (text[after] == '['))
            {
                const unsigned int last = latex_bracket_end(after, to);
                macro.optional = 1;
                macro.default_from = after + 1u;
                macro.default_to = last;
                at = (last < to) ? last + 1u : to;
            }
        }
        unsigned int body[2] = {0u, 0u};
        at = expand_token(at, to, body);
        macro.body_from = body[0];
        macro.body_to = body[1];
    }
    else if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "def") ||
             EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "gdef") ||
             EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "edef"))
    {
        at = latex_blank_end(at, to);
        if ((at >= to) || (text[at] != '\\'))
        {
            return LATEX_NONE;
        }
        named[0] = at + 1u;
        named[1] = latex_name_end(named[0], to);
        const unsigned int brace = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                            .text = text, .at = named[1], .size = to, .set = "{");
        const unsigned long long count = EMBED_CALL(cli_text_size_byte.count, CliTextSizeByteCfg,
                                                    .text = text + named[1], .size = brace - named[1], .byte = '#');
        macro.args = (count < LATEX_ARGS) ? (unsigned int)count : LATEX_ARGS;
        const unsigned int close = latex_group_end(brace, to);
        macro.body_from = (brace < to) ? brace + 1u : to;
        macro.body_to = close;
        at = (close < to) ? close + 1u : to;
    }
    else if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end, .bytes = "let"))
    {
        at = latex_blank_end(at, to);
        if ((at >= to) || (text[at] != '\\'))
        {
            return LATEX_NONE;
        }
        named[0] = at + 1u;
        named[1] = latex_name_end(named[0], to);
        at = latex_blank_end(named[1], to);
        at = ((at < to) && (text[at] == '=')) ? at + 1u : at;
        unsigned int body[2] = {0u, 0u};
        at = expand_token(at, to, body);
        macro.body_from = body[0];
        macro.body_to = body[1];
    }
    else if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                        .bytes = "DeclareMathOperator"))
    {
        macro.kind = ((at < to) && (text[at] == '*')) ? EXPAND_OPERATOR_LIMITS : EXPAND_OPERATOR;
        at = (macro.kind == EXPAND_OPERATOR_LIMITS) ? at + 1u : at;
        unsigned int token[2] = {0u, 0u};
        at = expand_token(at, to, token);
        const unsigned int name_at = (text[token[0]] == '\\') ? token[0] : latex_blank_end(token[0], to);
        if ((name_at >= to) || (text[name_at] != '\\'))
        {
            return LATEX_NONE;
        }
        named[0] = name_at + 1u;
        named[1] = latex_name_end(named[0], to);
        unsigned int body[2] = {0u, 0u};
        at = expand_token(at, to, body);
        macro.body_from = body[0];
        macro.body_to = body[1];
    }
    else if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                        .bytes = "newenvironment") ||
             EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                        .bytes = "renewenvironment"))
    {
        macro.kind = EXPAND_ENVIRONMENT;
        at = ((at < to) && (text[at] == '*')) ? at + 1u : at;
        at = expand_token(at, to, named);
        unsigned int after = latex_blank_end(at, to);
        if ((after < to) && (text[after] == '['))
        {
            const unsigned int close = latex_bracket_end(after, to);
            const unsigned long long count = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = text,
                                                        .at = latex_blank_end(after + 1u, close), .size = close);
            macro.args = (count < LATEX_ARGS) ? (unsigned int)count : LATEX_ARGS;
            at = (close < to) ? close + 1u : to;
            after = latex_blank_end(at, to);
            if ((after < to) && (text[after] == '['))
            {
                const unsigned int last = latex_bracket_end(after, to);
                macro.optional = 1;
                macro.default_from = after + 1u;
                macro.default_to = last;
                at = (last < to) ? last + 1u : to;
            }
        }
        unsigned int body[2] = {0u, 0u};
        at = expand_token(at, to, body);
        macro.body_from = body[0];
        macro.body_to = body[1];
        unsigned int end[2] = {0u, 0u};
        at = expand_token(at, to, end);
        macro.end_from = end[0];
        macro.end_to = end[1];
    }
    else
    {
        return LATEX_NONE;
    }
    EMBED_CALL(expand_recorded, ExpandCtx, .record = args->record, .macro = &macro, .bytes = text + named[0],
               .length = named[1] - named[0]);
    if (args->named_out != NULL)
    {
        args->named_out[0] = named[0];
        args->named_out[1] = named[1];
    }
    return at;
}

// the place past the verbatim environment `bytes` whose \begin starts at `from`. Its body goes out where `length` is 1,
// or its newlines alone where it is 0. LATEX_NONE where the environment is no verbatim one
static unsigned int expand_verbatim(const ExpandCtx *args)
{
    const char *const text = g_cli_latex.text;
    unsigned int at = latex_blank_end(args->name_end, args->to);
    if ((at >= args->to) || (text[at] != '{'))
    {
        return LATEX_NONE;
    }
    const unsigned int close = latex_group_end(at, args->to);
    const unsigned int env = at + 1u;
    for (unsigned int kind = 0u; kind < sizeof(s_verbatims) / sizeof(s_verbatims[0]); kind += 1u)
    {
        if (!EMBED_CALL(expand_named, ExpandCtx, .name = env, .name_end = close, .bytes = s_verbatims[kind]))
        {
            continue;
        }
        char ending[LATEX_NEEDLE];
        const unsigned int length = close - env;
        memor.cpy(&(MemoriaCfg){.dst = ending, .src = "\\end{", .bytes = 5u});
        memor.cpy(&(MemoriaCfg){.dst = ending + 5u, .src = text + env, .bytes = length});
        ending[5u + length] = '}';
        ending[6u + length] = '\0';
        const char *const found = cellul.find(&(CatenaFinitaCfg){.src = text + close,
                                                                 .cap = args->to - close,
                                                                 .other = ending,
                                                                 .other_cap = LATEX_NEEDLE - 8u,
                                                                 .other_len = 6u + length});
        // a place inside the text is far inside what a word holds
        const unsigned int end = (found != NULL) ? (unsigned int)(found - text) + length + 6u : args->to;
        if (kind == 5u)
        {
            EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from, .to = end,
                       .depth = args->depth);
        }
        else
        {
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                       .length = end - args->from);
        }
        return end;
    }
    return LATEX_NONE;
}

static void expand_range(const ExpandCtx *args);

// the arguments of a use of `macro` read from `from`, into `margs_out`: the place past them
static unsigned int expand_arguments(const ExpandCtx *args, ExpandArgs *margs_out)
{
    const char *const text = g_cli_latex.text;
    const ExpandMacro *const macro = args->macro;
    unsigned int at = args->from;
    unsigned int arg = 0u;
    margs_out->count = macro->args;
    margs_out->outer = args->outer;
    if (macro->optional && (macro->args != 0u))
    {
        const unsigned int after = latex_blank_end(at, args->to);
        if ((after < args->to) && (text[after] == '['))
        {
            const unsigned int close = latex_bracket_end(after, args->to);
            margs_out->from[0] = after + 1u;
            margs_out->to[0] = close;
            at = (close < args->to) ? close + 1u : args->to;
        }
        else
        {
            margs_out->from[0] = macro->default_from;
            margs_out->to[0] = macro->default_to;
        }
        arg = 1u;
    }
    for (; arg < macro->args; arg += 1u)
    {
        unsigned int range[2] = {0u, 0u};
        at = expand_token(at, args->to, range);
        margs_out->from[arg] = range[0];
        margs_out->to[arg] = range[1];
    }
    return at;
}

// the command whose backslash is at `from` written out: a macro expanded, a definition taken out, a verbatim body
// kept. The place past it
static unsigned int expand_command(const ExpandCtx *args)
{
    const char *const text = g_cli_latex.text;
    const unsigned int name = args->from + 1u;
    const unsigned int name_end = latex_name_end(name, args->to);
    const int word = (name_end > name) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)text[name]});
    if (!word)
    {
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                   .length = name_end - args->from);
        return name_end;
    }
    const int begin = EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "begin");
    const int end = EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "end");
    if (begin)
    {
        const unsigned int verbatim = expand_verbatim(&(ExpandCtx){.out = args->out,
                                                                   .at = args->at,
                                                                   .from = args->from,
                                                                   .to = args->to,
                                                                   .name_end = name_end,
                                                                   .depth = args->depth});
        if (verbatim != LATEX_NONE)
        {
            return verbatim;
        }
    }
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "verb"))
    {
        const unsigned int open = ((name_end < args->to) && (text[name_end] == '*')) ? name_end + 1u : name_end;
        if (open < args->to)
        {
            const char delimiter[2] = {text[open], '\0'};
            const unsigned int close =
                (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                         .at = open + 1u, .size = args->to, .set = delimiter);
            const unsigned int past = (close < args->to) ? close + 1u : args->to;
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                       .length = past - args->from);
            return past;
        }
    }
    unsigned int named[2] = {0u, 0u};
    const unsigned int defined = expand_definition(
        &(ExpandCtx){.to = args->to, .name = name, .name_end = name_end, .record = 0, .named_out = named});
    if (defined != LATEX_NONE)
    {
        // A definition of \arraystretch stays in the text. The layout reads it where it stands, and the end of its
        // group takes it back. Every other definition leaves its newlines alone
        if (EMBED_CALL(expand_named, ExpandCtx, .name = named[0], .name_end = named[1], .bytes = "arraystretch"))
        {
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                       .length = defined - args->from);
        }
        else
        {
            EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from, .to = defined,
                       .depth = args->depth);
        }
        return defined;
    }
    // an environment of the text's own: its name read from its braces, the macro found under the brace's prefix
    char key[LATEX_NAME];
    unsigned int key_length = name_end - name;
    unsigned int after = name_end;
    if ((begin || end) && (args->depth < LATEX_DEPTH))
    {
        unsigned int env[2] = {0u, 0u};
        const unsigned int past = expand_token(name_end, args->to, env);
        if ((env[1] > env[0]) && ((env[1] - env[0]) + 1u < LATEX_NAME))
        {
            key[0] = '{';
            memor.cpy(&(MemoriaCfg){.dst = key + 1, .src = text + env[0], .bytes = env[1] - env[0]});
            key_length = (env[1] - env[0]) + 1u;
            const ExpandMacro *const macro =
                EMBED_CALL(expand_macro_found, ExpandCtx, .bytes = key, .length = key_length);
            if (macro != NULL)
            {
                ExpandArgs margs = {.count = 0u};
                after = begin ? expand_arguments(
                                    &(ExpandCtx){.from = past, .to = args->to, .macro = macro, .outer = args->outer},
                                    &margs)
                              : past;
                expand_range(&(ExpandCtx){.out = args->out,
                                          .at = args->at,
                                          .from = begin ? macro->body_from : macro->end_from,
                                          .to = begin ? macro->body_to : macro->end_to,
                                          .outer = &margs,
                                          .depth = args->depth + 1u});
                EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from,
                           .to = after, .depth = args->depth);
                return after;
            }
        }
    }
    const ExpandMacro *const macro =
        (args->depth < LATEX_DEPTH)
            ? EMBED_CALL(expand_macro_found, ExpandCtx, .bytes = text + name, .length = name_end - name)
            : NULL;
    if ((macro == NULL) || (macro->kind == EXPAND_ENVIRONMENT))
    {
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                   .length = name_end - args->from);
        return name_end;
    }
    ExpandArgs margs = {.count = 0u};
    after =
        expand_arguments(&(ExpandCtx){.from = name_end, .to = args->to, .macro = macro, .outer = args->outer}, &margs);
    if (macro->kind == EXPAND_BODY)
    {
        expand_range(&(ExpandCtx){.out = args->out,
                                  .at = args->at,
                                  .from = macro->body_from,
                                  .to = macro->body_to,
                                  .outer = &margs,
                                  .depth = args->depth + 1u});
    }
    else
    {
        const char *const opened = (macro->kind == EXPAND_OPERATOR_LIMITS) ? "\\operatorname*{" : "\\operatorname{";
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = opened,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = opened, .cap = LATEX_NAME}));
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + macro->body_from,
                   .length = macro->body_to - macro->body_from);
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = "}", .length = 1ULL);
    }
    // a control word eats the spaces after it, where it takes no argument
    if (macro->args == 0u)
    {
        after = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text,
                                         .at = after, .size = args->to, .set = " \t");
    }
    EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from, .to = after,
               .depth = args->depth);
    return after;
}

// the text from `from` to before `to` written out, `depth` macros deep, with the arguments `outer` in the places of
// its parameters
static void expand_range(const ExpandCtx *args)
{
    const char *const text = g_cli_latex.text;
    const char *const set = (args->depth == 0u) ? "\\%" : "\\%#\n";
    unsigned int at = args->from;
    while (at < args->to)
    {
        const unsigned int next = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                           .text = text, .at = at, .size = args->to, .set = set);
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + at, .length = next - at);
        if (next >= args->to)
        {
            return;
        }
        const char byte = text[next];
        if (byte == '%')
        {
            const unsigned int line_end =
                (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                         .at = next, .size = args->to, .set = "\n");
            if ((line_end < args->to) && (args->depth == 0u))
            {
                EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = "\x1f\n", .length = 2ULL);
            }
            at = (line_end < args->to) ? line_end + 1u : args->to;
            at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text,
                                          .at = at, .size = args->to, .set = " \t");
        }
        else if (byte == '\n')
        {
            const unsigned int after =
                (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = text,
                                         .at = next + 1u, .size = args->to, .set = " \t");
            const int blank = (after < args->to) && (text[after] == '\n');
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = blank ? " \\par " : " ",
                       .length = blank ? 6ULL : 1ULL);
            at = blank ? (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                  .text = text, .at = after, .size = args->to, .set = " \t\n")
                       : next + 1u;
        }
        else if (byte == '#')
        {
            const char digit = (next + 1u < args->to) ? text[next + 1u] : '\0';
            const ExpandArgs *const outer = args->outer;
            if ((outer != NULL) && (digit >= '1') && (digit <= '9') && ((unsigned int)(digit - '1') < outer->count))
            {
                // a digit's value is below nine
                const unsigned int index = (unsigned int)(digit - '1');
                expand_range(&(ExpandCtx){.out = args->out,
                                          .at = args->at,
                                          .from = outer->from[index],
                                          .to = outer->to[index],
                                          .outer = outer->outer,
                                          .depth = args->depth + 1u});
                at = next + 2u;
            }
            else
            {
                EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = "#", .length = 1ULL);
                at = (digit == '#') ? next + 2u : next + 1u;
            }
        }
        else
        {
            at = expand_command(&(ExpandCtx){.out = args->out,
                                             .at = args->at,
                                             .from = next,
                                             .to = args->to,
                                             .outer = args->outer,
                                             .depth = args->depth});
        }
    }
}

void latex_definitions_read(const char *text, unsigned int length)
{
    g_cli_latex.text = text;
    g_cli_latex.length = length;
    s_macro_count = 0u;
    unsigned int at = 0u;
    while (at < length)
    {
        at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text, .at = at,
                                      .size = length, .set = "\\%");
        if (at >= length)
        {
            break;
        }
        if (text[at] == '%')
        {
            at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                          .at = at, .size = length, .set = "\n");
            continue;
        }
        const unsigned int name = at + 1u;
        const unsigned int name_end = latex_name_end(name, length);
        if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "begin"))
        {
            unsigned long long skipped = 0ULL;
            const unsigned int verbatim = expand_verbatim(
                &(ExpandCtx){.at = &skipped, .from = at, .to = length, .name_end = name_end, .depth = 1u});
            if (verbatim != LATEX_NONE)
            {
                at = verbatim;
                continue;
            }
        }
        const unsigned int defined =
            expand_definition(&(ExpandCtx){.to = length, .name = name, .name_end = name_end, .record = 1});
        at = (defined != LATEX_NONE) ? defined : name_end;
    }
    EMBED_CALL(cli_sort, CliSortCfg, .base = s_macros, .count = s_macro_count, .size = sizeof(s_macros[0]),
               .order = expand_macro_order);
    // of two definitions of a name, the later stays
    unsigned int kept = 0u;
    for (unsigned int place = 0u; place < s_macro_count; place += 1u)
    {
        const int later = (place + 1u < s_macro_count) && (s_macros[place].length == s_macros[place + 1u].length) &&
                          (memor.cmp(&(MemoriaCfg){.src = s_macros[place].name,
                                                   .other = s_macros[place + 1u].name,
                                                   .bytes = s_macros[place].length}) == 0);
        if (!later)
        {
            s_macros[kept] = s_macros[place];
            kept += 1u;
        }
    }
    s_macro_count = kept;
    s_source = text;
}

const char *latex_macro_body(const char *name, unsigned int length, unsigned int *length_out)
{
    const ExpandMacro *const macro = EMBED_CALL(expand_macro_found, ExpandCtx, .bytes = name, .length = length);
    if ((macro == NULL) || (s_source == NULL) || (macro->body_to < macro->body_from))
    {
        *length_out = 0u;
        return NULL;
    }
    *length_out = macro->body_to - macro->body_from;
    return s_source + macro->body_from;
}

unsigned long long latex_expanded(const char *text, unsigned int length, char *out)
{
    g_cli_latex.text = text;
    g_cli_latex.length = length;
    unsigned long long at = 0ULL;
    expand_range(&(ExpandCtx){.out = out, .at = &at, .from = 0u, .to = length, .outer = NULL, .depth = 0u});
    return at;
}
