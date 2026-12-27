// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch.c: the walk of a stored text that the tree colors as a branch. The walk applies its grammar a line at
// a time. It passes on the runs of each line that it colors. It saves with the line the state that the walk colored it
// from, and the state that it ends in.
//
// The walk works out from a line, the first of the view, the nearest lines first, below before above at each
// distance. A run of lines below enters in the state that the line above it ends in. A run above starts from root, as
// far above as it reaches. The walk colors the lines after a run again until one enters in the same state as before.
//
// Once it colored every line, the walk colors again a line that enters in a state that the line above does not end
// in. It does so until each line enters in the state that the line above ends in, root for the first. Only the lines
// colored go on.
//
// The walk goes over a paged text in the same way, once the view mirrors some of its lines. It reads the lines through
// the pages, as far as their index read. It colors every line, and only the runs of the lines that the view mirrors go
// on.
//
// As the walk colors each line, it saves with it the regions that the roles of its grammar open and close on it. Once
// it colored every line of a text, and its regions moved since, its folds go on. A fold is a region from the line that
// it opens on to the last line that the fold hides. For a paged text, they are those that meet the lines that the view
// mirrors.
//
// Each step of the walk runs as a job of the store. It claims each batch of lines, and copies out its lines and the
// state that the first enters in. Then it colors the copies in an own work of the coloring, inside the same job. It
// puts what the coloring found in where the text did not move in that time.
//
// Thus the walk, the views and the reads color at once, each on its own thread. No call that reads a text waits on
// them. The walk runs on as many threads as the machine has processors to spare, each on one text at a time. Every
// coloring passes its colors on in the order that they went in
//
// This file holds the states, the lines and the runs of the walk. It colors the lines, and it reads what the walk
// colored
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_branch_calls.h"
#include "document_branch_colors.h"
#include "document_branch_lines.h"
#include "document_branch_puts.h"
#include "document_branch_scopes.h"
#include "document_branch_states.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

#define CLI_DOC_STEP_BYTES 16384ULL

// the max walkers. Then where the colors go, and whether walkers walk them out. Then how many can walk at once: the
// processors of the machine but one, and one at the fewest. Then the walkers, and past them the walk that a caller
// takes on its own thread. The colors go in the order that they went in
#define CLI_DOC_WALKERS 8u

static int branch_step(const DocumentBranchCtx *args);

// The state that more than one of the document_branch files reads. The file that defines each one describes it
static DocColored s_document_colored;

static int s_document_threaded;

static unsigned int s_document_walkers_max;

static CliBranchWalker s_document_walkers[CLI_DOC_WALKERS + 1u];

// The reads of what the walk colored. That is the folds, the runs and the roles of
// a line, the map, the words and the lines of a text. Also the walk's start and its threads.

// One step of a walk given to the store as a job: the walker, and whether it walks on its own thread. Then whether
// the walk ended, whether the step passed runs on, and whom the step tells
typedef struct
{
    CliBranchWalker *walker;
    int own;
    int ended;
    int transferred;
    DocColored colored;
} BranchWalkStep;

// one step of the walk, as a job of the store, with the coloring of each bundle inside it
static void branch_walk_step_owned(void *context)
{
    // Explicit cast reads the context as the step that the walker gave
    BranchWalkStep *const walk = (BranchWalkStep *)context;
    {
        CliStoredText *one = cli_document_texts();
        while ((one != EMBED_NULL) && (one->walked || one->resting))
        {
            one = one->next;
        }
        if (one == EMBED_NULL)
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
        if (!stepped && EMBED_CALL(document_branch_folds_ready, DocumentBranchCtx, .one_read = one))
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
        walk->colored = s_document_colored;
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
        BranchWalkStep walk = {args->walker, args->own, 0, 0, EMBED_NULL};
        cli_document_run(branch_walk_step_owned, &walk);
        if (!walk.ended && walk.transferred && (walk.colored != EMBED_NULL))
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
        walking += s_document_walkers[at].walking ? 1u : 0u;
        free_at = (!s_document_walkers[at].walking && (free_at == CLI_DOC_WALKERS)) ? at : free_at;
    }
    unsigned int walked = 0u;
    unsigned int waiting = 0u;
    for (const CliStoredText *text = cli_document_texts(); text != EMBED_NULL; text = text->next)
    {
        walked += text->walked ? 1u : 0u;
        waiting += (!text->walked && !text->resting) ? 1u : 0u;
    }
    // a walker started where more texts wait than the walkers between steps take up, and fewer walk than may
    const unsigned int between = (walking > walked) ? (walking - walked) : 0u;
    if (s_document_threaded && (free_at != CLI_DOC_WALKERS) && (walking < s_document_walkers_max) &&
        (waiting > between))
    {
        CliBranchWalker *const walker = &s_document_walkers[free_at];
        walker->thread = (Thread){branch_walk_run, walker, PLATFORM_PRIORITY_WORK};
        walker->walking = EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &walker->thread);
    }
}

void cli_document_colored_wake(void)
{
    const DocColored colored = s_document_colored;
    if (colored != EMBED_NULL)
    {
        colored();
    }
}

static void colors_to_locked(const DocumentColoredCfg *args)
{
    const unsigned int reserve = platform_processors() - 1u;
    s_document_colored = args->colored;
    s_document_threaded = args->threaded;
    if (reserve == 0u)
    {
        s_document_walkers_max = 1u;
    }
    else if (reserve < CLI_DOC_WALKERS)
    {
        s_document_walkers_max = reserve;
    }
    else
    {
        s_document_walkers_max = CLI_DOC_WALKERS;
    }
}

// colors to, as a job of the store
static void colors_to_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    const CliDocumentCall *const call = (const CliDocumentCall *)context;
    // Explicit cast reads the parameters of the call as the type that the entry took
    colors_to_locked((const DocumentColoredCfg *)call->args);
}

void document_colors_to(const DocumentColoredCfg *args)
{
    CliDocumentCall call = {args, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(colors_to_owned, &call);
}

void document_walk(void)
{
    EMBED_CALL(branch_walk, DocumentBranchCtx, .walker = &s_document_walkers[CLI_DOC_WALKERS], .own = 0);
}

static unsigned int walkers_locked(void)
{
    unsigned int walking = 0u;
    for (unsigned int at = 0u; at < CLI_DOC_WALKERS; at += 1u)
    {
        walking += s_document_walkers[at].walking ? 1u : 0u;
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

unsigned int document_walkers(void)
{
    CliDocumentCall call = {EMBED_NULL, 0LL, 0ULL, EMBED_NULL};
    cli_document_run(walkers_owned, &call);
    // Explicit cast narrows the answer to the type that the section gave, which it holds
    return (unsigned int)call.answer;
}

// The coloring of a batch of lines. It reads the scopes and the regions that the
// grammar's roles name, and finds the state that each line ends in. Then it takes the step of the walk.

// whether the walk writes a telemetry line a step to the error stream, which the window turns on
static int s_telemetry;

void document_telemetry_on(void)
{
    s_telemetry = 1;
}

void document_telemetry_off(void)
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
static int branch_step(const DocumentBranchCtx *args)
{
    CliStoredText *one = args->one;
    one->refused =
        one->refused || (one->paged && !EMBED_CALL(cli_document_internal.paged_count, CliDocumentCtx, .one = one));
    unsigned int low = 0u;
    unsigned int high = 0u;
    EMBED_CALL(document_branch_bounds, DocumentBranchCtx, .one_read = one, .low_pointer = &low, .high_pointer = &high);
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
        if (((origin + distance) < high) && EMBED_CALL(document_branch_uncolored, DocumentBranchCtx, .one_read = one,
                                                       .line = origin + distance, .yielding = 1))
        {
            at = origin + distance;
        }
        else if ((distance < (origin - low)) &&
                 EMBED_CALL(document_branch_uncolored, DocumentBranchCtx, .one_read = one,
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
        EMBED_CALL(document_branch_run_get, DocumentBranchCtx, .one_read = one, .at = at, .down = down, .low = low,
                   .high = high, .yielding = 1, .first_pointer = &first, .end_pointer = &end);
    }
    if (at == CLI_DOC_NONE)
    {
        first =
            EMBED_CALL(document_branch_entered_astray, DocumentBranchCtx, .one_read = one, .low = low, .high = high);
        end = first + 1u;
    }
    if (first == CLI_DOC_NONE)
    {
        return 0;
    }
    CliBranchRange range =
        EMBED_CALL(document_branch_range_begin, DocumentBranchCtx, .one_read = one, .any_pointer = args->transferred,
                   .columns = one->columns, .bytes = CLI_DOC_STEP_BYTES, .high = high);
    EMBED_CALL(document_branch_range_color, DocumentBranchCtx, .one = one, .first = first, .end = end, .onward = 1,
               .range = &range);
    if (s_telemetry)
    {
        EMBED_CALL(document_branch_telemetry, DocumentBranchCtx, .one_read = one, .low = first, .high = end,
                   .line = origin);
    }
    return 1;
}
