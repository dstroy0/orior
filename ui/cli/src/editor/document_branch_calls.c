// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_calls.c: the calls of document_branch_calls.h, with the steps that only they take
#include "document_branch_calls.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_branch_colors.h"
#include "document_branch_lines.h"
#include "document_branch_puts.h"
#include "document_branch_scopes.h"
#include "document_branch_states.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

#define CLI_DOC_COLORS_CAPACITY (1ULL << 20u)

static int folds_each_locked(const DocumentContextCfg *args);
static void folds_each_owned(void *context);
static unsigned int run_roles_locked(const DocumentKeyLineCfg *args);
static void run_roles_owned(void *context);
static int runs_walk_locked(const DocumentRunsCfg *args);
static void runs_walk_owned(void *context);
static CliDocumentWords *words_alloc_locked(const DocumentWordsCfg *args);
static void *text_units_locked(const DocumentKeyCfg *args);
EMBED_INLINE char *text_from_units(const DocumentBranchCtx *args);
static void text_units_owned(void *context);
static void lines_read_owned(void *context);
static char *lines_alloc_locked(const DocumentKeyCfg *args);
static void lines_alloc_owned(void *context);
static int bounds_locked(const DocumentKeyLowCfg *args);
static void bounds_owned(void *context);
EMBED_INLINE int names_grammar_read(const DocumentBranchCtx *args);

static int folds_each_locked(const DocumentContextCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one != EMBED_NULL)
    {
        EMBED_CALL(document_branch_folds_each, DocumentBranchCtx, .one_read = one, .each = args->each_fold_each,
                   .context = args->context);
    }
    return one != EMBED_NULL;
}

// folds each, as a job of the store
static void folds_each_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = folds_each_locked((const DocumentContextCfg *)call->args);
}

int document_folds_each(const DocumentContextCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(folds_each_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (int)call.answer;
}

// the roles of the run that holds the unit `col` of the line `line` of the text under `key`. They are as the text saved
// them for the name of the run. The return is 0 where no text is under the key, the line saves no runs, or `col` is
// before its first run. The same is true where the call did not read the roles of the names yet
static unsigned int run_roles_locked(const DocumentKeyLineCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if ((one == EMBED_NULL) || (args->line >= one->lines.lines) || !one->roles_complete)
    {
        return 0u;
    }
    unsigned int place = 0u;
    unsigned long long length = 0ULL;
    unsigned int *const record = EMBED_CALL(document_branch_line_record, DocumentBranchCtx, .one_read = one,
                                            .line_number = args->line, .place_out = &place, .length_out = &length);
    if (record == EMBED_NULL)
    {
        return 0u;
    }
    const unsigned int runs = record[0];
    const unsigned int *const col = record + CLI_DOC_RECORD_HEAD;
    unsigned int name = CLI_DOC_NONE;
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        name = (col[run] <= args->col) ? col[run + runs] : name;
    }
    g_platform_guard->buf_release(record, g_editor_owner);
    unsigned int roles = 0u;
    if ((name != CLI_DOC_NONE) && (name < one->roles_capacity))
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->roles,
                                .offset = (unsigned long long)name * EMBED_SIZEOF(roles),
                                .dst = &roles,
                                .bytes = EMBED_SIZEOF(roles)});
    }
    return roles & (CLI_DOC_ROLES_KNOWN - 1u);
}

// run roles, as a job of the store
static void run_roles_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = run_roles_locked((const DocumentKeyLineCfg *)call->args);
}

unsigned int document_run_roles(const DocumentKeyLineCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(run_roles_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (unsigned int)call.answer;
}

static int runs_walk_locked(const DocumentRunsCfg *args)
{
    CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(cli_document_internal.holder_add, CliDocumentCtx, .one = one);
    one->refused =
        one->refused || (one->paged && !EMBED_CALL(cli_document_internal.paged_count, CliDocumentCtx, .one = one));
    (void)EMBED_CALL(document_branch_runs_walked, DocumentBranchCtx, .one = one, .number = args->number,
                     .capacity = args->count, .columns = args->mirrored ? one->columns : 0ULL,
                     .mirrored = args->mirrored);
    EMBED_CALL(cli_document_internal.holder_end, CliDocumentCtx, .one = one);
    return 1;
}

// the walk of the runs, as a job of the store, with the coloring of each bundle inside it
static void runs_walk_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = runs_walk_locked((const DocumentRunsCfg *)call->args);
}

int document_runs_walk(const DocumentRunsCfg *args)
{
    // the walk starts and ends as a job of the store, and the coloring of a bundle runs on the thread of this call
    CliDocumentCall call = {args, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(runs_walk_owned, &call);
    // Explicit cast narrows the answer, 0 or 1
    return (int)call.answer;
}

unsigned int document_line_runs(const DocumentLineRunCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one == EMBED_NULL)
    {
        return 0u;
    }
    const unsigned int place = EMBED_CALL(
        document_branch_runs_place, DocumentBranchCtx, .one_read = one,
        .line = EMBED_CALL(document_branch_line_asked, DocumentBranchCtx, .one_read = one, .first_u64 = args->line));
    return (place == DOC_NO_RUNS) ? 0u
                                  : EMBED_CALL(document_branch_record_runs, DocumentBranchCtx, .one_read = one,
                                               .place = place, .columns = args->mirrored ? one->columns : 0ULL);
}

int document_line_run(const DocumentLineRunCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one == EMBED_NULL)
    {
        return 0;
    }
    const unsigned int place = EMBED_CALL(
        document_branch_runs_place, DocumentBranchCtx, .one_read = one,
        .line = EMBED_CALL(document_branch_line_asked, DocumentBranchCtx, .one_read = one, .first_u64 = args->line));
    if ((place == DOC_NO_RUNS) ||
        (args->run >= EMBED_CALL(document_branch_record_runs, DocumentBranchCtx, .one_read = one, .place = place,
                                 .columns = args->mirrored ? one->columns : 0ULL)))
    {
        return 0;
    }
    // a record holds its count, then its columns, then its names
    unsigned int recorded = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = one->run,
                            .offset = (unsigned long long)place * EMBED_SIZEOF(recorded),
                            .dst = &recorded,
                            .bytes = EMBED_SIZEOF(recorded)});
    const unsigned long long col_at = (unsigned long long)place + CLI_DOC_RECORD_HEAD;
    if (args->column != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->run,
                                .offset = (col_at + args->run) * EMBED_SIZEOF(unsigned int),
                                .dst = args->column,
                                .bytes = EMBED_SIZEOF(unsigned int)});
    }
    if (args->name != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->run,
                                .offset = (col_at + recorded + args->run) * EMBED_SIZEOF(unsigned int),
                                .dst = args->name,
                                .bytes = EMBED_SIZEOF(unsigned int)});
    }
    return 1;
}

static CliDocumentWords *words_alloc_locked(const DocumentWordsCfg *args)
{
    CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    EMBED_CALL(cli_document_internal.holder_add, CliDocumentCtx, .one = one);
    const CliStoredLines *const lines = &one->lines;
    // the lines asked are among those the text counts, which an unsigned int counts
    const unsigned int from = (args->first < lines->lines) ? (unsigned int)args->first : lines->lines;
    const unsigned int to = (args->last < lines->lines) ? ((unsigned int)args->last + 1u) : lines->lines;
    // the words and their bytes at max, three a unit, counted off the records
    unsigned long long max = 0ULL;
    unsigned long long units = 0ULL;
    EMBED_CALL(document_branch_words_count, DocumentBranchCtx, .one_read = one, .from = from, .to = to,
               .cursor_line = args->cursor.line, .cursor_col = args->cursor.col, .max_pointer = &max,
               .units_pointer = &units);
    CliDocumentWords *const words = g_platform_guard->temporary_buf_alloc(
        EMBED_SIZEOF(*words) + (max * (EMBED_SIZEOF(unsigned long long) + EMBED_SIZEOF(unsigned int))) +
            (3ULL * units) + 1ULL,
        g_editor_owner);
    // the order of the words and the room its sort writes, the words' count of places each, one at the fewest
    const unsigned long long places = (max != 0ULL) ? max : 1ULL;
    BranchWordPlace *const order =
        (words != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc(2ULL * places * EMBED_SIZEOF(BranchWordPlace), g_editor_owner)
            : EMBED_NULL;
    if (words != EMBED_NULL)
    {
        words->count = 0u;
        words->at = (unsigned long long *)(void *)(words + 1);
        words->length = (unsigned int *)(void *)(words->at + max);
        words->text = (char *)(void *)(words->length + max);
    }
    if (order != EMBED_NULL)
    {
        EMBED_CALL(document_branch_words_fill, DocumentBranchCtx, .one_read = one, .from = from, .to = to,
                   .words = words, .cursor_line = args->cursor.line, .cursor_col = args->cursor.col);
        document_branch_words_once(words, order, order + places);
    }
    EMBED_CALL(cli_document_internal.holder_end, CliDocumentCtx, .one = one);
    g_platform_guard->buf_release(order, g_editor_owner);
    return words;
}

void document_words_each(const DocumentWordsCfg *args)
{
    CliDocumentWords *const words = words_alloc_locked(args);
    // the words go to the caller: the list is this call's own
    for (unsigned int at = 0u; (words != EMBED_NULL) && (at < words->count); at += 1u)
    {
        EMBED_CALL(args->each, EachTextLengthCfg, .context = args->context, .text = words->text + words->at[at],
                   .length = words->length[at]);
    }
    g_platform_guard->buf_release(words, g_editor_owner);
}

// A text read whole copied out of its cells as a job of the store, in three reads. Its lines' starts and lengths go
// into one cell of the temporary tier, then all its units. The count of lines goes into `size_pointer`. Returns the
// cell, or EMBED_NULL where the key holds no text read whole or the cells cannot meet it
static void *text_units_locked(const DocumentKeyCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if ((one == EMBED_NULL) || one->paged)
    {
        return EMBED_NULL;
    }
    const CliStoredLines *const lines = &one->lines;
    const unsigned long long places = (unsigned long long)lines->lines * EMBED_SIZEOF(unsigned long long);
    const unsigned long long units = ((lines->units != EMBED_NULL) ? lines->used : 0ULL) * EMBED_SIZEOF(unsigned short);
    char *const copy = g_platform_guard->temporary_buf_alloc((2ULL * places) + units + 1ULL, args->owner);
    if (copy == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = lines->starts, .dst = copy, .bytes = places});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = lines->lengths, .dst = copy + places, .bytes = places});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = lines->units, .dst = copy + (2ULL * places), .bytes = units});
    if (lines->units == EMBED_NULL)
    {
        // a text whose cells hold no units writes each line empty
        memor.set(&(MemoriaCfg){.dst = copy + places, .val = 0, .bytes = places});
    }
    *args->size_pointer = lines->lines;
    return copy;
}

// The text the copy `copy_read` of text_units_locked holds, written as UTF-8 into a cell of the temporary tier. Its
// `count_u64` lines have a newline between each two and a NUL after the last. The caller gives the cell back. Its
// bytes go into `length_out`. Returns the cell, or EMBED_NULL where the cells cannot meet it
EMBED_INLINE char *text_from_units(const DocumentBranchCtx *args)
{
    // the starts, lengths and units lie in that order, the units 2-byte aligned after two arrays of 8-byte words
    const unsigned long long lines = args->count_u64;
    const unsigned long long *const start = args->copy_read;
    const unsigned long long *const length = start + lines;
    const unsigned short *const unit = (const unsigned short *)(const void *)(length + lines);
    // each unit written as three bytes at max, each line's newline, and the NUL after the last
    unsigned long long capacity = 1ULL;
    for (unsigned long long line = 0ULL; line < lines; line += 1ULL)
    {
        capacity += (3ULL * length[line]) + 1ULL;
    }
    char *const reserved = g_platform_guard->temporary_buf_alloc(capacity, g_editor_owner);
    if (reserved == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    VerbaLinea text = {reserved, capacity, 0ULL};
    for (unsigned long long line = 0ULL; line < lines; line += 1ULL)
    {
        EMBED_CALL(document_branch_units_utf8, DocumentBranchCtx, .units = unit + start[line],
                   .count_u64 = length[line], .out = &text);
        mmgr_line_put(&text, ((line + 1ULL) < lines) ? "\n" : "");
    }
    reserved[text.at] = '\0';
    *args->length_out = text.at;
    return reserved;
}

// the copy of the cells of a text, as a job of the store
static void text_units_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->pointer = text_units_locked((const DocumentKeyCfg *)call->args);
}

int document_text_each(const DocumentKeyCfg *args)
{
    unsigned long long size = 0ULL;
    unsigned long long lines = 0ULL;
    // a job of the store makes the copy of the cells alone; the text comes from the copy on the thread of this call
    const DocumentKeyCfg copied = {.key = args->key, .size_pointer = &lines, .owner = g_editor_owner};
    CliDocumentCall call = {&copied, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(text_units_owned, &call);
    // Explicit cast drops the qualifier of the copy, which this call gives back
    void *const copy = (void *)(embed_address)call.pointer;
    char *const text = (copy != EMBED_NULL) ? EMBED_CALL(text_from_units, DocumentBranchCtx, .copy_read = copy,
                                                         .count_u64 = lines, .length_out = &size)
                                            : EMBED_NULL;
    g_platform_guard->buf_release(copy, g_editor_owner);
    // the text goes to the caller: the cell is this call's own
    if (text != EMBED_NULL)
    {
        EMBED_CALL(args->each, EachTextLengthCfg, .context = args->context, .text = text, .length = size);
    }
    g_platform_guard->buf_release(text, g_editor_owner);
    return text != EMBED_NULL;
}

// the lines of the call put into its line, as a job of the store
static void lines_read_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    const DocumentKeyCfg *const args = (const DocumentKeyCfg *)call->args;
    call->answer = document_branch_lines_put_locked(args, args->out);
}

int document_lines_read(const DocumentKeyCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(lines_read_owned, &call);
    return (call.answer != 0LL) && mmgr_line_ok(args->out);
}

static char *lines_alloc_locked(const DocumentKeyCfg *args)
{
    unsigned long long *size = args->size_pointer;
    PlatformText written;
    // The owner's place is its line of the owner table, which the platform's text names it by. Explicit cast takes
    // the line's count, which is below the table's bound
    platform_text_begun(&written, CLI_DOC_COLORS_CAPACITY, (unsigned int)(args->owner - mmgr_owner_table),
                        PLATFORM_TIER_TEMPORARY);
    const int made = written.cell != EMBED_NULL;
    VerbaLinea *const text = &written.line;
    const int found = made && document_branch_lines_put_locked(args, text);
    const int reserved = made && found && mmgr_line_ok(text);
    if (made && !reserved)
    {
        platform_text_ended(&written);
    }
    // the call passes the cell of the lines to the caller, who gives it back
    *size = reserved ? platform_text_size(&written) : 0ULL;
    return reserved ? written.cell : EMBED_NULL;
}

// the lines of the call copied into a cell for the caller, as a job of the store
static void lines_alloc_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->pointer = lines_alloc_locked((const DocumentKeyCfg *)call->args);
}

int document_lines_each(const DocumentKeyCfg *args)
{
    unsigned long long size = 0ULL;
    const DocumentKeyCfg alloc = {.key = args->key,
                                  .first = args->first,
                                  .last = args->last,
                                  .size_pointer = &size,
                                  .state = args->state,
                                  .capacity = args->capacity,
                                  .owner = g_editor_owner};
    CliDocumentCall call = {&alloc, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(lines_alloc_owned, &call);
    // Explicit cast drops the qualifier of the lines, which this call gives back
    char *const text = (char *)(embed_address)call.pointer;
    // the lines go to the caller: the cell is this call's own
    if (text != EMBED_NULL)
    {
        EMBED_CALL(args->each, EachTextLengthCfg, .context = args->context, .text = text, .length = size);
    }
    g_platform_guard->buf_release(text, g_editor_owner);
    return text != EMBED_NULL;
}

static int bounds_locked(const DocumentKeyLowCfg *args)
{
    unsigned long long *low = args->low;
    unsigned long long *high = args->high;
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    unsigned int from = 0u;
    unsigned int to = 0u;
    if (one != EMBED_NULL)
    {
        EMBED_CALL(document_branch_bounds, DocumentBranchCtx, .one_read = one, .low_pointer = &from,
                   .high_pointer = &to);
    }
    *low = from;
    *high = to;
    return one != EMBED_NULL;
}

// bounds, as a job of the store
static void bounds_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = bounds_locked((const DocumentKeyLowCfg *)call->args);
}

int document_bounds(const DocumentKeyLowCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(bounds_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (int)call.answer;
}

// the grammar of the text under `key`, copied into `text_out`. The return is 1, or 0 where the store holds no text
// there
EMBED_INLINE int names_grammar_read(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = one->grammar, .bytes = EMBED_SIZEOF(one->grammar)});
    }
    return one != EMBED_NULL;
}

unsigned int document_names_count(const DocumentNamesCfg *args)
{
    char grammar[NAME_MAX_LEN];
    if (!EMBED_CALL(names_grammar_read, DocumentBranchCtx, .key = args->key, .text_out = grammar))
    {
        if (args->serial != EMBED_NULL)
        {
            *args->serial = 0u;
        }
        return 0u;
    }
    return EMBED_CALL(cli_highlight_names.count, CliHighlightNamesCfg, .key = grammar, .serial = args->serial);
}

int document_name_read(const DocumentNamesCfg *args)
{
    char grammar[NAME_MAX_LEN];
    return EMBED_CALL(names_grammar_read, DocumentBranchCtx, .key = args->key, .text_out = grammar) &&
           EMBED_CALL(cli_highlight_names.read, CliHighlightNamesCfg, .key = grammar, .name = args->name,
                      .out = args->out);
}

unsigned int document_name_place(const DocumentNamesCfg *args)
{
    char grammar[NAME_MAX_LEN];
    return EMBED_CALL(names_grammar_read, DocumentBranchCtx, .key = args->key, .text_out = grammar)
               ? EMBED_CALL(cli_highlight_names.place, CliHighlightNamesCfg, .key = grammar, .text = args->text)
               : 0u;
}
