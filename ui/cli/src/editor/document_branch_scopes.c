// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_scopes.c: the calls of document_branch_scopes.h, with the steps that only they take
#include "document_branch_scopes.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_branch_lines.h"
#include "document_branch_states.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

// the mark of a fold that shows on its first line the line it closes on, after what it hides
#define CLI_DOC_FOLD_DISPLAYED 0x80000000u

static unsigned int branch_depth_rank(const DocumentBranchCtx *args);
EMBED_INLINE void branch_region_unopened(const DocumentBranchCtx *args);
static unsigned int branch_regions_get(const DocumentBranchCtx *args);
EMBED_INLINE unsigned int branch_fold_get(const DocumentBranchCtx *args);
EMBED_INLINE void branch_scope_leave(const DocumentBranchCtx *args);
EMBED_INLINE void branch_scope_append(const DocumentBranchCtx *args);
EMBED_INLINE unsigned int branch_scope_by_name(const DocumentBranchCtx *args);
EMBED_INLINE void branch_scope_write(const DocumentBranchCtx *args);
EMBED_INLINE unsigned int branch_scope_find(const DocumentBranchCtx *args);
EMBED_INLINE void branch_scope_region(const DocumentBranchCtx *args);
EMBED_INLINE unsigned int branch_scope_named(const DocumentBranchCtx *args);
EMBED_INLINE unsigned int branch_pair_named(const DocumentBranchCtx *args);
EMBED_INLINE CliLeaves branch_uses_by_name(const DocumentBranchCtx *args);

// how many of the names of `leaves` before the name at `name` count the depth of a pair. It is as the text saved it as
// the walk claimed the lines of the bundle, else counted
static unsigned int branch_depth_rank(const DocumentBranchCtx *args)
{
    const unsigned int saved =
        (args->name < args->finding->roles_count) ? (args->finding->roles[args->name] >> CLI_DOC_RANK_AT) : 0u;
    if (saved != 0u)
    {
        return saved - 1u;
    }
    unsigned int rank = 0u;
    for (unsigned int before = 0u; before < args->name; before += 1u)
    {
        rank += ((EMBED_CALL(document_branch_roles, DocumentBranchCtx, .finding = args->finding, .leaves = args->leaves,
                             .name = before) &
                  ROLE_PAIR) != 0u)
                    ? 1u
                    : 0u;
    }
    return rank;
}

// a region that a run closes while none is open on its line. The first, where it is a `mark`, marks the line in
// `found_bits`. It counts among those that the line closes. While no leaf fills the line before it, it also counts
// among the `unled` closes
EMBED_INLINE void branch_region_unopened(const DocumentBranchCtx *args)
{
    unsigned int *const found = args->found_bits;
    unsigned int *const closes = args->closes_pointer;
    unsigned int *const unled = args->unled_pointer;
    *found |= ((*closes == 0u) && args->mark) ? CLI_DOC_REGION_MARK : 0u;
    *unled += (((*found & CLI_DOC_REGION_FILLED) == 0u) && (*unled < CLI_DOC_REGION_COUNT)) ? 1u : 0u;
    *closes += (*closes < CLI_DOC_REGION_COUNT) ? 1u : 0u;
}

// the regions of the leaves of one line, recorded as the regions of a line are. The call takes each run in turn. A
// region that it opens stays open until a run after it on the line closes it. One that it closes, which no run before
// it on the line opened, counts among those opened above
static unsigned int branch_regions_get(const DocumentBranchCtx *args)
{
    unsigned int opens = 0u;
    unsigned int closes = 0u;
    unsigned int unled = 0u;
    unsigned int found = CLI_DOC_REGION_CLOSERS;
    for (unsigned int run = 0u; run < args->leaves->runs; run += 1u)
    {
        const unsigned int name = args->leaves->name[run];
        const unsigned int end = ((run + 1u) < args->leaves->runs) ? args->leaves->col[run + 1u] : args->leaves->end;
        const int mark = end <= args->leaves->col[run];
        const unsigned int roles = EMBED_CALL(document_branch_roles, DocumentBranchCtx, .finding = args->finding,
                                              .leaves = args->leaves, .name = name);
        if ((roles & ROLE_REGION_OPENS) != 0u)
        {
            opens += (opens < CLI_DOC_REGION_COUNT) ? 1u : 0u;
        }
        else if (((roles & ROLE_REGION_CLOSES) != 0u) && (opens > 0u))
        {
            opens -= 1u;
        }
        else if ((roles & ROLE_REGION_CLOSES) != 0u)
        {
            EMBED_CALL(branch_region_unopened, DocumentBranchCtx, .found_bits = &found, .closes_pointer = &closes,
                       .unled_pointer = &unled, .mark = mark);
        }
        // a leaf is a run its grammar names of a character or more, the empty name the first
        const int leaf = (name != 0u) && !mark;
        found &= (leaf && ((roles & ROLE_CLOSING) == 0u)) ? ~CLI_DOC_REGION_CLOSERS : ~0u;
        found |= leaf ? CLI_DOC_REGION_FILLED : 0u;
    }
    found &= (closes != 0u) ? ~0u : ~CLI_DOC_REGION_CLOSERS;
    return found | opens | (closes << CLI_DOC_REGION_CLOSES_AT) | (unled << CLI_DOC_REGION_UNLED_AT);
}

// the fold of the region opened on the line `opened` that the line `line` closes, the `close`th region that it closes.
// `regions` is the regions of the line, and `filled` the last line above it that holds a leaf. The return is the last
// line that it hides, plus 1, marked CLI_DOC_FOLD_DISPLAYED where it shows the line that it closes on. It is 0 where it
// hides no line.
//
// A mark of no characters closes a region on the line that it ends, with a leaf before it. Else it closes it on the
// last line above that holds one. A bracket closes it on the line before its own, where a leaf is before it, or another
// leaf on its line closes nothing. It closes it on its own line, shown, where its line holds only closers
EMBED_INLINE unsigned int branch_fold_get(const DocumentBranchCtx *args)
{
    const int mark = (args->regions & CLI_DOC_REGION_MARK) != 0u;
    const int led = args->close >= ((args->regions >> CLI_DOC_REGION_UNLED_AT) & CLI_DOC_REGION_COUNT);
    const int displayed = !mark && !led && ((args->regions & CLI_DOC_REGION_CLOSERS) != 0u);
    unsigned int last;
    if (mark && led)
    {
        last = args->line;
    }
    else if (mark)
    {
        last = args->filled;
    }
    else if (displayed)
    {
        last = args->line;
    }
    else
    {
        last = args->line - 1u;
    }
    // a line shown on the first line of the fold is not a hidden line
    const unsigned int hidden = displayed ? (last - 1u) : last;
    if ((last == CLI_DOC_NONE) || (hidden <= args->opened))
    {
        return 0u;
    }
    return (last + 1u) | (displayed ? CLI_DOC_FOLD_DISPLAYED : 0u);
}

// the folds of `one` found, each passed to `each` with its first line and the last line that it hides. Then whether it
// shows the line that it closes on after what it hides. Each fold is the widest of the regions that open on its first
// line, in the order of their first lines. For a paged text, they are those of the lines that the view mirrors alone.
// There are none where the cells cannot meet the capacity that the call finds them in. This runs as a job of the
// store
void document_branch_folds_each(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one_read->lines;
    unsigned int first = 0u;
    unsigned int end = 0u;
    EMBED_CALL(document_branch_bounds, DocumentBranchCtx, .one_read = args->one_read, .low_pointer = &first,
               .high_pointer = &end);
    const unsigned int saved = end - first;
    // the widest fold of each line and the regions open above a line, no more than the regions they open
    unsigned long long opening = 0ULL;
    for (unsigned int line = first; line < end; line += 1u)
    {
        unsigned int word_4 = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * lines->lines) + line) * EMBED_SIZEOF(word_4),
            .dst = &word_4,
            .bytes = EMBED_SIZEOF(word_4)});

        opening += word_4 & CLI_DOC_REGION_COUNT;
    }
    const unsigned long long widest_bytes = (unsigned long long)saved * EMBED_SIZEOF(unsigned int);
    unsigned int *const widest =
        (saved != 0u) ? g_platform_guard->temporary_buf_alloc(widest_bytes + (opening * EMBED_SIZEOF(unsigned int)),
                                                              g_editor_owner)
                      : EMBED_NULL;
    if (widest == EMBED_NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = widest, .val = 0, .bytes = widest_bytes});
    unsigned int *const opened_on = widest + saved;
    unsigned int open = 0u;
    unsigned int filled = CLI_DOC_NONE;
    for (unsigned int line = first; line < end; line += 1u)
    {
        unsigned int regions = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * lines->lines) + line) * EMBED_SIZEOF(regions),
            .dst = &regions,
            .bytes = EMBED_SIZEOF(regions)});
        const unsigned int closes = (regions >> CLI_DOC_REGION_CLOSES_AT) & CLI_DOC_REGION_COUNT;
        unsigned int close = 0u;
        while ((close < closes) && (open != 0u))
        {
            open -= 1u;
            const unsigned int opened = opened_on[open];
            const unsigned int fold = EMBED_CALL(branch_fold_get, DocumentBranchCtx, .opened = opened, .line = line,
                                                 .close = close, .regions = regions, .filled = filled);
            if ((fold & ~CLI_DOC_FOLD_DISPLAYED) > (widest[opened - first] & ~CLI_DOC_FOLD_DISPLAYED))
            {
                widest[opened - first] = fold;
            }
            close += 1u;
        }
        for (unsigned int opens = regions & CLI_DOC_REGION_COUNT; opens != 0u; opens -= 1u)
        {
            opened_on[open] = line;
            open += 1u;
        }
        filled = ((regions & CLI_DOC_REGION_FILLED) != 0u) ? line : filled;
    }
    for (unsigned int at = 0u; at < saved; at += 1u)
    {
        if (widest[at] != 0u)
        {
            EMBED_CALL(args->each, FoldEachCfg, .context = args->context, .first = first + at,
                       .last = (widest[at] & ~CLI_DOC_FOLD_DISPLAYED) - 1u,
                       .displayed = (widest[at] & CLI_DOC_FOLD_DISPLAYED) != 0u);
        }
    }
    g_platform_guard->buf_release(widest, g_editor_owner);
}

// whether the folds of `one` go on. That is where its regions moved since they last went, and the walk colored every
// line of it. The step of the walk over it colored none, no coloring under way claims any, and the view mirrors lines
// of it
int document_branch_folds_ready(const DocumentBranchCtx *args)
{
    return args->one_read->regions_moved && !args->one_read->refused &&
           (args->one_read->cached_to > args->one_read->cached_from) && (args->one_read->lines.lines != 0u) &&
           !document_branch_claims_any(args);
}

// the names of `scope`, saved only where the region that each belongs to is at max `depth` deep. Where `waiting` is 1,
// the call also saves only those that do not wait for their region to open. The texts of those saved move down over
// those let go
EMBED_INLINE void branch_scope_leave(const DocumentBranchCtx *args)
{
    unsigned int saved = 0u;
    unsigned int used = 0u;
    for (unsigned int at = 0u; at < args->scope->count; at += 1u)
    {
        if ((args->scope->belongs[at] > args->depth) || (args->waiting && (args->scope->waits[at] != 0u)))
        {
            continue;
        }
        memor.move_down(&(MemoriaCfg){.dst = args->scope->text + used,
                                      .src = args->scope->text + args->scope->text_at[at],
                                      .bytes = args->scope->size[at]});
        args->scope->text_at[saved] = used;
        args->scope->size[saved] = args->scope->size[at];
        args->scope->named[saved] = args->scope->named[at];
        args->scope->belongs[saved] = args->scope->belongs[at];
        args->scope->waits[saved] = args->scope->waits[at];
        used += args->scope->size[saved];
        saved += 1u;
    }
    args->scope->moved = args->scope->moved || (saved != args->scope->count);
    args->scope->count = saved;
    args->scope->used = used;
}

// `size` bytes of `text` declared in `scope`, with a use of it named `named`. It belongs to the region `belongs` deep,
// and waits for it to open where `waits` is 1. The call passes over it where the scope holds no more
EMBED_INLINE void branch_scope_append(const DocumentBranchCtx *args)
{
    if ((args->scope->count == CLI_DOC_SCOPE_NAMES) || ((args->scope->used + args->size) > CLI_DOC_SCOPE_TEXT))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->scope->text + args->scope->used, .src = args->text, .bytes = args->size});
    args->scope->text_at[args->scope->count] = args->scope->used;
    args->scope->size[args->scope->count] = args->size;
    args->scope->named[args->scope->count] = args->named;
    args->scope->belongs[args->scope->count] = args->belongs;
    // `waiting` is 0 or 1
    args->scope->waits[args->scope->count] = (unsigned char)args->waits;
    args->scope->used += args->size;
    args->scope->count += 1u;
    args->scope->moved = 1;
}

// the name a use of `size` bytes of `text` takes in `scope`, its last declaration's that does not wait: CLI_DOC_NONE
// where none declares it
EMBED_INLINE unsigned int branch_scope_by_name(const DocumentBranchCtx *args)
{
    for (unsigned int at = args->scope_read->count; at > 0u; at -= 1u)
    {
        const unsigned int one = at - 1u;
        if ((args->scope_read->waits[one] == 0u) && (args->scope_read->size[one] == args->size_u64) &&
            (memor.cmp(&(MemoriaCfg){.src = args->scope_read->text + args->scope_read->text_at[one],
                                     .other = args->text,
                                     .bytes = args->size_u64}) == 0))
        {
            return args->scope_read->named[one];
        }
    }
    return CLI_DOC_NONE;
}

// `scope` written into `out`: its depth and the depth of its pairs as `depth.pairs`, then each name as
// `;named.belongs.waits.size:` and its text
EMBED_INLINE void branch_scope_write(const DocumentBranchCtx *args)
{
    mmgr_line_decimal(args->out, args->scope_read->depth, 1u);
    mmgr_line_ch(args->out, '.');
    mmgr_line_decimal(args->out, args->scope_read->pairs, 1u);
    for (unsigned int at = 0u; at < args->scope_read->count; at += 1u)
    {
        mmgr_line_ch(args->out, ';');
        mmgr_line_decimal(args->out, args->scope_read->named[at], 1u);
        mmgr_line_ch(args->out, '.');
        mmgr_line_decimal(args->out, args->scope_read->belongs[at], 1u);
        mmgr_line_ch(args->out, '.');
        mmgr_line_decimal(args->out, args->scope_read->waits[at], 1u);
        mmgr_line_ch(args->out, '.');
        mmgr_line_decimal(args->out, args->scope_read->size[at], 1u);
        mmgr_line_ch(args->out, ':');
        mmgr_line_put_n(args->out, args->scope_read->text + args->scope_read->text_at[at], args->scope_read->size[at]);
    }
}

// the scope written at the place `place` among the states of `one`, read into `scope`. The call reads as far as the
// text of each name is within it, and saves its place. It is empty where `place` is CLI_DOC_NONE or past the states
void document_branch_scope_read(const DocumentBranchCtx *args)
{
    unsigned int place = args->place;
    args->scope->depth = 0u;
    args->scope->pairs = 0u;
    args->scope->count = 0u;
    args->scope->used = 0u;
    args->scope->place = CLI_DOC_NONE;
    args->scope->moved = 1;
    if ((place == CLI_DOC_NONE) || (place >= args->one_read->state_count))
    {
        return;
    }
    char text[CLI_DOC_STATE];
    (void)EMBED_CALL(document_branch_state_text, DocumentBranchCtx, .one_read = args->one_read, .at = place,
                     .text_out = text);
    const char *at = text;
    args->scope->depth = EMBED_CALL(document_branch_digits, DocumentBranchCtx, .from_characters = &at, .after = '.');
    args->scope->pairs = EMBED_CALL(document_branch_digits, DocumentBranchCtx, .from_characters = &at, .after = '\0');
    while (at[0] == ';')
    {
        at += 1;
        const unsigned int named =
            EMBED_CALL(document_branch_digits, DocumentBranchCtx, .from_characters = &at, .after = '.');
        const unsigned int belongs =
            EMBED_CALL(document_branch_digits, DocumentBranchCtx, .from_characters = &at, .after = '.');
        const int waits =
            EMBED_CALL(document_branch_digits, DocumentBranchCtx, .from_characters = &at, .after = '.') != 0u;
        const unsigned int size =
            EMBED_CALL(document_branch_digits, DocumentBranchCtx, .from_characters = &at, .after = ':');
        if (cellul.len(&(CatenaFinitaCfg){.src = at, .cap = POOL_BYTES}) < size)
        {
            return;
        }
        EMBED_CALL(branch_scope_append, DocumentBranchCtx, .scope = args->scope, .text = at, .size = size,
                   .named = named, .belongs = belongs, .waits = waits);
        at += size;
    }
    args->scope->place = place;
    args->scope->moved = 0;
}

// the scope that the line `finding` colored last ends in, written into `out`. The call finds its place among the states
// of the text as it goes in. It writes it again only where it moved since the one before it. The return is its bytes.
// It is CLI_DOC_NONE for a scope with no depth, pairs or names, or one too large to write, and CLI_DOC_SCOPE_SAME for
// the one before it
EMBED_INLINE unsigned int branch_scope_find(const DocumentBranchCtx *args)
{
    CliBranchScope *const scope = &args->finding_out->scope;
    if ((scope->depth == 0u) && (scope->pairs == 0u) && (scope->count == 0u))
    {
        return CLI_DOC_NONE;
    }
    if (!scope->moved && args->finding_out->positioned)
    {
        return CLI_DOC_SCOPE_SAME;
    }
    EMBED_CALL(branch_scope_write, DocumentBranchCtx, .scope_read = scope, .out = args->out);
    const unsigned long long size = mmgr_line_finish(args->out);
    scope->moved = 0;
    args->finding_out->positioned = size != 0ULL;
    // a scope written within its capacity, which an unsigned int counts
    return (size != 0ULL) ? (unsigned int)size : CLI_DOC_NONE;
}

// the scope moved by a run whose roles are `roles`. The scope enters a region that the run opens, with the names that
// wait for it, or leaves a region that the run closes
EMBED_INLINE void branch_scope_region(const DocumentBranchCtx *args)
{
    CliBranchScope *const scope = args->scope;
    if ((args->roles & ROLE_REGION_OPENS) != 0u)
    {
        scope->depth += 1u;
        scope->moved = 1;
        for (unsigned int at = 0u; at < scope->count; at += 1u)
        {
            scope->waits[at] = (scope->belongs[at] == scope->depth) ? 0u : scope->waits[at];
        }
    }
    else if (((args->roles & ROLE_REGION_CLOSES) != 0u) && (scope->depth > 0u))
    {
        scope->depth -= 1u;
        scope->moved = 1;
        EMBED_CALL(branch_scope_leave, DocumentBranchCtx, .scope = scope, .depth = scope->depth, .waiting = 0);
    }
}

// a run named `named` whose roles are `roles`, with its `size` bytes at `text`. The call puts a parameter in the scope
// of the region that it opens, and a local in the scope that it is in. Where `renames`, it reads any other name
// through the scope. The return is the name that the run takes, `named` where the scope gives it none
EMBED_INLINE unsigned int branch_scope_named(const DocumentBranchCtx *args)
{
    CliBranchScope *const scope = args->scope;
    if ((args->roles & ROLE_PARAMETER) != 0u)
    {
        EMBED_CALL(branch_scope_append, DocumentBranchCtx, .scope = scope, .text = args->text, .size = args->size,
                   .named = args->named, .belongs = scope->depth + 1u, .waits = 1);
        return args->named;
    }
    if ((args->roles & ROLE_LOCAL) != 0u)
    {
        EMBED_CALL(branch_scope_append, DocumentBranchCtx, .scope = scope, .text = args->text, .size = args->size,
                   .named = args->named, .belongs = scope->depth, .waits = 0);
        return args->named;
    }
    if (!args->renames || ((args->roles & ROLE_NAME) == 0u))
    {
        return args->named;
    }
    const unsigned int declared = EMBED_CALL(branch_scope_by_name, DocumentBranchCtx, .scope_read = scope,
                                             .text = args->text, .size_u64 = args->size);
    return (declared != CLI_DOC_NONE) ? declared : args->named;
}

// the depth of the pairs, moved by a run named `name` whose roles are `roles`. The return is the name that a pair takes
// after the `names` that the language gives, by its rank and its depth. That is where `renames`, and the language ranks
// it. Else it is CLI_DOC_NONE. A pair that closes is at the depth of the one that it closes
EMBED_INLINE unsigned int branch_pair_named(const DocumentBranchCtx *args)
{
    CliBranchScope *const scope = args->scope;
    const int closes = (args->roles & ROLE_DEPTH_CLOSES) != 0u;
    const int opens = (args->roles & ROLE_DEPTH_OPENS) != 0u;
    scope->pairs -= (closes && (scope->pairs > 0u)) ? 1u : 0u;
    const unsigned int rank = ((closes || opens) && args->renames)
                                  ? EMBED_CALL(branch_depth_rank, DocumentBranchCtx, .finding = args->finding,
                                               .leaves = args->leaves, .name = args->name)
                                  : CLI_DOC_NONE;
    const unsigned int paired =
        (rank != CLI_DOC_NONE) ? args->names + (rank * CLI_HIGHLIGHT_DEPTHS) + (scope->pairs % CLI_HIGHLIGHT_DEPTHS)
                               : CLI_DOC_NONE;
    scope->pairs += opens ? 1u : 0u;
    scope->moved = scope->moved || closes || opens;
    return paired;
}

// the leaves of one line, walked through the scope of `finding`:
//
// - a region that its runs open deepens the scope, and the parameters of its function that wait for it open in it. A
//   region that they close lets go the names that belong to it.
// - the walk declares a local in the region that it is in, and a parameter in the one that the next region opens.
// - the end of a statement or a directive lets go the parameters that still wait, at once and at the end of the line.
// - each bare name, a use of the last declaration of it in the scope, takes the name of that declaration. One that the
//   walk reaches through the operator before it, with blanks between, does not.
// - a pair that it opens deepens the pairs of the scope, and one that it closes lets one go. Each run that opens or
//   closes one takes its name by the depth that it is at, from the name at `names` on, as `cli_document_names_write`
//   writes them.
//
// The return is the leaves, with the name of each run taken in that way, in the capacity of the work for them. It is
// the leaves as they came where the cells cannot meet that capacity
EMBED_INLINE CliLeaves branch_uses_by_name(const DocumentBranchCtx *args)
{
    CliLeaves named = *args->leaves;
    CliBranchScope *const scope = &args->finding_out->scope;
    const unsigned int names = args->finding_out->names;
    const int renaming = (args->leaves->runs != 0u) && (args->leaves->runs <= args->finding_out->named_capacity);
    unsigned int *const renamed = args->finding_out->named;
    const char *const line = args->leaves->line;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = line, .cap = POOL_BYTES});
    unsigned long long byte = 0ULL;
    unsigned int col = 0u;
    int ended = 0;
    int reached = 0;
    for (unsigned int run = 0u; run < args->leaves->runs; run += 1u)
    {
        const unsigned int name = args->leaves->name[run];
        const unsigned int roles = EMBED_CALL(document_branch_roles, DocumentBranchCtx, .finding = args->finding_out,
                                              .leaves = args->leaves, .name = name);
        const int through = reached;
        // the empty name, a blank's, is between an operator and the name it reaches
        reached = ((roles & ROLE_REACHES) != 0u) || (reached && (name == 0u));
        const unsigned long long from =
            EMBED_CALL(cli_symbols_size_internal.byte_at, CliSymbolsSizeCtx, .line = line, .size = size,
                       .col = args->leaves->col[run], .byte = &byte, .at = &col);
        const unsigned int end = ((run + 1u) < args->leaves->runs) ? args->leaves->col[run + 1u] : args->leaves->end;
        const unsigned long long to = EMBED_CALL(cli_symbols_size_internal.byte_at, CliSymbolsSizeCtx, .line = line,
                                                 .size = size, .col = end, .byte = &byte, .at = &col);
        // a run's bytes lie within its line, which an unsigned int counts
        const unsigned int bytes = (unsigned int)(to - from);
        EMBED_CALL(branch_scope_region, DocumentBranchCtx, .scope = scope, .roles = roles);
        const unsigned int as =
            EMBED_CALL(branch_scope_named, DocumentBranchCtx, .scope = scope, .roles = roles, .text = line + from,
                       .size = bytes, .named = name, .renames = renaming && !through);
        if ((roles & ROLE_ENDS) != 0u)
        {
            EMBED_CALL(branch_scope_leave, DocumentBranchCtx, .scope = scope, .depth = CLI_DOC_NONE, .waiting = 1);
            ended = 1;
        }
        const unsigned int paired = EMBED_CALL(branch_pair_named, DocumentBranchCtx, .scope = scope, .roles = roles,
                                               .renames = renaming && (names != 0u), .names = names,
                                               .finding = args->finding_out, .leaves = args->leaves, .name = name);
        if (renaming)
        {
            renamed[run] = (paired != CLI_DOC_NONE) ? paired : as;
        }
    }
    if (ended)
    {
        EMBED_CALL(branch_scope_leave, DocumentBranchCtx, .scope = scope, .depth = CLI_DOC_NONE, .waiting = 1);
    }
    named.name = renaming ? renamed : args->leaves->name;
    return named;
}

// the leaves of one line, colored inside the step's job. The call names its runs through the scope, and reads its
// regions.
// It writes the state that the colorer leaves it in, and the scope that it ends in, as a record of its own. That goes
// after what the bundle found on the lines before it. It writes nothing where the cells refused the capacity for one
// before it, or refuse it
void document_branch_find(const CliLeavesEachCfg *args)
{
    const CliLeaves *leaves = args->leaves;
    CliBranchFinding *const finding = (CliBranchFinding *)args->context;
    if (finding->refused || finding->filled)
    {
        return;
    }
    const CliLeaves named =
        EMBED_CALL(branch_uses_by_name, DocumentBranchCtx, .finding_out = finding, .leaves = leaves);
    const unsigned int regions =
        EMBED_CALL(branch_regions_get, DocumentBranchCtx, .finding = finding, .leaves = leaves);
    char scoped[CLI_DOC_STATE];
    VerbaLinea scope = {scoped, EMBED_SIZEOF(scoped), 0ULL};
    const unsigned int scope_size =
        EMBED_CALL(branch_scope_find, DocumentBranchCtx, .finding_out = finding, .out = &scope);
    const unsigned int scope_bytes =
        ((scope_size != CLI_DOC_NONE) && (scope_size != CLI_DOC_SCOPE_SAME)) ? scope_size : 0u;
    // the state of the colorer, no longer than the capacity that it goes in, which an unsigned int counts
    const unsigned int ended = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = leaves->ended, .cap = POOL_BYTES});
    const unsigned long long ended_words = (ended + 3ULL) / 4ULL;
    const unsigned long long words =
        CLI_DOC_FOUND_HEAD + (2ULL * named.runs) + ended_words + ((scope_bytes + 3ULL) / 4ULL);
    // the lines past the capacity are the next bundle's
    if ((finding->used + words) > finding->found_capacity)
    {
        finding->filled = 1;
        return;
    }
    unsigned int *const record = finding->found + finding->used;
    record[0] = named.runs;
    record[1] = regions;
    record[2] = ended;
    record[3] = scope_size;
    record[4] = leaves->end;
    unsigned int *const cols = record + CLI_DOC_FOUND_HEAD;
    memor.cpy(&(MemoriaCfg){.dst = cols, .src = named.col, .bytes = named.runs * EMBED_SIZEOF(*cols)});
    memor.cpy(&(MemoriaCfg){.dst = cols + named.runs, .src = named.name, .bytes = named.runs * EMBED_SIZEOF(*cols)});
    char *const text = (char *)(cols + (2u * named.runs));
    memor.cpy(&(MemoriaCfg){.dst = text, .src = leaves->ended, .bytes = ended});
    memor.cpy(&(MemoriaCfg){.dst = text + (4ULL * ended_words), .src = scoped, .bytes = scope_bytes});
    finding->used += words;
}

// what `finding` found on the lines from `first`, put into `one` in turn. The walk enters the first line in the state
// `*entering`, and in the scope at the place `place` among the states of the text. For each line, the call puts:
//
// - the state that the walk entered it in, and the state that it ends in
// - its regions, and its runs saved: those of a paged text where the view mirrors the line or the range passes it on
// - the runs passed on, where the range passes it on, each no further than the columns of the text where the range
//   names them
//
// Where `stopping` is 1, the call stops at the first line that the walk entered in the state that it entered it in
// before, and sets `*stopped`. The return is the line after the last put. This runs as a job of the store
unsigned int document_branch_found_append(const DocumentBranchCtx *args)
{
    unsigned int *entering = args->entering;
    int *stopped = args->stopped;
    const CliStoredLines *const lines = &args->one->lines;
    const unsigned int hand_from = args->range->requested ? args->range->hand_from : args->one->cached_from;
    const unsigned int hand_to = args->range->requested ? args->range->hand_to : args->one->cached_to;
    args->range->columns = (args->range->columns != 0ULL) ? args->one->columns : 0ULL;
    const unsigned int *record = args->finding->found;
    const unsigned int *const last = record + args->finding->used;
    // the words that the records of the bundle take at max, thus the call takes the cell of the runs once for the
    // bundle
    unsigned long long more = 0ULL;
    for (const unsigned int *counted = record; counted < last;)
    {
        const unsigned int runs = counted[0];
        const unsigned int scope_size = counted[3];
        const int written = (scope_size != CLI_DOC_NONE) && (scope_size != CLI_DOC_SCOPE_SAME);
        more += CLI_DOC_RECORD_HEAD + (2ULL * runs);
        counted +=
            CLI_DOC_FOUND_HEAD + (2u * runs) + ((counted[2] + 3u) / 4u) + (written ? ((scope_size + 3u) / 4u) : 0u);
    }
    if (((args->one->run_used + more) > args->one->run_capacity) &&
        !EMBED_CALL(document_branch_runs_capacity, DocumentBranchCtx, .one = args->one, .more = more))
    {
        args->one->refused = 1;
    }
    unsigned int line = args->first;
    unsigned int scoped = args->place;
    while ((record < last) && (line < lines->lines) && !args->one->refused)
    {
        unsigned int begun_word = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + line) * EMBED_SIZEOF(begun_word),
            .dst = &begun_word,
            .bytes = EMBED_SIZEOF(begun_word)});
        if (args->stopping && (begun_word == *entering))
        {
            *stopped = 1;
            break;
        }
        const unsigned int runs = record[0];
        const unsigned int ended_words = (record[2] + 3u) / 4u;
        const unsigned int *const found_col = record + CLI_DOC_FOUND_HEAD;
        const char *const ended = (const char *)(found_col + (2u * runs));
        const unsigned int scope_size = record[3];
        const int written = (scope_size != CLI_DOC_NONE) && (scope_size != CLI_DOC_SCOPE_SAME);
        {
            const unsigned int stored_value = *entering;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = lines->words,
                .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + line) * EMBED_SIZEOF(stored_value),
                .src = &stored_value,
                .bytes = EMBED_SIZEOF(stored_value)});
        }
        const unsigned int ends = EMBED_CALL(document_branch_state_ended, DocumentBranchCtx, .one = args->one,
                                             .record = record, .text = ended, .read = &scoped);
        {
            const unsigned int stored_value = ends;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = lines->words,
                .offset = (((unsigned long long)CLI_DOC_WORD_ENDED * lines->lines) + line) * EMBED_SIZEOF(stored_value),
                .src = &stored_value,
                .bytes = EMBED_SIZEOF(stored_value)});
        }
        unsigned int regions_word = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * lines->lines) + line) * EMBED_SIZEOF(regions_word),
            .dst = &regions_word,
            .bytes = EMBED_SIZEOF(regions_word)});
        args->one->regions_moved = args->one->regions_moved || (regions_word != record[1]);
        {
            const unsigned int stored_value = record[1];
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = lines->words,
                                    .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * lines->lines) + line) *
                                              EMBED_SIZEOF(stored_value),
                                    .src = &stored_value,
                                    .bytes = EMBED_SIZEOF(stored_value)});
        }
        const CliLeaves saved = {EMBED_NULL, runs,       found_col,  found_col + runs,
                                 EMBED_NULL, EMBED_NULL, EMBED_NULL, record[4]};
        const int transferred = (line >= hand_from) && (line < hand_to);
        const int cached = (line >= args->one->cached_from) && (line < args->one->cached_to);
        if (!args->one->paged || cached || transferred)
        {
            EMBED_CALL(document_branch_runs_save, DocumentBranchCtx, .one = args->one, .line = line, .leaves = &saved);
        }
        else
        {
            {
                const unsigned int stored_value = DOC_NO_RUNS;
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = lines->words,
                                        .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) *
                                                  EMBED_SIZEOF(stored_value),
                                        .src = &stored_value,
                                        .bytes = EMBED_SIZEOF(stored_value)});
            }
        }
        if (transferred)
        {
            EMBED_CALL(document_branch_runs_append, DocumentBranchCtx, .range = args->range, .line = line,
                       .leaves = &saved);
        }
        *entering = ends;
        line += 1u;
        record += CLI_DOC_FOUND_HEAD + (2u * runs) + ended_words + (written ? ((scope_size + 3u) / 4u) : 0u);
    }
    return line;
}
