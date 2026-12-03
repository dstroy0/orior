// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_reads.c: the reads of what the walk colored. That is the folds, the runs and the roles of
// a line, the map, the words and the lines of a text. Also the walk's start and its threads.
#include "document_branch_internal.h"

// the mark of a fold that shows on its first line the line it closes on, after what it hides
#define CLI_DOC_FOLD_DISPLAYED 0x80000000u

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
static void branch_folds_each(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one_read->lines;
    unsigned int first = 0u;
    unsigned int end = 0u;
    EMBED_CALL(branch_bounds, DocumentBranchCtx, .one_read = args->one_read, .low_pointer = &first,
               .high_pointer = &end);
    const unsigned int saved = end - first;
    // the widest fold of each line and the regions open above a line, no more than the regions they open
    unsigned long long opening = 0ULL;
    for (unsigned int line = first; line < end; line += 1u)
    {
        unsigned int word_4 = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * lines->lines) + line) * sizeof(word_4),
            .dst = &word_4,
            .bytes = sizeof(word_4)});

        opening += word_4 & CLI_DOC_REGION_COUNT;
    }
    const unsigned long long widest_bytes = (unsigned long long)saved * sizeof(unsigned int);
    unsigned int *const widest =
        (saved != 0u)
            ? g_platform_guard->temporary_buf_alloc(widest_bytes + (opening * sizeof(unsigned int)), g_cli_editor_owner)
            : NULL;
    if (widest == NULL)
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
            .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * lines->lines) + line) * sizeof(regions),
            .dst = &regions,
            .bytes = sizeof(regions)});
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
            EMBED_CALL(args->each, CliFoldEachCfg, .context = args->context, .first = first + at,
                       .last = (widest[at] & ~CLI_DOC_FOLD_DISPLAYED) - 1u,
                       .displayed = (widest[at] & CLI_DOC_FOLD_DISPLAYED) != 0u);
        }
    }
    g_platform_guard->persistent_buf_release(widest, g_cli_editor_owner);
}

static int folds_each_locked(const CliDocumentContextCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one != NULL)
    {
        EMBED_CALL(branch_folds_each, DocumentBranchCtx, .one_read = one, .each = args->each_fold_each,
                   .context = args->context);
    }
    return one != NULL;
}

// folds each, as a job of the store
static void folds_each_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = folds_each_locked((const CliDocumentContextCfg *)call->args);
}

int cli_document_folds_each(const CliDocumentContextCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, NULL};
    cli_document_run(folds_each_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (int)call.answer;
}

static unsigned int openers_locked(const CliDocumentKeyLineCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    unsigned int end;
    if (one != NULL)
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
            .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * (&one->lines)->lines) + at) * sizeof(word_5),
            .dst = &word_5,
            .bytes = sizeof(word_5)});

        opening += word_5 & CLI_DOC_REGION_COUNT;
    }
    unsigned int *const opened_on =
        (opening != 0ULL) ? g_platform_guard->temporary_buf_alloc(opening * sizeof(unsigned int), g_cli_editor_owner)
                          : NULL;
    unsigned int open = 0u;
    for (unsigned int at = 0u; (opened_on != NULL) && (at < end); at += 1u)
    {
        unsigned int regions = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = (&one->lines)->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_REGIONS * (&one->lines)->lines) + at) * sizeof(regions),
            .dst = &regions,
            .bytes = sizeof(regions)});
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
    g_platform_guard->persistent_buf_release(opened_on, g_cli_editor_owner);
    return count;
}

// openers, as a job of the store
static void openers_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = openers_locked((const CliDocumentKeyLineCfg *)call->args);
}

unsigned int cli_document_openers(const CliDocumentKeyLineCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, NULL};
    cli_document_run(openers_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (unsigned int)call.answer;
}

// the roles of the run that holds the unit `col` of the line `line` of the text under `key`. They are as the text saved
// them for the name of the run. The return is 0 where no text is under the key, the line saves no runs, or `col` is
// before its first run. The same is true where the call did not read the roles of the names yet
static unsigned int run_roles_locked(const CliDocumentKeyLineCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if ((one == NULL) || (args->line >= one->lines.lines) || !one->roles_complete)
    {
        return 0u;
    }
    unsigned int place = 0u;
    unsigned long long length = 0ULL;
    unsigned int *const record = EMBED_CALL(branch_line_record, DocumentBranchCtx, .one_read = one,
                                            .line_number = args->line, .place_out = &place, .length_out = &length);
    if (record == NULL)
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
    g_platform_guard->persistent_buf_release(record, g_cli_editor_owner);
    unsigned int roles = 0u;
    if ((name != CLI_DOC_NONE) && (name < one->roles_capacity))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one->roles,
                                                                     .offset = (unsigned long long)name * sizeof(roles),
                                                                     .dst = &roles,
                                                                     .bytes = sizeof(roles)});
    }
    return roles & (CLI_DOC_ROLES_KNOWN - 1u);
}

// run roles, as a job of the store
static void run_roles_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = run_roles_locked((const CliDocumentKeyLineCfg *)call->args);
}

unsigned int cli_document_run_roles(const CliDocumentKeyLineCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, NULL};
    cli_document_run(run_roles_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (unsigned int)call.answer;
}

// whether the folds of `one` go on. That is where its regions moved since they last went, and the walk colored every
// line of it. The step of the walk over it colored none, no coloring under way claims any, and the view mirrors lines
// of it
EMBED_INLINE int branch_folds_ready(const DocumentBranchCtx *args)
{
    return args->one_read->regions_moved && !args->one_read->refused &&
           (args->one_read->cached_to > args->one_read->cached_from) && (args->one_read->lines.lines != 0u) &&
           !branch_claims_any(args);
}

// One step of a walk given to the store as a job: the walker, and whether it walks on its own thread. Then whether
// the walk ended, whether the step passed runs on, and whom the step tells
typedef struct
{
    CliBranchWalker *walker;
    int own;
    int ended;
    int transferred;
    CliDocColored colored;
} BranchWalkStep;

// one step of the walk, as a job of the store, with the coloring of each bundle inside it
static void branch_walk_step_owned(void *context)
{
    // Explicit cast reads the context as the step that the walker gave
    BranchWalkStep *const walk = (BranchWalkStep *)context;
    {
        CliStoredText *one = cli_document_texts();
        while ((one != NULL) && (one->walked || one->resting))
        {
            one = one->next;
        }
        if (one == NULL)
        {
            walk->walker->walking = walk->own ? 0 : walk->walker->walking;
            walk->ended = 1;
            return;
        }
        int transferred = 0;
        one->walked = 1;
        EMBED_CALL(cli_document_internal.holder_add, CliDocumentCtx, .one = one);
        int stepped = EMBED_CALL(branch_step, DocumentBranchCtx, .one = one, .transferred = &transferred);
        // the walk colored all of a text that the step colored none of. Its folds move on where its regions moved
        if (!stepped && EMBED_CALL(branch_folds_ready, DocumentBranchCtx, .one_read = one))
        {
            one->regions_moved = 0;
            stepped = 1;
            transferred = 1;
        }
        one->resting = !stepped;
        one->walked = 0;
        (void)EMBED_ATOMIC_ADD_32(&one->colors_serial, transferred ? 1u : 0u);
        EMBED_CALL(cli_document_internal.holder_end, CliDocumentCtx, .one = one);
        walk->transferred = transferred;
        walk->colored = g_document_colored;
    }
}

// the walk taken by `walker` step by step, until no text that it can walk has a line to color. Each step is on a text
// that no walker walks, and that the walk did not find colored whole since it last moved. The call tells whoever
// `colored` names, once a step colored a line that a reader reads. This runs on the own thread of a walker where `own`
// is 1. The call then marks the walker as one that walks no more as it ends
static void branch_walk(const DocumentBranchCtx *args)
{
    // No caller waits for a walker of its own thread, and each step works on the texts in the pool. Thus each step
    // holds a pass of the pool, and the walker holds none between its steps. Where the pool closed, the process ends,
    // and the walk ends with it
    PlatformPoolPass pass;
    for (;;)
    {
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        BranchWalkStep walk = {args->walker, args->own, 0, 0, NULL};
        cli_document_run(branch_walk_step_owned, &walk);
        if (!walk.ended && walk.transferred && (walk.colored != NULL))
        {
            walk.colored();
        }
        platform_pool_pass_left(&pass);
        if (walk.ended)
        {
            return;
        }
    }
}

static void branch_walk_run(void *context)
{
    EMBED_CALL(branch_walk, DocumentBranchCtx, .walker = (CliBranchWalker *)context, .own = 1);
}

void cli_document_wake(const CliDocumentCtx *args)
{
    if (args->one->let_go)
    {
        return;
    }
    args->one->resting = 0;
    // the walkers that walk, and the first free one. Then the texts that a walker walks now, and those that wait for
    // one
    unsigned int walking = 0u;
    unsigned int free_at = CLI_DOC_WALKERS;
    for (unsigned int at = 0u; at < CLI_DOC_WALKERS; at += 1u)
    {
        walking += g_document_walkers[at].walking ? 1u : 0u;
        free_at = (!g_document_walkers[at].walking && (free_at == CLI_DOC_WALKERS)) ? at : free_at;
    }
    unsigned int walked = 0u;
    unsigned int waiting = 0u;
    for (const CliStoredText *text = cli_document_texts(); text != NULL; text = text->next)
    {
        walked += text->walked ? 1u : 0u;
        waiting += (!text->walked && !text->resting) ? 1u : 0u;
    }
    // a walker started where more texts wait than the walkers between steps take up, and fewer walk than may
    const unsigned int between = (walking > walked) ? (walking - walked) : 0u;
    if (g_document_threaded && (free_at != CLI_DOC_WALKERS) && (walking < g_document_walkers_max) &&
        (waiting > between))
    {
        CliBranchWalker *const walker = &g_document_walkers[free_at];
        walker->thread = (CliThread){branch_walk_run, walker, PLATFORM_PRIORITY_WORK};
        walker->walking = EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &walker->thread);
    }
}

void cli_document_colored_wake(void)
{
    const CliDocColored colored = g_document_colored;
    if (colored != NULL)
    {
        colored();
    }
}

static void colors_to_locked(const CliDocumentColoredCfg *args)
{
    const unsigned int reserve = platform_processors() - 1u;
    g_document_colored = args->colored;
    g_document_threaded = args->threaded;
    if (reserve == 0u)
    {
        g_document_walkers_max = 1u;
    }
    else if (reserve < CLI_DOC_WALKERS)
    {
        g_document_walkers_max = reserve;
    }
    else
    {
        g_document_walkers_max = CLI_DOC_WALKERS;
    }
}

// colors to, as a job of the store
static void colors_to_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    const CliDocumentCall *const call = (const CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    colors_to_locked((const CliDocumentColoredCfg *)call->args);
}

void cli_document_colors_to(const CliDocumentColoredCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, NULL};
    cli_document_run(colors_to_owned, &call);
}

// The grammar of a text set and its colors cleared, as a job of the store. The count of the names of
// the grammar is in `count`, and the answer is 1 where the store holds the text
static void colored_by_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    const CliDocumentKeyGrammarCfg *const args = (const CliDocumentKeyGrammarCfg *)call->args;
    // Explicit cast narrows the count of the names, which an unsigned int counted
    const unsigned int names = (unsigned int)call->count;
    CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->grammar, .cap = CLI_POOL_BYTES});
    if ((one != NULL) && (length < CLI_NAME_MAX_LEN))
    {
        memor.cpy(&(MemoriaCfg){.dst = one->grammar, .src = args->grammar, .bytes = length + 1ULL});
        EMBED_CALL(cli_document_internal.serial_move, CliDocumentCtx, .one = one);
        one->names = names;
        (void)EMBED_ATOMIC_ADD_32(&one->colors_serial, 1u);
        // the cells of the states go back, and the call empties the index. The cells of their identities and of the
        // index stay for the states to come
        EMBED_CALL(cli_document_internal.states_released, CliDocumentCtx, .one = one);
        one->refused = 0;
        (void)EMBED_CALL(branch_state, DocumentBranchCtx, .one = one, .text = "root");
        for (unsigned int line = 0u; line < one->lines.lines; line += 1u)
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = one->lines.words,
                .offset = (((unsigned long long)(CLI_DOC_WORD_BEGUN)*one->lines.lines) + line) * sizeof(unsigned int),
                .src = &(unsigned int){CLI_DOC_UNCOLORED},
                .bytes = sizeof(unsigned int)});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = one->lines.words,
                .offset = (((unsigned long long)(CLI_DOC_WORD_ENDED)*one->lines.lines) + line) * sizeof(unsigned int),
                .src = &(unsigned int){CLI_DOC_UNCOLORED},
                .bytes = sizeof(unsigned int)});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = one->lines.words,
                .offset = (((unsigned long long)(CLI_DOC_WORD_REGIONS)*one->lines.lines) + line) * sizeof(unsigned int),
                .src = &(unsigned int){0u},
                .bytes = sizeof(unsigned int)});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = one->lines.words,
                .offset = (((unsigned long long)(CLI_DOC_WORD_RUNS)*one->lines.lines) + line) * sizeof(unsigned int),
                .src = &(unsigned int){CLI_DOC_NO_RUNS},
                .bytes = sizeof(unsigned int)});
        }
        one->run_used = 0u;
        // the roles saved were the last grammar's names', read again for this one as its lines are first claimed
        one->roles_complete = 0;
        one->regions_moved = 1;
        EMBED_CALL(cli_document_internal.wake, CliDocumentCtx, .one = one);
    }
    call->answer = one != NULL;
}

int cli_document_colored_by(const CliDocumentKeyGrammarCfg *args)
{
    // the call counts the names that the tokens of the grammar take before it goes to the store as a job
    const unsigned int names =
        (args->grammar[0] != '\0')
            ? EMBED_CALL(cli_highlight_key_context.names_each, CliHighlightKeyContextCfg, .key = args->grammar,
                         .each_name_each = branch_name_pass, .context = NULL)
            : 0u;
    CliDocumentCall call = {args, 0LL, names, NULL};
    cli_document_run(colored_by_owned, &call);
    // Explicit cast narrows the answer, 0 or 1
    return (int)call.answer;
}

// the lines that the view mirrors, moved to those from `from` to before `to`. The lines of a paged text that the view
// lets go let their runs go with them. The walk colors again a line that the view comes to mirror and that saves no
// runs that exist, as it comes to it. The return is the count of those lines
EMBED_INLINE unsigned int branch_cache_moved(const DocumentBranchCtx *args)
{
    unsigned int uncolored = 0u;
    const CliStoredText *const one = args->one;
    const CliStoredLines *const lines = &one->lines;
    const unsigned int was_from = one->cached_from;
    const unsigned int was_to = (one->cached_to < lines->lines) ? one->cached_to : lines->lines;
    for (unsigned int line = was_from; one->paged && (line < was_to); line += 1u)
    {
        if ((line < args->from) || (line >= args->to))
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
    }
    for (unsigned int line = args->from; line < args->to; line += 1u)
    {
        const int passed = (line >= was_from) && (line < was_to);
        if (!passed && !EMBED_CALL(branch_runs_existing, DocumentBranchCtx, .one_read = one, .line = line))
        {
            {
                const unsigned int stored_value = CLI_DOC_UNCOLORED;
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = lines->words,
                    .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + line) * sizeof(stored_value),
                    .src = &stored_value,
                    .bytes = sizeof(stored_value)});
            }
            uncolored += 1u;
        }
    }
    return uncolored;
}

static int cache_locked(const CliDocumentKeyFromCfg *args)
{
    CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one != NULL)
    {
        one->refused =
            one->refused || (one->paged && !EMBED_CALL(cli_document_internal.paged_count, CliDocumentCtx, .one = one));
        const CliStoredLines *const lines = &one->lines;
        // the lines the view mirrors are among those the pages count, which an unsigned int counts
        const unsigned int cached_from = (args->from < lines->lines) ? (unsigned int)args->from : lines->lines;
        const unsigned int cached_to = (args->to < lines->lines) ? (unsigned int)args->to : lines->lines;
        const unsigned int uncolored =
            EMBED_CALL(branch_cache_moved, DocumentBranchCtx, .one = one, .from = cached_from, .to = cached_to);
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
    return one != NULL;
}

// cache, as a job of the store
static void cache_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = cache_locked((const CliDocumentKeyFromCfg *)call->args);
}

int cli_document_cache(const CliDocumentKeyFromCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, NULL};
    cli_document_run(cache_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (int)call.answer;
}

// the lines from `first` to before `end` of `one` walked where they save no runs that are, their columns cut at
// `columns`
EMBED_INLINE void branch_lines_walk(const DocumentBranchCtx *args)
{
    CliStoredText *const one = args->one;
    int any = 0;
    CliBranchRange range = EMBED_CALL(branch_range_begin, DocumentBranchCtx, .one_read = one, .any_pointer = &any,
                                      .columns = args->columns, .bytes = CLI_DOC_ALL_BYTES, .high = args->end);
    range.requested = 1;
    range.hand_from = args->first;
    range.hand_to = args->end;
    for (unsigned int line = args->first;
         (one->grammar[0] != '\0') && !one->refused && !range.stale && (line < args->end);)
    {
        if (EMBED_CALL(branch_runs_existing, DocumentBranchCtx, .one_read = one, .line = line))
        {
            line += 1u;
            continue;
        }
        unsigned int end = line + 1u;
        while ((end < args->end) && !EMBED_CALL(branch_runs_existing, DocumentBranchCtx, .one_read = one, .line = end))
        {
            end += 1u;
        }
        EMBED_CALL(branch_range_color, DocumentBranchCtx, .one = one, .first = line, .end = end, .onward = 0,
                   .range = &range);
        line = (range.next > end) ? range.next : end;
    }
}

// how many lines in order from `at` of the `count` at `number` follow one another
EMBED_INLINE unsigned long long branch_lines_following(const DocumentBranchCtx *args)
{
    unsigned long long end = args->word_at;
    while (((end + 1ULL) < args->capacity) && (args->number[end + 1ULL] == (args->number[end] + 1ULL)))
    {
        end += 1ULL;
    }
    return end + 1ULL;
}

// the `capacity` lines that `number` names, walked, with those that follow one another together. The call cuts each at
// `columns` where that is not 0, and widens the lines that the frame mirrors to them where `mirrored`. The return is
// the words that their runs take, counted from the records
EMBED_INLINE unsigned long long branch_runs_walked(const DocumentBranchCtx *args)
{
    CliStoredText *const one = args->one;
    const CliStoredLines *const lines = &one->lines;
    unsigned long long words = 0ULL;
    for (unsigned long long at = 0ULL; at < args->capacity;)
    {
        const unsigned long long end = EMBED_CALL(branch_lines_following, DocumentBranchCtx, .number = args->number,
                                                  .capacity = args->capacity, .word_at = at);
        // the lines of a text are among those it counts, which an unsigned int counts
        const unsigned int from = (args->number[at] < lines->lines) ? (unsigned int)args->number[at] : lines->lines;
        const unsigned int to =
            (args->number[end - 1ULL] < lines->lines) ? ((unsigned int)args->number[end - 1ULL] + 1u) : lines->lines;
        EMBED_CALL(branch_lines_walk, DocumentBranchCtx, .one = one, .first = from, .end = to,
                   .columns = args->columns);
        for (unsigned int line = from; line < to; line += 1u)
        {
            unsigned int place = 0u;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = lines->words,
                .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) * sizeof(place),
                .dst = &place,
                .bytes = sizeof(place)});
            if (place != CLI_DOC_NO_RUNS)
            {
                unsigned int line_runs = 0u;
                (void)g_platform_guard->movable_buf_read(
                    &(CarcerMovableCfg){.cell = one->run,
                                        .offset = (unsigned long long)place * sizeof(line_runs),
                                        .dst = &line_runs,
                                        .bytes = sizeof(line_runs)});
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

static int runs_walk_locked(const CliDocumentRunsCfg *args)
{
    CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one == NULL)
    {
        return 0;
    }
    EMBED_CALL(cli_document_internal.holder_add, CliDocumentCtx, .one = one);
    one->refused =
        one->refused || (one->paged && !EMBED_CALL(cli_document_internal.paged_count, CliDocumentCtx, .one = one));
    (void)EMBED_CALL(branch_runs_walked, DocumentBranchCtx, .one = one, .number = args->number, .capacity = args->count,
                     .columns = args->mirrored ? one->columns : 0ULL, .mirrored = args->mirrored);
    EMBED_CALL(cli_document_internal.holder_end, CliDocumentCtx, .one = one);
    return 1;
}

// the walk of the runs, as a job of the store, with the coloring of each bundle inside it
static void runs_walk_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = runs_walk_locked((const CliDocumentRunsCfg *)call->args);
}

int cli_document_runs_walk(const CliDocumentRunsCfg *args)
{
    // the walk starts and ends as a job of the store, and the coloring of a bundle runs on the thread of this call
    CliDocumentCall call = {args, 0LL, 0ULL, NULL};
    cli_document_run(runs_walk_owned, &call);
    // Explicit cast narrows the answer, 0 or 1
    return (int)call.answer;
}

// the place of the record of runs the line `line` saves in the text's runs cell: CLI_DOC_NO_RUNS where it saves none
EMBED_INLINE unsigned int branch_runs_place(const DocumentBranchCtx *args)
{
    const CliStoredLines *const lines = &args->one_read->lines;
    unsigned int place = CLI_DOC_NO_RUNS;
    if (args->line < lines->lines)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + args->line) * sizeof(place),
            .dst = &place,
            .bytes = sizeof(place)});
    }
    return place;
}

// how many runs the record at `place` holds, those that start at or past `columns` left off where it is not 0
EMBED_INLINE unsigned int branch_record_runs(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = args->one_read;
    unsigned int recorded = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = one->run,
                            .offset = (unsigned long long)args->place * sizeof(recorded),
                            .dst = &recorded,
                            .bytes = sizeof(recorded)});
    const unsigned long long col_at = (unsigned long long)args->place + CLI_DOC_RECORD_HEAD;
    unsigned int runs = recorded;
    unsigned int last = 0u;
    while ((args->columns != 0ULL) && (runs > 1u))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = one->run, .offset = (col_at + runs - 1u) * sizeof(last), .dst = &last, .bytes = sizeof(last)});
        if (last < args->columns)
        {
            break;
        }
        runs -= 1u;
    }
    return runs;
}

// the line asked of the text `one_read`, or the count of its lines where it is past them. A line of a text is among
// the lines that it counts, which an unsigned int counts
EMBED_INLINE unsigned int branch_line_asked(const DocumentBranchCtx *args)
{
    const unsigned int lines = args->one_read->lines.lines;
    return (args->first_u64 < lines) ? (unsigned int)args->first_u64 : lines;
}

unsigned int cli_document_line_runs(const CliDocumentLineRunCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one == NULL)
    {
        return 0u;
    }
    const unsigned int place =
        EMBED_CALL(branch_runs_place, DocumentBranchCtx, .one_read = one,
                   .line = EMBED_CALL(branch_line_asked, DocumentBranchCtx, .one_read = one, .first_u64 = args->line));
    return (place == CLI_DOC_NO_RUNS) ? 0u
                                      : EMBED_CALL(branch_record_runs, DocumentBranchCtx, .one_read = one,
                                                   .place = place, .columns = args->mirrored ? one->columns : 0ULL);
}

int cli_document_line_run(const CliDocumentLineRunCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one == NULL)
    {
        return 0;
    }
    const unsigned int place =
        EMBED_CALL(branch_runs_place, DocumentBranchCtx, .one_read = one,
                   .line = EMBED_CALL(branch_line_asked, DocumentBranchCtx, .one_read = one, .first_u64 = args->line));
    if ((place == CLI_DOC_NO_RUNS) ||
        (args->run >= EMBED_CALL(branch_record_runs, DocumentBranchCtx, .one_read = one, .place = place,
                                 .columns = args->mirrored ? one->columns : 0ULL)))
    {
        return 0;
    }
    // a record holds its count, then its columns, then its names
    unsigned int recorded = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one->run,
                                                                 .offset = (unsigned long long)place * sizeof(recorded),
                                                                 .dst = &recorded,
                                                                 .bytes = sizeof(recorded)});
    const unsigned long long col_at = (unsigned long long)place + CLI_DOC_RECORD_HEAD;
    if (args->column != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->run,
                                .offset = (col_at + args->run) * sizeof(unsigned int),
                                .dst = args->column,
                                .bytes = sizeof(unsigned int)});
    }
    if (args->name != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->run,
                                .offset = (col_at + recorded + args->run) * sizeof(unsigned int),
                                .dst = args->name,
                                .bytes = sizeof(unsigned int)});
    }
    return 1;
}

// the bars of the line that a record saves, arranged on the map. A run with a name gets a bar, and the empty name a
// gap. The gap that opens the line is `tab` cells for each unit
EMBED_INLINE void branch_map_line(const DocumentBranchCtx *args)
{
    const unsigned int *const record = args->record;
    const unsigned int runs = record[0];
    const unsigned int *const col = record + CLI_DOC_RECORD_HEAD;
    const unsigned int *const name = col + runs;
    unsigned int cell = 0u;
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        const unsigned int to = ((run + 1u) < runs) ? col[run + 1u] : record[1];
        const unsigned int width = to - col[run];
        if (name[run] == 0u)
        {
            cell += width * ((col[run] == 0u) ? args->tab : 1u);
        }
        else if (width != 0u)
        {
            const CliDocumentMapBar bar = {cell, width, name[run]};
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = args->map_cell,
                                    .offset = CLI_DOCUMENT_MAP_BAR_AT(args->map_count, *args->bars_pointer),
                                    .src = &bar,
                                    .bytes = sizeof(bar)});
            *args->bars_pointer += 1u;
            cell += width;
        }
    }
}

const CarcerMovableEntry *cli_document_map_cell(const CliDocumentMapCfg *args)
{
    if ((args->map != NULL) && (*args->capacity >= args->bytes))
    {
        return args->map;
    }
    (void)g_platform_guard->movable_buf_release(args->map, args->owner);
    const unsigned long long room = args->bytes + (args->bytes / 2ULL);
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(room, args->owner);
    *args->capacity = (cell != NULL) ? room : 0ULL;
    return cell;
}

static const CarcerMovableEntry *map_alloc_locked(const CliDocumentMapCfg *args)
{
    CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one == NULL)
    {
        // a key with no text gives the view's cell back, as a refused take does
        (void)g_platform_guard->movable_buf_release(args->map, args->owner);
        *args->capacity = 0ULL;
        return NULL;
    }
    EMBED_CALL(cli_document_internal.holder_add, CliDocumentCtx, .one = one);
    one->refused =
        one->refused || (one->paged && !EMBED_CALL(cli_document_internal.paged_count, CliDocumentCtx, .one = one));
    const CliStoredLines *const lines = &one->lines;
    // the lines asked are among those the text counts, which an unsigned int counts
    const unsigned int from = (args->first < lines->lines) ? (unsigned int)args->first : lines->lines;
    const unsigned int to = (args->last < lines->lines) ? ((unsigned int)args->last + 1u) : lines->lines;
    EMBED_CALL(branch_lines_walk, DocumentBranchCtx, .one = one, .first = from, .end = to, .columns = 0ULL);
    // a bar for each run at max and one for a line with none, counted off the records
    unsigned long long max = 0ULL;
    for (unsigned int line = from; line < to; line += 1u)
    {
        unsigned int place = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) * sizeof(place),
            .dst = &place,
            .bytes = sizeof(place)});
        unsigned int word_10 = 0u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one->run,
                                .offset = (unsigned long long)place * sizeof(word_10),
                                .dst = &word_10,
                                .bytes = sizeof(word_10)});

        max += (place != CLI_DOC_NO_RUNS) ? word_10 : 1ULL;
    }
    const unsigned int count = to - from;
    // the map's lines for a view's frames go into the cell the view keeps, where it holds them
    const CarcerMovableEntry *const map =
        cli_document_map_cell(&(CliDocumentMapCfg){.owner = args->owner,
                                                   .map = args->map,
                                                   .capacity = args->capacity,
                                                   .bytes = CLI_DOCUMENT_MAP_BAR_AT(count, max)});
    if (map != NULL)
    {
        unsigned int bars = 0u;
        // each line's record read into one work cell of the temporary tier, which goes back as the map ends
        BranchWork work = {NULL, 0ULL};
        for (unsigned int at = 0u; at <= count; at += 1u)
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = map, .offset = CLI_DOCUMENT_MAP_LINE_AT(at), .src = &bars, .bytes = sizeof(bars)});
            if (at == count)
            {
                break;
            }
            const unsigned int line = from + at;
            unsigned int place = 0u;
            unsigned long long length = 0ULL;
            const unsigned int *const record =
                EMBED_CALL(branch_line_record, DocumentBranchCtx, .one_read = one, .line_number = line,
                           .place_out = &place, .length_out = &length, .work = &work);
            if (record != NULL)
            {
                EMBED_CALL(branch_map_line, DocumentBranchCtx, .map_cell = map, .map_count = count,
                           .bars_pointer = &bars, .tab = args->tab, .record = record);
            }
            else if ((place == CLI_DOC_NO_RUNS) && !one->paged && (length != 0ULL))
            {
                // the units of a line a map shows are far inside what an unsigned int represents
                const CliDocumentMapBar bar = {0u, (unsigned int)length, 0u};
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = map, .offset = CLI_DOCUMENT_MAP_BAR_AT(count, bars), .src = &bar, .bytes = sizeof(bar)});
                bars += 1u;
            }
        }
        g_platform_guard->persistent_buf_release(work.cell, g_cli_editor_owner);
        const CliDocumentMapHead head = {from, count, bars};
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = map, .offset = 0ULL, .src = &head, .bytes = sizeof(head)});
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
    call->pointer = map_alloc_locked((const CliDocumentMapCfg *)call->args);
}

const CarcerMovableEntry *cli_document_map_alloc(const CliDocumentMapCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, NULL};
    cli_document_run(map_alloc_owned, &call);
    // Explicit cast reads the address of the answer as the type that the section gave
    return (const CarcerMovableEntry *)call.pointer;
}

// the order of two words, by their hash: below 0, 0 or above 0
static int branch_word_order(const void *left, const void *right)
{
    const BranchWordPlace *const one = (const BranchWordPlace *)left;
    const BranchWordPlace *const other = (const BranchWordPlace *)right;
    return (one->hash > other->hash) - (one->hash < other->hash);
}

// 1 where the words `one` and `other` have the same bytes
static int branch_word_same(const CliDocumentWords *words, unsigned int one, unsigned int other)
{
    return (words->length[one] == words->length[other]) &&
           (memor.cmp(&(MemoriaCfg){.src = words->text + words->at[one],
                                    .other = words->text + words->at[other],
                                    .bytes = words->length[one]}) == 0);
}

// 1 where a word that stays, from `first` up to `later` in `order`, has the bytes of the word at `later`
static int branch_word_earlier(const CliDocumentWords *words, const BranchWordPlace *order, unsigned int first,
                               unsigned int later)
{
    for (unsigned int earlier = first; earlier < later; earlier += 1u)
    {
        if ((words->length[order[earlier].word] != 0u) &&
            branch_word_same(words, order[earlier].word, order[later].word))
        {
            return 1;
        }
    }
    return 0;
}

// Each word put once. The call orders the words by their hash, with a stable sort, so that the first of a hash comes
// first. A word that an earlier word of its hash repeats takes the length 0. Then the words close up over those, in
// the order that they came. `order` and `room` hold the count of places of the words
static void branch_words_once(CliDocumentWords *words, BranchWordPlace *order, BranchWordPlace *room)
{
    for (unsigned int at = 0u; at < words->count; at += 1u)
    {
        order[at] = (BranchWordPlace){EMBED_CALL(branch_state_hash, DocumentBranchCtx,
                                                 .text = words->text + words->at[at], .length = words->length[at]),
                                      at};
    }
    (void)memor.sort(&(MemoriaCfg){.dst = order,
                                   .scratch = room,
                                   .count = words->count,
                                   .bytes = sizeof(BranchWordPlace),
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
            if (branch_word_earlier(words, order, first, later))
            {
                words->length[order[later].word] = 0u;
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
                                .offset = (unsigned long long)(name) * sizeof(roles),
                                .dst = &roles,
                                .bytes = sizeof(roles)});
    }
    const unsigned int from = col[args->name];
    const unsigned int after = ((args->name + 1u) < runs) ? col[args->name + 1u] : record[1];
    const int typed = (args->cursor_line == args->line) && (from <= args->cursor_col) && (args->cursor_col <= after);
    return (((roles & CLI_ROLE_WORD) != 0u) && ((after - from) >= 2u) && !typed) ? (after - from) : 0u;
}

// the words of the lines of the text from `from` to before `to`, counted into `max_pointer`, with their units into
// `units_pointer`. The call leaves out the word typed at the cursor. A paged text gives none
EMBED_INLINE void branch_words_count(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = args->one_read;
    const CliStoredLines *const lines = &one->lines;
    // each line's record read into one work cell of the temporary tier, which goes back as the count ends
    BranchWork work = {NULL, 0ULL};
    for (unsigned int line = args->from; !one->paged && (line < args->to); line += 1u)
    {
        unsigned int place = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = lines->words,
            .offset = (((unsigned long long)CLI_DOC_WORD_RUNS * lines->lines) + line) * sizeof(place),
            .dst = &place,
            .bytes = sizeof(place)});
        const unsigned int *const record =
            (place != CLI_DOC_NO_RUNS)
                ? EMBED_CALL(branch_record_alloc, DocumentBranchCtx, .one_read = one, .place = place, .work = &work)
                : NULL;
        for (unsigned int run = 0u; (record != NULL) && (run < record[0]); run += 1u)
        {
            const unsigned int taken =
                EMBED_CALL(branch_word_units, DocumentBranchCtx, .one_read = one, .record = record, .name = run,
                           .line = line, .cursor_line = args->cursor_line, .cursor_col = args->cursor_col);
            *args->max_pointer += (taken != 0u) ? 1ULL : 0ULL;
            *args->units_pointer += taken;
        }
    }
    g_platform_guard->persistent_buf_release(work.cell, g_cli_editor_owner);
}

// the words of the lines of the text from `from` to before `to`, put in `words`. Each goes as the bytes of its units,
// three for each unit at the max. A word goes in as often as the lines give it. The call leaves out the word typed at
// the cursor
EMBED_INLINE void branch_words_fill(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = args->one_read;
    const CliStoredLines *const lines = &one->lines;
    CliDocumentWords *const words = args->words;
    unsigned long long used = 0ULL;
    // each line's record and units read into two work cells of the temporary tier, which go back as the fill ends
    BranchWork record_work = {NULL, 0ULL};
    BranchWork unit_work = {NULL, 0ULL};
    for (unsigned int line = args->from; !one->paged && (line < args->to); line += 1u)
    {
        unsigned int place = 0u;
        unsigned long long length = 0ULL;
        const unsigned int *const record =
            EMBED_CALL(branch_line_record, DocumentBranchCtx, .one_read = one, .line_number = line, .place_out = &place,
                       .length_out = &length, .work = &record_work);
        unsigned short *const unit = ((record != NULL) && (length != 0ULL))
                                         ? EMBED_CALL(branch_work_room, DocumentBranchCtx, .work = &unit_work,
                                                      .at_u64 = length * sizeof(unsigned short))
                                         : NULL;
        if (unit != NULL)
        {
            {
                unsigned long long line_start = 0ULL;
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = lines->starts,
                                                                             .offset = line * sizeof(line_start),
                                                                             .dst = &line_start,
                                                                             .bytes = sizeof(line_start)});
                (void)g_platform_guard->movable_buf_read(
                    &(CarcerMovableCfg){.cell = lines->units,
                                        .offset = line_start * sizeof(unsigned short),
                                        .dst = unit,
                                        .bytes = length * sizeof(unsigned short)});
            }
        }
        for (unsigned int run = 0u; (unit != NULL) && (run < record[0]); run += 1u)
        {
            const unsigned int taken =
                EMBED_CALL(branch_word_units, DocumentBranchCtx, .one_read = one, .record = record, .name = run,
                           .line = line, .cursor_line = args->cursor_line, .cursor_col = args->cursor_col);
            if (taken == 0u)
            {
                continue;
            }
            VerbaLinea written = {words->text + used, 3ULL * taken, 0ULL};
            EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &written,
                       .units = unit + record[CLI_DOC_RECORD_HEAD + run], .count = taken);
            words->at[words->count] = used;
            // a word's bytes are far inside what an unsigned int represents
            words->length[words->count] = (unsigned int)written.at;
            used += written.at;
            words->count += 1u;
        }
    }
    g_platform_guard->persistent_buf_release(unit_work.cell, g_cli_editor_owner);
    g_platform_guard->persistent_buf_release(record_work.cell, g_cli_editor_owner);
}

static CliDocumentWords *words_alloc_locked(const CliDocumentWordsCfg *args)
{
    CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if (one == NULL)
    {
        return NULL;
    }
    EMBED_CALL(cli_document_internal.holder_add, CliDocumentCtx, .one = one);
    const CliStoredLines *const lines = &one->lines;
    // the lines asked are among those the text counts, which an unsigned int counts
    const unsigned int from = (args->first < lines->lines) ? (unsigned int)args->first : lines->lines;
    const unsigned int to = (args->last < lines->lines) ? ((unsigned int)args->last + 1u) : lines->lines;
    // the words and their bytes at max, three a unit, counted off the records
    unsigned long long max = 0ULL;
    unsigned long long units = 0ULL;
    EMBED_CALL(branch_words_count, DocumentBranchCtx, .one_read = one, .from = from, .to = to,
               .cursor_line = args->cursor.line, .cursor_col = args->cursor.col, .max_pointer = &max,
               .units_pointer = &units);
    CliDocumentWords *const words = g_platform_guard->temporary_buf_alloc(
        sizeof(*words) + (max * (sizeof(unsigned long long) + sizeof(unsigned int))) + (3ULL * units) + 1ULL,
        g_cli_editor_owner);
    // the order of the words and the room its sort writes, the words' count of places each, one at the fewest
    const unsigned long long places = (max != 0ULL) ? max : 1ULL;
    BranchWordPlace *const order =
        (words != NULL)
            ? g_platform_guard->temporary_buf_alloc(2ULL * places * sizeof(BranchWordPlace), g_cli_editor_owner)
            : NULL;
    if (words != NULL)
    {
        words->count = 0u;
        words->at = (unsigned long long *)(void *)(words + 1);
        words->length = (unsigned int *)(void *)(words->at + max);
        words->text = (char *)(void *)(words->length + max);
    }
    if (order != NULL)
    {
        EMBED_CALL(branch_words_fill, DocumentBranchCtx, .one_read = one, .from = from, .to = to, .words = words,
                   .cursor_line = args->cursor.line, .cursor_col = args->cursor.col);
        branch_words_once(words, order, order + places);
    }
    EMBED_CALL(cli_document_internal.holder_end, CliDocumentCtx, .one = one);
    g_platform_guard->persistent_buf_release(order, g_cli_editor_owner);
    return words;
}

void cli_document_words_each(const CliDocumentWordsCfg *args)
{
    CliDocumentWords *const words = words_alloc_locked(args);
    // the words go to the caller: the list is this call's own
    for (unsigned int at = 0u; (words != NULL) && (at < words->count); at += 1u)
    {
        EMBED_CALL(args->each, CliEachTextLengthCfg, .context = args->context, .text = words->text + words->at[at],
                   .length = words->length[at]);
    }
    g_platform_guard->persistent_buf_release(words, g_cli_editor_owner);
}

void cli_document_walk(void)
{
    EMBED_CALL(branch_walk, DocumentBranchCtx, .walker = &g_document_walkers[CLI_DOC_WALKERS], .own = 0);
}

static unsigned int walkers_locked(void)
{
    unsigned int walking = 0u;
    for (unsigned int at = 0u; at < CLI_DOC_WALKERS; at += 1u)
    {
        walking += g_document_walkers[at].walking ? 1u : 0u;
    }
    return walking;
}

// walkers, as a job of the store
static void walkers_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    call->answer = walkers_locked();
}

unsigned int cli_document_walkers(void)
{
    CliDocumentCall call = {NULL, 0LL, 0ULL, NULL};
    cli_document_run(walkers_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (unsigned int)call.answer;
}

// A text read whole copied out of its cells as a job of the store, in three reads. Its lines' starts and lengths go
// into one cell of the temporary tier, then all its units. The count of lines goes into `size_pointer`. Returns the
// cell, or NULL where the key holds no text read whole or the cells cannot meet it
static void *text_units_locked(const CliDocumentKeyCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if ((one == NULL) || one->paged)
    {
        return NULL;
    }
    const CliStoredLines *const lines = &one->lines;
    const unsigned long long places = (unsigned long long)lines->lines * sizeof(unsigned long long);
    const unsigned long long units = ((lines->units != NULL) ? lines->used : 0ULL) * sizeof(unsigned short);
    char *const copy = g_platform_guard->temporary_buf_alloc((2ULL * places) + units + 1ULL, args->owner);
    if (copy == NULL)
    {
        return NULL;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = lines->starts, .dst = copy, .bytes = places});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = lines->lengths, .dst = copy + places, .bytes = places});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = lines->units, .dst = copy + (2ULL * places), .bytes = units});
    if (lines->units == NULL)
    {
        // a text whose cells hold no units writes each line empty
        memor.set(&(MemoriaCfg){.dst = copy + places, .val = 0, .bytes = places});
    }
    *args->size_pointer = lines->lines;
    return copy;
}

// The text the copy `copy_read` of text_units_locked holds, written as UTF-8 into a cell of the temporary tier. Its
// `count_u64` lines have a newline between each two and a NUL after the last. The caller gives the cell back. Its
// bytes go into `length_out`. Returns the cell, or NULL where the cells cannot meet it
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
    char *const reserved = g_platform_guard->temporary_buf_alloc(capacity, g_cli_editor_owner);
    if (reserved == NULL)
    {
        return NULL;
    }
    VerbaLinea text = {reserved, capacity, 0ULL};
    for (unsigned long long line = 0ULL; line < lines; line += 1ULL)
    {
        EMBED_CALL(branch_units_utf8, DocumentBranchCtx, .units = unit + start[line], .count_u64 = length[line],
                   .out = &text);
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
    call->pointer = text_units_locked((const CliDocumentKeyCfg *)call->args);
}

int cli_document_text_each(const CliDocumentKeyCfg *args)
{
    unsigned long long size = 0ULL;
    unsigned long long lines = 0ULL;
    // a job of the store makes the copy of the cells alone; the text comes from the copy on the thread of this call
    const CliDocumentKeyCfg copied = {.key = args->key, .size_pointer = &lines, .owner = g_cli_editor_owner};
    CliDocumentCall call = {&copied, 0LL, 0ULL, NULL};
    cli_document_run(text_units_owned, &call);
    // Explicit cast drops the qualifier of the copy, which this call gives back
    void *const copy = (void *)(uintptr_t)call.pointer;
    char *const text = (copy != NULL) ? EMBED_CALL(text_from_units, DocumentBranchCtx, .copy_read = copy,
                                                   .count_u64 = lines, .length_out = &size)
                                      : NULL;
    g_platform_guard->persistent_buf_release(copy, g_cli_editor_owner);
    // the text goes to the caller: the cell is this call's own
    if (text != NULL)
    {
        EMBED_CALL(args->each, CliEachTextLengthCfg, .context = args->context, .text = text, .length = size);
    }
    g_platform_guard->persistent_buf_release(text, g_cli_editor_owner);
    return text != NULL;
}

static int file_put_locked(const CliDocumentOutCfg *args)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    if ((one == NULL) || one->paged)
    {
        mmgr_line_put(args->err_msg, "no text read whole is stored under ");
        mmgr_line_put(args->err_msg, args->key);
        return 0;
    }
    const CliStoredLines *const lines = &one->lines;
    const char *const ending = lines->crlf ? "\r\n" : "\n";
    // each line's units read into one work cell of the temporary tier, which goes back as the put ends
    BranchWork work = {NULL, 0ULL};
    for (unsigned int line = 0u; line < lines->lines; line += 1u)
    {
        mmgr_line_put(args->out, (line != 0u) ? ending : "");
        EMBED_CALL(branch_line_append, DocumentBranchCtx, .lines = lines, .line = line, .out = args->out,
                   .work = &work);
    }
    g_platform_guard->persistent_buf_release(work.cell, g_cli_editor_owner);
    return mmgr_line_ok(args->out);
}

// file put, as a job of the store
static void file_put_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = file_put_locked((const CliDocumentOutCfg *)call->args);
}

int cli_document_file_put(const CliDocumentOutCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, NULL};
    cli_document_run(file_put_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (int)call.answer;
}

// the lines asked of a stored text, `first_u64` to `last_u64` cut to the text, into `first_pointer` and `end_pointer`,
// the last of them. The own state of the colorer that the walk enters the first in goes into `entered`, with the scope
// after its mark left out. The call writes the lines into `out`, with a newline between each two. For a paged text, it
// writes its key into `text_out`, CLI_NAME_MAX_LEN bytes. Then a reader reads its lines through the pages outside the
// jobs of the store
EMBED_INLINE void branch_lines_stored(const DocumentBranchCtx *args)
{
    const CliStoredText *const one = args->one_read;
    const CliStoredLines *const lines = &one->lines;
    // the lines asked are below the text's last, which an unsigned int counts
    const unsigned int to = (args->last_u64 < lines->lines) ? (unsigned int)args->last_u64 : (lines->lines - 1u);
    const unsigned int from = (args->first_u64 <= to) ? (unsigned int)args->first_u64 : to;
    *args->first_pointer = from;
    *args->end_pointer = to;
    unsigned int word_7 = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = lines->words,
                            .offset = (((unsigned long long)CLI_DOC_WORD_BEGUN * lines->lines) + from) * sizeof(word_7),
                            .dst = &word_7,
                            .bytes = sizeof(word_7)});

    const unsigned int begun = (lines->lines != 0u) ? word_7 : CLI_DOC_UNCOLORED;
    // the state that the walk enters the first line in, read from the cell of the states
    char state[CLI_DOC_STATE];
    const unsigned long long state_length =
        (begun != CLI_DOC_UNCOLORED)
            ? EMBED_CALL(branch_state_text, DocumentBranchCtx, .one_read = one, .at = begun, .text_out = state)
            : 0ULL;
    const char *const begun_in = (state_length != 0ULL) ? state : "root";
    const char *const mark =
        cellul.chr(&(CatenaFinitaCfg){.src = begun_in, .cap = CLI_POOL_BYTES, .byte = CLI_DOC_SCOPE_MARK});
    mmgr_line_put_n(args->entered, begun_in,
                    (mark != NULL) ? (unsigned long long)(mark - begun_in)
                                   : cellul.len(&(CatenaFinitaCfg){.src = begun_in, .cap = CLI_POOL_BYTES}));
    if (one->paged && (lines->lines != 0u))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = one->key, .bytes = CLI_NAME_MAX_LEN});
    }
    for (unsigned int at = from; !one->paged && (lines->lines != 0u) && (at <= to); at += 1u)
    {
        EMBED_CALL(branch_line_append, DocumentBranchCtx, .lines = lines, .line = at, .out = args->out);
        mmgr_line_put(args->out, (at < to) ? "\n" : "");
    }
}

// the lines `from` to `to` of the paged text under the key `text` read through its pages and written into `out`, a
// newline between each two
EMBED_INLINE void branch_lines_paged(const DocumentBranchCtx *args)
{
    const unsigned long long required = (unsigned long long)(args->to + 1u - args->from);
    const char **const starts =
        g_platform_guard->temporary_buf_alloc(required * sizeof(const char *), g_cli_editor_owner);
    unsigned long long count = 0ULL;
    char *const reserved = (starts != NULL) ? EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = args->text,
                                                         .from = args->from, .to = args->to + 1u, .line = starts,
                                                         .count = &count, .owner = g_cli_editor_owner)
                                            : NULL;
    for (unsigned long long at = 0ULL; (reserved != NULL) && (at < count); at += 1ULL)
    {
        mmgr_line_put(args->out, starts[at]);
        mmgr_line_put(args->out, ((args->from + at) < args->to) ? "\n" : "");
    }
    g_platform_guard->persistent_buf_release(reserved, g_cli_editor_owner);
    g_platform_guard->persistent_buf_release(starts, g_cli_editor_owner);
}

// the lines from `first` to `last` of the text under `key`, put after `text`, with the state that the walk enters the
// first in written into `state`. The return is 1, or 0 where no text is under `key`
static int lines_put_locked(const CliDocumentKeyCfg *args, VerbaLinea *text)
{
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    VerbaLinea entered = {args->state, args->capacity, 0ULL};
    // a paged text's lines, read through the pages outside the jobs of the store: its key, and the lines asked
    char paged[CLI_NAME_MAX_LEN];
    paged[0] = '\0';
    unsigned int from = 0u;
    unsigned int to = 0u;
    if (one != NULL)
    {
        EMBED_CALL(branch_lines_stored, DocumentBranchCtx, .one_read = one, .first_u64 = args->first,
                   .last_u64 = args->last, .first_pointer = &from, .end_pointer = &to, .entered = &entered,
                   .text_out = paged, .out = text);
    }
    if (paged[0] != '\0')
    {
        EMBED_CALL(branch_lines_paged, DocumentBranchCtx, .text = paged, .from = from, .to = to, .out = text);
    }
    if ((mmgr_line_finish(&entered) == 0ULL) && (args->capacity != 0ULL))
    {
        args->state[0] = '\0';
    }
    return one != NULL;
}

// the lines of the call put into its line, as a job of the store
static void lines_read_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    const CliDocumentKeyCfg *const args = (const CliDocumentKeyCfg *)call->args;
    call->answer = lines_put_locked(args, args->out);
}

int cli_document_lines_read(const CliDocumentKeyCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, NULL};
    cli_document_run(lines_read_owned, &call);
    return (call.answer != 0LL) && mmgr_line_ok(args->out);
}

static char *lines_alloc_locked(const CliDocumentKeyCfg *args)
{
    unsigned long long *size = args->size_pointer;
    PlatformText written;
    // The owner's place is its line of the owner table, which the platform's text names it by. Explicit cast takes
    // the line's count, which is below the table's bound
    platform_text_begun(&written, CLI_DOC_COLORS_CAPACITY, (unsigned int)(args->owner - mmgr_owner_table),
                        PLATFORM_TIER_TEMPORARY);
    const int made = written.cell != NULL;
    VerbaLinea *const text = &written.line;
    const int found = made && lines_put_locked(args, text);
    const int reserved = made && found && mmgr_line_ok(text);
    if (made && !reserved)
    {
        platform_text_ended(&written);
    }
    // the call passes the cell of the lines to the caller, who gives it back
    *size = reserved ? platform_text_size(&written) : 0ULL;
    return reserved ? written.cell : NULL;
}

// the lines of the call copied into a cell for the caller, as a job of the store
static void lines_alloc_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->pointer = lines_alloc_locked((const CliDocumentKeyCfg *)call->args);
}

int cli_document_lines_each(const CliDocumentKeyCfg *args)
{
    unsigned long long size = 0ULL;
    const CliDocumentKeyCfg alloc = {.key = args->key,
                                     .first = args->first,
                                     .last = args->last,
                                     .size_pointer = &size,
                                     .state = args->state,
                                     .capacity = args->capacity,
                                     .owner = g_cli_editor_owner};
    CliDocumentCall call = {&alloc, 0LL, 0ULL, NULL};
    cli_document_run(lines_alloc_owned, &call);
    // Explicit cast drops the qualifier of the lines, which this call gives back
    char *const text = (char *)(uintptr_t)call.pointer;
    // the lines go to the caller: the cell is this call's own
    if (text != NULL)
    {
        EMBED_CALL(args->each, CliEachTextLengthCfg, .context = args->context, .text = text, .length = size);
    }
    g_platform_guard->persistent_buf_release(text, g_cli_editor_owner);
    return text != NULL;
}

static int bounds_locked(const CliDocumentKeyLowCfg *args)
{
    unsigned long long *low = args->low;
    unsigned long long *high = args->high;
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    unsigned int from = 0u;
    unsigned int to = 0u;
    if (one != NULL)
    {
        EMBED_CALL(branch_bounds, DocumentBranchCtx, .one_read = one, .low_pointer = &from, .high_pointer = &to);
    }
    *low = from;
    *high = to;
    return one != NULL;
}

// bounds, as a job of the store
static void bounds_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    CliDocumentCall *const call = (CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    call->answer = bounds_locked((const CliDocumentKeyLowCfg *)call->args);
}

int cli_document_bounds(const CliDocumentKeyLowCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, NULL};
    cli_document_run(bounds_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (int)call.answer;
}
