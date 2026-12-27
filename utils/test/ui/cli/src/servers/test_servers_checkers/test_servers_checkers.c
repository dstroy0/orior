// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_checkers.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_start.c
//
// The checkers are stand-ins: `ruff` checks Python and reads the editor's text, `mypy` checks Python from the disk,
// and `treechk` checks a tree whole. The reader's settings, a file's language and key, and the findings stored are
// stand-ins too. A job runs at once on the case's thread. The counts of the runs and the servers' table are real
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/servers/servers_internal.h"
#include "includes/program/machine/settings.h"
#include "includes/program/plugins/plugins.h"
#include "ui/cli/src/toolchains/checkers.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// each call that the parts took and each finding stored, after a `|`
static char s_said[4096];

static void said(const char *word, const char *text)
{
    VerbaLinea line = {s_said, EMBED_SIZEOF(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, word);
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

// a checker's id by its name, in any case: `ruff`, `mypy`, `treechk`, and any name that starts with `c`
static int by_name_given(const CliCheckersNameCfg *args)
{
    static const char *const s_known[3] = {"ruff", "mypy", "treechk"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_known[at], .cap = 64u, .ci = EMBED_TRUE}))
        {
            memor.cpy(
                &(MemoriaCfg){.dst = args->id_out, .src = s_known[at], .bytes = CLI_UNITY_LENGTH(s_known[at]) + 1u});
            return 1;
        }
    }
    if (args->name[0] == 'c')
    {
        memor.cpy(&(MemoriaCfg){.dst = args->id_out, .src = args->name, .bytes = CLI_UNITY_LENGTH(args->name) + 1u});
        return 1;
    }
    return 0;
}

static int is(const char *id, const char *name)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = id, .other = name, .cap = NAME_MAX_LEN});
}

static int checks_given(const CliCheckersCfg *args)
{
    return (is(args->id, "ruff") || is(args->id, "mypy")) && is(args->language, "python");
}

static int reads_input_given(const CliCheckersCfg *args)
{
    return is(args->id, "ruff");
}

static int reads_tree_given(const CliCheckersCfg *args)
{
    return is(args->id, "treechk");
}

// whether a check succeeds, and whether its findings pass their room
static int s_check_works;
static int s_check_big;

static void findings_written(const char *id, VerbaLinea *out)
{
    if (s_check_big)
    {
        static char s_piece[1u << 20u];
        memor.set(&(MemoriaCfg){.dst = s_piece, .val = 'b', .bytes = EMBED_SIZEOF(s_piece) - 1u});
        s_piece[EMBED_SIZEOF(s_piece) - 1u] = '\0';
        for (unsigned int at = 0u; (at < 40u) && mmgr_line_ok(out); at += 1u)
        {
            mmgr_line_put(out, s_piece);
        }
        return;
    }
    mmgr_line_put(out, "[\"");
    mmgr_line_put(out, id);
    mmgr_line_put(out, "\"]");
}

static int check_file_given(const CliCheckersOutCfg *args)
{
    said("file:", args->id);
    said("text:", (args->text != EMBED_NULL) ? args->text : "(disk)");
    findings_written(args->id, args->out);
    return s_check_works;
}

static int check_tree_given(const CliCheckersOutCfg *args)
{
    said("tree:", args->root);
    findings_written(args->id, args->out);
    return s_check_works;
}

static int language_for_given(const PluginsLanguagesPathCfg *args)
{
    const unsigned long long size = CLI_UNITY_LENGTH(args->path);
    if ((size < 3u) || !is(args->path + size - 3u, ".py"))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->id_out, .src = "python", .bytes = 7u});
    return 1;
}

static void key_get_given(const ServersPathKeyCtx *args)
{
    memor.cpy(&(MemoriaCfg){.dst = args->key_out, .src = args->path, .bytes = CLI_UNITY_LENGTH(args->path) + 1ULL});
}

static int later_given(const ServersRunCtx *args)
{
    args->run(&(ServersJobCfg){.job = args->job, .size = args->size});
    return 1;
}

static void findings_store_given(const ServersSizeCtx *args)
{
    TEST_ASSERT_EQUAL_INT(0, args->always);
    TEST_ASSERT_EQUAL_STRING("sinktree", args->sink->tree);
    char found[256];
    VerbaLinea line = {found, EMBED_SIZEOF(found), 0ULL};
    mmgr_line_put_n(&line, args->found, args->size);
    (void)mmgr_line_finish(&line);
    said("stored:", found);
}

// The reader's settings: their own settings.json as JSON, none where EMBED_NULL, and the setting over it and under it
static const char *s_reader_json;
static const char *s_over;
static const char *s_under;

static void reader_given(const SettingsPathCfg *args)
{
    args->chain->files = 0u;
    if (s_reader_json == EMBED_NULL)
    {
        return;
    }
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    args->chain->values[0] =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &args->chain->json,
                   .text = s_reader_json, .size = CLI_UNITY_LENGTH(s_reader_json), .nodes_more = 0u, .text_more = 0ULL,
                   .err_msg = &err_msg, .owner = g_servers_owner);
    args->chain->files = 1u;
}

static void layers_given(const SettingsRootCfg *args)
{
    (void)args;
}

static const char *layer_given(const SettingsKeyCfg *args)
{
    TEST_ASSERT_EQUAL_STRING("checkers", args->key);
    return args->over ? s_over : s_under;
}

// the pool's temporary cells, the one at count `s_cell_refused` refused, none where it is 0
static unsigned int s_cell_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_cell_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CliCheckersNameNs s_test_name = {.by_name = by_name_given};
static const CliCheckersNs s_test_checkers = {
    .reads_tree = reads_tree_given, .reads_input = reads_input_given, .checks = checks_given};
static const CliCheckersOutNs s_test_out = {.check_file = check_file_given, .check_tree = check_tree_given};
static const PluginsLanguagesPathNs s_test_language = {.language_for = language_for_given};
static const ServersPathKeyNs s_test_key_get = {.key_get = key_get_given};
static const ServersRunNs s_test_run = {.later = later_given};
static const SettingsPathNs s_test_reader = {.reader = reader_given};
static const SettingsRootNs s_test_layers = {.layers = layers_given};
static const SettingsKeyNs s_test_layer = {.layer = layer_given};

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static void(servers_findings_store)(const ServersSizeCtx *args);

#define cli_checkers_name s_test_name
#define cli_checkers s_test_checkers
#define cli_checkers_out s_test_out
#define plugins_languages_path s_test_language
#define servers_path_key_internal s_test_key_get
#define servers_run_internal s_test_run
#define settings_path_table s_test_reader
#define settings_root s_test_layers
#define settings_key s_test_layer
#define g_platform_guard s_test_guard
#define servers_findings_store(args_) servers_findings_store_source(args_)
#include "ui/cli/src/servers/servers_changed.c"
#include "ui/cli/src/servers/servers_checkers.c"
#include "ui/cli/src/servers/servers_launch.c"
#include "ui/cli/src/servers/servers_messages.c"
#include "ui/cli/src/servers/servers_owners.c"
#include "ui/cli/src/servers/servers_paths.c"
#include "ui/cli/src/servers/servers_plugin_list.c"
#include "ui/cli/src/servers/servers_quiet.c"
#include "ui/cli/src/servers/servers_start.c"
#undef servers_findings_store
#undef cli_checkers_name
#undef cli_checkers
#undef cli_checkers_out
#undef plugins_languages_path
#undef servers_path_key_internal
#undef servers_run_internal
#undef settings_path_table
#undef settings_root
#undef settings_key
#undef g_platform_guard

static void servers_findings_store(const ServersSizeCtx *args)
{
    findings_store_given(args);
}

// ---- the fixture ----

static ServersSink s_sink;

// the checkers named in the servers' table, joined by `|`
static const char *named(void)
{
    static char s_named[SERVERS_CHECKERS * NAME_MAX_LEN];
    VerbaLinea line = {s_named, EMBED_SIZEOF(s_named), 0ULL};
    for (unsigned int at = 0u; at < s_servers.checkers; at += 1u)
    {
        mmgr_line_ch(&line, '|');
        mmgr_line_put(&line, s_servers.checker[at]);
    }
    (void)mmgr_line_finish(&line);
    return s_named;
}

// the checkers `first` and `second` named, EMBED_NULL for none
static void checkers_set(const char *first, const char *second)
{
    s_servers.checkers = 0u;
    const char *const ids[2] = {first, second};
    for (unsigned int at = 0u; (at < 2u) && (ids[at] != EMBED_NULL); at += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_servers.checker[at], .src = ids[at], .bytes = CLI_UNITY_LENGTH(ids[at]) + 1u});
        s_servers.checkers += 1u;
    }
}

// the file at `path` run past the checkers, its text `text` or none, and whether the disk has it as the text is
static void run_on(const char *path, const char *text, unsigned long long size, int disk)
{
    servers_run_checkers(&(ServersPathSizeRootSinkCtx){
        .path = path, .size = size, .root = "/tree", .sink = &s_sink, .text = text, .disk = disk});
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_sink, .val = 0, .bytes = EMBED_SIZEOF(s_sink)});
    memor.cpy(&(MemoriaCfg){.dst = s_sink.tree, .src = "sinktree", .bytes = 9u});
    s_said[0] = '\0';
    s_check_works = 1;
    s_check_big = 0;
    s_reader_json = EMBED_NULL;
    s_over = EMBED_NULL;
    s_under = EMBED_NULL;
    s_servers.checkers = 0u;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_cell_refused = 0u;
    s_taken = 0u;
}

void tearDown(void)
{
}

// ---- servers_checkers_named ----

void test_the_setting_over_the_reader_s_own_names_the_checkers_once_each(void)
{
    s_over = "ruff, mypy\tRuff  ,,unknown, ";
    s_reader_json = "{\"checkers\":[\"treechk\"]}";
    servers_checkers_named();
    TEST_ASSERT_EQUAL_STRING("|ruff|mypy", named());
}

void test_the_reader_s_own_settings_name_the_checkers_as_a_list_or_a_text(void)
{
    s_reader_json = "{\"checkers\":[\"mypy\",1,\"ruff treechk\"]}";
    servers_checkers_named();
    TEST_ASSERT_EQUAL_STRING("|mypy|ruff|treechk", named());
    s_reader_json = "{\"checkers\":\"ruff\"}";
    servers_checkers_named();
    TEST_ASSERT_EQUAL_STRING("|ruff", named());
}

void test_the_setting_under_names_the_checkers_where_neither_over_nor_the_reader_s_own_names_any(void)
{
    s_under = "treechk";
    servers_checkers_named();
    TEST_ASSERT_EQUAL_STRING("|treechk", named());
    s_reader_json = "{\"other\":1}";
    s_under = "mypy";
    servers_checkers_named();
    TEST_ASSERT_EQUAL_STRING("|mypy", named());
    s_under = EMBED_NULL;
    servers_checkers_named();
    TEST_ASSERT_EQUAL_STRING("", named());
}

void test_names_past_their_room_or_the_count_of_checkers_are_left_out(void)
{
    static char s_names[(SERVERS_CHECKERS + 4u) * 8u + NAME_MAX_LEN + 8u];
    VerbaLinea line = {s_names, EMBED_SIZEOF(s_names), 0ULL};
    for (unsigned int at = 0u; at < NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'c');
    }
    for (unsigned int at = 0u; at < (SERVERS_CHECKERS + 2u); at += 1u)
    {
        mmgr_line_put(&line, " c");
        mmgr_line_decimal(&line, at, 1u);
    }
    (void)mmgr_line_finish(&line);
    s_over = s_names;
    servers_checkers_named();
    TEST_ASSERT_EQUAL_UINT(SERVERS_CHECKERS, s_servers.checkers);
    TEST_ASSERT_EQUAL_STRING("c0", s_servers.checker[0]);
}

void test_a_read_whose_cell_the_pool_refuses_names_nothing_new(void)
{
    checkers_set("ruff", EMBED_NULL);
    s_over = "mypy";
    s_cell_refused = 1u;
    servers_checkers_named();
    TEST_ASSERT_EQUAL_STRING("|ruff", named());
}

// ---- servers_run_count and servers_run_last ----

void test_each_run_of_a_checker_on_a_file_counts_and_only_the_last_is_the_last(void)
{
    const unsigned long long first = servers_run_count(&(ServersKeyCtx){.key = "/count.py", .id = "ruff"});
    const unsigned long long second = servers_run_count(&(ServersKeyCtx){.key = "/count.py", .id = "ruff"});
    TEST_ASSERT_EQUAL_UINT64(first + 1ULL, second);
    TEST_ASSERT_TRUE(servers_run_last(&(ServersKeyCtx){.key = "/count.py", .id = "ruff", .run_u64 = second}));
    TEST_ASSERT_FALSE(servers_run_last(&(ServersKeyCtx){.key = "/count.py", .id = "ruff", .run_u64 = first}));
    // another checker counts its own runs, and a file never run has its last at 0
    TEST_ASSERT_EQUAL_UINT64(1ULL, servers_run_count(&(ServersKeyCtx){.key = "/count.py", .id = "mypy"}));
    TEST_ASSERT_TRUE(servers_run_last(&(ServersKeyCtx){.key = "/never.py", .id = "ruff", .run_u64 = 0ULL}));
}

void test_a_count_stored_at_another_size_starts_over(void)
{
    char joined[PATH_MAX_LEN + NAME_MAX_LEN + 2u];
    EMBED_CALL(servers_checkers_run_key, ServersCheckersCtx, .key = "/odd.py", .id = "ruff", .joined = joined,
               .capacity = EMBED_SIZEOF(joined));
    (void)EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = &s_runs, .key = joined,
                     .adjacent_value = "", .text = "abc", .size_value = 3ULL);
    TEST_ASSERT_FALSE(servers_run_last(&(ServersKeyCtx){.key = "/odd.py", .id = "ruff", .run_u64 = 5ULL}));
    TEST_ASSERT_EQUAL_UINT64(1ULL, servers_run_count(&(ServersKeyCtx){.key = "/odd.py", .id = "ruff"}));
}

// ---- servers_run_checkers and checkers_file_job ----

void test_a_file_is_checked_by_each_checker_of_its_language_with_its_text_where_it_reads_it(void)
{
    checkers_set("ruff", "mypy");
    run_on("/tree/a.py", "x = 1", 5ULL, 0);
    TEST_ASSERT_EQUAL_STRING("|file:ruff|text:x = 1|stored:[\"ruff\"]", s_said);
    s_said[0] = '\0';
    run_on("/tree/a.py", "x = 1", 5ULL, 1);
    TEST_ASSERT_EQUAL_STRING("|file:ruff|text:x = 1|stored:[\"ruff\"]|file:mypy|text:x = 1|stored:[\"mypy\"]", s_said);
}

void test_a_file_with_no_text_or_too_large_is_checked_as_the_disk_has_it(void)
{
    checkers_set("ruff", EMBED_NULL);
    run_on("/tree/a.py", EMBED_NULL, 0ULL, 1);
    TEST_ASSERT_EQUAL_STRING("|file:ruff|text:(disk)|stored:[\"ruff\"]", s_said);
    s_said[0] = '\0';
    run_on("/tree/a.py", "x", SERVERS_LARGEST + 1ULL, 1);
    TEST_ASSERT_EQUAL_STRING("|file:ruff|text:(disk)|stored:[\"ruff\"]", s_said);
}

void test_no_checker_or_no_language_or_a_checker_of_another_language_checks_nothing(void)
{
    run_on("/tree/a.py", "x", 1ULL, 1);
    checkers_set("ruff", "treechk");
    run_on("/tree/a.txt", "x", 1ULL, 1);
    TEST_ASSERT_EQUAL_STRING("", s_said);
    run_on("/tree/a.py", "x", 1ULL, 1);
    TEST_ASSERT_EQUAL_STRING("|file:ruff|text:x|stored:[\"ruff\"]", s_said);
}

void test_a_check_that_fails_or_whose_findings_pass_their_room_stores_nothing(void)
{
    checkers_set("ruff", EMBED_NULL);
    s_check_works = 0;
    run_on("/tree/a.py", "x", 1ULL, 1);
    TEST_ASSERT_EQUAL_STRING("|file:ruff|text:x", s_said);
    s_said[0] = '\0';
    s_check_works = 1;
    s_check_big = 1;
    run_on("/tree/a.py", "x", 1ULL, 1);
    TEST_ASSERT_EQUAL_STRING("|file:ruff|text:x", s_said);
}

void test_a_run_that_a_later_one_took_the_place_of_stores_nothing(void)
{
    static CliServersCheckerJob s_job;
    memor.set(&(MemoriaCfg){.dst = &s_job, .val = 0, .bytes = EMBED_SIZEOF(s_job)});
    memor.cpy(&(MemoriaCfg){.dst = s_job.id, .src = "ruff", .bytes = 5u});
    memor.cpy(&(MemoriaCfg){.dst = s_job.key, .src = "/tree/old.py", .bytes = 13u});
    s_job.sink = s_sink;
    s_job.run = servers_run_count(&(ServersKeyCtx){.key = "/tree/old.py", .id = "ruff"});
    (void)servers_run_count(&(ServersKeyCtx){.key = "/tree/old.py", .id = "ruff"});
    checkers_file_job(&(ServersJobCfg){.job = &s_job, .size = EMBED_SIZEOF(s_job)});
    TEST_ASSERT_EQUAL_STRING("|file:ruff|text:(disk)", s_said);
    // a job shorter than the text it holds does nothing
    s_said[0] = '\0';
    s_job.has_text = 1;
    s_job.size = 8ULL;
    checkers_file_job(&(ServersJobCfg){.job = &s_job, .size = EMBED_SIZEOF(s_job)});
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

void test_a_check_whose_job_cell_the_pool_refuses_goes_on_to_the_next_checker(void)
{
    checkers_set("ruff", "mypy");
    s_cell_refused = 1u;
    run_on("/tree/a.py", "x", 1ULL, 1);
    TEST_ASSERT_EQUAL_STRING("|file:mypy|text:x|stored:[\"mypy\"]", s_said);
}

// ---- servers_check_tree_with_checkers and checkers_tree_job ----

void test_a_tree_is_checked_whole_by_each_checker_that_reads_a_tree(void)
{
    checkers_set("ruff", "treechk");
    servers_check_tree_with_checkers(&(ServersServersFilesCtx){.root = "/tree", .sink = &s_sink});
    TEST_ASSERT_EQUAL_STRING("|tree:/tree|stored:[\"treechk\"]", s_said);
}

void test_a_tree_check_that_fails_or_passes_its_room_or_a_short_job_stores_nothing(void)
{
    checkers_set("treechk", EMBED_NULL);
    s_check_works = 0;
    servers_check_tree_with_checkers(&(ServersServersFilesCtx){.root = "/tree", .sink = &s_sink});
    TEST_ASSERT_EQUAL_STRING("|tree:/tree", s_said);
    s_said[0] = '\0';
    s_check_works = 1;
    s_check_big = 1;
    servers_check_tree_with_checkers(&(ServersServersFilesCtx){.root = "/tree", .sink = &s_sink});
    TEST_ASSERT_EQUAL_STRING("|tree:/tree", s_said);
    s_said[0] = '\0';
    static CliServersCheckerJob s_job;
    checkers_tree_job(&(ServersJobCfg){.job = &s_job, .size = 8ULL});
    TEST_ASSERT_EQUAL_STRING("", s_said);
}
