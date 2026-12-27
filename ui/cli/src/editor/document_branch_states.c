// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_states.c: the calls of document_branch_states.h, with the steps that only they take
#include "document_branch_states.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

// a place of the states' index: the hash of a state's text, and its number
typedef struct
{
    unsigned int hash;
    unsigned int place;
} BranchStatePlace;

#define CLI_DOC_STATES_MAX 8192u

#define CLI_DOC_STATE_RUN 256u

EMBED_INLINE int branch_state_is(const DocumentBranchCtx *args);
static int branch_place_order(const void *left, const void *right);
static BranchStatePlace branch_index_place(const CliStoredText *one, unsigned int at);
static unsigned int branch_index_found(const DocumentBranchCtx *args, unsigned int hash, unsigned long long length);
static int branch_index_merged(CliStoredText *one);
EMBED_INLINE void branch_index_append(const DocumentBranchCtx *args);
EMBED_INLINE int branch_index_init(const DocumentBranchCtx *args);

// the cell of the state at the place `at` among the text's states, EMBED_NULL past them
const CarcerMovableEntry *document_branch_state_cell(const DocumentBranchCtx *args)
{
    const CarcerMovableEntry *cell = EMBED_NULL;
    if ((args->one_read->state_cells != EMBED_NULL) && (args->at < args->one_read->state_count))
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->one_read->state_cells,
                                .offset = (unsigned long long)args->at * EMBED_SIZEOF(const CarcerMovableEntry *),
                                .dst = &cell,
                                .bytes = EMBED_SIZEOF(const CarcerMovableEntry *)});
    }
    return cell;
}

// the state at the place `at` among the states of the text, copied into `text_out`, CLI_DOC_STATE bytes, ended by a
// NUL. The return is its length, 0 with an empty text where no state is there
unsigned long long document_branch_state_text(const DocumentBranchCtx *args)
{
    args->text_out[0] = '\0';
    const CarcerMovableEntry *const cell =
        EMBED_CALL(document_branch_state_cell, DocumentBranchCtx, .one_read = args->one_read, .at = args->at);
    if (cell == EMBED_NULL)
    {
        return 0ULL;
    }
    const embed_word measured = g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = cell});
    const unsigned long long length = (measured < CLI_DOC_STATE) ? measured : (CLI_DOC_STATE - 1ULL);
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = cell, .dst = args->text_out, .bytes = length});
    args->text_out[length] = '\0';
    return length;
}

// the hash of `length` bytes of `text`, FNV-1a over its bytes
unsigned int document_branch_state_hash(const DocumentBranchCtx *args)
{
    unsigned int hash = 2166136261u;
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        hash = (hash ^ (unsigned char)args->text[at]) * 16777619u;
    }
    return hash;
}

// whether the state at the place `at` among the text's states is `length` bytes of `text`
EMBED_INLINE int branch_state_is(const DocumentBranchCtx *args)
{
    const CarcerMovableEntry *const cell =
        EMBED_CALL(document_branch_state_cell, DocumentBranchCtx, .one_read = args->one_read, .at = args->at);
    // the call compares the length of the state first, so that a state that the text only starts differs from it
    return (cell != EMBED_NULL) &&
           (g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = cell}) == args->length) &&
           (g_platform_guard->movable_buf_compare(
                &(CarcerMovableCfg){.cell = cell, .src = args->text, .bytes = args->length + 1ULL}) == 0);
}

// the order of two places, by their hash: below 0, 0 or above 0
static int branch_place_order(const void *left, const void *right)
{
    const BranchStatePlace *const one = (const BranchStatePlace *)left;
    const BranchStatePlace *const other = (const BranchStatePlace *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

// the place `at` of the index's order read
static BranchStatePlace branch_index_place(const CliStoredText *one, unsigned int at)
{
    BranchStatePlace place = {0u, 0u};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = one->state_index,
                            .offset = (unsigned long long)at * EMBED_SIZEOF(BranchStatePlace),
                            .dst = &place,
                            .bytes = EMBED_SIZEOF(place)});
    return place;
}

// the number of the state of `length` bytes of `text`, of the hash `hash`, CLI_DOC_NONE where the text has none. The
// call looks in the run first, then in the order from the first place of the hash, which a binary search finds
static unsigned int branch_index_found(const DocumentBranchCtx *args, unsigned int hash, unsigned long long length)
{
    const CliStoredText *const one = args->one;
    BranchStatePlace run[CLI_DOC_STATE_RUN];
    if (one->state_run != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->state_index,
                                .offset = (unsigned long long)CLI_DOC_STATES_MAX * EMBED_SIZEOF(BranchStatePlace),
                                .dst = run,
                                .bytes = (unsigned long long)one->state_run * EMBED_SIZEOF(BranchStatePlace)});
    }
    for (unsigned int each = 0u; each < one->state_run; each += 1u)
    {
        if ((run[each].hash == hash) && EMBED_CALL(branch_state_is, DocumentBranchCtx, .one_read = one,
                                                   .at = run[each].place, .text = args->text, .length = length))
        {
            return run[each].place;
        }
    }
    unsigned int low = 0u;
    unsigned int high = one->state_ordered;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (branch_index_place(one, middle).hash < hash)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    for (unsigned int each = low; each < one->state_ordered; each += 1u)
    {
        const BranchStatePlace place = branch_index_place(one, each);
        if (place.hash != hash)
        {
            break;
        }
        if (EMBED_CALL(branch_state_is, DocumentBranchCtx, .one_read = one, .at = place.place, .text = args->text,
                       .length = length))
        {
            return place.place;
        }
    }
    return CLI_DOC_NONE;
}

// the run of the index, where it is full, sorted once and merged into the order from its end. The call does that
// through a cell of the temporary tier that holds the order and the run. The return is 1, or 0 where the cells cannot
// meet it
static int branch_index_merged(CliStoredText *one)
{
    if (one->state_run < CLI_DOC_STATE_RUN)
    {
        return 1;
    }
    const unsigned int count = one->state_ordered + one->state_run;
    BranchStatePlace *const order = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * EMBED_SIZEOF(BranchStatePlace), g_editor_owner);
    if (order == EMBED_NULL)
    {
        return 0;
    }
    BranchStatePlace run[CLI_DOC_STATE_RUN];
    BranchStatePlace room[CLI_DOC_STATE_RUN];
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one->state_index, .dst = order, .bytes = (unsigned long long)count * EMBED_SIZEOF(BranchStatePlace)});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = one->state_index,
                            .offset = (unsigned long long)CLI_DOC_STATES_MAX * EMBED_SIZEOF(BranchStatePlace),
                            .dst = run,
                            .bytes = EMBED_SIZEOF(run)});
    (void)memor.sort(&(MemoriaCfg){.dst = run,
                                   .scratch = room,
                                   .count = CLI_DOC_STATE_RUN,
                                   .bytes = EMBED_SIZEOF(BranchStatePlace),
                                   .order = branch_place_order});
    unsigned int from_order = one->state_ordered;
    unsigned int from_run = CLI_DOC_STATE_RUN;
    unsigned int to = count;
    while (from_run != 0u)
    {
        const int order_first = (from_order != 0u) && (order[from_order - 1u].hash > run[from_run - 1u].hash);
        to -= 1u;
        if (order_first)
        {
            from_order -= 1u;
            order[to] = order[from_order];
        }
        else
        {
            from_run -= 1u;
            order[to] = run[from_run];
        }
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = one->state_index, .src = order, .bytes = (unsigned long long)count * EMBED_SIZEOF(BranchStatePlace)});
    g_platform_guard->buf_release(order, g_editor_owner);
    one->state_ordered = count;
    one->state_run = 0u;
    return 1;
}

// the state at the place `at`, of the hash `hash`, put at the end of the index's run, which has room for it
EMBED_INLINE void branch_index_append(const DocumentBranchCtx *args)
{
    const BranchStatePlace place = {args->hash_u32, args->at};
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->one->state_index,
        .offset = ((unsigned long long)CLI_DOC_STATES_MAX + args->one->state_run) * EMBED_SIZEOF(BranchStatePlace),
        .src = &place,
        .bytes = EMBED_SIZEOF(place)});
    args->one->state_run += 1u;
}

// the index and the cells of the states, taken at their max where they are untaken. The return is 1, or 0 where the
// cells cannot meet them or the text holds CLI_DOC_STATES_MAX states
EMBED_INLINE int branch_index_init(const DocumentBranchCtx *args)
{
    if (args->one->state_indexed == 0u)
    {
        const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(
            (CLI_DOC_STATES_MAX + CLI_DOC_STATE_RUN) * EMBED_SIZEOF(BranchStatePlace), g_editor_owner);
        if (cell == EMBED_NULL)
        {
            return 0;
        }
        const CarcerMovableEntry *const cells = g_platform_guard->movable_buf_alloc(
            CLI_DOC_STATES_MAX * EMBED_SIZEOF(const CarcerMovableEntry *), g_editor_owner);
        if (cells == EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(cell, g_editor_owner);
            return 0;
        }
        args->one->state_index = cell;
        args->one->state_cells = cells;
        args->one->state_indexed = 1u;
        args->one->state_ordered = 0u;
        args->one->state_run = 0u;
    }
    return (args->one->state_count + 1u) <= CLI_DOC_STATES_MAX;
}

// the place of the state `text` among the states of the text, found by its hash, with the place found last tried
// first. The call writes it after them where it is not there. The return is the place of root where the cells cannot
// meet it, with the colors of the text refused
unsigned int document_branch_state(const DocumentBranchCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
    if ((args->one->state_count != 0u) && EMBED_CALL(branch_state_is, DocumentBranchCtx, .one_read = args->one,
                                                     .at = args->one->state_last, .text = args->text, .length = length))
    {
        return args->one->state_last;
    }
    if (!branch_index_init(args))
    {
        args->one->refused = 1;
        return CLI_DOC_ROOT;
    }
    const unsigned int hash =
        EMBED_CALL(document_branch_state_hash, DocumentBranchCtx, .text = args->text, .length = length);
    const unsigned int found = branch_index_found(args, hash, length);
    if (found != CLI_DOC_NONE)
    {
        args->one->state_last = found;
        return found;
    }
    if ((args->one->state_count >= CLI_DOC_STATES_MAX) || !branch_index_merged(args->one))
    {
        args->one->refused = 1;
        return CLI_DOC_ROOT;
    }
    // the state in a cell of its own, with the size of its text. Its identity goes after those of the states before
    // it, and its place is the number of states before it
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(length + 1ULL, g_editor_owner);
    if (cell == EMBED_NULL)
    {
        args->one->refused = 1;
        return CLI_DOC_ROOT;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .src = args->text, .bytes = length + 1ULL});
    const unsigned int at = args->one->state_count;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->one->state_cells,
                            .offset = (unsigned long long)at * EMBED_SIZEOF(const CarcerMovableEntry *),
                            .src = &cell,
                            .bytes = EMBED_SIZEOF(const CarcerMovableEntry *)});
    args->one->state_count += 1u;
    EMBED_CALL(branch_index_append, DocumentBranchCtx, .one = args->one, .at = at, .hash_u32 = hash);
    args->one->state_last = at;
    return at;
}

// the roles that the name at `name` among the names of `leaves` gives a run. They are those that the text saved as the
// walk claimed the lines of the bundle, else read from its segments
unsigned int document_branch_roles(const DocumentBranchCtx *args)
{
    unsigned int name = args->name;
    return ((name < args->finding->roles_count) && ((args->finding->roles[name] & CLI_DOC_ROLES_KNOWN) != 0u))
               ? (args->finding->roles[name] & (CLI_DOC_ROLES_KNOWN - 1u))
               : EMBED_CALL(symbols_query.name_roles, SymbolsQueryCfg,
                            .name = args->leaves->text + args->leaves->name_at[name]);
}

// the number the digits from `*from` write, `*from` moved past them and past the character `after` where it follows
// them, never past the NUL that ends them
unsigned int document_branch_digits(const DocumentBranchCtx *args)
{
    const char **from = args->from_characters;
    unsigned int value = 0u;
    unsigned long long end = 0ULL;
    // a state's digits write a place among the states, which an unsigned int counts
    value =
        (unsigned int)EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = *from, .at = 0ULL,
                                 .size = cellul.len(&(CatenaFinitaCfg){.src = *from, .cap = POOL_BYTES}), .end = &end);
    *from += end;
    *from += (((*from)[0] == args->after) && (args->after != '\0')) ? 1 : 0;
    return value;
}

// whether a coloring under way claims the line `line` of `one`
int document_branch_claim(const DocumentBranchCtx *args)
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
int document_branch_claims_any(const DocumentBranchCtx *args)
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
unsigned int document_branch_claim_append(const DocumentBranchCtx *args)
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
void document_branch_claim_drop(const DocumentBranchCtx *args)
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
unsigned int document_branch_state_ended(const DocumentBranchCtx *args)
{
    const unsigned int *const record = args->record;
    const char *const ended = args->text;
    const unsigned int scope_size = record[3];
    if ((scope_size != CLI_DOC_NONE) && (scope_size != CLI_DOC_SCOPE_SAME))
    {
        char scope[CLI_DOC_STATE];
        memor.cpy(&(MemoriaCfg){.dst = scope, .src = ended + (4u * ((record[2] + 3u) / 4u)), .bytes = scope_size});
        scope[scope_size] = '\0';
        *args->read = EMBED_CALL(document_branch_state, DocumentBranchCtx, .one = args->one, .text = scope);
    }
    char state[CLI_DOC_STATE];
    VerbaLinea out = {state, EMBED_SIZEOF(state), 0ULL};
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
    return EMBED_CALL(document_branch_state, DocumentBranchCtx, .one = args->one, .text = state);
}

// whether the line `line` of `one` is one to color. The walk did not color it, and where `yielding` is 1, as the walk
// yields, no coloring under way claims it
int document_branch_uncolored(const DocumentBranchCtx *args)
{
    unsigned int begun = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->one_read->lines.words,
        .offset =
            (((unsigned long long)CLI_DOC_WORD_BEGUN * args->one_read->lines.lines) + args->line) * EMBED_SIZEOF(begun),
        .dst = &begun,
        .bytes = EMBED_SIZEOF(begun)});
    return (begun == DOC_UNCOLORED) && !(args->yielding && document_branch_claim(args));
}
