// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_color.c: the coloring of a batch of lines. It reads the scopes and the regions that the
// grammar's roles name, and finds the state that each line ends in. Then it takes the step of the walk.
#include "document_branch_internal.h"

// one name of a grammar, passed over as the call counts its names
void branch_name_pass(const CliNameEachCfg *args)
{
    (void)args;
}

// the grammar of the text under `key`, copied into `text_out`. The return is 1, or 0 where the store holds no text
// there
EMBED_INLINE int names_grammar_read(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = one->grammar, .bytes = sizeof(one->grammar)});
    }
    return one != NULL;
}

unsigned int cli_document_names_count(const CliDocumentNamesCfg *args)
{
    char grammar[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(names_grammar_read, DocumentBranchCtx, .key = args->key, .text_out = grammar))
    {
        if (args->serial != NULL)
        {
            *args->serial = 0u;
        }
        return 0u;
    }
    return EMBED_CALL(cli_highlight_names.count, CliHighlightNamesCfg, .key = grammar, .serial = args->serial);
}

int cli_document_name_read(const CliDocumentNamesCfg *args)
{
    char grammar[CLI_NAME_MAX_LEN];
    return EMBED_CALL(names_grammar_read, DocumentBranchCtx, .key = args->key, .text_out = grammar) &&
           EMBED_CALL(cli_highlight_names.read, CliHighlightNamesCfg, .key = grammar, .name = args->name,
                      .out = args->out);
}

unsigned int cli_document_name_place(const CliDocumentNamesCfg *args)
{
    char grammar[CLI_NAME_MAX_LEN];
    return EMBED_CALL(names_grammar_read, DocumentBranchCtx, .key = args->key, .text_out = grammar)
               ? EMBED_CALL(cli_highlight_names.place, CliHighlightNamesCfg, .key = grammar, .text = args->text)
               : 0u;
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

// the number the digits from `*from` write, `*from` moved past them and past the character `after` where it follows
// them, never past the NUL that ends them
EMBED_INLINE unsigned int branch_digits(const DocumentBranchCtx *args)
{
    const char **from = args->from_characters;
    unsigned int value = 0u;
    unsigned long long end = 0ULL;
    // a state's digits write a place among the states, which an unsigned int counts
    value = (unsigned int)EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = *from, .at = 0ULL,
                                     .size = cellul.len(&(CatenaFinitaCfg){.src = *from, .cap = CLI_POOL_BYTES}),
                                     .end = &end);
    *from += end;
    *from += (((*from)[0] == args->after) && (args->after != '\0')) ? 1 : 0;
    return value;
}

// the scope written at the place `place` among the states of `one`, read into `scope`. The call reads as far as the
// text of each name is within it, and saves its place. It is empty where `place` is CLI_DOC_NONE or past the states
EMBED_INLINE void branch_scope_read(const DocumentBranchCtx *args)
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
    (void)EMBED_CALL(branch_state_text, DocumentBranchCtx, .one_read = args->one_read, .at = place, .text_out = text);
    const char *at = text;
    args->scope->depth = EMBED_CALL(branch_digits, DocumentBranchCtx, .from_characters = &at, .after = '.');
    args->scope->pairs = EMBED_CALL(branch_digits, DocumentBranchCtx, .from_characters = &at, .after = '\0');
    while (at[0] == ';')
    {
        at += 1;
        const unsigned int named = EMBED_CALL(branch_digits, DocumentBranchCtx, .from_characters = &at, .after = '.');
        const unsigned int belongs = EMBED_CALL(branch_digits, DocumentBranchCtx, .from_characters = &at, .after = '.');
        const int waits = EMBED_CALL(branch_digits, DocumentBranchCtx, .from_characters = &at, .after = '.') != 0u;
        const unsigned int size = EMBED_CALL(branch_digits, DocumentBranchCtx, .from_characters = &at, .after = ':');
        if (cellul.len(&(CatenaFinitaCfg){.src = at, .cap = CLI_POOL_BYTES}) < size)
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
    if ((args->roles & CLI_ROLE_REGION_OPENS) != 0u)
    {
        scope->depth += 1u;
        scope->moved = 1;
        for (unsigned int at = 0u; at < scope->count; at += 1u)
        {
            scope->waits[at] = (scope->belongs[at] == scope->depth) ? 0u : scope->waits[at];
        }
    }
    else if (((args->roles & CLI_ROLE_REGION_CLOSES) != 0u) && (scope->depth > 0u))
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
    if ((args->roles & CLI_ROLE_PARAMETER) != 0u)
    {
        EMBED_CALL(branch_scope_append, DocumentBranchCtx, .scope = scope, .text = args->text, .size = args->size,
                   .named = args->named, .belongs = scope->depth + 1u, .waits = 1);
        return args->named;
    }
    if ((args->roles & CLI_ROLE_LOCAL) != 0u)
    {
        EMBED_CALL(branch_scope_append, DocumentBranchCtx, .scope = scope, .text = args->text, .size = args->size,
                   .named = args->named, .belongs = scope->depth, .waits = 0);
        return args->named;
    }
    if (!args->renames || ((args->roles & CLI_ROLE_NAME) == 0u))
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
    const int closes = (args->roles & CLI_ROLE_DEPTH_CLOSES) != 0u;
    const int opens = (args->roles & CLI_ROLE_DEPTH_OPENS) != 0u;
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
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = line, .cap = CLI_POOL_BYTES});
    unsigned long long byte = 0ULL;
    unsigned int col = 0u;
    int ended = 0;
    int reached = 0;
    for (unsigned int run = 0u; run < args->leaves->runs; run += 1u)
    {
        const unsigned int name = args->leaves->name[run];
        const unsigned int roles = EMBED_CALL(branch_roles, DocumentBranchCtx, .finding = args->finding_out,
                                              .leaves = args->leaves, .name = name);
        const int through = reached;
        // the empty name, a blank's, is between an operator and the name it reaches
        reached = ((roles & CLI_ROLE_REACHES) != 0u) || (reached && (name == 0u));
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
        if ((roles & CLI_ROLE_ENDS) != 0u)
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
static void branch_find(const CliLeavesEachCfg *args)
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
    VerbaLinea scope = {scoped, sizeof(scoped), 0ULL};
    const unsigned int scope_size =
        EMBED_CALL(branch_scope_find, DocumentBranchCtx, .finding_out = finding, .out = &scope);
    const unsigned int scope_bytes =
        ((scope_size != CLI_DOC_NONE) && (scope_size != CLI_DOC_SCOPE_SAME)) ? scope_size : 0u;
    // the state of the colorer, no longer than the capacity that it goes in, which an unsigned int counts
    const unsigned int ended =
        (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = leaves->ended, .cap = CLI_POOL_BYTES});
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
    memor.cpy(&(MemoriaCfg){.dst = cols, .src = named.col, .bytes = named.runs * sizeof(*cols)});
    memor.cpy(&(MemoriaCfg){.dst = cols + named.runs, .src = named.name, .bytes = named.runs * sizeof(*cols)});
    char *const text = (char *)(cols + (2u * named.runs));
    memor.cpy(&(MemoriaCfg){.dst = text, .src = leaves->ended, .bytes = ended});
    memor.cpy(&(MemoriaCfg){.dst = text + (4ULL * ended_words), .src = scoped, .bytes = scope_bytes});
    finding->used += words;
}

// whether a coloring under way claims the line `line` of `one`
EMBED_INLINE int branch_claim(const DocumentBranchCtx *args)
{
    for (unsigned int at = 0u; at < CLI_DOC_CLAIMS; at += 1u)
    {
        if ((args->line >= args->one_read->claim_from[at]) && (args->line < args->one_read->claim_to[at]))
        {
            return 1;
        }
    }
    return 0;
}

// whether a coloring under way claims any line of `one`
int branch_claims_any(const DocumentBranchCtx *args)
{
    for (unsigned int at = 0u; at < CLI_DOC_CLAIMS; at += 1u)
    {
        if (args->one_read->claim_to[at] > args->one_read->claim_from[at])
        {
            return 1;
        }
    }
    return 0;
}

// the lines from `first` to before `end` of `one`, claimed by a coloring under way. The return is the place of the
// claim among those of the text, CLI_DOC_CLAIMS where every place is in use, with none claimed
EMBED_INLINE unsigned int branch_claim_append(const DocumentBranchCtx *args)
{
    for (unsigned int at = 0u; at < CLI_DOC_CLAIMS; at += 1u)
    {
        if (args->one->claim_from[at] == args->one->claim_to[at])
        {
            args->one->claim_from[at] = args->first;
            args->one->claim_to[at] = args->end;
            return at;
        }
    }
    return CLI_DOC_CLAIMS;
}

// the claim at `at` among those of `one` let go, and the walk woken for the lines it claimed, which it left to it
EMBED_INLINE void branch_claim_drop(const DocumentBranchCtx *args)
{
    CliStoredText *one = args->one;
    if (args->at < CLI_DOC_CLAIMS)
    {
        one->claim_from[args->at] = 0u;
        one->claim_to[args->at] = 0u;
    }
    EMBED_CALL(cli_document_internal.wake, CliDocumentCtx, .one = one);
}

// the state that a line ends in, of the record that the bundle found for it at `record`, with the state of its colorer
// at `text`. It is the state of the colorer, with the place of its scope after the mark. The call reads the place where
// the record writes the scope, and else takes the one that `read` gives, and saves it back into `read`. It is the
// state of the colorer alone where the scope has no place, or the two do not fit. The return is the place of the state
// among those of the text
EMBED_INLINE unsigned int branch_state_ended(const DocumentBranchCtx *args)
{
    const unsigned int *const record = args->record;
    const char *const ended = args->text;
    const unsigned int scope_size = record[3];
    if ((scope_size != CLI_DOC_NONE) && (scope_size != CLI_DOC_SCOPE_SAME))
    {
        char scope[CLI_DOC_STATE];
        memor.cpy(&(MemoriaCfg){.dst = scope, .src = ended + (4u * ((record[2] + 3u) / 4u)), .bytes = scope_size});
        scope[scope_size] = '\0';
        *args->read = EMBED_CALL(branch_state, DocumentBranchCtx, .one = args->one, .text = scope);
    }
    char state[CLI_DOC_STATE];
    VerbaLinea out = {state, sizeof(state), 0ULL};
    mmgr_line_put_n(&out, ended, record[2]);
    const unsigned long long colorer = out.at;
    if ((scope_size != CLI_DOC_NONE) && (*args->read != CLI_DOC_NONE))
    {
        mmgr_line_ch(&out, CLI_DOC_SCOPE_MARK);
        mmgr_line_decimal(&out, *args->read, 1u);
    }
    if (mmgr_line_finish(&out) == 0ULL)
    {
        state[colorer] = '\0';
    }
    return EMBED_CALL(branch_state, DocumentBranchCtx, .one = args->one, .text = state);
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
EMBED_INLINE unsigned int branch_found_append(const DocumentBranchCtx *args)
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
        !EMBED_CALL(branch_runs_capacity, DocumentBranchCtx, .one = args->one, .more = more))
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
            .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + line) * sizeof(begun_word),
            .dst = &begun_word,
            .bytes = sizeof(begun_word)});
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
                .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + line) * sizeof(stored_value),
                .src = &stored_value,
                .bytes = sizeof(stored_value)});
        }
        const unsigned int ends = EMBED_CALL(branch_state_ended, DocumentBranchCtx, .one = args->one, .record = record,
                                             .text = ended, .read = &scoped);
        {
            const unsigned int stored_value = ends;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = lines->words,
                .offset = (((unsigned long long)CLI_DOC_WORD_ENDED * lines->lines) + line) * sizeof(stored_value),
                .src = &stored_value,
                .bytes = sizeof(stored_value)});
        }
        unsigned int regions_word = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * lines->lines) + line) * sizeof(regions_word),
            .dst = &regions_word,
            .bytes = sizeof(regions_word)});
        args->one->regions_moved = args->one->regions_moved || (regions_word != record[1]);
        {
            const unsigned int stored_value = record[1];
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = lines->words,
                .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * lines->lines) + line) * sizeof(stored_value),
                .src = &stored_value,
                .bytes = sizeof(stored_value)});
        }
        const CliLeaves saved = {NULL, runs, found_col, found_col + runs, NULL, NULL, NULL, record[4]};
        const int transferred = (line >= hand_from) && (line < hand_to);
        const int cached = (line >= args->one->cached_from) && (line < args->one->cached_to);
        if (!args->one->paged || cached || transferred)
        {
            EMBED_CALL(branch_runs_save, DocumentBranchCtx, .one = args->one, .line = line, .leaves = &saved);
        }
        else
        {
            {
                const unsigned int stored_value = CLI_DOC_NO_RUNS;
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = lines->words,
                    .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) * sizeof(stored_value),
                    .src = &stored_value,
                    .bytes = sizeof(stored_value)});
            }
        }
        if (transferred)
        {
            EMBED_CALL(branch_runs_append, DocumentBranchCtx, .range = args->range, .line = line, .leaves = &saved);
        }
        *entering = ends;
        line += 1u;
        record += CLI_DOC_FOUND_HEAD + (2u * runs) + ended_words + (written ? ((scope_size + 3u) / 4u) : 0u);
    }
    return line;
}

// the state that the walk enters the line `first` in, that of the text at `entering`, copied into `text_out`,
// CLI_DOC_STATE bytes, cut at its mark. The call reads the scope at the place after the mark into that of the finding.
// The return is whether it copied the state whole
EMBED_INLINE int branch_state_entered(const DocumentBranchCtx *args)
{
    char *const state = args->text_out;
    CliBranchFinding *const finding = args->finding_out;
    const int stated = EMBED_CALL(branch_state_text, DocumentBranchCtx, .one_read = args->one_read,
                                  .at = *args->entering, .text_out = state) != 0ULL;
    const char *const mark =
        stated ? cellul.chr(&(CatenaFinitaCfg){.src = state, .cap = CLI_POOL_BYTES, .byte = CLI_DOC_SCOPE_MARK}) : NULL;
    const char *place = (mark != NULL) ? (mark + 1) : NULL;
    EMBED_CALL(branch_scope_read, DocumentBranchCtx, .one_read = args->one_read,
               .place = (place != NULL)
                            ? EMBED_CALL(branch_digits, DocumentBranchCtx, .from_characters = &place, .after = '\0')
                            : CLI_DOC_NONE,
               .scope = &finding->scope);
    finding->positioned = finding->scope.place != CLI_DOC_NONE;
    if (mark != NULL)
    {
        // the mark is within the state copied
        state[mark - state] = '\0';
    }
    return stated;
}

// the lines of `line_characters` from `first` to before `to` that the bytes of the range reach, counted, one at the
// least. The call takes the bytes spent from those of the range, where it counts them. It puts their bytes, each with
// its newline, into `units_pointer`, and those of the longest into `max_pointer`
EMBED_INLINE unsigned int branch_lines_spent(const DocumentBranchCtx *args)
{
    const char **const line = args->line_characters;
    CliBranchRange *const range = args->range;
    unsigned int spend = 0u;
    unsigned long long spent = 0ULL;
    while ((line != NULL) && ((args->first + spend) < args->to) &&
           ((spend == 0u) || (range->bytes == CLI_DOC_ALL_BYTES) || (spent < range->bytes)))
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = line[spend], .cap = CLI_POOL_BYTES});
        spent += (range->bytes != CLI_DOC_ALL_BYTES) ? (length + 1ULL) : 0ULL;
        *args->units_pointer += length + 1ULL;
        *args->max_pointer = (length > *args->max_pointer) ? length : *args->max_pointer;
        spend += 1u;
    }
    if (range->bytes != CLI_DOC_ALL_BYTES)
    {
        range->bytes -= (spent < range->bytes) ? spent : range->bytes;
    }
    return spend;
}

// One coloring of a bundle, inside the step's job. It holds the grammar, the state that
// the first line enters in, and the lines and their count. Then whether the last ends the text, and what the coloring
// finds. Last are the state that it ends in, why it refused, and whether it colored
typedef struct
{
    const char *grammar;
    const char *state;
    const char **lines;
    unsigned int count;
    int ends;
    CliBranchFinding *finding;
    VerbaLinea *ended;
    VerbaLinea *err_msg;
    int colored;
} BranchColoring;

// the lines of the bundle colored inside the step's job, from the copies that the step made
static void branch_bundle_colored(void *context)
{
    // Explicit cast reads the context as the coloring that the step gave
    BranchColoring *const coloring = (BranchColoring *)context;
    coloring->colored =
        EMBED_CALL(cli_highlight_key.leaves, CliHighlightKeyCfg, .key = coloring->grammar, .state = coloring->state,
                   .lines = coloring->lines, .count = coloring->count, .ends = coloring->ends, .each = branch_find,
                   .context = coloring->finding, .ended = coloring->ended, .err_msg = coloring->err_msg);
}

// one bundle of the lines from `first` to before `to` of `one`, colored from the state `*entering` that the walk enters
// the first in. That is no more than CLI_DOC_BATCH lines where `stopping` is 1, else CLI_DOC_RUN, or CLI_DOC_STEP where
// the bytes of the range reach no further. Of those, it is as many as its bytes reach, one at the least, with those
// spent taken from them.
//
// The call claims the lines, colors them in `work`, and puts them in, all inside one job of the store. Its caller saves
// the text across it.
//
// Where the text moved meanwhile, the call puts none in, and marks the range stale. Where the grammar or the cells
// refused them, it puts none in, and marks the text refused. The return is the line after the last put. This runs as
// a job of the store
EMBED_INLINE unsigned int branch_batch_color(const DocumentBranchCtx *args)
{
    unsigned int to = args->to;
    unsigned int max = CLI_DOC_BATCH;
    if (!args->stopping)
    {
        max = (args->range->bytes != CLI_DOC_ALL_BYTES) ? CLI_DOC_STEP : CLI_DOC_RUN;
    }
    const unsigned int end = ((to - args->first) > max) ? (args->first + max) : to;
    // what the bundle reads outside the jobs of the store, copied as the call claims its lines. It is the serial of the
    // text, its key, and the key of its grammar. Then whether it is a paged text, whether its last line ends it, and
    // how many lines it counts
    const unsigned long long serial = args->one->serial;
    char key[CLI_NAME_MAX_LEN];
    char grammar[CLI_NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = key, .src = args->one->key, .bytes = sizeof(key)});
    memor.cpy(&(MemoriaCfg){.dst = grammar, .src = args->one->grammar, .bytes = sizeof(grammar)});
    const int paged = args->one->paged;
    const int whole = args->one->whole;
    const unsigned int count = args->one->lines.lines;
    CliBranchFinding finding;
    finding.named = NULL;
    finding.named_capacity = 0ULL;
    finding.found = NULL;
    finding.found_capacity = 0ULL;
    finding.filled = 0;
    finding.names = args->one->names;
    finding.used = 0ULL;
    finding.refused = 0;
    // the state that the walk enters the first line in, copied out. The call passes the own state of the colorer to
    // it, and reads the scope at the place after the mark into the bundle
    char state[CLI_DOC_STATE];
    const int stated = EMBED_CALL(branch_state_entered, DocumentBranchCtx, .one_read = args->one,
                                  .entering = args->entering, .text_out = state, .finding_out = &finding);
    // the roles of the grammar's names copied, read first where they were not
    branch_roles_read(args);
    const unsigned int roles = args->one->roles_complete ? args->one->roles_capacity : 0u;
    // where each line read starts, the roles and the UTF-8 of a text read whole, in one cell the bundle gives back
    unsigned int read = args->first;
    const unsigned long long text_capacity =
        paged ? 0ULL
              : EMBED_CALL(branch_lines_measure, DocumentBranchCtx, .lines = &args->one->lines, .first = args->first,
                           .end = end, .bytes = args->range->bytes, .read = &read);
    const unsigned long long starts_bytes = (unsigned long long)(end - args->first) * sizeof(const char *);
    const unsigned long long roles_bytes = (unsigned long long)roles * sizeof(unsigned int);
    char *const cell =
        g_platform_guard->temporary_buf_alloc(starts_bytes + roles_bytes + text_capacity, g_cli_editor_owner);
    const char **line = (const char **)(void *)cell;
    finding.roles = NULL;
    finding.roles_count = 0u;
    if (cell != NULL)
    {
        finding.roles = (const unsigned int *)(void *)(cell + starts_bytes);
        finding.roles_count = roles;
        if (roles_bytes != 0ULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->one->roles, .dst = cell + starts_bytes, .bytes = roles_bytes});
        }
        if (!paged)
        {
            EMBED_CALL(branch_lines_write, DocumentBranchCtx, .lines = &args->one->lines, .from = args->first,
                       .to = read, .text_out = cell + starts_bytes + roles_bytes, .capacity = text_capacity,
                       .line_characters = line);
        }
    }
    const unsigned int claim =
        EMBED_CALL(branch_claim_append, DocumentBranchCtx, .one = args->one, .first = args->first, .end = end);
    char *reserved = NULL;
    if (paged && (cell != NULL))
    {
        unsigned long long inner_count = 0ULL;
        reserved = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = key, .from = args->first, .to = end,
                              .line = line, .count = &inner_count, .owner = g_cli_editor_owner);
        // the call reads no more lines than the caller asked, which an unsigned int counts
        read = args->first + (unsigned int)inner_count;
    }
    line = (paged && (reserved == NULL)) ? NULL : line;
    // the lines read colored as far as the range's bytes reach, one at the least
    unsigned long long total = 0ULL;
    unsigned long long longest = 0ULL;
    const unsigned int spend =
        EMBED_CALL(branch_lines_spent, DocumentBranchCtx, .line_characters = line, .first = args->first, .to = read,
                   .range = args->range, .units_pointer = &total, .max_pointer = &longest);
    // the names of the runs of a line, one run for each of its bytes at max, and the records. That is two words for
    // each run, the head of a record, and CLI_DOC_FOUND_STATE words of its state for each line. Then the words of one
    // state and scope whole. The lines past them go to the next bundle
    finding.named_capacity = longest + 2ULL;
    finding.found_capacity = (2ULL * total) + ((unsigned long long)spend * (CLI_DOC_FOUND_HEAD + CLI_DOC_FOUND_STATE)) +
                             (CLI_DOC_STATE / 2ULL);
    const unsigned long long named_bytes = finding.named_capacity * sizeof(unsigned int);
    char *const found_cell =
        (spend != 0u) ? g_platform_guard->temporary_buf_alloc(
                            named_bytes + (finding.found_capacity * sizeof(unsigned int)), g_cli_editor_owner)
                      : NULL;
    finding.named = (unsigned int *)(void *)found_cell;
    finding.found = (found_cell != NULL) ? (unsigned int *)(void *)(found_cell + named_bytes) : NULL;
    int colored = 0;
    if ((line != NULL) && (found_cell != NULL))
    {
        char ended[CLI_DOC_STATE];
        VerbaLinea last = {ended, sizeof(ended), 0ULL};
        char why[CLI_NAME_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        // the coloring runs inside the step's job, from the copies that the step made as it claimed the lines
        BranchColoring coloring = {grammar,
                                   stated ? state : "root",
                                   line,
                                   spend,
                                   ((args->first + spend) == count) && whole,
                                   &finding,
                                   &last,
                                   &err_msg,
                                   0};
        branch_bundle_colored(&coloring);
        colored = coloring.colored;
    }
    g_platform_guard->persistent_buf_release(reserved, g_cli_editor_owner);
    EMBED_CALL(branch_claim_drop, DocumentBranchCtx, .one = args->one, .at = claim);
    unsigned int put = args->first;
    if (args->one->let_go || (args->one->serial != serial))
    {
        args->range->stale = 1;
    }
    else if (!colored)
    {
        args->one->refused = 1;
    }
    else
    {
        put = EMBED_CALL(branch_found_append, DocumentBranchCtx, .one = args->one, .finding = &finding,
                         .first = args->first, .place = finding.scope.place, .stopping = args->stopping,
                         .entering = args->entering, .stopped = args->stopped, .range = args->range);
        args->one->refused = args->one->refused || finding.refused;
    }
    g_platform_guard->persistent_buf_release(found_cell, g_cli_editor_owner);
    g_platform_guard->persistent_buf_release(cell, g_cli_editor_owner);
    return put;
}

// the lines from `from` to `to` of `one`, colored. The walk enters the first in the state that the line above it ends
// in. It enters it from root where it is the first line, or where the walk did not color the line above. Where
// `stopping` is 1, the walk stops at the first line that it entered in the state that it entered it in before.
//
// It colors each line whole from left to right. The lines are those that the bytes of the range reach, the last maybe
// past them, with those spent taken from them. It colors one bundle at a time, in a work claimed for them.
//
// The call passes on in it the runs of those that the range passes on. Those of each line go no further than the
// columns of the range, where it names them. The return is the line after the last colored. This runs as a job of
// the store, with the coloring of each bundle inside it. Its caller saves the text across it
EMBED_INLINE unsigned int branch_color(const DocumentBranchCtx *args)
{
    unsigned int word_2 = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = (&args->one->lines)->words,
        .offset = (((unsigned long long)CLI_DOC_WORD_ENDED * (&args->one->lines)->lines) + (args->from - 1u)) *
                  sizeof(word_2),
        .dst = &word_2,
        .bytes = sizeof(word_2)});

    const unsigned int above = (args->from != 0u) ? word_2 : CLI_DOC_UNCOLORED;
    unsigned int entering = (above != CLI_DOC_UNCOLORED) ? above : CLI_DOC_ROOT;
    unsigned int line = args->from;
    int stopped = 0;
    while (!stopped && !args->one->refused && !args->range->stale && (line < args->to) && (args->range->bytes != 0ULL))
    {
        const unsigned int next =
            EMBED_CALL(branch_batch_color, DocumentBranchCtx, .one = args->one, .first = line, .to = args->to,
                       .stopping = args->stopping, .entering = &entering, .stopped = &stopped, .range = args->range);
        // a bundle that puts no line in ends the coloring
        stopped = stopped || (next == line);
        line = next;
    }
    return line;
}

// whether the line `line` of `one` is one to color. The walk did not color it, and where `yielding` is 1, as the walk
// yields, no coloring under way claims it
EMBED_INLINE int branch_uncolored(const DocumentBranchCtx *args)
{
    unsigned int begun = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->one_read->lines.words,
        .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * args->one_read->lines.lines) + args->line) * sizeof(begun),
        .dst = &begun,
        .bytes = sizeof(begun)});
    return (begun == CLI_DOC_UNCOLORED) && !(args->yielding && branch_claim(args));
}

// the run of lines of `one` to color about `at`, below the origin of the walk where `down` is 1. The call puts its
// first line, and the line after its last, into `first` and `end`. That is no more than CLI_DOC_STEP of them that reach
// from `at`, down or up. It is none outside the lines from `low` to before `high` that the walk colors. Where
// `yielding` is 1, it is none that a coloring under way claims. A run down whose line above ends in no known state
// reaches as far above as CLI_DOC_PREFIX lines to color reach
EMBED_INLINE void branch_run_get(const DocumentBranchCtx *args)
{
    unsigned int *first = args->first_pointer;
    unsigned int *end = args->end_pointer;
    unsigned int start = args->at;
    unsigned int stop = args->at + 1u;
    while (args->down && (stop < args->high) &&
           EMBED_CALL(branch_uncolored, DocumentBranchCtx, .one_read = args->one_read, .line = stop,
                      .yielding = args->yielding) &&
           ((stop - args->at) < CLI_DOC_STEP))
    {
        stop += 1u;
    }
    while (!args->down && (start > args->low) &&
           EMBED_CALL(branch_uncolored, DocumentBranchCtx, .one_read = args->one_read, .line = start - 1u,
                      .yielding = args->yielding) &&
           ((args->at + 1u - start) < CLI_DOC_STEP))
    {
        start -= 1u;
    }
    for (unsigned int lead = 0u; args->down && (start > args->low) &&
                                 EMBED_CALL(branch_uncolored, DocumentBranchCtx, .one_read = args->one_read,
                                            .line = start - 1u, .yielding = args->yielding) &&
                                 (lead < CLI_DOC_PREFIX);
         lead += 1u)
    {
        start -= 1u;
    }
    *first = start;
    *end = stop;
}

// the lines of `one` that the walk colors, from `*low` to before `*high`. For a paged text, those are the lines that
// the view mirrors alone, with the first of them entered from root. For any other text, they are every line
void branch_bounds(const DocumentBranchCtx *args)
{
    unsigned int *low = args->low_pointer;
    unsigned int *high = args->high_pointer;
    const unsigned int lines = args->one_read->lines.lines;
    *high = (args->one_read->paged && (args->one_read->cached_to < lines)) ? args->one_read->cached_to : lines;
    if (args->one_read->paged)
    {
        if (args->one_read->cached_from < *high)
        {
            *low = args->one_read->cached_from;
        }
        else
        {
            *low = *high;
        }
    }
    else
    {
        *low = 0u;
    }
}

// a range of lines begun. Each line goes no further than `columns` characters where that is not 0. There are no more
// lines than `bytes` reach. Those that the view mirrors go on, and the call colors none past `high`
CliBranchRange branch_range_begin(const DocumentBranchCtx *args)
{
    const CliBranchRange range = {
        args->any_pointer, args->columns, args->one_read->names, args->bytes, 0u, 0, 0, 0u, 0u, args->high};
    return range;
}

// the lines from `first` to `end` of `one`, colored in `range`. The call colors the lines after them again until the
// walk enters one in the state that it entered it in before. That is no more than CLI_DOC_STEP of those, and none past
// the last of the range. Where its columns are not 0, the call leaves the lines after them to the walk, unless `onward`
// is 1. The own step of the walk colors them.
//
// This runs as a job of the store, with the coloring of each bundle inside it. The call marks the range stale where the
// text moved
void branch_range_color(const DocumentBranchCtx *args)
{
    const unsigned int line = EMBED_CALL(branch_color, DocumentBranchCtx, .one = args->one, .from = args->first,
                                         .to = args->end, .stopping = 0, .range = args->range);
    const unsigned int high = args->range->high;
    // the word of the line at the end, where the text has one
    unsigned int end_begun = CLI_DOC_UNCOLORED;
    if (args->end < args->one->lines.lines)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->one->lines.words,
            .offset =
                (((unsigned long long)CLI_DOC_WORD_BEGUN * args->one->lines.lines) + args->end) * sizeof(end_begun),
            .dst = &end_begun,
            .bytes = sizeof(end_begun)});
    }
    if ((args->onward || (args->range->columns == 0ULL)) && !args->range->stale && (line == args->end) &&
        (args->end < high) && (args->end < args->one->lines.lines) && (end_begun != CLI_DOC_UNCOLORED))
    {
        const unsigned int max = ((high - args->end) > CLI_DOC_STEP) ? (args->end + CLI_DOC_STEP) : high;
        (void)EMBED_CALL(branch_color, DocumentBranchCtx, .one = args->one, .from = args->end, .to = max, .stopping = 1,
                         .range = args->range);
    }
}

// the first line from `low` to before `high`, past `low` where it is not the first of the text, that no work claims.
// The walk entered it in another state than the one that the line above it ends in. The return is CLI_DOC_NONE where
// none is
EMBED_INLINE unsigned int branch_entered_astray(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one_read->lines;
    for (unsigned int line = (args->low != 0u) ? (args->low + 1u) : 0u; line < args->high; line += 1u)
    {
        unsigned int begun = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + line) * sizeof(begun),
            .dst = &begun,
            .bytes = sizeof(begun)});
        unsigned int word_3 = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_ENDED * lines->lines) + (line - 1u)) * sizeof(word_3),
            .dst = &word_3,
            .bytes = sizeof(word_3)});

        const unsigned int above = (line == 0u) ? CLI_DOC_ROOT : word_3;
        if ((begun != above) && !EMBED_CALL(branch_claim, DocumentBranchCtx, .one_read = args->one_read, .line = line))
        {
            return line;
        }
    }
    return CLI_DOC_NONE;
}

// whether the walk writes a telemetry line a step to the error stream, which the window turns on
static int s_telemetry;

// the telemetry line of the walk: `walk <key> colored <first> <end> origin <origin>`. It is the lines of the text under
// the key that the step colored, from `low` to before `high`. Then the line that the walk spread out from
EMBED_INLINE void branch_telemetry(const DocumentBranchCtx *args)
{
    char text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "walk ");
    mmgr_line_put(&line, args->one_read->key);
    mmgr_line_put(&line, " colored ");
    mmgr_line_decimal(&line, args->low, 1u);
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, args->high, 1u);
    mmgr_line_put(&line, " origin ");
    mmgr_line_decimal(&line, args->line, 1u);
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
               .length = mmgr_line_finish(&line));
}

void cli_document_telemetry_on(void)
{
    s_telemetry = 1;
}

void cli_document_telemetry_off(void)
{
    s_telemetry = 0;
}

// one step of the walk of `one`. The call colors the run of lines to color nearest its origin. Where the walk colored
// or claimed every line, it colors again the first line whose start state differs from the end state above. It sets
// `*transferred` where it passes on the runs of a line that the view mirrors. The return is 1 where it colored a line,
// else 0.
//
// The call counts the lines of a paged text again first, and walks it across the lines that the view mirrors alone.
// This runs as a job of the store, with its coloring inside it. Its caller saves the text across it
int branch_step(const DocumentBranchCtx *args)
{
    CliStoredText *one = args->one;
    one->refused =
        one->refused || (one->paged && !EMBED_CALL(cli_document_internal.paged_count, CliDocumentCtx, .one = one));
    unsigned int low = 0u;
    unsigned int high = 0u;
    EMBED_CALL(branch_bounds, DocumentBranchCtx, .one_read = one, .low_pointer = &low, .high_pointer = &high);
    if ((one->grammar[0] == '\0') || one->refused || (high <= low) || (one->cached_to <= one->cached_from))
    {
        return 0;
    }
    // the line the walk spreads out from, cut to the lines it walks
    unsigned int origin = (one->origin < low) ? low : one->origin;
    origin = (origin < high) ? origin : (high - 1u);
    unsigned int at = CLI_DOC_NONE;
    int down = 1;
    unsigned int distance = 0u;
    while ((at == CLI_DOC_NONE) && (((origin + distance) < high) || (distance < (origin - low))))
    {
        if (((origin + distance) < high) &&
            EMBED_CALL(branch_uncolored, DocumentBranchCtx, .one_read = one, .line = origin + distance, .yielding = 1))
        {
            at = origin + distance;
        }
        else if ((distance < (origin - low)) && EMBED_CALL(branch_uncolored, DocumentBranchCtx, .one_read = one,
                                                           .line = origin - distance - 1u, .yielding = 1))
        {
            at = origin - distance - 1u;
            down = 0;
        }
        distance += 1u;
    }
    unsigned int first = CLI_DOC_NONE;
    unsigned int end = 0u;
    if (at != CLI_DOC_NONE)
    {
        EMBED_CALL(branch_run_get, DocumentBranchCtx, .one_read = one, .at = at, .down = down, .low = low, .high = high,
                   .yielding = 1, .first_pointer = &first, .end_pointer = &end);
    }
    if (at == CLI_DOC_NONE)
    {
        first = EMBED_CALL(branch_entered_astray, DocumentBranchCtx, .one_read = one, .low = low, .high = high);
        end = first + 1u;
    }
    if (first == CLI_DOC_NONE)
    {
        return 0;
    }
    CliBranchRange range =
        EMBED_CALL(branch_range_begin, DocumentBranchCtx, .one_read = one, .any_pointer = args->transferred,
                   .columns = one->columns, .bytes = CLI_DOC_STEP_BYTES, .high = high);
    EMBED_CALL(branch_range_color, DocumentBranchCtx, .one = one, .first = first, .end = end, .onward = 1,
               .range = &range);
    if (s_telemetry)
    {
        EMBED_CALL(branch_telemetry, DocumentBranchCtx, .one_read = one, .low = first, .high = end, .line = origin);
    }
    return 1;
}
