// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_slices.c: a server that gets the tree's slices verifies the text, and does nothing else. It gets slices and
// publishes their problems, and no request reaches it. It runs only while something asks it. Each slice that it gets is
// an ask. A file that the tree's check slices waits on it until the check lets the file go.
//
// A watcher lets it go once nothing waits on it, no slice owes its diagnostics, and the tree's check does not run. It
// must also be quiet for as long as its asks of the last minute earn it. That is CLI_SERVERS_QUIET_MIN, and
// CLI_SERVERS_QUIET_EACH more for each ask, CLI_SERVERS_QUIET_MAX at max. The watcher ends it with no file closed. Thus
// what it published stays.
//
// The next slice of a file that it got starts it again. The file opens with its stored slice and the editor's text. The
// store keeps the language that each sliced file opened as by its key.
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/servers/servers_internal.h"

// how often the watcher looks, in milliseconds, and the max sliced files whose language the store keeps
#define CLI_SERVERS_SAVE_LOOK 500ULL
#define CLI_SERVERS_SAVE_FILES 256u

// the languages that the sliced files opened as, by their keys
static CliKeyed s_languages = {"sliced languages", {NULL}, 0u, CLI_SERVERS_SAVE_FILES};
// the jobs that read and write the languages of the sliced files, one at a time, on a claim and job ring of their own
static CliJobRing s_languages_jobs = CLI_JOB_RING_INIT(s_languages_jobs);

// `run` with `context` run as one job of the languages ring
static void languages_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_languages_jobs, run, context);
}
// the watcher, and whether it started, which jobs of the servers' table alone read and write
static CliThread s_watcher;
static int s_watching;

typedef struct
{
    const CliLsp *server;
    const CliServerRunning *one;
    unsigned long long now;
    int waits;
    const char *path;
    char *language;
} ServersSaveCtx;
// the running place of `server` given the tree's slices, CLI_SERVERS_MAX where none is. The call runs in a job of the
// servers' table
EMBED_INLINE unsigned int save_position(const ServersSaveCtx *args)
{
    for (unsigned int at = 0u; at < CLI_SERVERS_MAX; at += 1u)
    {
        const CliServerRunning *const one = &g_cli_servers.running[at];
        if (one->used && (one->lsp == args->server) && one->spec.slices)
        {
            return at;
        }
    }
    return CLI_SERVERS_MAX;
}

// how many asks of the running place `one` came within the last minute, `now` the time
EMBED_INLINE unsigned int save_requests_recent(const ServersSaveCtx *args)
{
    const unsigned int saved = (args->one->pending_requests < CLI_SERVERS_REQUESTS)
                                   ? (unsigned int)args->one->pending_requests
                                   : CLI_SERVERS_REQUESTS;
    unsigned int recent = 0u;
    for (unsigned int at = 0u; at < saved; at += 1u)
    {
        recent += ((args->now - args->one->requested[at]) <= CLI_SERVERS_REQUESTS_WITHIN) ? 1u : 0u;
    }
    return recent;
}

// the quiet after which the watcher lets the running place `one` go, `now` the time
EMBED_INLINE unsigned long long save_quiet(const ServersSaveCtx *args)
{
    const unsigned long long earned =
        CLI_SERVERS_QUIET_MIN + ((unsigned long long)save_requests_recent(args) * CLI_SERVERS_QUIET_EACH);
    return (earned < CLI_SERVERS_QUIET_MAX) ? earned : CLI_SERVERS_QUIET_MAX;
}

// The servers that the watcher lets go: each server, and their count
typedef struct
{
    CliLsp *going[CLI_SERVERS_MAX];
    unsigned int goes;
} SaveGoing;

// each server of the slices that nothing waits on and that was quiet long enough taken out of its place. The call
// runs as a job of the servers' table
static void save_going_job(void *context)
{
    // Explicit cast reads the context as the servers that go
    SaveGoing *const going = (SaveGoing *)context;
    const unsigned long long now = cli_clock_milliseconds();
    for (unsigned int at = 0u; at < CLI_SERVERS_MAX; at += 1u)
    {
        CliServerRunning *const one = &g_cli_servers.running[at];
        if (one->used && one->spec.slices && (one->waits == 0u) &&
            ((now - one->quiet_from) >= EMBED_CALL(save_quiet, ServersSaveCtx, .one = one, .now = now)))
        {
            one->used = 0;
            going->going[going->goes] = one->lsp;
            going->goes += 1u;
        }
    }
}

// The watcher: every CLI_SERVERS_SAVE_LOOK, it looks at the servers that get the tree's slices. It lets each go once
// nothing waits on it and it was quiet for long enough. No caller waits for the watcher, and a look works in cells of
// the pool. Thus each look holds a pass of the pool, and the watcher holds none while it pauses. Where the pool refuses
// the pass, the process ends, and the watcher ends with it
static void save_watch(void *context)
{
    (void)context;
    PlatformPoolPass pass;
    for (;;)
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx,
                   .milliseconds = (unsigned int)CLI_SERVERS_SAVE_LOOK);
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        // a slice that owes its diagnostics, or a check of the tree that runs, keeps every one
        if (!cli_servers_slices_pending() && !cli_servers_checking())
        {
            // the quiet servers taken out of their places in a job, and each stopped after it
            SaveGoing going = {{NULL}, 0u};
            cli_servers_table_run(save_going_job, &going);
            for (unsigned int at = 0u; at < going.goes; at += 1u)
            {
                EMBED_CALL(cli_servers_path_lsp_internal.stop_later, CliServersPathLspCtx, .lsp = going.going[at]);
            }
        }
        platform_pool_pass_left(&pass);
    }
}

// the watcher started, once. The call runs in a job of the servers' table, which no two threads hold at once
static void save_watcher_start(void)
{
    if (!s_watching)
    {
        s_watcher = (CliThread){save_watch, NULL};
        s_watching = EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_watcher);
    }
}

// an ask of `server` counted: its time put in its ring and its quiet begun again, and the waits on it moved by `waits`
EMBED_INLINE void save_request_run(const ServersSaveCtx *args)
{
    int waits = args->waits;
    const unsigned int at = save_position(args);
    if (at < CLI_SERVERS_MAX)
    {
        CliServerRunning *const one = &g_cli_servers.running[at];
        const unsigned long long now = cli_clock_milliseconds();
        if (waits >= 0)
        {
            one->requested[one->pending_requests % CLI_SERVERS_REQUESTS] = now;
            one->pending_requests += 1ULL;
        }
        if (waits > 0)
        {
            one->waits = one->waits + 1u;
        }
        else if ((waits < 0) && (one->waits > 0u))
        {
            one->waits = one->waits - 1u;
        }
        else
        {
            one->waits = one->waits;
        }
        one->quiet_from = now;
    }
    if (at < CLI_SERVERS_MAX)
    {
        save_watcher_start();
    }
}

// One call of save_request as a job of the servers_table: its arguments, and its result as the job ends
typedef struct
{
    const ServersSaveCtx *args;
} CliServersTableJobSaveRequest;

// the job of save_request, run by the thread that holds the claim of the servers_table
static void save_request_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliServersTableJobSaveRequest *const call = (const CliServersTableJobSaveRequest *)context;
    save_request_run(call->args);
}

EMBED_INLINE void save_request(const ServersSaveCtx *args)
{
    CliServersTableJobSaveRequest call = {args};
    cli_servers_table_run(save_request_job, &call);
}

void cli_servers_request_begin(const CliServersCtx *args)
{
    EMBED_CALL(save_request, ServersSaveCtx, .server = args->server_read, .waits = 1);
}

void cli_servers_request_end(const CliServersCtx *args)
{
    EMBED_CALL(save_request, ServersSaveCtx, .server = args->server_read, .waits = -1);
}

void cli_servers_request_note(const CliServersCtx *args)
{
    EMBED_CALL(save_request, ServersSaveCtx, .server = args->server_read, .waits = 0);
}

static void cli_servers_language_note_run(const CliServersPathLanguageCtx *args)
{
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_languages, .key = key,
                     .adjacent_value = args->language, .text = "", .size_value = 0ULL);
}

// One call of cli_servers_language_note as a job of the languages: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathLanguageCtx *args;
} CliLanguagesJobServersLanguageNote;

// the job of cli_servers_language_note, run by the thread that holds the claim of the languages
static void cli_servers_language_note_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliLanguagesJobServersLanguageNote *const call = (const CliLanguagesJobServersLanguageNote *)context;
    cli_servers_language_note_run(call->args);
}

void cli_servers_language_note(const CliServersPathLanguageCtx *args)
{
    CliLanguagesJobServersLanguageNote call = {args};
    languages_run(cli_servers_language_note_job, &call);
}

static void cli_servers_language_forgotten_run(const CliServersPathLspCtx *args)
{
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_languages, .key = key);
}

// One call of cli_servers_language_forgotten as a job of the languages: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathLspCtx *args;
} CliLanguagesJobServersLanguageForgotten;

// the job of cli_servers_language_forgotten, run by the thread that holds the claim of the languages
static void cli_servers_language_forgotten_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliLanguagesJobServersLanguageForgotten *const call =
        (const CliLanguagesJobServersLanguageForgotten *)context;
    cli_servers_language_forgotten_run(call->args);
}

void cli_servers_language_forgotten(const CliServersPathLspCtx *args)
{
    CliLanguagesJobServersLanguageForgotten call = {args};
    languages_run(cli_servers_language_forgotten_job, &call);
}

// the language that the sliced file at `path` opened as, into `language`, sized for CLI_NAME_MAX_LEN. 1, or 0 where the
// store has none
EMBED_INLINE int save_language_get_run(const ServersSaveCtx *args)
{
    const char *path = args->path;
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = path, .key_out = key);
    const unsigned int place =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_languages, .key = key);
    const int found = place != CLI_KEYED_NONE;
    // the language's name is beside the key, a name's length at max
    char named[CLI_NAME_MAX_LEN] = "";
    if (found)
    {
        CliKeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_languages.page[place / CLI_KEYED_PAGE],
                                .offset = (embed_word)(place % CLI_KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
        const unsigned long long bytes =
            (one.adjacent_size < sizeof(named)) ? one.adjacent_size : (sizeof(named) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = one.cell, .offset = one.key_size + 1u, .dst = named, .bytes = (embed_word)bytes});
        named[bytes] = '\0';
    }
    VerbaLinea line = {args->language, CLI_NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&line, named);
    const int integer = mmgr_line_finish(&line) != 0ULL;
    return found && integer;
}

// One call of save_language_get as a job of the languages: its arguments, and its result as the job ends
typedef struct
{
    const ServersSaveCtx *args;
    int result;
} CliLanguagesJobSaveLanguageGet;

// the job of save_language_get, run by the thread that holds the claim of the languages
static void save_language_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliLanguagesJobSaveLanguageGet *const call = (CliLanguagesJobSaveLanguageGet *)context;
    call->result = save_language_get_run(call->args);
}

EMBED_INLINE int save_language_get(const ServersSaveCtx *args)
{
    CliLanguagesJobSaveLanguageGet call = {args, 0};
    languages_run(save_language_get_job, &call);
    return call.result;
}

CliLsp *cli_servers_owner_start(const CliServersPathLspCtx *args)
{
    const char *path = args->path;
    CliLsp *const running = EMBED_CALL(cli_servers_path_lsp_internal.owner_get, CliServersPathLspCtx, .path = path);
    if ((running != NULL) || !EMBED_CALL(cli_servers_path_lsp_internal.slice, CliServersPathLspCtx, .path = path))
    {
        return running;
    }
    char language[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(save_language_get, ServersSaveCtx, .path = path, .language = language))
    {
        return NULL;
    }
    // two asks of the file at once start it and open it once
    CliLsp *server = EMBED_CALL(cli_servers_path_lsp_internal.owner_get, CliServersPathLspCtx, .path = path);
    if (server == NULL)
    {
        CliServersTree tree;
        cli_servers_tree_read(&tree);
        const char *const root = tree.root;
        const int has_sink = tree.has_sink;
        const CliServersSink sink = tree.sink;
        CliServerSpec *const spec =
            has_sink ? g_platform_guard->temporary_buf_alloc(sizeof(CliServerSpec), g_cli_servers_owner) : NULL;
        char why[1024];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        server = (spec != NULL) ? EMBED_CALL(cli_servers_language_internal.server, CliServersLanguageCtx, .root = root,
                                             .language = language, .sink = &sink, .spec = spec, .err_msg = &err_msg)
                                : NULL;
        unsigned long long size = 0ULL;
        char *const text = (server != NULL) ? EMBED_CALL(cli_servers_path_size_type_internal.text_alloc,
                                                         CliServersPathSizeTypeCtx, .path = path, .size_pointer = &size)
                                            : NULL;
        char id[CLI_NAME_MAX_LEN];
        if (text != NULL)
        {
            EMBED_CALL(cli_servers_path_language_internal.id_get, CliServersPathLanguageCtx, .spec_read = spec,
                       .path = path, .language = language, .id_out = id);
        }
        // a server that could not get the file gives no answer about it
        if ((server != NULL) &&
            ((text == NULL) ||
             !EMBED_CALL(cli_servers_path_size_root_internal.slice_send, CliServersPathSizeRootCtx, .server = server,
                         .root = root, .path = path, .id = id, .text = text, .size = size, .err_msg = &err_msg)))
        {
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
            server = NULL;
        }
        g_platform_guard->buf_release(text, g_cli_servers_owner);
        g_platform_guard->buf_release(spec, g_cli_servers_owner);
    }
    return server;
}

CliLsp *cli_servers_owner_answering(const CliServersPathLspCtx *args)
{
    if (cli_servers_path_lsp_internal.slice(args))
    {
        return NULL;
    }
    CliLsp *const server = cli_servers_path_lsp_internal.owner_get(args);
    if ((server != NULL) && EMBED_CALL(cli_servers_internal.slicing, CliServersCtx, .server_read = server))
    {
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
        return NULL;
    }
    return server;
}
