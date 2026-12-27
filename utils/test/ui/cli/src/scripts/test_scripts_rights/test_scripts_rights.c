// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_scripts_rights.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/scripts/scripts_rights.c
//
// Its cases come from the first suites test_scripts and test_scripts_rights.
//
// test_scripts.c: the hosts of the script plugins, with a plugin of the test's own in a fresh ORIOR_HOME. An ask starts
// the host and answers. The state that the plugin keeps comes back after a stop, and an unknown command fails.
//
// A read of a file outside reads, or of a right that the reader refused, fails. A read or a write that the reader
// allowed reads or writes the file. A read of a right with no answer waits on the question. The tree's files are those
// that reads names, and a refused reads refuses them. A whole path in the tree gives its path from the top, and a path
// outside gives null.
//
// A secret that the plugin keeps reads back, a secret that it forgets reads null, and a key that secrets does not list
// fails. The settings that the plugin writes read back, and a plugin that wrote none reads null. A program that starts
// lists runs, and its input and output pass through orior. A child of such a program runs in the program's box. The
// host refuses a program that starts does not list.
//
// A host past its memory ends, and the next ask starts it again. A quiet stops the host
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/json_tree/json_tree.h"
#include "ui/cli/src/scripts/scripts.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The plugin's code: a count that it keeps, and a growth past its memory. A read of a file that reads lists, and a
// read of a file that it does not list. A write of a file that writes lists. The tree's files in order, and the path
// in the tree of a whole path.
//
// A secret kept and then read, a secret forgotten and then read, and a secret of a key that secrets does not list. The
// plugin's own settings read, written and read again. Each call answers what it got, or 'refused'
static const char s_code[] =
    "let count = orior.state?.count ?? 0;\n"
    "orior.commands.on('count', (value) => { count += Number(value ?? 1); return { count }; });\n"
    "const tried = async (call) => { try { return await call(); } catch (error) { return 'refused'; } };\n"
    "orior.commands.on('read', () => tried(() => orior.files.read('a.txt')));\n"
    "orior.commands.on('readUnlisted', () => tried(() => orior.files.read('b.txt')));\n"
    "orior.commands.on('write', () => tried(async () => { await orior.files.write('out/c.txt', 'made'); "
    "return 'written'; }));\n"
    "orior.commands.on('files', async () => (await orior.tree.files()).sort());\n"
    "orior.commands.on('relative', (path) => orior.tree.relative(path));\n"
    "orior.commands.on('store', (value) => tried(async () => { await orior.secrets.write('token', value); "
    "return orior.secrets.read('token'); }));\n"
    "orior.commands.on('forget', () => tried(async () => { await orior.secrets.write('token', null); "
    "return orior.secrets.read('token'); }));\n"
    "orior.commands.on('storeUnlisted', () => tried(() => orior.secrets.write('other', 'kept')));\n"
    "orior.commands.on('settings', async (value) => { const before = await orior.settings.read(); "
    "await orior.settings.write(value); return [before, await orior.settings.read()]; });\n"
    "orior.commands.on('grow', () => { const all = []; for (;;) { all.push(new Array(1 << 20).fill(all.length)); } "
    "});\n"
    "orior.commands.on('spawn', (program) => new Promise((resolve) => {\n"
    "  const child = orior.process.spawn(program, ['-e', 'process.stdin.pipe(process.stdout)']);\n"
    "  let out = '';\n"
    "  child.stdout.on('data', (piece) => { out += piece; });\n"
    "  child.on('error', () => resolve('refused'));\n"
    "  child.on('close', (code) => resolve(out + ':' + code));\n"
    "  child.stdin.write('ping');\n"
    "  child.stdin.end();\n"
    "}));\n"
    "orior.commands.on('spawnChild', (program) => new Promise((resolve) => {\n"
    "  const child = orior.process.spawn(program, ['-e', \"try { "
    "require('child_process').execFileSync(process.execPath, "
    "['-e', '0']); process.stdout.write('ran'); } catch (error) { process.stdout.write('refused'); }\"]);\n"
    "  let out = '';\n"
    "  child.stdout.on('data', (piece) => { out += piece; });\n"
    "  child.on('error', () => resolve('not started'));\n"
    "  child.on('close', (code) => resolve(out + ':' + code));\n"
    "  child.stdin.end();\n"
    "}));\n"
    "orior.saveState(() => ({ count }));\n";

static const char s_manifest[] =
    "{\"id\": \"counter\", \"name\": \"Counter\", \"version\": \"1.0.0\", \"type\": \"script\", "
    "\"api\": 5, \"main\": \"plugin.js\", \"resources\": {\"memoryMiB\": 64}, \"reads\": [\"a.txt\"], "
    "\"writes\": [\"out/*.txt\"], \"secrets\": [\"token\"], \"starts\": [\"node\"]}";

static char s_tree[PATH_MAX_LEN];

static int s_written;

static char s_answer[4096];

static char s_why[ERR_MSG_MAX_LEN];

static void file_written(const char *folder, const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
    for (char *at = path + CLI_UNITY_LENGTH(folder) + 1u; at[0] != '\0'; at += 1)
    {
        if (at[0] == '/')
        {
            at[0] = '\0';
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
            at[0] = '/';
        }
    }
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = text, .size = CLI_UNITY_LENGTH(text)),
                             name);
}

// the plugin written once in a fresh ORIOR_HOME
static void counter_written(void)
{
    if (s_written)
    {
        return;
    }
    char home[PATH_MAX_LEN];
    cli_unity_folder("scripts_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    file_written(home, "plugins/counter/plugin.json", s_manifest);
    file_written(home, "plugins/counter/plugin.js", s_code);
    // the test tells the plugins module of the change, as the folder watch tells it in the window
    plugins_languages_changed();
    // the tree that the plugin's files calls read and write in
    cli_unity_folder("scripts_tree", s_tree);
    file_written(s_tree, "a.txt", "hello");
    file_written(s_tree, "b.txt", "unlisted");
    file_written(s_tree, "out/store.txt", "");
    EMBED_CALL(cli_scripts_tree.set_tree, CliScriptsTreeCfg, .root = s_tree);
    s_written = 1;
}

// the reader's answer `answer` for the right `right` of the plugin, put in the store
static void counter_answered(unsigned int right, unsigned int answer)
{
    counter_written();
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_rights.answer_set, CliScriptsRightsCfg, .id = "counter", .right = right,
                                .answer = answer, .err_msg = &err_msg));
}

// The reader in the window, on a thread of its own: it waits for the question, then allows the right. The question's
// title goes into s_question
static char s_question[256];

static void reader_allows(void *context)
{
    (void)context;
    int asked = 0;
    unsigned int tries = 0u;
    while (!asked && (tries < 3000u))
    {
        VerbaLinea title = {s_question, EMBED_SIZEOF(s_question), 0ULL};
        char body[512];
        VerbaLinea bodied = {body, EMBED_SIZEOF(body), 0ULL};
        asked =
            EMBED_CALL(cli_scripts_question_table.question, CliScriptsQuestionCfg, .title = &title, .body = &bodied);
        (void)mmgr_line_finish(&title);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = asked ? 0u : 10u);
        tries += 1u;
    }
    EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = CLI_SCRIPTS_ALLOWED);
}

// the command `name` asked of the plugin with the JSON `value`: 1 with its answer in s_answer, or 0 with why in s_why
static int counter_asked(const char *name, const char *value)
{
    counter_written();
    VerbaLinea answer = {s_answer, EMBED_SIZEOF(s_answer), 0ULL};
    VerbaLinea why = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int asked =
        EMBED_CALL(cli_scripts.ask, CliScriptsCfg, .id = "counter", .source = CLI_SCRIPTS_COMMAND, .name = name,
                   .value = value, .length = CLI_UNITY_LENGTH(value), .answer = &answer, .err_msg = &why);
    (void)mmgr_line_finish(&answer);
    (void)mmgr_line_finish(&why);
    return asked;
}

static void scripts_set_up(void)
{
    cli_unity_begun();
}

static void scripts_tear_down(void)
{
}

void test_a_read_waits_on_the_question_and_gets_the_file_once_the_reader_allows_it(void)
{
    counter_answered(CLI_SCRIPTS_READS, CLI_SCRIPTS_UNASKED);
    Thread reader = {reader_allows, EMBED_NULL, 0u};
    TEST_ASSERT_TRUE(EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &reader));
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("read", "null"), s_why);
    TEST_ASSERT_EQUAL_STRING("\"hello\"", s_answer);
    TEST_ASSERT_EQUAL_STRING("counter wants to read project files", s_question);
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_ALLOWED, EMBED_CALL(cli_scripts_rights.answer, CliScriptsRightsCfg,
                                                           .id = "counter", .right = CLI_SCRIPTS_READS));
}

// ---- the cases of the first suite test_scripts_rights ----

static const char scripts_rights_s_manifest[] =
    "{\"id\": \"rights\", \"name\": \"Rights\", \"version\": \"1.0.0\", \"type\": \"script\", \"api\": 5, "
    "\"main\": \"plugin.js\", \"reads\": [\"src/**\", \"*.md\"], \"writes\": [\".sonarlint/*.json\"], "
    "\"reaches\": [\"localhost\", \"*.sonarcloud.io\"]}";

static int scripts_rights_s_written;

static void scripts_rights_file_written(const char *folder, const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
    for (char *at = path + CLI_UNITY_LENGTH(folder) + 1u; at[0] != '\0'; at += 1)
    {
        if (at[0] == '/')
        {
            at[0] = '\0';
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
            at[0] = '/';
        }
    }
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = text, .size = CLI_UNITY_LENGTH(text)),
                             name);
}

// the plugin written once in a fresh ORIOR_HOME
static void rights_written(void)
{
    if (scripts_rights_s_written)
    {
        return;
    }
    char home[PATH_MAX_LEN];
    cli_unity_folder("scripts_rights_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    scripts_rights_file_written(home, "plugins/rights/plugin.json", scripts_rights_s_manifest);
    scripts_rights_file_written(home, "plugins/rights/plugin.js", "orior.commands.on('none', () => null);\n");
    // the test tells the plugins module of the change, as the folder watch tells it in the window
    plugins_languages_changed();
    scripts_rights_s_written = 1;
}

// whether the plugin's list of `right` names `name`
static int rights_named(unsigned int right, const char *name)
{
    rights_written();
    return EMBED_CALL(cli_scripts_rights.named, CliScriptsRightsCfg, .id = "rights", .right = right, .name = name);
}

static void scripts_rights_set_up(void)
{
    cli_unity_begun();
}

static void scripts_rights_tear_down(void)
{
}

void test_reads_names_the_paths_its_patterns_name(void)
{
    TEST_ASSERT_TRUE(rights_named(CLI_SCRIPTS_READS, "src/a/b.c"));
    TEST_ASSERT_TRUE(rights_named(CLI_SCRIPTS_READS, "README.md"));
    TEST_ASSERT_TRUE(rights_named(CLI_SCRIPTS_READS, "docs/guide.md"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_READS, "lib/a.c"));
}

void test_writes_names_only_the_files_its_pattern_names(void)
{
    TEST_ASSERT_TRUE(rights_named(CLI_SCRIPTS_WRITES, ".sonarlint/connected.json"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_WRITES, ".sonarlint/folder/connected.json"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_WRITES, "connected.json"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_WRITES, "src/a.c"));
}

void test_a_path_outside_the_tree_is_never_named(void)
{
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_READS, "../outside.md"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_READS, "src/../../outside.md"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_READS, "/etc/outside.md"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_READS, "C:/outside.md"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_READS, "src\\a.c"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_READS, "./README.md"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_READS, ""));
}

void test_reaches_names_a_host_and_the_hosts_under_a_star(void)
{
    TEST_ASSERT_TRUE(rights_named(CLI_SCRIPTS_REACHES, "localhost"));
    TEST_ASSERT_TRUE(rights_named(CLI_SCRIPTS_REACHES, "LocalHost"));
    TEST_ASSERT_TRUE(rights_named(CLI_SCRIPTS_REACHES, "api.sonarcloud.io"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_REACHES, "sonarcloud.io"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_REACHES, "evilsonarcloud.io"));
    TEST_ASSERT_FALSE(rights_named(CLI_SCRIPTS_REACHES, "example.com"));
}

void test_a_plugin_that_lists_nothing_names_nothing(void)
{
    rights_written();
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts_rights.named, CliScriptsRightsCfg, .id = "nobody",
                                 .right = CLI_SCRIPTS_READS, .name = "README.md"));
}

void test_the_store_holds_one_answer_for_each_right(void)
{
    rights_written();
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_UNASKED, EMBED_CALL(cli_scripts_rights.answer, CliScriptsRightsCfg,
                                                           .id = "rights", .right = CLI_SCRIPTS_READS));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_rights.answer_set, CliScriptsRightsCfg, .id = "rights",
                                .right = CLI_SCRIPTS_READS, .answer = CLI_SCRIPTS_ALLOWED, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_rights.answer_set, CliScriptsRightsCfg, .id = "rights",
                                .right = CLI_SCRIPTS_REACHES, .answer = CLI_SCRIPTS_REFUSED, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_ALLOWED, EMBED_CALL(cli_scripts_rights.answer, CliScriptsRightsCfg,
                                                           .id = "rights", .right = CLI_SCRIPTS_READS));
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_UNASKED, EMBED_CALL(cli_scripts_rights.answer, CliScriptsRightsCfg,
                                                           .id = "rights", .right = CLI_SCRIPTS_WRITES));
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_REFUSED, EMBED_CALL(cli_scripts_rights.answer, CliScriptsRightsCfg,
                                                           .id = "rights", .right = CLI_SCRIPTS_REACHES));
}

void test_a_plugin_declares_the_rights_whose_lists_hold_items(void)
{
    rights_written();
    TEST_ASSERT_EQUAL_UINT((1u << CLI_SCRIPTS_READS) | (1u << CLI_SCRIPTS_WRITES) | (1u << CLI_SCRIPTS_REACHES),
                           EMBED_CALL(cli_scripts_rights.declared, CliScriptsRightsCfg, .id = "rights"));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_scripts_rights.declared, CliScriptsRightsCfg, .id = "nobody"));
    TEST_ASSERT_EQUAL_STRING(
        "reaches", EMBED_CALL(cli_scripts_rights.right_name, CliScriptsRightsCfg, .right = CLI_SCRIPTS_REACHES));
    TEST_ASSERT_EQUAL_STRING(
        "", EMBED_CALL(cli_scripts_rights.right_name, CliScriptsRightsCfg, .right = CLI_SCRIPTS_RIGHTS));
}

// the times that the walk passes the plugin "rights"
static unsigned int scripts_rights_s_passed;

static void rights_plugin_passed(const PluginIdCfg *args)
{
    const int named = cellul.eq(&(CatenaFinitaCfg){.src = args->id, .other = "rights", .cap = NAME_MAX_LEN});
    scripts_rights_s_passed += named ? 1u : 0u;
}

void test_the_walk_passes_each_plugin_that_declares_a_right(void)
{
    rights_written();
    scripts_rights_s_passed = 0u;
    EMBED_CALL(cli_scripts_rights_each.plugins_each, PluginsEachIdCfg, .each = rights_plugin_passed);
    TEST_ASSERT_EQUAL_UINT(1u, scripts_rights_s_passed);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_scripts[] = {
    "test_a_read_waits_on_the_question_and_gets_the_file_once_the_reader_allows_it", EMBED_NULL};
static const char *const s_fixture_scripts_rights[] = {"test_reads_names_the_paths_its_patterns_name",
                                                       "test_writes_names_only_the_files_its_pattern_names",
                                                       "test_a_path_outside_the_tree_is_never_named",
                                                       "test_reaches_names_a_host_and_the_hosts_under_a_star",
                                                       "test_a_plugin_that_lists_nothing_names_nothing",
                                                       "test_the_store_holds_one_answer_for_each_right",
                                                       "test_a_plugin_declares_the_rights_whose_lists_hold_items",
                                                       "test_the_walk_passes_each_plugin_that_declares_a_right",
                                                       EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_scripts))
    {
        scripts_set_up();
    }
    if (fixture_holds(s_fixture_scripts_rights))
    {
        scripts_rights_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_scripts))
    {
        scripts_tear_down();
    }
    if (fixture_holds(s_fixture_scripts_rights))
    {
        scripts_rights_tear_down();
    }
}
