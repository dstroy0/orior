// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_checkers.c: the checkers that the reader named, by their ids. As the reader names them, the call checks again
// with them each file that the editor has open. It also checks the tree where its check is on. A checker that the
// reader no longer names takes its findings with it.
//
// The call checks one file with each checker named for its language, on a thread of the servers'. It uses the text as
// the editor has it, where the checker reads its input. Where `disk` says that the disk has it, it uses the text as the
// disk stores it. A later run of the same checker over the same file takes the place of an earlier one that still goes
// on.
//
// Last, the call runs over the tree each checker that reads a tree whole.
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/machine/settings.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/text/text.h"
#include "../toolchains/checkers.h"
#include "../../../../includes/servers/servers_internal.h"

// the max runs counted
#define CLI_SERVERS_RUNS_MAX 16384u

// A checker's run: the checker, its tree, the file, its key and its run. Also where its reports go, whether the text
// follows, and its size
typedef struct
{
    char id[CLI_NAME_MAX_LEN];
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN];
    unsigned long long run;
    CliServersSink sink;
    int has_text;
    unsigned long long size;
} CliServersCheckerJob;

// the runs of each checker on each file, counted by the key of the two, read and written in jobs of the runs ring
static CliKeyed s_runs = {"checker runs", {NULL}, 0u, CLI_SERVERS_RUNS_MAX};
static CliJobRing s_runs_jobs = CLI_JOB_RING_INIT(s_runs_jobs);

// `run` with `context` run as one job of the runs ring
static void checkers_runs_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_runs_jobs, run, context);
}

typedef struct
{
    const char *key;
    const char *id;
    char *joined;
    unsigned long long capacity;
    const char *path;
    char *into;
} ServersCheckersCtx;
// the key that counts a run: the file's key and the checker's id
EMBED_INLINE void checkers_run_key(const ServersCheckersCtx *args)
{
    VerbaLinea line = {args->joined, args->capacity, 0ULL};
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, '\n');
    mmgr_line_put(&line, args->id);
    (void)mmgr_line_finish(&line);
}

static unsigned long long cli_servers_run_count_run(const CliServersKeyCtx *args)
{
    char joined[CLI_PATH_MAX_LEN + CLI_NAME_MAX_LEN + 2u];
    EMBED_CALL(checkers_run_key, ServersCheckersCtx, .key = args->key, .id = args->id, .joined = joined,
               .capacity = sizeof(joined));
    const unsigned int stored =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_runs, .key = joined);
    unsigned long long run = 0ULL;
    if (stored != CLI_KEYED_NONE)
    {
        CliKeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_runs.page[stored / CLI_KEYED_PAGE],
                                .offset = (embed_word)(stored % CLI_KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
        if (one.text_size == sizeof(run))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = one.cell, .offset = (embed_word)one.text_at, .dst = &run, .bytes = sizeof(run)});
        }
    }
    run += 1ULL;
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_runs, .key = joined,
                     .adjacent_value = "", .text = (const char *)&run, .size_value = sizeof(run));
    return run;
}

// One call of cli_servers_run_count as a job of the checker_runs: its arguments, and its result as the job ends
typedef struct
{
    const CliServersKeyCtx *args;
    unsigned long long result;
} CliCheckerRunsJobServersRunCount;

// the job of cli_servers_run_count, run by the thread that holds the claim of the checker_runs
static void cli_servers_run_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCheckerRunsJobServersRunCount *const call = (CliCheckerRunsJobServersRunCount *)context;
    call->result = cli_servers_run_count_run(call->args);
}

unsigned long long cli_servers_run_count(const CliServersKeyCtx *args)
{
    CliCheckerRunsJobServersRunCount call = {args, 0};
    checkers_runs_run(cli_servers_run_count_job, &call);
    return call.result;
}

static int cli_servers_run_last_run(const CliServersKeyCtx *args)
{
    char joined[CLI_PATH_MAX_LEN + CLI_NAME_MAX_LEN + 2u];
    EMBED_CALL(checkers_run_key, ServersCheckersCtx, .key = args->key, .id = args->id, .joined = joined,
               .capacity = sizeof(joined));
    const unsigned int stored =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_runs, .key = joined);
    unsigned long long last = 0ULL;
    if (stored != CLI_KEYED_NONE)
    {
        CliKeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_runs.page[stored / CLI_KEYED_PAGE],
                                .offset = (embed_word)(stored % CLI_KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
        if (one.text_size == sizeof(last))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = one.cell, .offset = (embed_word)one.text_at, .dst = &last, .bytes = sizeof(last)});
        }
    }
    return last == args->run_u64;
}

// One call of cli_servers_run_last as a job of the checker_runs: its arguments, and its result as the job ends
typedef struct
{
    const CliServersKeyCtx *args;
    int result;
} CliCheckerRunsJobServersRunLast;

// the job of cli_servers_run_last, run by the thread that holds the claim of the checker_runs
static void cli_servers_run_last_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCheckerRunsJobServersRunLast *const call = (CliCheckerRunsJobServersRunLast *)context;
    call->result = cli_servers_run_last_run(call->args);
}

int cli_servers_run_last(const CliServersKeyCtx *args)
{
    CliCheckerRunsJobServersRunLast call = {args, 0};
    checkers_runs_run(cli_servers_run_last_job, &call);
    return call.result;
}

// one file checked by one checker, its findings written on a line grown to them and stored where
// its run is still the last
static void checkers_file_job(const CliServersJobCfg *args)
{
    unsigned long long size = args->size;
    const CliServersCheckerJob *const one = args->job;
    if (size < sizeof(*one) + (one->has_text ? one->size : 0ULL))
    {
        return;
    }
    PlatformText found;
    platform_text_begun(&found, CLI_SERVERS_ANSWER, platform_place_g_cli_servers_owner, PLATFORM_TIER_TEMPORARY);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const char *const text = one->has_text ? (const char *)args->job + sizeof(*one) : NULL;
    const int checked =
        EMBED_CALL(cli_checkers_out.check_file, CliCheckersOutCfg, .id = one->id, .root = one->root, .path = one->path,
                   .text = text, .length = one->size, .out = &found.line, .err_msg = &err_msg);
    if (checked && mmgr_line_ok(&found.line) &&
        EMBED_CALL(cli_servers_key_internal.run_last, CliServersKeyCtx, .key = one->key, .id = one->id,
                   .run_u64 = one->run))
    {
        EMBED_CALL(cli_servers_size_internal.findings_store, CliServersSizeCtx, .id = one->id, .found = found.cell,
                   .size = platform_text_size(&found), .always = 0, .sink = &one->sink);
    }
    platform_text_ended(&found);
}

// the tree checked whole by one checker, its findings written on a line grown to them and stored
static void checkers_tree_job(const CliServersJobCfg *args)
{
    unsigned long long size = args->size;
    const CliServersCheckerJob *const one = args->job;
    if (size < sizeof(*one))
    {
        return;
    }
    PlatformText found;
    platform_text_begun(&found, CLI_SERVERS_FINDINGS, platform_place_g_cli_servers_owner, PLATFORM_TIER_TEMPORARY);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const int checked = EMBED_CALL(cli_checkers_out.check_tree, CliCheckersOutCfg, .id = one->id, .root = one->root,
                                   .out = &found.line, .err_msg = &err_msg);
    if (checked && mmgr_line_ok(&found.line))
    {
        EMBED_CALL(cli_servers_size_internal.findings_store, CliServersSizeCtx, .id = one->id, .found = found.cell,
                   .size = platform_text_size(&found), .always = 0, .sink = &one->sink);
    }
    platform_text_ended(&found);
}

// a path copied into a buffer with room for CLI_PATH_MAX_LEN
EMBED_INLINE void checkers_path_copy(const ServersCheckersCtx *args)
{
    VerbaLinea line = {args->into, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->path);
    (void)mmgr_line_finish(&line);
}

// the reader's setting that names the checkers: a list of names, or one text of names that commas or white space
// part. Each is a checker's toolchain id or its name in any case. Then the bytes that part two names
#define CLI_SERVERS_CHECKERS_KEY "checkers"
#define CLI_SERVERS_CHECKERS_PARTS ", \t\n\v\f\r"

// What a read of the checkers' setting reads, a cell of the temporary tier of the read. That is the reader's chain, an
// empty chain for a tree, and their layers. Then the checkers named, each by its toolchain's id, and how many
typedef struct
{
    CliChain reader;
    CliChain none;
    CliLayers layers;
    char id[CLI_SERVERS_CHECKERS][CLI_NAME_MAX_LEN];
    unsigned int count;
} CliServersCheckersRead;

// the checker that `length` bytes of `name` name put once among those read, where one is
static void checkers_named_put(CliServersCheckersRead *read, const char *name, unsigned long long length)
{
    char named[CLI_NAME_MAX_LEN];
    char id[CLI_NAME_MAX_LEN];
    if ((length == 0ULL) || (length >= sizeof(named)) || (read->count == CLI_SERVERS_CHECKERS))
    {
        return;
    }
    // a name below CLI_NAME_MAX_LEN bytes, as checked above
    memor.cpy(&(MemoriaCfg){.dst = named, .src = name, .bytes = (embed_word)length});
    named[length] = '\0';
    if (!EMBED_CALL(cli_checkers_name.by_name, CliCheckersNameCfg, .name = named, .id_out = id))
    {
        return;
    }
    for (unsigned int at = 0u; at < read->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = read->id[at], .other = id, .cap = CLI_NAME_MAX_LEN}))
        {
            return;
        }
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = read->id[read->count], .src = id, .cap = CLI_NAME_MAX_LEN});
    read->count += 1u;
}

// each name of `size` bytes of `names`, which commas or white space part, put among those read
static void checkers_names_put(CliServersCheckersRead *read, const char *names, unsigned long long size)
{
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long start =
            EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = names, .at = at, .size = size,
                       .set = CLI_SERVERS_CHECKERS_PARTS);
        const unsigned long long stop =
            EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = names, .at = start,
                       .size = size, .set = CLI_SERVERS_CHECKERS_PARTS);
        checkers_named_put(read, names + start, stop - start);
        // A name starts past a part at `at`, or at `at` and takes its byte. Thus `stop` always passes `at`
        at = (stop > at) ? stop : size; // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    }
}

// the names of the reader's own settings.json put among those read: each string of a list, or a string's names
static void checkers_own_put(CliServersCheckersRead *read)
{
    const CliJson *const json = &read->reader.json;
    const unsigned int value =
        (read->reader.files != 0u)
            ? EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                         .object = read->reader.values[read->reader.files - 1u], .name = CLI_SERVERS_CHECKERS_KEY)
            : CLI_JSON_NONE;
    const int list = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                .node = value, .type = CFG_JSON_ARRAY);
    unsigned int item = list ? json->node[value].first : value;
    while (item != CLI_JSON_NONE)
    {
        unsigned long long length = 0ULL;
        const char *const named = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                             .json_read = json, .node = item, .length_pointer = &length);
        if (named != NULL)
        {
            checkers_names_put(read, named, length);
        }
        item = list ? json->node[item].next : CLI_JSON_NONE;
    }
}

// the checkers named stored in the servers' table, as a job of the table
static void checkers_named_job(void *context)
{
    // Explicit cast reads the context as the read
    const CliServersCheckersRead *const read = (const CliServersCheckersRead *)context;
    memor.cpy(&(MemoriaCfg){.dst = g_cli_servers.checker, .src = read->id, .bytes = sizeof(read->id)});
    g_cli_servers.checkers = read->count;
}

void cli_servers_checkers_named(void)
{
    CliServersCheckersRead *const read = g_platform_guard->temporary_buf_alloc(sizeof(*read), g_cli_servers_owner);
    if (read == NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = read, .val = 0, .bytes = sizeof(*read)});
    EMBED_CALL(cli_settings_path_table.reader, CliSettingsPathCfg, .chain = &read->reader);
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &read->none.json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    EMBED_CALL(cli_settings_root.layers, CliSettingsRootCfg, .reader = &read->reader, .tree = &read->none, .root = "",
               .layers = &read->layers);
    // the setting over the reader's own, else their own settings.json's, else under it
    const char *const over = EMBED_CALL(cli_settings_key.layer, CliSettingsKeyCfg, .layers_read = &read->layers,
                                        .key = CLI_SERVERS_CHECKERS_KEY, .over = 1);
    if (over != NULL)
    {
        checkers_names_put(read, over, cellul.len(&(CatenaFinitaCfg){.src = over, .cap = CLI_POOL_BYTES}));
    }
    else
    {
        checkers_own_put(read);
    }
    const char *const under = ((over == NULL) && (read->count == 0u))
                                  ? EMBED_CALL(cli_settings_key.layer, CliSettingsKeyCfg, .layers_read = &read->layers,
                                               .key = CLI_SERVERS_CHECKERS_KEY, .over = 0)
                                  : NULL;
    if (under != NULL)
    {
        checkers_names_put(read, under, cellul.len(&(CatenaFinitaCfg){.src = under, .cap = CLI_POOL_BYTES}));
    }
    cli_servers_table_run(checkers_named_job, read);
    platform_text_ended(&read->layers.grown);
    g_platform_guard->buf_release(read->reader.json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), read->reader.json.node));
    g_platform_guard->buf_release(read, g_cli_servers_owner);
}

// The checkers named, copied out of the servers' table: each id, and how many
typedef struct
{
    char id[CLI_SERVERS_CHECKERS][CLI_NAME_MAX_LEN];
    unsigned int count;
} CliServersCheckersCopy;

// the checkers named copied out, as a job of the servers' table
static void checkers_copied_job(void *context)
{
    // Explicit cast reads the context as the copy
    CliServersCheckersCopy *const copy = (CliServersCheckersCopy *)context;
    memor.cpy(&(MemoriaCfg){.dst = copy->id, .src = g_cli_servers.checker, .bytes = sizeof(copy->id)});
    copy->count = g_cli_servers.checkers;
}

void cli_servers_run_checkers(const CliServersPathSizeRootSinkCtx *args)
{
    const char *path = args->path;
    unsigned long long size = args->size;
    const CliServersSink *sink = args->sink;
    CliServersCheckersCopy named;
    cli_servers_table_run(checkers_copied_job, &named);
    const char (*const id_read)[CLI_NAME_MAX_LEN] = named.id;
    const unsigned int ids = named.count;
    char language[CLI_NAME_MAX_LEN];
    const int known = (ids != 0u) && EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg,
                                                .path = path, .id_out = language);
    if (!known)
    {
        return;
    }
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = path, .key_out = key);
    for (unsigned int at = 0u; at < ids; at += 1u)
    {
        if (!EMBED_CALL(cli_checkers.checks, CliCheckersCfg, .id = id_read[at], .language = language))
        {
            continue;
        }
        const int input = EMBED_CALL(cli_checkers.reads_input, CliCheckersCfg, .id = id_read[at]);
        if (!args->disk && !input)
        {
            continue;
        }
        // the job made in a cell of this call's own, with the text after it where the checker has it. Then the call
        // copies it into the cell that the servers' thread takes it from
        const int has_text = (args->text != NULL) && (size <= CLI_SERVERS_LARGEST);
        const unsigned long long text_size = has_text ? size : 0ULL;
        char *const job =
            g_platform_guard->temporary_buf_alloc(sizeof(CliServersCheckerJob) + text_size, g_cli_servers_owner);
        if (job == NULL)
        {
            continue;
        }
        CliServersCheckerJob *const one = (CliServersCheckerJob *)(void *)job;
        memor.set(&(MemoriaCfg){.dst = one, .val = 0, .bytes = sizeof(*one)});
        memor.cpy(&(MemoriaCfg){.dst = one->id, .src = id_read[at], .bytes = sizeof(one->id)});
        EMBED_CALL(checkers_path_copy, ServersCheckersCtx, .path = args->root, .into = one->root);
        EMBED_CALL(checkers_path_copy, ServersCheckersCtx, .path = path, .into = one->path);
        memor.cpy(&(MemoriaCfg){.dst = one->key, .src = key, .bytes = sizeof(key)});
        one->run = EMBED_CALL(cli_servers_key_internal.run_count, CliServersKeyCtx, .key = key, .id = id_read[at]);
        one->sink = *sink;
        one->has_text = has_text;
        one->size = text_size;
        if (has_text)
        {
            // a size under CLI_SERVERS_LARGEST fits a embed_word
            memor.cpy(&(MemoriaCfg){.dst = job + sizeof(*one), .src = args->text, .bytes = (embed_word)text_size});
        }
        (void)EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = checkers_file_job, .job = job,
                         .size = sizeof(*one) + text_size);
        g_platform_guard->buf_release(job, g_cli_servers_owner);
    }
}

void cli_servers_check_tree_with_checkers(const CliServersFilesCtx *args)
{
    const CliServersSink *sink = args->sink;
    CliServersCheckersCopy named;
    cli_servers_table_run(checkers_copied_job, &named);
    const char (*const id_read)[CLI_NAME_MAX_LEN] = named.id;
    const unsigned int ids = named.count;
    for (unsigned int at = 0u; at < ids; at += 1u)
    {
        if (!EMBED_CALL(cli_checkers.reads_tree, CliCheckersCfg, .id = id_read[at]))
        {
            continue;
        }
        CliServersCheckerJob one;
        memor.set(&(MemoriaCfg){.dst = &one, .val = 0, .bytes = sizeof(one)});
        memor.cpy(&(MemoriaCfg){.dst = one.id, .src = id_read[at], .bytes = sizeof(one.id)});
        EMBED_CALL(checkers_path_copy, ServersCheckersCtx, .path = args->root, .into = one.root);
        one.sink = *sink;
        (void)EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = checkers_tree_job, .job = &one,
                         .size = sizeof(one));
    }
}
