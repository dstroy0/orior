// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_slice.c: the slice of the tree that clangd gets for lines of a branch. The call walks the branch to its first
// line. It keeps the bytes and leaves of each branch that the walk reaches in the walk's cells until it writes the
// slice. Then it follows the names that the lines hold to what the walk met that defines them, and the names that those
// hold. It writes each as the lines it is on, with the branch and line it came from.
//
// The roles that its grammar's tokens name give a name, a bracket, a region's bracket and a statement's end. The text
// of the bracket that closes an open bracket in its branch closes it in the slice.
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "symbols_internal.h"

// One name a slice follows: its text, among a branch's bytes in the walk's cells, and its length
typedef struct
{
    const char *text;
    unsigned long long length;
} CliSliceName;
// One run of a branch's leaves, written as the lines they are on. It holds the branch, a place among those that the
// walk read whole, and its first leaf and the leaf after its last
typedef struct
{
    unsigned int branch;
    unsigned int first;
    unsigned int end;
} CliSlicePart;
// A slice in its cut: the walk, and the branch that its lines are in, among those that the walk read whole. Also the
// followed names and the lines' own parts, in one cell. Last, for each thing that the walk met, whether the slice
// writes it, in a cell of its own
typedef struct
{
    CliEffect *effect;
    unsigned int start;
    CliSliceName *name;
    unsigned int names;
    unsigned int name_capacity;
    CliSlicePart *part;
    unsigned int parts;
    unsigned int part_capacity;
    unsigned char *written;
} CliSlice;
// the max lines that an opener's head runs across to the bracket that opens its region, and the max openers read. Also
// the max brackets that the slice closes after its lines
#define CLI_SLICE_HEAD_LINES 64u
#define CLI_SLICE_OPENERS 64u
#define CLI_SLICE_OPEN 256u
// the max walks that one slice takes, and the bytes of the names that a walk carries to the next
#define CLI_SLICE_ROUNDS 4u
#define CLI_SLICE_CARRIED_BYTES (256ULL << 10u)

// The names that each sifted walk of one slice sifts for: their texts and lengths, how many, and the max. Also the
// texts of those carried from a walk before, and how many bytes of the max are in use. Last, the walks left after this
// one, and whether this walk carried a name it did not sift for. Then another walk runs
typedef struct
{
    const char **name;
    unsigned long long *length;
    unsigned int names;
    unsigned int name_capacity;
    char *text;
    unsigned long long used;
    unsigned long long text_capacity;
    unsigned int rounds_left;
    int again;
} CliSliceCarry;

typedef struct
{
    const CliSlice *slice_read;
    unsigned int branch;
    const CliLeafRead *read;
    unsigned int line;
    unsigned int leaf;
    CliSlice *slice;
    const char *text;
    unsigned long long length;
    unsigned int first;
    unsigned int end;
    int function;
    int *defined;
    unsigned int *first_pointer;
    unsigned int *last;
    unsigned int seen;
    CliSliceName name;
    unsigned int from;
    unsigned int view;
    const unsigned int *head_first;
    const unsigned int *head_end;
    unsigned int heads;
    CliSliceLine each;
    void *context;
    unsigned int open;
    CliEffect *effect;
    const char *path;
    unsigned int last_value;
    const unsigned int *opener;
    unsigned int openers;
    CliSliceCarry *carry;
} SymbolsSliceCtx;
// the leaves of the branch the walk read whole at `branch`
EMBED_INLINE const CliLeafRead *cli_slice_read(const SymbolsSliceCtx *args)
{
    return &args->slice_read->effect->branch_read[args->branch].read;
}

// the first leaf of `read` on line `line` or past it, `read->count` where none is
EMBED_INLINE unsigned int cli_slice_line_first(const SymbolsSliceCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->read->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (args->read->leaf[middle].line < args->line)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// whether the leaf `leaf` is a bracket its grammar names one that opens, 1, one that closes, -1, or neither, 0
EMBED_INLINE int cli_slice_bracket(const SymbolsSliceCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int leaf = args->leaf;
    if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                   .roles = CLI_LEAF_OPEN))
    {
        return 1;
    }
    if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                   .roles = CLI_LEAF_CLOSE))
    {
        return -1;
    }
    return 0;
}

// the name `text`, `length` bytes, put among those the slice follows where it is new
EMBED_INLINE void cli_slice_name_append(const SymbolsSliceCtx *args)
{
    for (unsigned int at = 0u; at < args->slice->names; at += 1u)
    {
        if ((args->slice->name[at].length == args->length) &&
            EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = args->slice->name[at].text,
                       .other_pointer = args->text, .size = args->length))
        {
            return;
        }
    }
    if (args->slice->names >= args->slice->name_capacity)
    {
        args->slice->effect->refused = 1;
        return;
    }
    args->slice->name[args->slice->names] = (CliSliceName){args->text, args->length};
    args->slice->names += 1u;
}

// the names that the leaves from `first` to before `end` of the branch at `branch` hold, put among those followed. Each
// is a leaf that its grammar names a name or a type, but not one that declares
EMBED_INLINE void cli_slice_names_get(const SymbolsSliceCtx *args)
{
    const CliLeafRead *const read =
        EMBED_CALL(cli_slice_read, SymbolsSliceCtx, .slice_read = args->slice, .branch = args->branch);
    const unsigned long long named = CLI_LEAF_NAME | CLI_LEAF_TYPE;
    const unsigned long long passed = CLI_LEAF_DECLARES | CLI_LEAF_STRING | CLI_LEAF_COMMENT;
    for (unsigned int leaf = args->first; leaf < args->end; leaf += 1u)
    {
        const unsigned long long is = read->leaf[leaf].is;
        if (((is & named) != 0u) && ((is & passed) == 0u))
        {
            unsigned long long length = 0ULL;
            const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                .read_read = read, .leaf = leaf, .length_pointer = &length);
            EMBED_CALL(cli_slice_name_append, SymbolsSliceCtx, .slice = args->slice, .text = text, .length = length);
        }
    }
}

// the leaves from `first` to before `end` of the branch at `branch` put among the lines' own parts, in the order of
// their leaves
EMBED_INLINE void cli_slice_part_append(const SymbolsSliceCtx *args)
{
    if (args->slice->parts >= args->slice->part_capacity)
    {
        args->slice->effect->refused = 1;
        return;
    }
    unsigned int at = args->slice->parts;
    while ((at > 0u) && (args->slice->part[at - 1u].first > args->first))
    {
        args->slice->part[at] = args->slice->part[at - 1u];
        at -= 1u;
    }
    args->slice->part[at] = (CliSlicePart){args->branch, args->first, args->end};
    args->slice->parts += 1u;
}

// the leaf after the last of the statement whose first leaf is `first`. It is its end, as its grammar names it, at the
// depth it starts at. For a function, `function` 1, whose head a body follows, it is the bracket that closes the body's
// region, with `*defined` 1 then. A directive's line at that depth ends a statement that runs into it
EMBED_INLINE unsigned int cli_slice_statement(const SymbolsSliceCtx *args)
{
    const CliLeafRead *read = args->read;
    int *defined = args->defined;
    *defined = 0;
    unsigned int depth = 0u;
    for (unsigned int leaf = args->first; leaf < read->count; leaf += 1u)
    {
        if ((depth == 0u) && ((read->leaf[leaf].is & CLI_LEAF_DIRECTIVE) != 0u) &&
            (read->leaf[leaf].line != read->leaf[args->first].line))
        {
            return EMBED_CALL(cli_slice_line_first, SymbolsSliceCtx, .read = read, .line = read->leaf[leaf].line);
        }
        *defined |= args->function && (depth == 0u) &&
                    EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                               .roles = CLI_LEAF_REGION | CLI_LEAF_OPEN);
        const int bracket = EMBED_CALL(cli_slice_bracket, SymbolsSliceCtx, .read = read, .leaf = leaf);
        if (bracket > 0)
        {
            depth = depth + 1u;
        }
        else if ((bracket < 0) && (depth > 0u))
        {
            depth = depth - 1u;
        }
        const int closed = *defined && (bracket < 0);
        if ((depth == 0u) &&
            (closed || (!*defined && EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx,
                                                .read_read = read, .leaf = leaf, .roles = CLI_LEAF_STATEMENT))))
        {
            return leaf + 1u;
        }
    }
    return read->count;
}

// whether the line `line` of `read` is a directive's
EMBED_INLINE int cli_slice_directive_line(const SymbolsSliceCtx *args)
{
    for (unsigned int leaf = cli_slice_line_first(args);
         (leaf < args->read->count) && (args->read->leaf[leaf].line == args->line); leaf += 1u)
    {
        if ((args->read->leaf[leaf].is & CLI_LEAF_DIRECTIVE) != 0u)
        {
            return 1;
        }
    }
    return 0;
}

// the last leaf before the leaf `leaf` none of whose blank or comment it is, `read->count` where none is
EMBED_INLINE unsigned int cli_slice_last_before(const SymbolsSliceCtx *args)
{
    unsigned int leaf = args->leaf;
    while ((leaf > 0u) && ((args->read->leaf[leaf - 1u].is & (CLI_LEAF_BLANK | CLI_LEAF_COMMENT)) != 0u))
    {
        leaf -= 1u;
    }
    return (leaf > 0u) ? (leaf - 1u) : args->read->count;
}

// whether a statement or a region's head ends at the leaf `leaf`: a statement's end, a region's bracket, or the last
// leaf of a directive's line
EMBED_INLINE int cli_slice_ends(const SymbolsSliceCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int leaf = args->leaf;
    return EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                      .roles = CLI_LEAF_STATEMENT) ||
           EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                      .roles = CLI_LEAF_REGION) ||
           EMBED_CALL(cli_slice_directive_line, SymbolsSliceCtx, .read = read, .line = read->leaf[leaf].line);
}

// the lines `*first` to `*last`, widened to whole statements, CLI_SLICE_HEAD_LINES lines at max each way. The first
// goes back to the line after one that ends a statement, and the last goes on to one that ends one
EMBED_INLINE void cli_slice_widened(const SymbolsSliceCtx *args)
{
    unsigned int *first = args->first_pointer;
    unsigned int *last = args->last;
    for (unsigned int lines = 0u; lines < CLI_SLICE_HEAD_LINES; lines += 1u)
    {
        const unsigned int before =
            EMBED_CALL(cli_slice_last_before, SymbolsSliceCtx, .read = args->read,
                       .leaf = EMBED_CALL(cli_slice_line_first, SymbolsSliceCtx, .read = args->read, .line = *first));
        if ((before == args->read->count) ||
            EMBED_CALL(cli_slice_ends, SymbolsSliceCtx, .read = args->read, .leaf = before))
        {
            break;
        }
        *first = args->read->leaf[before].line;
    }
    for (unsigned int lines = 0u; lines < CLI_SLICE_HEAD_LINES; lines += 1u)
    {
        const unsigned int after =
            EMBED_CALL(cli_slice_line_first, SymbolsSliceCtx, .read = args->read, .line = *last + 1u);
        const unsigned int ending =
            EMBED_CALL(cli_slice_last_before, SymbolsSliceCtx, .read = args->read, .leaf = after);
        if ((after == args->read->count) || (ending == args->read->count) ||
            EMBED_CALL(cli_slice_ends, SymbolsSliceCtx, .read = args->read, .leaf = ending))
        {
            break;
        }
        *last = args->read->leaf[after].line;
    }
}

// the leaf after the bracket that opens the region that the line `line` opens. It is the first region's opening at the
// depth that the line starts at, within CLI_SLICE_HEAD_LINES lines. Else it is the line's end
EMBED_INLINE unsigned int cli_slice_head(const SymbolsSliceCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int depth = 0u;
    for (unsigned int leaf = EMBED_CALL(cli_slice_line_first, SymbolsSliceCtx, .read = read, .line = args->line);
         (leaf < read->count) && (read->leaf[leaf].line < (args->line + CLI_SLICE_HEAD_LINES)); leaf += 1u)
    {
        if ((depth == 0u) && EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                        .leaf = leaf, .roles = CLI_LEAF_REGION | CLI_LEAF_OPEN))
        {
            return leaf + 1u;
        }
        const int bracket = EMBED_CALL(cli_slice_bracket, SymbolsSliceCtx, .read = read, .leaf = leaf);
        if (bracket > 0)
        {
            depth = depth + 1u;
        }
        else if ((bracket < 0) && (depth > 0u))
        {
            depth = depth - 1u;
        }
    }
    return EMBED_CALL(cli_slice_line_first, SymbolsSliceCtx, .read = read, .line = args->line + 1u);
}

// the thing the walk met at `seen`, its leaves running to before its `end`, written with the slice, and the names its
// leaves hold followed
EMBED_INLINE void cli_slice_pick(const SymbolsSliceCtx *args)
{
    const CliEffectSeen *const one = &args->slice->effect->seen[args->seen];
    if ((args->slice->written[args->seen] != 0u) || (one->branch == CLI_JSON_NONE))
    {
        return;
    }
    args->slice->written[args->seen] = 1u;
    EMBED_CALL(cli_slice_names_get, SymbolsSliceCtx, .slice = args->slice, .branch = one->branch, .first = one->first,
               .end = one->end);
}

// what the walk met that defines the name `name`. It is the define in effect where a macro is in effect under it. Else
// it is the last declaration of it that the walk met in an active region with no body after it. Else it is the last one
// whose body follows it, with the body
EMBED_INLINE void cli_slice_follow(const SymbolsSliceCtx *args)
{
    CliSliceName name = args->name;
    CliEffect *const effect = args->slice->effect;
    const unsigned int macro = EMBED_CALL(cli_symbols_name_internal.effect_macro, CliSymbolsNameCtx,
                                          .effect_read = effect, .name = name.text, .length = name.length);
    if (macro != CLI_JSON_NONE)
    {
        if (effect->macro[macro].seen != CLI_JSON_NONE)
        {
            EMBED_CALL(cli_slice_pick, SymbolsSliceCtx, .slice = args->slice, .seen = effect->macro[macro].seen);
        }
        return;
    }
    unsigned int chosen = CLI_JSON_NONE;
    for (unsigned int at = effect->seens; at > 0u; at -= 1u)
    {
        CliEffectSeen *const one = &effect->seen[at - 1u];
        if ((one->is != CLI_SEEN_DECLARED) || (one->branch == CLI_JSON_NONE) || (one->length != name.length) ||
            !EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg,
                        .one = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx, .effect_read = effect,
                                          .at_value = one->name),
                        .other_pointer = name.text, .size = name.length))
        {
            continue;
        }
        const int function =
            cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx,
                                                           .effect_read = effect, .at_value = one->type),
                                         .other = "function",
                                         .cap = CLI_POOL_BYTES});
        int defined = 0;
        one->end = EMBED_CALL(
            cli_slice_statement, SymbolsSliceCtx,
            .read = EMBED_CALL(cli_slice_read, SymbolsSliceCtx, .slice_read = args->slice, .branch = one->branch),
            .first = one->first, .function = function, .defined = &defined);
        chosen = ((chosen == CLI_JSON_NONE) || !defined) ? (at - 1u) : chosen;
        if (!defined)
        {
            break;
        }
    }
    if (chosen != CLI_JSON_NONE)
    {
        EMBED_CALL(cli_slice_pick, SymbolsSliceCtx, .slice = args->slice, .seen = chosen);
    }
}

// the locals declared from the leaf `from` to before the leaf `view`, which the slice's names name. Each is a statement
// whose line holds a leaf that its grammar names a local. It is at the depth of the regions that the openers' heads
// `head_first` to `head_end`, `heads` of them, open above it. The call puts them among the lines' own parts, and
// follows the names they hold
EMBED_INLINE void cli_slice_locals(const SymbolsSliceCtx *args)
{
    const CliLeafRead *const read =
        EMBED_CALL(cli_slice_read, SymbolsSliceCtx, .slice_read = args->slice, .branch = args->slice->start);
    unsigned int depth = 0u;
    unsigned int leaf = args->from;
    while (leaf < args->view)
    {
        // an opener's head is no local's: its leaves passed over, the bracket that opens its region counted
        unsigned int opened = 0u;
        unsigned int head = args->heads;
        for (unsigned int at = 0u; at < args->heads; at += 1u)
        {
            opened += (args->head_end[at] <= leaf) ? 1u : 0u;
            head = (args->head_first[at] == leaf) ? at : head;
        }
        if (head != args->heads)
        {
            depth += 1u;
            leaf = args->head_end[head];
            continue;
        }
        const unsigned int line = read->leaf[leaf].line;
        const unsigned int line_end =
            EMBED_CALL(cli_slice_line_first, SymbolsSliceCtx, .read = read, .line = line + 1u);
        unsigned int named = args->slice->names;
        for (unsigned int each = leaf; (depth == opened) && (each < line_end) && (each < args->view); each += 1u)
        {
            if ((read->leaf[each].is & CLI_LEAF_LOCAL) == 0u)
            {
                continue;
            }
            unsigned long long length = 0ULL;
            const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                .read_read = read, .leaf = each, .length_pointer = &length);
            for (unsigned int at = 0u; at < args->slice->names; at += 1u)
            {
                named = ((args->slice->name[at].length == length) &&
                         EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = args->slice->name[at].text,
                                    .other_pointer = text, .size = length))
                            ? at
                            : named;
            }
        }
        if (named != args->slice->names)
        {
            int defined = 0;
            const unsigned int end = EMBED_CALL(cli_slice_statement, SymbolsSliceCtx, .read = read, .first = leaf,
                                                .function = 0, .defined = &defined);
            EMBED_CALL(cli_slice_part_append, SymbolsSliceCtx, .slice = args->slice, .branch = args->slice->start,
                       .first = leaf, .end = end);
            EMBED_CALL(cli_slice_names_get, SymbolsSliceCtx, .slice = args->slice, .branch = args->slice->start,
                       .first = leaf, .end = end);
            leaf = (end > leaf) ? end : line_end;
            continue;
        }
        for (; (leaf < line_end) && (leaf < args->view); leaf += 1u)
        {
            depth += EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                                .roles = CLI_LEAF_REGION | CLI_LEAF_OPEN)
                         ? 1u
                         : 0u;
            depth -= (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                                 .roles = CLI_LEAF_REGION | CLI_LEAF_CLOSE) &&
                      (depth > 0u))
                         ? 1u
                         : 0u;
        }
    }
}

// the lines that the leaves from `first` to before `end` of the branch at `branch` are on, passed to `each`. Each goes
// with the branch and line it came from, without the blanks and comments at its end
EMBED_INLINE void cli_slice_lines_dispatch(const SymbolsSliceCtx *args)
{
    unsigned int end = args->end;
    const CliEffectBranchRead *const whole = &args->slice_read->effect->branch_read[args->branch];
    const CliLeafRead *const read = &whole->read;
    while ((end > args->first) && ((read->leaf[end - 1u].is & (CLI_LEAF_BLANK | CLI_LEAF_COMMENT)) != 0u))
    {
        end -= 1u;
    }
    if (end <= args->first)
    {
        return;
    }
    const char *const path = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx,
                                        .effect_read = args->slice_read->effect, .at_value = whole->path);
    const unsigned int last = read->leaf[end - 1u].line;
    unsigned int leaf = args->first;
    for (unsigned int line = read->leaf[args->first].line; line <= last; line += 1u)
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        int any = 0;
        while ((leaf < end) && (read->leaf[leaf].line == line))
        {
            from = any ? from : read->leaf[leaf].from;
            to = read->leaf[leaf].to;
            any = 1;
            leaf += 1u;
        }
        EMBED_CALL(args->each, CliSliceLineCfg, .context = args->context, .path = path, .line = line,
                   .text = (const char *)whole->bytes + from, .length = to - from);
    }
}

// the leaf of `read` that closes the bracket that opens at the leaf `open`, at its depth, `read->count` where none does
EMBED_INLINE unsigned int cli_slice_closer(const SymbolsSliceCtx *args)
{
    unsigned int depth = 0u;
    for (unsigned int leaf = args->open + 1u; leaf < args->read->count; leaf += 1u)
    {
        const int bracket = EMBED_CALL(cli_slice_bracket, SymbolsSliceCtx, .read = args->read, .leaf = leaf);
        if ((bracket < 0) && (depth == 0u))
        {
            return leaf;
        }
        if (bracket > 0)
        {
            depth = depth + 1u;
        }
        else if ((bracket < 0) && (depth > 0u))
        {
            depth = depth - 1u;
        }
    }
    return args->read->count;
}

// the slice passed to `each` a line at a time. First comes each include of no file of the tree. Then comes each thing
// that it writes of what the walk met, in the order that the walk met them. Then come the lines' own parts. Last comes
// a line that closes each bracket they leave open, innermost first, from no branch. Each is the text of the bracket
// that closes it in its branch
EMBED_INLINE void cli_slice_dispatch(const SymbolsSliceCtx *args)
{
    const CliEffect *const effect = args->slice_read->effect;
    for (unsigned int at = 0u; at < effect->seens; at += 1u)
    {
        const CliEffectSeen *const one = &effect->seen[at];
        const int writes = (one->is == CLI_SEEN_INCLUDE) || (args->slice_read->written[at] != 0u);
        if (writes && (one->branch != CLI_JSON_NONE))
        {
            EMBED_CALL(cli_slice_lines_dispatch, SymbolsSliceCtx, .slice_read = args->slice_read, .branch = one->branch,
                       .first = one->first, .end = one->end, .each = args->each, .context = args->context);
        }
    }
    const CliLeafRead *open_read[CLI_SLICE_OPEN];
    unsigned int open_leaf[CLI_SLICE_OPEN];
    unsigned int opens = 0u;
    for (unsigned int at = 0u; at < args->slice_read->parts; at += 1u)
    {
        const CliSlicePart *const part = &args->slice_read->part[at];
        const CliLeafRead *const read =
            EMBED_CALL(cli_slice_read, SymbolsSliceCtx, .slice_read = args->slice_read, .branch = part->branch);
        EMBED_CALL(cli_slice_lines_dispatch, SymbolsSliceCtx, .slice_read = args->slice_read, .branch = part->branch,
                   .first = part->first, .end = part->end, .each = args->each, .context = args->context);
        for (unsigned int leaf = part->first; leaf < part->end; leaf += 1u)
        {
            const int bracket = EMBED_CALL(cli_slice_bracket, SymbolsSliceCtx, .read = read, .leaf = leaf);
            if ((bracket > 0) && (opens < CLI_SLICE_OPEN))
            {
                open_read[opens] = read;
                open_leaf[opens] = leaf;
                opens += 1u;
            }
            opens -= ((bracket < 0) && (opens > 0u)) ? 1u : 0u;
        }
    }
    for (; opens > 0u; opens -= 1u)
    {
        const CliLeafRead *const read = open_read[opens - 1u];
        const unsigned int closer =
            EMBED_CALL(cli_slice_closer, SymbolsSliceCtx, .read = read, .open = open_leaf[opens - 1u]);
        unsigned long long length = 0ULL;
        const char *const text = (closer < read->count)
                                     ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                  .read_read = read, .leaf = closer, .length_pointer = &length)
                                     : "";
        if (length > 0ULL)
        {
            EMBED_CALL(args->each, CliSliceLineCfg, .context = args->context, .path = NULL, .line = CLI_SLICE_NOWHERE,
                       .text = text, .length = length);
        }
    }
}

// The slice written as JSON: where it goes, and whether a line is in it yet
typedef struct
{
    VerbaLinea *out;
    int any;
} CliSliceJson;

// the first leaf of the line `line` of `read`. Where the line begins with brackets that close regions, it is the first
// leaf past them and the blanks about them. A line that closes one region and opens another gives the head of the
// region that it opens
EMBED_INLINE unsigned int cli_slice_head_first(const SymbolsSliceCtx *args)
{
    const CliLeafRead *read = args->read;
    const unsigned int first = EMBED_CALL(cli_slice_line_first, SymbolsSliceCtx, .read = read, .line = args->line);
    unsigned int leaf = first;
    int closed = 0;
    while ((leaf < read->count) && (read->leaf[leaf].line == args->line) &&
           (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_REGION | CLI_LEAF_CLOSE) ||
            ((read->leaf[leaf].is & (CLI_LEAF_BLANK | CLI_LEAF_COMMENT)) != 0u)))
    {
        closed |= EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                             .roles = CLI_LEAF_REGION | CLI_LEAF_CLOSE);
        leaf += 1u;
    }
    return closed ? leaf : first;
}

// the slice of the lines `first` to `last` of the branch at `path`, cut from the walk `effect` as far as it went. The
// lines that open the regions that `first` is in are `opener`, `openers` of them. The call passes the slice to `each` a
// line at a time. 1, or 0 with the walk refused where the cells cannot meet it
static int cli_slice_cut(const SymbolsSliceCtx *args)
{
    CliEffect *effect = args->effect;
    const unsigned long long name_bytes = CLI_EFFECT_LIST_MAX * sizeof(CliSliceName);
    char *const lists = g_platform_guard->temporary_buf_alloc(name_bytes + (CLI_EFFECT_LIST_MAX * sizeof(CliSlicePart)),
                                                              g_cli_code_owner);
    CliSlice slice = {effect, CLI_JSON_NONE, NULL, 0u, 0u, NULL, 0u, 0u, NULL};
    if (lists != NULL)
    {
        slice.name = (CliSliceName *)(void *)lists;
        slice.name_capacity = CLI_EFFECT_LIST_MAX;
        slice.part = (CliSlicePart *)(void *)(lists + name_bytes);
        slice.part_capacity = CLI_EFFECT_LIST_MAX;
    }
    else
    {
        effect->refused = 1;
    }
    // the branch the lines are in, the last read whole of its path
    for (unsigned int at = 0u; at < effect->branches_read; at += 1u)
    {
        slice.start = cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx,
                                                                     .effect_read = effect,
                                                                     .at_value = effect->branch_read[at].path),
                                                   .other = args->path,
                                                   .cap = CLI_POOL_BYTES})
                          ? at
                          : slice.start;
    }
    slice.written = (effect->seens != 0u)
                        ? g_platform_guard->temporary_buf_alloc((unsigned long long)effect->seens, g_cli_code_owner)
                        : NULL;
    effect->refused |= (effect->seens != 0u) && (slice.written == NULL);
    if (slice.written != NULL)
    {
        mmgr_buf_zero(slice.written, (embed_word)effect->seens);
    }
    unsigned int head_first[CLI_SLICE_OPENERS];
    unsigned int head_end[CLI_SLICE_OPENERS];
    const unsigned int heads = (args->openers < CLI_SLICE_OPENERS) ? args->openers : CLI_SLICE_OPENERS;
    if (!effect->refused && (slice.start != CLI_JSON_NONE))
    {
        const CliLeafRead *const read =
            EMBED_CALL(cli_slice_read, SymbolsSliceCtx, .slice_read = &slice, .branch = slice.start);
        // the openers' heads and the lines themselves, then the locals they name, then what the names follow to
        for (unsigned int at = 0u; at < heads; at += 1u)
        {
            head_first[at] = EMBED_CALL(cli_slice_head_first, SymbolsSliceCtx, .read = read, .line = args->opener[at]);
            head_end[at] = EMBED_CALL(cli_slice_head, SymbolsSliceCtx, .read = read, .line = args->opener[at]);
            EMBED_CALL(cli_slice_part_append, SymbolsSliceCtx, .slice = &slice, .branch = slice.start,
                       .first = head_first[at], .end = head_end[at]);
            EMBED_CALL(cli_slice_names_get, SymbolsSliceCtx, .slice = &slice, .branch = slice.start,
                       .first = head_first[at], .end = head_end[at]);
        }
        unsigned int view_first = args->first;
        unsigned int view_last = args->last_value;
        EMBED_CALL(cli_slice_widened, SymbolsSliceCtx, .read = read, .first_pointer = &view_first, .last = &view_last);
        const unsigned int view = EMBED_CALL(cli_slice_line_first, SymbolsSliceCtx, .read = read, .line = view_first);
        const unsigned int view_end =
            EMBED_CALL(cli_slice_line_first, SymbolsSliceCtx, .read = read, .line = view_last + 1u);
        EMBED_CALL(cli_slice_part_append, SymbolsSliceCtx, .slice = &slice, .branch = slice.start, .first = view,
                   .end = view_end);
        EMBED_CALL(cli_slice_names_get, SymbolsSliceCtx, .slice = &slice, .branch = slice.start, .first = view,
                   .end = view_end);
        if (heads != 0u)
        {
            EMBED_CALL(cli_slice_locals, SymbolsSliceCtx, .slice = &slice, .from = head_end[0], .view = view,
                       .head_first = head_first + 1, .head_end = head_end + 1, .heads = heads - 1u);
        }
        for (unsigned int at = 0u; !effect->refused && (at < slice.names); at += 1u)
        {
            EMBED_CALL(cli_slice_follow, SymbolsSliceCtx, .slice = &slice, .name = slice.name[at]);
        }
    }
    // a name that the slice follows but the walk did not sift for goes on to the next walk, which sifts for it too.
    // Only a walk that sifted for every name it follows, or the last walk, writes the slice
    CliSliceCarry *const carry = args->carry;
    for (unsigned int at = 0u; (carry != NULL) && (carry->rounds_left != 0u) && !effect->refused && (at < slice.names);
         at += 1u)
    {
        const CliSliceName *const one = &slice.name[at];
        int sifted = 0;
        for (unsigned int each = 0u; !sifted && (each < effect->sift_names); each += 1u)
        {
            sifted = (effect->sift_length[each] == one->length) &&
                     (memor.cmp(&(MemoriaCfg){
                          .src = effect->sift_name[each], .other = one->text, .bytes = (embed_word)one->length}) == 0);
        }
        if (sifted || (carry->names >= carry->name_capacity) || ((carry->used + one->length) > carry->text_capacity))
        {
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = carry->text + carry->used, .src = one->text, .bytes = (embed_word)one->length});
        carry->name[carry->names] = carry->text + carry->used;
        carry->length[carry->names] = one->length;
        carry->names += 1u;
        carry->used += one->length;
        carry->again = 1;
    }
    if (!effect->refused && (slice.start != CLI_JSON_NONE) && ((carry == NULL) || !carry->again))
    {
        EMBED_CALL(cli_slice_dispatch, SymbolsSliceCtx, .slice_read = &slice, .each = args->each,
                   .context = args->context);
    }
    g_platform_guard->buf_release(lists, g_cli_code_owner);
    g_platform_guard->buf_release(slice.written, g_cli_code_owner);
    return !effect->refused;
}

int cli_symbols_slice_each(const CliSymbolsPathCfg *args)
{
    // the names every walk sifts for and the texts of those carried from a walk before, in one cell
    const unsigned long long name_bytes = CLI_EFFECT_SIFT_NAMES * (sizeof(const char *) + sizeof(unsigned long long));
    char *const cell = g_platform_guard->temporary_buf_alloc(name_bytes + CLI_SLICE_CARRIED_BYTES, g_cli_code_owner);
    if (cell == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("symbols-slice.not-enough-memory-slice"));
        return 0;
    }
    CliSliceCarry carry = {(const char **)(void *)cell,
                           (unsigned long long *)(void *)(cell + (CLI_EFFECT_SIFT_NAMES * sizeof(const char *))),
                           0u,
                           CLI_EFFECT_SIFT_NAMES,
                           cell + name_bytes,
                           0ULL,
                           CLI_SLICE_CARRIED_BYTES,
                           CLI_SLICE_ROUNDS - 1u,
                           0};
    // the view's lines the walk lexes: from the outermost region the first is in, or its widening, to the
    // widening past the last
    const unsigned int outer = (args->openers != 0u) ? args->opener[0] : args->first;
    const unsigned int from = (outer < args->first) ? outer : args->first;
    int cut = 0;
    // a walk its lists or texts fill goes again a scale up, in the same round; a refused walk cuts no line
    unsigned int scale = cli_effect_scale_first();
    for (;;)
    {
        CliEffect *const effect =
            EMBED_CALL(cli_symbols_path_name_internal.effect_init, CliSymbolsPathNameCtx, .path = args->path,
                       .name = "", .slicing = 1, .err_msg = args->err_msg, .scale = scale);
        if (effect == NULL)
        {
            break;
        }
        effect->start_text = args->text;
        effect->start_size = args->size;
        effect->sifting = 1;
        effect->view_from = (from > CLI_SLICE_HEAD_LINES) ? (from - CLI_SLICE_HEAD_LINES) : 0u;
        effect->view_to = args->last + CLI_SLICE_HEAD_LINES + 1u;
        effect->sift_name = carry.name;
        effect->sift_length = carry.length;
        effect->sift_names = carry.names;
        effect->sift_capacity = carry.name_capacity;
        carry.again = 0;
        EMBED_CALL(cli_symbols_path_effect_internal.effect_alloc, CliSymbolsPathEffectCtx, .effect = effect,
                   .path = args->path, .line_u32 = args->first);
        carry.names = effect->sift_names;
        cut = !effect->refused &&
              EMBED_CALL(cli_slice_cut, SymbolsSliceCtx, .effect = effect, .path = args->path, .first = args->first,
                         .last_value = args->last, .opener = args->opener, .openers = args->openers,
                         .each = args->each_slice_line, .context = args->context, .carry = &carry);
        const int again = cli_effect_scale_again(effect);
        EMBED_CALL(cli_symbols_text_length_internal.effect_input_back, CliSymbolsTextLengthCtx, .effect = effect);
        if (again)
        {
            scale += 1u;
            continue;
        }
        if (!cut || !carry.again)
        {
            break;
        }
        carry.rounds_left -= 1u;
    }
    g_platform_guard->buf_release(cell, g_cli_code_owner);
    if (!cut)
    {
        mmgr_line_put(args->err_msg, cli_message("symbols-slice.not-enough-memory-slice"));
    }
    return cut;
}

// The slices of a branch cut in one walk of it: the walk and the branch's path. Also where each slice's lines and each
// window go, and the lines that a window holds and the first of the next. Last, the lines that open the regions that
// the walk is in, outermost first, how many, and those open past the max read
typedef struct
{
    CliEffect *effect;
    const char *path;
    CliSliceLine each;
    CliSliceWindow window;
    void *context;
    unsigned int height;
    unsigned int next;
    unsigned int opener[CLI_SLICE_OPENERS];
    unsigned int openers;
    unsigned int beyond;
} CliSlices;

// the line that the head of the region opened by the bracket at `leaf` starts on. The call goes back from it to the
// leaf after the last that ends a statement or a region's head, CLI_SLICE_HEAD_LINES lines at max
EMBED_INLINE unsigned int cli_slice_head_line(const SymbolsSliceCtx *args)
{
    unsigned int first = args->leaf;
    int started = 0;
    while (!started)
    {
        const unsigned int before =
            EMBED_CALL(cli_slice_last_before, SymbolsSliceCtx, .read = args->read, .leaf = first);
        started = (before == args->read->count) ||
                  EMBED_CALL(cli_slice_ends, SymbolsSliceCtx, .read = args->read, .leaf = before) ||
                  ((args->read->leaf[args->leaf].line - args->read->leaf[before].line) >= CLI_SLICE_HEAD_LINES);
        first = started ? first : before;
    }
    return args->read->leaf[first].line;
}

// a line of the branch that the walk reaches. Where it is the first line of a window to hold a leaf, the call cuts the
// window that it begins. The regions open above it are its openers. The brackets of an active line that is no directive
// open and close regions for the windows after it
static int cli_slices_reach(const CliEffectReachedCfg *args)
{
    void *context = args->context;
    const CliLeafRead *read = args->read;
    unsigned int leaf = args->leaf;
    CliSlices *const slices = (CliSlices *)context;
    const unsigned int line = read->leaf[leaf].line;
    if (line >= slices->next)
    {
        const unsigned int first = line - (line % slices->height);
        const unsigned int last = first + (slices->height - 1u);
        slices->next = first + slices->height;
        if (!EMBED_CALL(cli_slice_cut, SymbolsSliceCtx, .effect = slices->effect, .path = slices->path, .first = first,
                        .last_value = last, .opener = slices->opener, .openers = slices->openers, .each = slices->each,
                        .context = slices->context) ||
            !EMBED_CALL(slices->window, CliSliceWindowCfg, .context = slices->context, .first = first, .last = last,
                        .opener = slices->opener, .openers = slices->openers))
        {
            return 0;
        }
    }
    if (!args->active || EMBED_CALL(cli_slice_directive_line, SymbolsSliceCtx, .read = read, .line = line))
    {
        return 1;
    }
    for (unsigned int at = leaf; (at < read->count) && (read->leaf[at].line == line); at += 1u)
    {
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = at,
                       .roles = CLI_LEAF_REGION | CLI_LEAF_OPEN))
        {
            const int read_capacity = slices->openers < CLI_SLICE_OPENERS;
            if (read_capacity)
            {
                slices->opener[slices->openers] =
                    EMBED_CALL(cli_slice_head_line, SymbolsSliceCtx, .read = read, .leaf = at);
                slices->openers += 1u;
            }
            slices->beyond += read_capacity ? 0u : 1u;
        }
        else if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = at,
                            .roles = CLI_LEAF_REGION | CLI_LEAF_CLOSE))
        {
            const int end = slices->beyond > 0u;
            slices->beyond -= end ? 1u : 0u;
            slices->openers -= (!end && (slices->openers > 0u)) ? 1u : 0u;
        }
    }
    return 1;
}

int cli_symbols_slices_each(const CliSymbolsPathTextSizeContextErrMsgCfg *args)
{
    // This walk hands its slices on as it reaches their lines, and a second walk would hand them on twice. Thus its
    // cell takes the max scale
    CliEffect *const effect =
        EMBED_CALL(cli_symbols_path_name_internal.effect_init, CliSymbolsPathNameCtx, .path = args->path, .name = "",
                   .slicing = 1, .err_msg = args->err_msg, .scale = CLI_EFFECT_SCALES - 1u);
    if (effect == NULL)
    {
        return 0;
    }
    effect->start_text = args->text;
    effect->start_size = args->size;
    CliSlices slices = {effect,
                        args->path,
                        args->each_slice_line,
                        args->window,
                        args->context,
                        (args->height > 0u) ? args->height : 1u,
                        0u,
                        {0u},
                        0u,
                        0u};
    effect->reached = cli_slices_reach;
    effect->reached_context = &slices;
    EMBED_CALL(cli_symbols_path_effect_internal.effect_alloc, CliSymbolsPathEffectCtx, .effect = effect,
               .path = args->path, .line_u32 = CLI_EFFECT_INPUT);
    const int refused = effect->refused;
    EMBED_CALL(cli_symbols_text_length_internal.effect_input_back, CliSymbolsTextLengthCtx, .effect = effect);
    if (refused)
    {
        mmgr_line_put(args->err_msg, cli_message("symbols-slice.not-enough-memory-slices"));
    }
    return !refused;
}
