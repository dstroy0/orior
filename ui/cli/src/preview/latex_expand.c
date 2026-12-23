// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_expand.c: a LaTeX text with its own macros expanded, before the layout reads it. A first walk reads each
// definition of the text into a table, sorted once by name. The later of two definitions of a name wins. A second walk
// writes the text with each use of a macro in its place, its arguments in the places of its parameters.
//
// The options of a class and of a package work as LaTeX's do. The join marks the text of each class and package with
// its name and the options of its command. `\DeclareOption` keeps the code of an option of the file that the walk is
// in. `\ExecuteOptions` runs the code of each option that it names. `\ProcessOptions` runs the code of each option that
// the file declares and takes, in the order of the declarations. A file takes its own options, the options of the
// class, and the options that `\PassOptionsToPackage` and `\PassOptionsToClass` pass to it.
//
// `\@curroptions` in the text of a file writes the options passed to that file, then its own.
// `\@ifclassloaded` runs its second argument where the text loads the class of its first, else its third.
//
// In the first walk the definitions in that code count where it runs. In the second walk the code goes out in the
// place of the command.
//
// The expansion keeps each newline of the text. A use of a macro whose arguments run over lines writes its newlines
// after its expansion. A newline inside a macro's body is a space. Thus a line of the expanded text is the line of the
// source. A comment goes, and its newline stays after LATEX_JOIN. The bodies of verbatim environments and of \verb stay
// as they are, and a comment environment keeps its newlines alone
#include "latex_internal.h"

#include "../../../../includes/text/text.h"
#include "../text/sort.h"

// the kinds of macro: a body that takes arguments, an operator's name, and an operator's name with limits. Then an
// environment with the code of its start and of its end, and the code of an option of a class or a package
#define EXPAND_BODY 0u
#define EXPAND_OPERATOR 1u
#define EXPAND_OPERATOR_LIMITS 2u
#define EXPAND_ENVIRONMENT 3u
#define EXPAND_OPTION 4u

// The name of an option is a bracket, the name of its file, a slash and its own name, as [article/11pt. No command's
// name holds a bracket. The most options that one \ProcessOptions runs
#define EXPAND_OPTIONS 64u
// the most option lists that \PassOptionsToPackage and \PassOptionsToClass keep for the files that load later
#define EXPAND_PASSED 32u

// One file whose text the walk is in, as the join marks it: the range of its name and of its options
typedef struct
{
    unsigned int name[2];
    unsigned int options[2];
} ExpandFile;

// The options of one walk. They are the files that it is in, how deep, and the options of the class. Then the names of
// the classes that the text loads, and their count. Then the option lists passed to files that load later, and their
// count. Each range is of the text of the walk
static ExpandFile s_files[LATEX_INCLUDE_DEPTH];
static unsigned int s_file_depth;
static unsigned int s_class_options[2];
static unsigned int s_classes[LATEX_INCLUDE_DEPTH][2];
static unsigned int s_class_count;
static ExpandFile s_passed[EXPAND_PASSED];
static unsigned int s_passed_count;
// whether the sort put the table of macros in order, so that a search goes by halves. Then how many option codes deep
// the first walk is
static int s_sorted;
static unsigned int s_walk_depth;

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
// the source text that the first walk reads the definitions from, which the caller holds for the whole layout
static const char *s_source;

// The arguments of one use of a macro: each one's bytes, and how many. Also the arguments in force where the walk
// reads them, which the parameters in them name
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
        EMBED_CALL(text_size_byte.count, TextSizeByteCfg, .text = g_cli_latex.text + args->from,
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
    const embed_iword bytes = memor.cmp(&(MemoriaCfg){.src = left->name, .other = right->name, .bytes = shorter});
    if (bytes != 0)
    {
        return (bytes > 0) ? 1 : -1;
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
        embed_iword order = memor.cmp(&(MemoriaCfg){.src = macro->name, .other = args->bytes, .bytes = shorter});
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

// the macro named by `length` bytes of `bytes`, NULL where none is. Before the sort, the search finds the later of
// two definitions of the name
static const ExpandMacro *expand_macro_any(const char *bytes, unsigned int length)
{
    if (s_sorted)
    {
        return EMBED_CALL(expand_macro_found, ExpandCtx, .bytes = bytes, .length = length);
    }
    for (unsigned int at = s_macro_count; at != 0u; at -= 1u)
    {
        const ExpandMacro *const macro = &s_macros[at - 1u];
        if ((macro->length == length) &&
            (memor.cmp(&(MemoriaCfg){.src = macro->name, .other = bytes, .bytes = length}) == 0))
        {
            return macro;
        }
    }
    return NULL;
}

// The next name of the list from `at` to before `to` of the text, split at its commas. Its range without the blanks
// about it goes into `item_out`. The return is the place past its comma
static unsigned int expand_list_next(unsigned int at, unsigned int to, unsigned int item_out[2])
{
    const char *const text = g_cli_latex.text;
    const unsigned int start = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                        .text = text, .at = at, .size = to, .set = " \t\n");
    const unsigned int comma = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                        .at = start, .size = to, .set = ", \t\n");
    item_out[0] = start;
    item_out[1] = comma;
    const unsigned int after = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                        .at = comma, .size = to, .set = ",");
    return (after < to) ? after + 1u : to;
}

// whether the list `list` of the text names `length` bytes of `bytes`
static int expand_listed(const unsigned int list[2], const char *bytes, unsigned int length)
{
    for (unsigned int at = list[0]; at < list[1];)
    {
        unsigned int item[2];
        at = expand_list_next(at, list[1], item);
        if (((item[1] - item[0]) == length) &&
            (memor.cmp(&(MemoriaCfg){.src = g_cli_latex.text + item[0], .other = bytes, .bytes = length}) == 0))
        {
            return 1;
        }
    }
    return 0;
}

// The name of the option named by `length` bytes of `bytes` of the file that the walk is in, into `key_out` of
// LATEX_NAME. The result is its length, 0 where it passes the bound of a name
static unsigned int expand_option_key(const char *bytes, unsigned int length, char *key_out)
{
    const ExpandFile *const file = (s_file_depth != 0u) ? &s_files[s_file_depth - 1u] : NULL;
    const unsigned int file_length = (file != NULL) ? file->name[1] - file->name[0] : 0u;
    if (2u + file_length + length >= LATEX_NAME)
    {
        return 0u;
    }
    key_out[0] = '[';
    if (file != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = key_out + 1, .src = g_cli_latex.text + file->name[0], .bytes = file_length});
    }
    key_out[1u + file_length] = '/';
    memor.cpy(&(MemoriaCfg){.dst = key_out + 2u + file_length, .src = bytes, .bytes = length});
    return 2u + file_length + length;
}

// The group or the bracket at `from` read into `range_out`, where the byte there is `open`. The return is the place
// past it, or `from` with an empty range where none is there
static unsigned int expand_delimited(unsigned int from, unsigned int to, char open, unsigned int range_out[2])
{
    const unsigned int at = latex_blank_end(from, to);
    range_out[0] = from;
    range_out[1] = from;
    if ((at >= to) || (g_cli_latex.text[at] != open))
    {
        return from;
    }
    const unsigned int close = (open == '[') ? latex_bracket_end(at, to) : latex_group_end(at, to);
    range_out[0] = at + 1u;
    range_out[1] = close;
    return (close < to) ? close + 1u : to;
}

// The call reads the command from `name` to before `name_end` as a mark of the join, where it is one. The mark
// \@pushfilename[options]{name} starts the text of a file, and \@popfilename ends it. The return is the place past
// it, LATEX_NONE where the command is no mark
static unsigned int expand_mark(unsigned int name, unsigned int name_end, unsigned int to)
{
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "@popfilename"))
    {
        s_file_depth -= (s_file_depth != 0u) ? 1u : 0u;
        return name_end;
    }
    if (!EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "@pushfilename"))
    {
        return LATEX_NONE;
    }
    ExpandFile file;
    unsigned int at = expand_delimited(name_end, to, '[', file.options);
    at = expand_delimited(at, to, '{', file.name);
    if (s_file_depth < LATEX_INCLUDE_DEPTH)
    {
        s_files[s_file_depth] = file;
        s_file_depth += 1u;
    }
    return at;
}

// The options that the command from `name` to before `name_end` passes on or takes, read, where it does. A class
// that the text loads keeps its options for every file. \PassOptionsToPackage and \PassOptionsToClass keep theirs
// for each file that they name. The return is the place past a command that passes, `name_end` for a class, and
// LATEX_NONE for any other
static unsigned int expand_options_kept(unsigned int name, unsigned int name_end, unsigned int to)
{
    if (latex_command_reads(g_cli_latex.text + name, name_end - name) == LATEX_READS_CLASS)
    {
        unsigned int class_name[2];
        (void)expand_delimited(expand_delimited(name_end, to, '[', s_class_options), to, '{', class_name);
        if (s_class_count < LATEX_INCLUDE_DEPTH)
        {
            s_classes[s_class_count][0] = class_name[0];
            s_classes[s_class_count][1] = class_name[1];
            s_class_count += 1u;
        }
        return name_end;
    }
    if (!EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "PassOptionsToPackage") &&
        !EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "PassOptionsToClass"))
    {
        return LATEX_NONE;
    }
    unsigned int options[2];
    unsigned int names[2];
    const unsigned int past = expand_delimited(expand_delimited(name_end, to, '{', options), to, '{', names);
    for (unsigned int at = names[0]; (at < names[1]) && (s_passed_count < EXPAND_PASSED);)
    {
        unsigned int item[2];
        at = expand_list_next(at, names[1], item);
        if (item[1] > item[0])
        {
            s_passed[s_passed_count] = (ExpandFile){.name = {item[0], item[1]}, .options = {options[0], options[1]}};
            s_passed_count += 1u;
        }
    }
    return past;
}

// whether the two ranges `one` and `other` of the text of the walk hold the same bytes
static int expand_ranges_same(const unsigned int one[2], const unsigned int other[2])
{
    const unsigned int length = one[1] - one[0];
    return ((other[1] - other[0]) == length) && (memor.cmp(&(MemoriaCfg){.src = g_cli_latex.text + one[0],
                                                                         .other = g_cli_latex.text + other[0],
                                                                         .bytes = length}) == 0);
}

// whether the file that the walk is in takes the option named by `length` bytes of `bytes`. It takes its own options,
// the options passed to it and the options of the class
static int expand_option_taken(const char *bytes, unsigned int length)
{
    const ExpandFile *const file = (s_file_depth != 0u) ? &s_files[s_file_depth - 1u] : NULL;
    int taken = expand_listed(s_class_options, bytes, length) ||
                ((file != NULL) && expand_listed(file->options, bytes, length));
    for (unsigned int at = 0u; !taken && (file != NULL) && (at < s_passed_count); at += 1u)
    {
        taken = expand_ranges_same(s_passed[at].name, file->name) &&
                expand_listed(s_passed[at].options, bytes, length);
    }
    return taken;
}

// the order of two options by their places among the definitions
static int expand_option_order(const void *one, const void *other)
{
    const ExpandMacro *const left = *(const ExpandMacro *const *)one;
    const ExpandMacro *const right = *(const ExpandMacro *const *)other;
    return (left->place < right->place) ? -1 : ((left->place > right->place) ? 1 : 0);
}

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
            const unsigned long long count = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text,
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
        const unsigned int brace = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                            .text = text, .at = named[1], .size = to, .set = "{");
        const unsigned long long count = EMBED_CALL(text_size_byte.count, TextSizeByteCfg, .text = text + named[1],
                                                    .size = brace - named[1], .byte = '#');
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
            const unsigned long long count = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text,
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
    else if (EMBED_CALL(expand_named, ExpandCtx, .name = args->name, .name_end = args->name_end,
                        .bytes = "DeclareOption"))
    {
        // the option of the file that the walk is in, or with a star the code of each option that it does not declare
        macro.kind = EXPAND_OPTION;
        unsigned int option[2] = {at, at};
        if ((at < to) && (text[at] == '*'))
        {
            option[1] = at + 1u;
            at += 1u;
        }
        else
        {
            at = expand_token(at, to, option);
        }
        unsigned int body[2] = {0u, 0u};
        at = expand_token(at, to, body);
        macro.body_from = body[0];
        macro.body_to = body[1];
        char key[LATEX_NAME];
        const unsigned int key_length = expand_option_key(text + option[0], option[1] - option[0], key);
        if (key_length != 0u)
        {
            EMBED_CALL(expand_recorded, ExpandCtx, .record = args->record, .macro = &macro, .bytes = key,
                       .length = key_length);
        }
        if (args->named_out != NULL)
        {
            args->named_out[0] = option[0];
            args->named_out[1] = option[0];
        }
        return at;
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

static void definitions_walked(unsigned int from, unsigned int to);

// The code from `from` to before `to` run. The first walk reads its definitions, and the second writes it out
static void expand_code_run(const ExpandCtx *args, unsigned int from, unsigned int to)
{
    if (args->record)
    {
        definitions_walked(from, to);
        return;
    }
    if (args->depth < LATEX_DEPTH)
    {
        expand_range(&(ExpandCtx){
            .out = args->out, .at = args->at, .from = from, .to = to, .outer = NULL, .depth = args->depth + 1u});
    }
}

// The code of the option `option` run
static void expand_option_run(const ExpandCtx *args, const ExpandMacro *option)
{
    expand_code_run(args, option->body_from, option->body_to);
}

// The options of the file that the walk is in written out, with a comma between two lists. The options passed to the
// file go first, and its own go last, as the later of two options wins
static void expand_options_written(const ExpandCtx *args)
{
    if (args->record || (s_file_depth == 0u))
    {
        return;
    }
    const ExpandFile *const file = &s_files[s_file_depth - 1u];
    for (unsigned int at = 0u; at < s_passed_count; at += 1u)
    {
        if (expand_ranges_same(s_passed[at].name, file->name))
        {
            expand_code_run(args, s_passed[at].options[0], s_passed[at].options[1]);
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = ",", .length = 1ULL);
        }
    }
    expand_code_run(args, file->options[0], file->options[1]);
}

// \@ifclassloaded from `name_end`, with the name of a class and two codes. The first code runs where the text loads
// that class, and the second runs where it does not. The return is the place past them
static unsigned int expand_ifclassloaded(const ExpandCtx *args, unsigned int name_end)
{
    unsigned int class_name[2];
    unsigned int code[2][2];
    unsigned int past = expand_delimited(name_end, args->to, '{', class_name);
    past = expand_delimited(past, args->to, '{', code[0]);
    past = expand_delimited(past, args->to, '{', code[1]);
    int loaded = 0;
    for (unsigned int at = 0u; !loaded && (at < s_class_count); at += 1u)
    {
        loaded = expand_ranges_same(s_classes[at], class_name);
    }
    const unsigned int *const run = loaded ? code[0] : code[1];
    expand_code_run(args, run[0], run[1]);
    return past;
}

// The code of each option of the list `list` of the file that the walk is in run, in the order of the list. The name
// of a macro in the list stands for the list that its body holds, where `macros` is 1
static void expand_list_run(const ExpandCtx *args, const unsigned int list[2], int macros)
{
    const char *const text = g_cli_latex.text;
    for (unsigned int at = list[0]; at < list[1];)
    {
        unsigned int item[2];
        at = expand_list_next(at, list[1], item);
        if (item[1] <= item[0])
        {
            continue;
        }
        if (text[item[0]] == '\\')
        {
            const ExpandMacro *const macro =
                macros ? expand_macro_any(text + item[0] + 1u, item[1] - item[0] - 1u) : NULL;
            if ((macro != NULL) && (macro->kind == EXPAND_BODY))
            {
                const unsigned int body[2] = {macro->body_from, macro->body_to};
                expand_list_run(args, body, 0);
            }
            continue;
        }
        char key[LATEX_NAME];
        const unsigned int key_length = expand_option_key(text + item[0], item[1] - item[0], key);
        const ExpandMacro *const option = (key_length != 0u) ? expand_macro_any(key, key_length) : NULL;
        if ((option != NULL) && (option->kind == EXPAND_OPTION))
        {
            expand_option_run(args, option);
        }
    }
}

// whether the name of the macro `macro` starts with the `length` bytes of `prefix`
static int expand_prefixed(const ExpandMacro *macro, const char *prefix, unsigned int length)
{
    return (macro->length >= length) &&
           (memor.cmp(&(MemoriaCfg){.src = macro->name, .other = prefix, .bytes = length}) == 0);
}

// \ProcessOptions, or \ProcessOptions* with a star, from `name_end`. The code of each option that the file that the
// walk is in declares and takes runs, in the order of the declarations. A \relax after the command goes with it. The
// return is the place past it
static unsigned int expand_process(const ExpandCtx *args, unsigned int name_end)
{
    const char *const text = g_cli_latex.text;
    unsigned int past = ((name_end < args->to) && (text[name_end] == '*')) ? name_end + 1u : name_end;
    const unsigned int relax = latex_blank_end(past, args->to);
    if ((relax < args->to) && (text[relax] == '\\') &&
        EMBED_CALL(expand_named, ExpandCtx, .name = relax + 1u, .name_end = latex_name_end(relax + 1u, args->to),
                   .bytes = "relax"))
    {
        past = latex_name_end(relax + 1u, args->to);
    }
    char prefix[LATEX_NAME];
    const unsigned int prefix_length = expand_option_key("", 0u, prefix);
    if (prefix_length == 0u)
    {
        return past;
    }
    // The declared options of the file. In the sorted table they follow each other from the first name not below the
    // prefix. A search by halves finds that name
    const ExpandMacro *found[EXPAND_OPTIONS];
    unsigned int count = 0u;
    unsigned int at = 0u;
    if (s_sorted)
    {
        unsigned int high = s_macro_count;
        while (at < high)
        {
            const unsigned int middle = at + ((high - at) / 2u);
            const ExpandMacro *const macro = &s_macros[middle];
            const unsigned int shorter = (macro->length < prefix_length) ? macro->length : prefix_length;
            const embed_iword order = memor.cmp(&(MemoriaCfg){.src = macro->name, .other = prefix, .bytes = shorter});
            if ((order < 0) || ((order == 0) && (macro->length < prefix_length)))
            {
                at = middle + 1u;
            }
            else
            {
                high = middle;
            }
        }
    }
    for (; (at < s_macro_count) && (count < EXPAND_OPTIONS); at += 1u)
    {
        const int prefixed = expand_prefixed(&s_macros[at], prefix, prefix_length);
        if (s_sorted && !prefixed)
        {
            break;
        }
        if (prefixed && (s_macros[at].kind == EXPAND_OPTION))
        {
            found[count] = &s_macros[at];
            count += 1u;
        }
    }
    EMBED_CALL(cli_sort, CliSortCfg, .base = found, .count = count, .size = sizeof(found[0]),
               .order = expand_option_order);
    for (unsigned int option = 0u; option < count; option += 1u)
    {
        const char *const name = found[option]->name + prefix_length;
        const unsigned int length = found[option]->length - prefix_length;
        if (((length != 1u) || (name[0] != '*')) && expand_option_taken(name, length))
        {
            expand_option_run(args, found[option]);
        }
    }
    return past;
}

// \ifcase from `name_end`, with its number, its branches split by \or, an \else and the \fi that ends it. A macro
// stands for the number that its body holds, and a \relax after the number goes. The branch of the number goes out,
// else the branch after \else, and the rest gives its newlines alone. Each \if inside a branch ends at its own \fi.
// The return is the place past the \fi
static unsigned int expand_ifcase(const ExpandCtx *args, unsigned int name_end)
{
    const char *const text = g_cli_latex.text;
    const unsigned int to = args->to;
    unsigned int at = latex_blank_end(name_end, to);
    unsigned int number_at = at;
    if ((at < to) && (text[at] == '\\'))
    {
        const unsigned int macro_end = latex_name_end(at + 1u, to);
        const ExpandMacro *const macro = expand_macro_any(text + at + 1u, macro_end - at - 1u);
        number_at = (macro != NULL) ? latex_blank_end(macro->body_from, macro->body_to) : at;
        at = macro_end;
    }
    else
    {
        at = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                      .size = to, .set = "0123456789");
    }
    const unsigned int relax = latex_blank_end(at, to);
    if ((relax < to) && (text[relax] == '\\') &&
        EMBED_CALL(expand_named, ExpandCtx, .name = relax + 1u, .name_end = latex_name_end(relax + 1u, to),
                   .bytes = "relax"))
    {
        at = latex_name_end(relax + 1u, to);
    }
    const unsigned long long number =
        (number_at < to) && (text[number_at] >= '0') && (text[number_at] <= '9')
            ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = number_at, .size = to)
            : 0ULL;
    unsigned int chosen[2] = {at, at};
    int selected = 0;
    int otherwise = 0;
    unsigned long long branch = 0ULL;
    unsigned int start = at;
    unsigned int depth = 0u;
    unsigned int past = to;
    unsigned int walk = at;
    while (walk < to)
    {
        walk = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = walk,
                                        .size = to, .set = "\\");
        if (walk >= to)
        {
            break;
        }
        const unsigned int name = walk + 1u;
        const unsigned int end = latex_name_end(name, to);
        const int fi = EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = end, .bytes = "fi");
        const int other = EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = end, .bytes = "else");
        const int split =
            (depth == 0u) &&
            (fi || other || EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = end, .bytes = "or"));
        if (split)
        {
            // the branch that ends here is that of the number, or the branch after \else where none was
            if (!selected && (otherwise || (branch == number)))
            {
                chosen[0] = start;
                chosen[1] = walk;
                selected = 1;
            }
            otherwise = other;
            branch += 1ULL;
            start = end;
            if (fi)
            {
                past = end;
                break;
            }
        }
        else if (fi)
        {
            depth -= 1u;
        }
        else if ((end >= name + 2u) && (text[name] == 'i') && (text[name + 1u] == 'f'))
        {
            depth += 1u;
        }
        walk = end;
    }
    EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from, .to = chosen[0],
               .depth = args->depth);
    expand_range(&(ExpandCtx){.out = args->out,
                              .at = args->at,
                              .from = chosen[0],
                              .to = chosen[1],
                              .outer = args->outer,
                              .depth = args->depth});
    EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = chosen[1], .to = past,
               .depth = args->depth);
    return past;
}

// The commands of the options read, where the command from `name` to before `name_end` is one. Those are the marks of
// the join, and the commands that pass options or load a class. \ExecuteOptions, \ProcessOptions, \@curroptions and
// \@ifclassloaded are the others. The first walk reads the definitions of each option that runs, and the second writes
// its code out. The return is the place past the command. It is LATEX_NONE where the command is none of them or where it
// loads a class
static unsigned int expand_options_read(const ExpandCtx *args, unsigned int name, unsigned int name_end)
{
    const unsigned int marked = expand_mark(name, name_end, args->to);
    if (marked != LATEX_NONE)
    {
        return marked;
    }
    const unsigned int kept = expand_options_kept(name, name_end, args->to);
    if ((kept != LATEX_NONE) && (kept != name_end))
    {
        return kept;
    }
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "ExecuteOptions"))
    {
        unsigned int list[2];
        const unsigned int past = expand_delimited(name_end, args->to, '{', list);
        expand_list_run(args, list, 1);
        return past;
    }
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "ProcessOptions"))
    {
        return expand_process(args, name_end);
    }
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "@curroptions"))
    {
        expand_options_written(args);
        return name_end;
    }
    if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "@ifclassloaded"))
    {
        return expand_ifclassloaded(args, name_end);
    }
    return LATEX_NONE;
}

// the command whose backslash is at `from` written out: a macro expanded, a definition taken out, a verbatim body
// kept. The place past it
static unsigned int expand_command(const ExpandCtx *args)
{
    const char *const text = g_cli_latex.text;
    const unsigned int name = args->from + 1u;
    const unsigned int name_end = latex_name_end(name, args->to);
    // a name of letters, or of an @ and letters, is a word. One other byte is a symbol
    const int word =
        (name_end > name + 1u) ||
        ((name_end > name) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)text[name]}));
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
                (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                         .at = open + 1u, .size = args->to, .set = delimiter);
            const unsigned int past = (close < args->to) ? close + 1u : args->to;
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                       .length = past - args->from);
            return past;
        }
    }
    const unsigned int optioned = expand_options_read(args, name, name_end);
    const unsigned int conditioned = (optioned == LATEX_NONE) && EMBED_CALL(expand_named, ExpandCtx, .name = name,
                                                                            .name_end = name_end, .bytes = "ifcase")
                                         ? expand_ifcase(args, name_end)
                                         : LATEX_NONE;
    if ((optioned != LATEX_NONE) || (conditioned != LATEX_NONE))
    {
        const unsigned int past = (optioned != LATEX_NONE) ? optioned : conditioned;
        if (optioned != LATEX_NONE)
        {
            EMBED_CALL(expand_newlines, ExpandCtx, .out = args->out, .at = args->at, .from = args->from, .to = past,
                       .depth = args->depth);
        }
        return past;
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
    if ((begin || end) && (args->depth < LATEX_DEPTH))
    {
        unsigned int env[2] = {0u, 0u};
        const unsigned int past = expand_token(name_end, args->to, env);
        if ((env[1] > env[0]) && ((env[1] - env[0]) + 1u < LATEX_NAME))
        {
            key[0] = '{';
            memor.cpy(&(MemoriaCfg){.dst = key + 1, .src = text + env[0], .bytes = env[1] - env[0]});
            const unsigned int key_length = (env[1] - env[0]) + 1u;
            const ExpandMacro *const macro =
                EMBED_CALL(expand_macro_found, ExpandCtx, .bytes = key, .length = key_length);
            if (macro != NULL)
            {
                ExpandArgs margs = {.count = 0u};
                const unsigned int after =
                    begin
                        ? expand_arguments(
                              &(ExpandCtx){.from = past, .to = args->to, .macro = macro, .outer = args->outer}, &margs)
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
    if ((macro == NULL) || (macro->kind == EXPAND_ENVIRONMENT) || (macro->kind == EXPAND_OPTION) ||
        latex_command_kept(text + name, name_end - name))
    {
        EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = text + args->from,
                   .length = name_end - args->from);
        return name_end;
    }
    ExpandArgs margs = {.count = 0u};
    unsigned int after =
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
        after = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = after,
                                         .size = args->to, .set = " \t");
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
        const unsigned int next = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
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
                (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = next,
                                         .size = args->to, .set = "\n");
            if ((line_end < args->to) && (args->depth == 0u))
            {
                EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = "\x1f\n", .length = 2ULL);
            }
            at = (line_end < args->to) ? line_end + 1u : args->to;
            at = (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                          .size = args->to, .set = " \t");
        }
        else if (byte == '\n')
        {
            const unsigned int after =
                (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                         .at = next + 1u, .size = args->to, .set = " \t");
            const int blank = (after < args->to) && (text[after] == '\n');
            EMBED_CALL(expand_put, ExpandCtx, .out = args->out, .at = args->at, .bytes = blank ? " \\par " : " ",
                       .length = blank ? 6ULL : 1ULL);
            at = blank ? (unsigned int)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                                  .at = after, .size = args->to, .set = " \t\n")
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

// The definitions of the text from `from` to before `to` read into the table, in the order of the text. The walk reads
// the code of each option that runs in its turn. A walk goes no deeper than LATEX_DEPTH options
static void definitions_walked(unsigned int from, unsigned int to)
{
    if (s_walk_depth >= LATEX_DEPTH)
    {
        return;
    }
    s_walk_depth += 1u;
    const char *const text = g_cli_latex.text;
    unsigned int at = from;
    while (at < to)
    {
        at = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                      .size = to, .set = "\\%");
        if (at >= to)
        {
            break;
        }
        if (text[at] == '%')
        {
            at = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = at,
                                          .size = to, .set = "\n");
            continue;
        }
        const unsigned int name = at + 1u;
        const unsigned int name_end = latex_name_end(name, to);
        if (EMBED_CALL(expand_named, ExpandCtx, .name = name, .name_end = name_end, .bytes = "begin"))
        {
            unsigned long long skipped = 0ULL;
            const unsigned int verbatim =
                expand_verbatim(&(ExpandCtx){.at = &skipped, .from = at, .to = to, .name_end = name_end, .depth = 1u});
            if (verbatim != LATEX_NONE)
            {
                at = verbatim;
                continue;
            }
        }
        const unsigned int optioned =
            expand_options_read(&(ExpandCtx){.to = to, .depth = 1u, .record = 1}, name, name_end);
        if (optioned != LATEX_NONE)
        {
            at = optioned;
            continue;
        }
        const unsigned int defined =
            expand_definition(&(ExpandCtx){.to = to, .name = name, .name_end = name_end, .record = 1});
        at = (defined != LATEX_NONE) ? defined : name_end;
    }
    s_walk_depth -= 1u;
}

// the options of a walk cleared before it begins
static void expand_options_cleared(void)
{
    s_file_depth = 0u;
    s_class_options[0] = 0u;
    s_class_options[1] = 0u;
    s_class_count = 0u;
    s_passed_count = 0u;
}

void latex_definitions_read(const char *text, unsigned int length)
{
    g_cli_latex.text = text;
    g_cli_latex.length = length;
    s_macro_count = 0u;
    s_sorted = 0;
    expand_options_cleared();
    definitions_walked(0u, length);
    EMBED_CALL(cli_sort, CliSortCfg, .base = s_macros, .count = s_macro_count, .size = sizeof(s_macros[0]),
               .order = expand_macro_order);
    s_sorted = 1;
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
    expand_options_cleared();
    unsigned long long at = 0ULL;
    expand_range(&(ExpandCtx){.out = out, .at = &at, .from = 0u, .to = length, .outer = NULL, .depth = 0u});
    return at;
}
