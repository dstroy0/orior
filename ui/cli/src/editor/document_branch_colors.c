// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_colors.c: the calls of document_branch_colors.h, with the steps that only they take
#include "document_branch_colors.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_branch_lines.h"
#include "document_branch_scopes.h"
#include "document_branch_states.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

#define CLI_DOC_BATCH 64u

#define CLI_DOC_RUN 4096u

// the constants of a found line:
//
// - CLI_DOC_FOUND_STATE: the words of capacity that the state and scope of a line get. Those of a line past them come
//   from the capacity of the lines after it.
// - CLI_DOC_SCOPE_SAME: the scope of a line, where it equals the scope that the line before it ended in
// - CLI_DOC_FOUND_HEAD: the words of a record before its runs
#define CLI_DOC_FOUND_STATE 64ULL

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

static void branch_role_read(const NameEachCfg *args);
static void branch_roles_read(const DocumentBranchCtx *args);
static int branch_word_order(const void *left, const void *right);
static int branch_word_same(const CliDocumentWords *words, unsigned int one, unsigned int other);
EMBED_INLINE unsigned int branch_word_units(const DocumentBranchCtx *args);
EMBED_INLINE int branch_state_entered(const DocumentBranchCtx *args);
static void branch_bundle_colored(void *context);
EMBED_INLINE unsigned int branch_batch_color(const DocumentBranchCtx *args);
EMBED_INLINE unsigned int branch_color(const DocumentBranchCtx *args);

// one name of the grammar of the text at `context` its roles read and saved among the text's roles at its place
static void branch_role_read(const NameEachCfg *args)
{
    const char *name = args->name;
    const CliStoredText *const one = (const CliStoredText *)args->context;
    if (args->place < one->roles_capacity)
    {
        const unsigned int roles =
            CLI_DOC_ROLES_KNOWN | EMBED_CALL(symbols_query.name_roles, SymbolsQueryCfg, .name = name);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = one->roles,
                                .offset = (unsigned long long)args->place * EMBED_SIZEOF(roles),
                                .src = &roles,
                                .bytes = EMBED_SIZEOF(roles)});
    }
}

// every name of the grammar of `one`, with its roles read from its segments and saved among the roles of the text by
// its place. Above them goes one more than how many names before it count the depth of a pair, once for the grammar.
// A coloring copies them as it claims its lines. This runs as a job of the store
static void branch_roles_read(const DocumentBranchCtx *args)
{
    const unsigned int names = (args->one->names != 0u) ? args->one->names : 1u;
    if (args->one->roles_complete || (names >= CLI_DOC_NONE))
    {
        return;
    }
    if (names != args->one->roles_capacity)
    {
        // the call reads the roles again over a cell with the size of the names counted
        (void)g_platform_guard->movable_buf_release(args->one->roles, g_editor_owner);
        args->one->roles =
            g_platform_guard->movable_buf_alloc((unsigned long long)names * EMBED_SIZEOF(unsigned int), g_editor_owner);
        if (args->one->roles == EMBED_NULL)
        {
            args->one->roles_capacity = 0u;
            return;
        }
        args->one->roles_capacity = names;
    }
    EMBED_CALL(document_branch_cell_zeroed, DocumentBranchCtx, .entry = args->one->roles, .at_u64 = 0ULL,
               .bytes = (unsigned long long)args->one->roles_capacity * EMBED_SIZEOF(unsigned int));
    (void)EMBED_CALL(cli_highlight_key_context.names_each, CliHighlightKeyContextCfg, .key = args->one->grammar,
                     .each_name_each = branch_role_read, .context = args->one);
    unsigned int rank = 0u;
    for (unsigned int place = 0u; place < args->one->roles_capacity; place += 1u)
    {
        // the rank saved plus 1, a name's place among no more than CLI_DOC_RANKS
        unsigned int roles = 0u;
        if (place < args->one->roles_capacity)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->one->roles,
                                    .offset = (unsigned long long)(place)*EMBED_SIZEOF(roles),
                                    .dst = &roles,
                                    .bytes = EMBED_SIZEOF(roles)});
        }
        roles |= (rank < CLI_DOC_RANKS) ? ((rank + 1u) << CLI_DOC_RANK_AT) : 0u;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->one->roles,
                                .offset = (unsigned long long)place * EMBED_SIZEOF(roles),
                                .src = &roles,
                                .bytes = EMBED_SIZEOF(roles)});
        rank += ((roles & ROLE_PAIR) != 0u) ? 1u : 0u;
    }
    args->one->roles_complete = 1;
}

// the lines from `first` to before `end` of `one` walked where they save no runs that are, their columns cut at
// `columns`
void document_branch_lines_walk(const DocumentBranchCtx *args)
{
    CliStoredText *const one = args->one;
    int any = 0;
    CliBranchRange range =
        EMBED_CALL(document_branch_range_begin, DocumentBranchCtx, .one_read = one, .any_pointer = &any,
                   .columns = args->columns, .bytes = CLI_DOC_ALL_BYTES, .high = args->end);
    range.requested = 1;
    range.hand_from = args->first;
    range.hand_to = args->end;
    for (unsigned int line = args->first;
         (one->grammar[0] != '\0') && !one->refused && !range.stale && (line < args->end);)
    {
        if (EMBED_CALL(document_branch_runs_existing, DocumentBranchCtx, .one_read = one, .line = line))
        {
            line += 1u;
            continue;
        }
        unsigned int end = line + 1u;
        while ((end < args->end) &&
               !EMBED_CALL(document_branch_runs_existing, DocumentBranchCtx, .one_read = one, .line = end))
        {
            end += 1u;
        }
        EMBED_CALL(document_branch_range_color, DocumentBranchCtx, .one = one, .first = line, .end = end, .onward = 0,
                   .range = &range);
        line = (range.next > end) ? range.next : end;
    }
}

// the `capacity` lines that `number` names, walked, with those that follow one another together. The call cuts each at
// `columns` where that is not 0, and widens the lines that the frame mirrors to them where `mirrored`. The return is
// the words that their runs take, counted from the records
unsigned long long document_branch_runs_walked(const DocumentBranchCtx *args)
{
    CliStoredText *const one = args->one;
    const CliStoredLines *const lines = &one->lines;
    unsigned long long words = 0ULL;
    for (unsigned long long at = 0ULL; at < args->capacity;)
    {
        const unsigned long long end = EMBED_CALL(document_branch_lines_following, DocumentBranchCtx,
                                                  .number = args->number, .capacity = args->capacity, .word_at = at);
        // the lines of a text are among those it counts, which an unsigned int counts
        const unsigned int from = (args->number[at] < lines->lines) ? (unsigned int)args->number[at] : lines->lines;
        const unsigned int to =
            (args->number[end - 1ULL] < lines->lines) ? ((unsigned int)args->number[end - 1ULL] + 1u) : lines->lines;
        EMBED_CALL(document_branch_lines_walk, DocumentBranchCtx, .one = one, .first = from, .end = to,
                   .columns = args->columns);
        for (unsigned int line = from; line < to; line += 1u)
        {
            unsigned int place = 0u;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = lines->words,
                .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) * EMBED_SIZEOF(place),
                .dst = &place,
                .bytes = EMBED_SIZEOF(place)});
            if (place != DOC_NO_RUNS)
            {
                unsigned int line_runs = 0u;
                (void)g_platform_guard->movable_buf_read(
                    &(CarcerMovableCfg){.cell = one->run,
                                        .offset = (unsigned long long)place * EMBED_SIZEOF(line_runs),
                                        .dst = &line_runs,
                                        .bytes = EMBED_SIZEOF(line_runs)});
                words += 2ULL * line_runs;
            }
        }
        if (args->mirrored)
        {
            const unsigned int cached_from = one->cached_from;
            const unsigned int cached_to = one->cached_to;
            const int meet = (from <= cached_to) && (to >= cached_from) && (cached_from < cached_to);
            one->cached_from = (meet && (cached_from < from)) ? cached_from : from;
            one->cached_to = (meet && (cached_to > to)) ? cached_to : to;
        }
        at = end;
    }
    return words;
}

// the order of two words, by their hash: below 0, 0 or above 0
static int branch_word_order(const void *left, const void *right)
{
    const BranchWordPlace *const one = (const BranchWordPlace *)left;
    const BranchWordPlace *const other = (const BranchWordPlace *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

// 1 where the words `one` and `other` have the same bytes
static int branch_word_same(const CliDocumentWords *words, unsigned int one, unsigned int other)
{
    return (words->length[one] == words->length[other]) &&
           (memor.cmp(&(MemoriaCfg){.src = words->text + words->at[one],
                                    .other = words->text + words->at[other],
                                    .bytes = words->length[one]}) == 0);
}

// Each word put once. The call orders the words by their hash, with a stable sort, so that the first of a hash comes
// first. A word that an earlier word of its hash repeats takes the length 0. Then the words close up over those, in
// the order that they came. `order` and `room` hold the count of places of the words
void document_branch_words_once(CliDocumentWords *words, BranchWordPlace *order, BranchWordPlace *room)
{
    for (unsigned int at = 0u; at < words->count; at += 1u)
    {
        order[at] = (BranchWordPlace){EMBED_CALL(document_branch_state_hash, DocumentBranchCtx,
                                                 .text = words->text + words->at[at], .length = words->length[at]),
                                      at};
    }
    (void)memor.sort(&(MemoriaCfg){.dst = order,
                                   .scratch = room,
                                   .count = words->count,
                                   .bytes = EMBED_SIZEOF(BranchWordPlace),
                                   .order = branch_word_order});
    unsigned int first = 0u;
    while (first < words->count)
    {
        unsigned int end = first + 1u;
        while ((end < words->count) && (order[end].hash == order[first].hash))
        {
            end += 1u;
        }
        for (unsigned int later = first + 1u; later < end; later += 1u)
        {
            for (unsigned int earlier = first; earlier < later; earlier += 1u)
            {
                if ((words->length[order[earlier].word] != 0u) &&
                    branch_word_same(words, order[earlier].word, order[later].word))
                {
                    words->length[order[later].word] = 0u;
                    break;
                }
            }
        }
        first = end;
    }
    unsigned int retained = 0u;
    for (unsigned int at = 0u; at < words->count; at += 1u)
    {
        if (words->length[at] != 0u)
        {
            words->at[retained] = words->at[at];
            words->length[retained] = words->length[at];
            retained += 1u;
        }
    }
    words->count = retained;
}

// the units of the run `run` of a record where it is a word to give, 0 where it is not. That is where the roles of its
// name name something, and it has two units or more. The cursor must be neither in it nor at its end
EMBED_INLINE unsigned int branch_word_units(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = args->one_read;
    const unsigned int *const record = args->record;
    const unsigned int runs = record[0];
    const unsigned int *const col = record + CLI_DOC_RECORD_HEAD;
    const unsigned int name = col[runs + args->name];
    unsigned int roles = 0u;
    if (name < one->roles_capacity)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->roles,
                                .offset = (unsigned long long)(name)*EMBED_SIZEOF(roles),
                                .dst = &roles,
                                .bytes = EMBED_SIZEOF(roles)});
    }
    const unsigned int from = col[args->name];
    const unsigned int after = ((args->name + 1u) < runs) ? col[args->name + 1u] : record[1];
    const int typed = (args->cursor_line == args->line) && (from <= args->cursor_col) && (args->cursor_col <= after);
    return (((roles & ROLE_WORD) != 0u) && ((after - from) >= 2u) && !typed) ? (after - from) : 0u;
}

// the words of the lines of the text from `from` to before `to`, counted into `max_pointer`, with their units into
// `units_pointer`. The call leaves out the word typed at the cursor. A paged text gives none
void document_branch_words_count(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = args->one_read;
    const CliStoredLines *const lines = &one->lines;
    // each line's record read into one work cell of the temporary tier, which goes back as the count ends
    BranchWork work = {EMBED_NULL, 0ULL};
    for (unsigned int line = args->from; !one->paged && (line < args->to); line += 1u)
    {
        unsigned int place = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) * EMBED_SIZEOF(place),
            .dst = &place,
            .bytes = EMBED_SIZEOF(place)});
        const unsigned int *const record = (place != DOC_NO_RUNS)
                                               ? EMBED_CALL(document_branch_record_alloc, DocumentBranchCtx,
                                                            .one_read = one, .place = place, .work = &work)
                                               : EMBED_NULL;
        for (unsigned int run = 0u; (record != EMBED_NULL) && (run < record[0]); run += 1u)
        {
            const unsigned int taken =
                EMBED_CALL(branch_word_units, DocumentBranchCtx, .one_read = one, .record = record, .name = run,
                           .line = line, .cursor_line = args->cursor_line, .cursor_col = args->cursor_col);
            *args->max_pointer += (taken != 0u) ? 1ULL : 0ULL;
            *args->units_pointer += taken;
        }
    }
    g_platform_guard->buf_release(work.cell, g_editor_owner);
}

// the words of the lines of the text from `from` to before `to`, put in `words`. Each goes as the bytes of its units,
// three for each unit at the max. A word goes in as often as the lines give it. The call leaves out the word typed at
// the cursor
void document_branch_words_fill(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = args->one_read;
    const CliStoredLines *const lines = &one->lines;
    CliDocumentWords *const words = args->words;
    unsigned long long used = 0ULL;
    // each line's record and units read into two work cells of the temporary tier, which go back as the fill ends
    BranchWork record_work = {EMBED_NULL, 0ULL};
    BranchWork unit_work = {EMBED_NULL, 0ULL};
    for (unsigned int line = args->from; !one->paged && (line < args->to); line += 1u)
    {
        unsigned int place = 0u;
        unsigned long long length = 0ULL;
        const unsigned int *const record =
            EMBED_CALL(document_branch_line_record, DocumentBranchCtx, .one_read = one, .line_number = line,
                       .place_out = &place, .length_out = &length, .work = &record_work);
        unsigned short *const unit = ((record != EMBED_NULL) && (length != 0ULL))
                                         ? EMBED_CALL(document_branch_work_room, DocumentBranchCtx, .work = &unit_work,
                                                      .at_u64 = length * EMBED_SIZEOF(unsigned short))
                                         : EMBED_NULL;
        if (unit != EMBED_NULL)
        {
            {
                unsigned long long line_start = 0ULL;
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = lines->starts,
                                                                             .offset = line * EMBED_SIZEOF(line_start),
                                                                             .dst = &line_start,
                                                                             .bytes = EMBED_SIZEOF(line_start)});
                (void)g_platform_guard->movable_buf_read(
                    &(CarcerMovableCfg){.cell = lines->units,
                                        .offset = line_start * EMBED_SIZEOF(unsigned short),
                                        .dst = unit,
                                        .bytes = length * EMBED_SIZEOF(unsigned short)});
            }
        }
        for (unsigned int run = 0u; (unit != EMBED_NULL) && (run < record[0]); run += 1u)
        {
            const unsigned int taken =
                EMBED_CALL(branch_word_units, DocumentBranchCtx, .one_read = one, .record = record, .name = run,
                           .line = line, .cursor_line = args->cursor_line, .cursor_col = args->cursor_col);
            if (taken == 0u)
            {
                continue;
            }
            VerbaLinea written = {words->text + used, 3ULL * taken, 0ULL};
            EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &written,
                       .units = unit + record[CLI_DOC_RECORD_HEAD + run], .count = taken);
            words->at[words->count] = used;
            // a word's bytes are far inside what an unsigned int represents
            words->length[words->count] = (unsigned int)written.at;
            used += written.at;
            words->count += 1u;
        }
    }
    g_platform_guard->buf_release(unit_work.cell, g_editor_owner);
    g_platform_guard->buf_release(record_work.cell, g_editor_owner);
}

// one name of a grammar, passed over as the call counts its names
void document_branch_name_pass(const NameEachCfg *args)
{
    (void)args;
}

// the state that the walk enters the line `first` in, that of the text at `entering`, copied into `text_out`,
// CLI_DOC_STATE bytes, cut at its mark. The call reads the scope at the place after the mark into that of the finding.
// The return is whether it copied the state whole
EMBED_INLINE int branch_state_entered(const DocumentBranchCtx *args)
{
    char *const state = args->text_out;
    CliBranchFinding *const finding = args->finding_out;
    const int stated = EMBED_CALL(document_branch_state_text, DocumentBranchCtx, .one_read = args->one_read,
                                  .at = *args->entering, .text_out = state) != 0ULL;
    const char *const mark =
        stated ? cellul.chr(&(CatenaFinitaCfg){.src = state, .cap = POOL_BYTES, .byte = CLI_DOC_SCOPE_MARK})
               : EMBED_NULL;
    const char *place = (mark != EMBED_NULL) ? (mark + 1) : EMBED_NULL;
    EMBED_CALL(document_branch_scope_read, DocumentBranchCtx, .one_read = args->one_read,
               .place = (place != EMBED_NULL) ? EMBED_CALL(document_branch_digits, DocumentBranchCtx,
                                                           .from_characters = &place, .after = '\0')
                                              : CLI_DOC_NONE,
               .scope = &finding->scope);
    finding->positioned = finding->scope.place != CLI_DOC_NONE;
    if (mark != EMBED_NULL)
    {
        // the mark is within the state copied
        state[mark - state] = '\0';
    }
    return stated;
}

// the lines of the bundle colored inside the step's job, from the copies that the step made
static void branch_bundle_colored(void *context)
{
    // Explicit cast reads the context as the coloring that the step gave
    BranchColoring *const coloring = (BranchColoring *)context;
    coloring->colored = EMBED_CALL(cli_highlight_key.leaves, CliHighlightKeyCfg, .key = coloring->grammar,
                                   .state = coloring->state, .lines = coloring->lines, .count = coloring->count,
                                   .ends = coloring->ends, .each = document_branch_find, .context = coloring->finding,
                                   .ended = coloring->ended, .err_msg = coloring->err_msg);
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
    char key[NAME_MAX_LEN];
    char grammar[NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = key, .src = args->one->key, .bytes = EMBED_SIZEOF(key)});
    memor.cpy(&(MemoriaCfg){.dst = grammar, .src = args->one->grammar, .bytes = EMBED_SIZEOF(grammar)});
    const int paged = args->one->paged;
    const int whole = args->one->whole;
    const unsigned int count = args->one->lines.lines;
    CliBranchFinding finding;
    finding.named = EMBED_NULL;
    finding.named_capacity = 0ULL;
    finding.found = EMBED_NULL;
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
              : EMBED_CALL(document_branch_lines_measure, DocumentBranchCtx, .lines = &args->one->lines,
                           .first = args->first, .end = end, .bytes = args->range->bytes, .read = &read);
    const unsigned long long starts_bytes = (unsigned long long)(end - args->first) * EMBED_SIZEOF(const char *);
    const unsigned long long roles_bytes = (unsigned long long)roles * EMBED_SIZEOF(unsigned int);
    char *const cell =
        g_platform_guard->temporary_buf_alloc(starts_bytes + roles_bytes + text_capacity, g_editor_owner);
    const char **line = (const char **)(void *)cell;
    finding.roles = EMBED_NULL;
    finding.roles_count = 0u;
    if (cell != EMBED_NULL)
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
            EMBED_CALL(document_branch_lines_write, DocumentBranchCtx, .lines = &args->one->lines, .from = args->first,
                       .to = read, .text_out = cell + starts_bytes + roles_bytes, .capacity = text_capacity,
                       .line_characters = line);
        }
    }
    const unsigned int claim =
        EMBED_CALL(document_branch_claim_append, DocumentBranchCtx, .one = args->one, .first = args->first, .end = end);
    char *reserved = EMBED_NULL;
    if (paged && (cell != EMBED_NULL))
    {
        unsigned long long inner_count = 0ULL;
        reserved = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = key, .from = args->first, .to = end,
                              .line = line, .count = &inner_count, .owner = g_editor_owner);
        // the call reads no more lines than the caller asked, which an unsigned int counts
        read = args->first + (unsigned int)inner_count;
    }
    line = (paged && (reserved == EMBED_NULL)) ? EMBED_NULL : line;
    // the lines read colored as far as the range's bytes reach, one at the least
    unsigned long long total = 0ULL;
    unsigned long long longest = 0ULL;
    const unsigned int spend =
        EMBED_CALL(document_branch_lines_spent, DocumentBranchCtx, .line_characters = line, .first = args->first,
                   .to = read, .range = args->range, .units_pointer = &total, .max_pointer = &longest);
    // the names of the runs of a line, one run for each of its bytes at max, and the records. That is two words for
    // each run, the head of a record, and CLI_DOC_FOUND_STATE words of its state for each line. Then the words of one
    // state and scope whole. The lines past them go to the next bundle
    finding.named_capacity = longest + 2ULL;
    finding.found_capacity = (2ULL * total) + ((unsigned long long)spend * (CLI_DOC_FOUND_HEAD + CLI_DOC_FOUND_STATE)) +
                             (CLI_DOC_STATE / 2ULL);
    const unsigned long long named_bytes = finding.named_capacity * EMBED_SIZEOF(unsigned int);
    char *const found_cell =
        (spend != 0u) ? g_platform_guard->temporary_buf_alloc(
                            named_bytes + (finding.found_capacity * EMBED_SIZEOF(unsigned int)), g_editor_owner)
                      : EMBED_NULL;
    finding.named = (unsigned int *)(void *)found_cell;
    finding.found = (found_cell != EMBED_NULL) ? (unsigned int *)(void *)(found_cell + named_bytes) : EMBED_NULL;
    int colored = 0;
    if ((line != EMBED_NULL) && (found_cell != EMBED_NULL))
    {
        char ended[CLI_DOC_STATE];
        VerbaLinea last = {ended, EMBED_SIZEOF(ended), 0ULL};
        char why[NAME_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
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
    g_platform_guard->buf_release(reserved, g_editor_owner);
    EMBED_CALL(document_branch_claim_drop, DocumentBranchCtx, .one = args->one, .at = claim);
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
        put = EMBED_CALL(document_branch_found_append, DocumentBranchCtx, .one = args->one, .finding = &finding,
                         .first = args->first, .place = finding.scope.place, .stopping = args->stopping,
                         .entering = args->entering, .stopped = args->stopped, .range = args->range);
        args->one->refused = args->one->refused || finding.refused;
    }
    g_platform_guard->buf_release(found_cell, g_editor_owner);
    g_platform_guard->buf_release(cell, g_editor_owner);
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
                  EMBED_SIZEOF(word_2),
        .dst = &word_2,
        .bytes = EMBED_SIZEOF(word_2)});

    const unsigned int above = (args->from != 0u) ? word_2 : DOC_UNCOLORED;
    unsigned int entering = (above != DOC_UNCOLORED) ? above : CLI_DOC_ROOT;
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

// a range of lines begun. Each line goes no further than `columns` characters where that is not 0. There are no more
// lines than `bytes` reach. Those that the view mirrors go on, and the call colors none past `high`
CliBranchRange document_branch_range_begin(const DocumentBranchCtx *args)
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
void document_branch_range_color(const DocumentBranchCtx *args)
{
    const unsigned int line = EMBED_CALL(branch_color, DocumentBranchCtx, .one = args->one, .from = args->first,
                                         .to = args->end, .stopping = 0, .range = args->range);
    const unsigned int high = args->range->high;
    // the word of the line at the end, where the text has one
    unsigned int end_begun = DOC_UNCOLORED;
    if (args->end < args->one->lines.lines)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->one->lines.words,
            .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * args->one->lines.lines) + args->end) *
                      EMBED_SIZEOF(end_begun),
            .dst = &end_begun,
            .bytes = EMBED_SIZEOF(end_begun)});
    }
    if ((args->onward || (args->range->columns == 0ULL)) && !args->range->stale && (line == args->end) &&
        (args->end < high) && (args->end < args->one->lines.lines) && (end_begun != DOC_UNCOLORED))
    {
        const unsigned int max = ((high - args->end) > CLI_DOC_STEP) ? (args->end + CLI_DOC_STEP) : high;
        (void)EMBED_CALL(branch_color, DocumentBranchCtx, .one = args->one, .from = args->end, .to = max, .stopping = 1,
                         .range = args->range);
    }
}

// the first line from `low` to before `high`, past `low` where it is not the first of the text, that no work claims.
// The walk entered it in another state than the one that the line above it ends in. The return is CLI_DOC_NONE where
// none is
unsigned int document_branch_entered_astray(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one_read->lines;
    for (unsigned int line = (args->low != 0u) ? (args->low + 1u) : 0u; line < args->high; line += 1u)
    {
        unsigned int begun = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + line) * EMBED_SIZEOF(begun),
            .dst = &begun,
            .bytes = EMBED_SIZEOF(begun)});
        unsigned int word_3 = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_ENDED * lines->lines) + (line - 1u)) * EMBED_SIZEOF(word_3),
            .dst = &word_3,
            .bytes = EMBED_SIZEOF(word_3)});

        const unsigned int above = (line == 0u) ? CLI_DOC_ROOT : word_3;
        if ((begun != above) &&
            !EMBED_CALL(document_branch_claim, DocumentBranchCtx, .one_read = args->one_read, .line = line))
        {
            return line;
        }
    }
    return CLI_DOC_NONE;
}

// the telemetry line of the walk: `walk <key> colored <first> <end> origin <origin>`. It is the lines of the text under
// the key that the step colored, from `low` to before `high`. Then the line that the walk spread out from
void document_branch_telemetry(const DocumentBranchCtx *args)
{
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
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
