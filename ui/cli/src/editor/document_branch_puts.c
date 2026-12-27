// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_puts.c: the calls of document_branch_puts.h, with the steps that only they take
#include "document_branch_puts.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_branch_colors.h"
#include "document_branch_lines.h"
#include "document_branch_scopes.h"
#include "document_branch_states.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

static unsigned int openers_locked(const DocumentKeyLineCfg *args);
static void openers_owned(void *context);
static void colored_by_owned(void *context);
static int cache_locked(const DocumentKeyFromCfg *args);
static void cache_owned(void *context);
static const CarcerMovableEntry *map_alloc_locked(const DocumentMapCfg *args);
static void map_alloc_owned(void *context);
static int file_put_locked(const DocumentOutCfg *args);
static void file_put_owned(void *context);

void cli_document_states_released(const CliDocumentCtx *args)
{
    CliStoredText *const one = args->one;
    for (unsigned int at = 0u; at < one->state_count; at += 1u)
    {
        const CarcerMovableEntry *const cell =
            EMBED_CALL(document_branch_state_cell, DocumentBranchCtx, .one_read = one, .at = at);
        (void)g_platform_guard->movable_buf_release(cell, g_editor_owner);
    }
    one->state_count = 0u;
    one->state_ordered = 0u;
    one->state_run = 0u;
}

static unsigned int openers_locked(const DocumentKeyLineCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    unsigned int end;
    if (one != EMBED_NULL)
    {
        if (args->line < one->lines.lines)
        {
            end = args->line;
        }
        else
        {
            end = one->lines.lines;
        }
    }
    else
    {
        end = 0u;
    }
    // the regions open above the line, no more than those the lines above it open
    unsigned long long opening = 0ULL;
    for (unsigned int at = 0u; at < end; at += 1u)
    {
        unsigned int word_5 = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = (&one->lines)->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * (&one->lines)->lines) + at) * EMBED_SIZEOF(word_5),
            .dst = &word_5,
            .bytes = EMBED_SIZEOF(word_5)});

        opening += word_5 & CLI_DOC_REGION_COUNT;
    }
    unsigned int *const opened_on =
        (opening != 0ULL) ? g_platform_guard->temporary_buf_alloc(opening * EMBED_SIZEOF(unsigned int), g_editor_owner)
                          : EMBED_NULL;
    unsigned int open = 0u;
    for (unsigned int at = 0u; (opened_on != EMBED_NULL) && (at < end); at += 1u)
    {
        unsigned int regions = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = (&one->lines)->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * (&one->lines)->lines) + at) * EMBED_SIZEOF(regions),
            .dst = &regions,
            .bytes = EMBED_SIZEOF(regions)});
        const unsigned int closes = (regions >> CLI_DOC_REGION_CLOSES_AT) & CLI_DOC_REGION_COUNT;
        open -= (closes < open) ? closes : open;
        for (unsigned int opens = regions & CLI_DOC_REGION_COUNT; opens != 0u; opens -= 1u)
        {
            opened_on[open] = at;
            open += 1u;
        }
    }
    const unsigned int count = (open < args->max_u32) ? open : args->max_u32;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        args->opener[at] = opened_on[open - count + at];
    }
    g_platform_guard->buf_release(opened_on, g_editor_owner);
    return count;
}

// openers, as a job of the store
static void openers_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = openers_locked((const DocumentKeyLineCfg *)call->args);
}

unsigned int document_openers(const DocumentKeyLineCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(openers_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (unsigned int)call.answer;
}

// The grammar of a text set and its colors cleared, as a job of the store. The count of the names of
// the grammar is in `count`, and the answer is 1 where the store holds the text
static void colored_by_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    const DocumentKeyGrammarCfg *const args = (const DocumentKeyGrammarCfg *)call->args;
    // Explicit cast narrows the count of the names, which an unsigned int counted
    const unsigned int names = (unsigned int)call->count;
    CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->grammar, .cap = POOL_BYTES});
    if ((one != EMBED_NULL) && (length < NAME_MAX_LEN))
    {
        memor.cpy(&(MemoriaCfg){.dst = one->grammar, .src = args->grammar, .bytes = length + 1ULL});
        EMBED_CALL(cli_document_internal.serial_move, CliDocumentCtx, .one = one);
        one->names = names;
        (void)EMBED_ATOMIC_ADD_32(&one->colors_serial, 1u);
        // the cells of the states go back, and the call empties the index. The cells of their identities and of the
        // index stay for the states to come
        EMBED_CALL(cli_document_internal.states_released, CliDocumentCtx, .one = one);
        one->refused = 0;
        (void)EMBED_CALL(document_branch_state, DocumentBranchCtx, .one = one, .text = "root");
        for (unsigned int line = 0u; line < one->lines.lines; line += 1u)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = one->lines.words,
                                    .offset = (((unsigned long long)(CLI_DOC_WORD_BEGUN)*one->lines.lines) + line) *
                                              EMBED_SIZEOF(unsigned int),
                                    .src = &(unsigned int){DOC_UNCOLORED},
                                    .bytes = EMBED_SIZEOF(unsigned int)});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = one->lines.words,
                                    .offset = (((unsigned long long)(CLI_DOC_WORD_ENDED)*one->lines.lines) + line) *
                                              EMBED_SIZEOF(unsigned int),
                                    .src = &(unsigned int){DOC_UNCOLORED},
                                    .bytes = EMBED_SIZEOF(unsigned int)});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = one->lines.words,
                                    .offset = (((unsigned long long)(CLI_DOC_WORD_REGIONS)*one->lines.lines) + line) *
                                              EMBED_SIZEOF(unsigned int),
                                    .src = &(unsigned int){0u},
                                    .bytes = EMBED_SIZEOF(unsigned int)});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = one->lines.words,
                                    .offset = (((unsigned long long)(CLI_DOC_WORD_RUNS)*one->lines.lines) + line) *
                                              EMBED_SIZEOF(unsigned int),
                                    .src = &(unsigned int){DOC_NO_RUNS},
                                    .bytes = EMBED_SIZEOF(unsigned int)});
        }
        one->run_used = 0u;
        // the roles saved were the last grammar's names', read again for this one as its lines are first claimed
        one->roles_complete = 0;
        one->regions_moved = 1;
        EMBED_CALL(cli_document_internal.wake, CliDocumentCtx, .one = one);
    }
    call->answer = one != EMBED_NULL;
}

int document_colored_by(const DocumentKeyGrammarCfg *args)
{
    // the call counts the names that the tokens of the grammar take before it goes to the store as a job
    const unsigned int names =
        (args->grammar[0] != '\0')
            ? EMBED_CALL(cli_highlight_key_context.names_each, CliHighlightKeyContextCfg, .key = args->grammar,
                         .each_name_each = document_branch_name_pass, .context = EMBED_NULL)
            : 0u;
    CliDocumentCall call = {args, 0LL, names, EMBED_NULL};
    cli_document_run(colored_by_owned, &call);
    // Explicit cast narrows the answer, 0 or 1
    return (int)call.answer;
}

static int cache_locked(const DocumentKeyFromCfg *args)
{
    CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one != EMBED_NULL)
    {
        one->refused =
            one->refused || (one->paged && !EMBED_CALL(cli_document_internal.paged_count, CliDocumentCtx, .one = one));
        const CliStoredLines *const lines = &one->lines;
        // the lines the view mirrors are among those the pages count, which an unsigned int counts
        const unsigned int cached_from = (args->from < lines->lines) ? (unsigned int)args->from : lines->lines;
        const unsigned int cached_to = (args->to < lines->lines) ? (unsigned int)args->to : lines->lines;
        const unsigned int uncolored = EMBED_CALL(document_branch_cache_moved, DocumentBranchCtx, .one = one,
                                                  .from = cached_from, .to = cached_to);
        // a paged text's folds are those of the lines the view mirrors
        const int folds_moved = one->paged && ((cached_from != one->cached_from) || (cached_to != one->cached_to));
        // A walk steps over every line of the text. Thus the call wakes it only for work that the move gave it. That
        // work is a line to color, folds to move, or the first lines that the view mirrors. A step of a walk with no
        // lines mirrored colors nothing
        const int first_lines = (one->cached_to <= one->cached_from) && (cached_to > cached_from);
        one->regions_moved = one->regions_moved || folds_moved;
        one->cached_from = cached_from;
        one->cached_to = cached_to;
        if ((uncolored != 0u) || folds_moved || first_lines)
        {
            EMBED_CALL(cli_document_internal.wake, CliDocumentCtx, .one = one);
        }
    }
    return one != EMBED_NULL;
}

// cache, as a job of the store
static void cache_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = cache_locked((const DocumentKeyFromCfg *)call->args);
}

int document_cache(const DocumentKeyFromCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(cache_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (int)call.answer;
}

const CarcerMovableEntry *document_map_cell(const DocumentMapCfg *args)
{
    if ((args->map != EMBED_NULL) && (*args->capacity >= args->bytes))
    {
        return args->map;
    }
    (void)g_platform_guard->movable_buf_release(args->map, args->owner);
    const unsigned long long room = args->bytes + (args->bytes / 2ULL);
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(room, args->owner);
    *args->capacity = (cell != EMBED_NULL) ? room : 0ULL;
    return cell;
}

static const CarcerMovableEntry *map_alloc_locked(const DocumentMapCfg *args)
{
    CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one == EMBED_NULL)
    {
        // a key with no text gives the view's cell back, as a refused take does
        (void)g_platform_guard->movable_buf_release(args->map, args->owner);
        *args->capacity = 0ULL;
        return EMBED_NULL;
    }
    EMBED_CALL(cli_document_internal.holder_add, CliDocumentCtx, .one = one);
    one->refused =
        one->refused || (one->paged && !EMBED_CALL(cli_document_internal.paged_count, CliDocumentCtx, .one = one));
    const CliStoredLines *const lines = &one->lines;
    // the lines asked are among those the text counts, which an unsigned int counts
    const unsigned int from = (args->first < lines->lines) ? (unsigned int)args->first : lines->lines;
    const unsigned int to = (args->last < lines->lines) ? ((unsigned int)args->last + 1u) : lines->lines;
    EMBED_CALL(document_branch_lines_walk, DocumentBranchCtx, .one = one, .first = from, .end = to, .columns = 0ULL);
    // a bar for each run at max and one for a line with none, counted off the records
    unsigned long long max = 0ULL;
    for (unsigned int line = from; line < to; line += 1u)
    {
        unsigned int place = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) * EMBED_SIZEOF(place),
            .dst = &place,
            .bytes = EMBED_SIZEOF(place)});
        unsigned int word_10 = 0u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->run,
                                .offset = (unsigned long long)place * EMBED_SIZEOF(word_10),
                                .dst = &word_10,
                                .bytes = EMBED_SIZEOF(word_10)});

        max += (place != DOC_NO_RUNS) ? word_10 : 1ULL;
    }
    const unsigned int count = to - from;
    // the map's lines for a view's frames go into the cell the view keeps, where it holds them
    const CarcerMovableEntry *const map = document_map_cell(&(DocumentMapCfg){
        .owner = args->owner, .map = args->map, .capacity = args->capacity, .bytes = DOCUMENT_MAP_BAR_AT(count, max)});
    if (map != EMBED_NULL)
    {
        unsigned int bars = 0u;
        // each line's record read into one work cell of the temporary tier, which goes back as the map ends
        BranchWork work = {EMBED_NULL, 0ULL};
        for (unsigned int at = 0u; at <= count; at += 1u)
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = map, .offset = DOCUMENT_MAP_LINE_AT(at), .src = &bars, .bytes = EMBED_SIZEOF(bars)});
            if (at == count)
            {
                break;
            }
            const unsigned int line = from + at;
            unsigned int place = 0u;
            unsigned long long length = 0ULL;
            const unsigned int *const record =
                EMBED_CALL(document_branch_line_record, DocumentBranchCtx, .one_read = one, .line_number = line,
                           .place_out = &place, .length_out = &length, .work = &work);
            if (record != EMBED_NULL)
            {
                EMBED_CALL(document_branch_map_line, DocumentBranchCtx, .map_cell = map, .map_count = count,
                           .bars_pointer = &bars, .tab = args->tab, .record = record);
            }
            else if ((place == DOC_NO_RUNS) && !one->paged && (length != 0ULL))
            {
                // the units of a line a map shows are far inside what an unsigned int represents
                const DocumentMapBar bar = {0u, (unsigned int)length, 0u};
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = map, .offset = DOCUMENT_MAP_BAR_AT(count, bars), .src = &bar, .bytes = EMBED_SIZEOF(bar)});
                bars += 1u;
            }
        }
        g_platform_guard->buf_release(work.cell, g_editor_owner);
        const DocumentMapHead head = {from, count, bars};
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = map, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(head)});
    }
    EMBED_CALL(cli_document_internal.holder_end, CliDocumentCtx, .one = one);
    return map;
}

// map alloc, as a job of the store
static void map_alloc_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->pointer = map_alloc_locked((const DocumentMapCfg *)call->args);
}

const CarcerMovableEntry *document_map_alloc(const DocumentMapCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(map_alloc_owned, &call);
    // Explicit cast reads the address of the answer as the type that the section gave
    return (const CarcerMovableEntry *)call.pointer;
}

static int file_put_locked(const DocumentOutCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if ((one == EMBED_NULL) || one->paged)
    {
        command_line_message_put(&(MessageCfg){.id = "document-branch-reads.no-text-read-whole",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"key"},
                                               .values = (const char *const[]){args->key},
                                               .count = 1u});
        return 0;
    }
    const CliStoredLines *const lines = &one->lines;
    const char *const ending = lines->crlf ? "\r\n" : "\n";
    // each line's units read into one work cell of the temporary tier, which goes back as the put ends
    BranchWork work = {EMBED_NULL, 0ULL};
    for (unsigned int line = 0u; line < lines->lines; line += 1u)
    {
        mmgr_line_put(args->out, (line != 0u) ? ending : "");
        EMBED_CALL(document_branch_line_append, DocumentBranchCtx, .lines = lines, .line = line, .out = args->out,
                   .work = &work);
    }
    g_platform_guard->buf_release(work.cell, g_editor_owner);
    return mmgr_line_ok(args->out);
}

// file put, as a job of the store
static void file_put_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = file_put_locked((const DocumentOutCfg *)call->args);
}

int document_file_put(const DocumentOutCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(file_put_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (int)call.answer;
}

// the lines from `first` to `last` of the text under `key`, put after `text`, with the state that the walk enters the
// first in written into `state`. The return is 1, or 0 where no text is under `key`
int document_branch_lines_put_locked(const DocumentKeyCfg *args, VerbaLinea *text)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    VerbaLinea entered = {args->state, args->capacity, 0ULL};
    // a paged text's lines, read through the pages outside the jobs of the store: its key, and the lines asked
    char paged[NAME_MAX_LEN];
    paged[0] = '\0';
    unsigned int from = 0u;
    unsigned int to = 0u;
    if (one != EMBED_NULL)
    {
        EMBED_CALL(document_branch_lines_stored, DocumentBranchCtx, .one_read = one, .first_u64 = args->first,
                   .last_u64 = args->last, .first_pointer = &from, .end_pointer = &to, .entered = &entered,
                   .text_out = paged, .out = text);
    }
    if (paged[0] != '\0')
    {
        EMBED_CALL(document_branch_lines_paged, DocumentBranchCtx, .text = paged, .from = from, .to = to, .out = text);
    }
    if ((mmgr_line_finish(&entered) == 0ULL) && (args->capacity != 0ULL))
    {
        args->state[0] = '\0';
    }
    return one != EMBED_NULL;
}
