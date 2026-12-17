// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_scripts.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/scripts/scripts.c
//
// Its cases come from the first suites test_scripts and test_scripts_server.
//
// test_scripts.c: the hosts of the script plugins, with a plugin of the test's own in a fresh ORIOR_HOME. An ask starts
// the host and answers. The state that the plugin keeps comes back after a stop, and an unknown command fails. A
// command gets the fields of its ask, and an empty object where the ask has none.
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
// A host past its memory ends, and the next ask starts it again. An ask past its seconds ends the host, and the next
// ask starts it again. A quiet stops the host. Each ask adds to the time of its plugin, and the read of the times gives
// the slowest plugin first
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/command_line.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/programs/executables.h"
#include "ui/cli/src/scripts/scripts.h"
#include "ui/cli/src/servers/servers.h"
#include "ui/cli/src/text/json_tree.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The plugin's code: a count that it keeps, and a growth past its memory. A read of a file that reads lists, and a
// read of a file that it does not list. A write of a file that writes lists. The tree's files in order, and the path
// in the tree of a whole path. The value and the fields of an ask.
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
    "orior.commands.on('fields', (value, fields) => ({ value, fields }));\n"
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

// A second plugin of one second for an ask. It counts its asks and does not keep the count. Its ask 'hang' never
// answers
static const char s_stuck_code[] = "let asks = 0;\n"
                                   "orior.commands.on('asks', () => { asks += 1; return asks; });\n"
                                   "orior.commands.on('hang', () => new Promise(() => {}));\n";

static const char s_stuck_manifest[] =
    "{\"id\": \"stuck\", \"name\": \"Stuck\", \"version\": \"1.0.0\", \"type\": \"script\", "
    "\"api\": 5, \"main\": \"plugin.js\", \"resources\": {\"askSeconds\": 1}}";

static char s_tree[CLI_PATH_MAX_LEN];

static int s_written;

static char s_answer[4096];

static char s_why[CLI_ERR_MSG_MAX_LEN];

static void file_written(const char *folder, const char *name, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = name, .joined = path);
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
    char home[CLI_PATH_MAX_LEN];
    cli_unity_folder("scripts_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    file_written(home, "plugins/counter/plugin.json", s_manifest);
    file_written(home, "plugins/counter/plugin.js", s_code);
    file_written(home, "plugins/stuck/plugin.json", s_stuck_manifest);
    file_written(home, "plugins/stuck/plugin.js", s_stuck_code);
    // the test tells the plugins module of the change, as the folder watch tells it in the window
    cli_plugins_languages_changed();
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
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_rights.answer_set, CliScriptsRightsCfg, .id = "counter", .right = right,
                                .answer = answer, .err_msg = &err_msg));
}

// the command `name` asked of the plugin `id` with the JSON `value`: 1 with its answer in s_answer, or 0 with why in
// s_why
static int plugin_asked(const char *id, const char *name, const char *value)
{
    counter_written();
    VerbaLinea answer = {s_answer, sizeof(s_answer), 0ULL};
    VerbaLinea why = {s_why, sizeof(s_why), 0ULL};
    const int asked = EMBED_CALL(cli_scripts.ask, CliScriptsCfg, .id = id, .source = CLI_SCRIPTS_COMMAND, .name = name,
                                 .value = value, .length = CLI_UNITY_LENGTH(value), .answer = &answer, .err_msg = &why);
    (void)mmgr_line_finish(&answer);
    (void)mmgr_line_finish(&why);
    return asked;
}

// the command `name` asked of the plugin counter with the JSON `value`, as plugin_asked answers
static int counter_asked(const char *name, const char *value)
{
    return plugin_asked("counter", name, value);
}

// the notices at rest: Do Not Disturb off, and the notice that the status bar shows taken away
static void notices_rested(void)
{
    cli_notices_focus(&(CliNoticesCfg){.on = 0});
    (void)cli_notices_step();
    if (cli_notice_displayed(&(CliNoticesCfg){.text_out = NULL}))
    {
        cli_notices_press(&(CliNoticesCfg){.part = CLI_NOTICES_PRESS_NOTICE});
    }
}

// whether the status bar shows the notice of the end of the host of plugin `id`, once the notices that wait show
static int ended_shown(const char *id)
{
    (void)cli_notices_step();
    char ended[CLI_NAME_MAX_LEN + 16u];
    VerbaLinea line = {ended, sizeof(ended), 0ULL};
    mmgr_line_put(&line, id);
    mmgr_line_put(&line, " ended: ");
    (void)mmgr_line_finish(&line);
    char notice[CLI_PATH_MAX_LEN] = "";
    return cli_notice_displayed(&(CliNoticesCfg){.text_out = notice}) &&
           cellul.starts(&(CatenaFinitaCfg){.src = notice, .other = ended, .cap = CLI_POOL_BYTES});
}

static void scripts_set_up(void)
{
    cli_unity_begun();
}

static void scripts_tear_down(void)
{
}

// The test ignores the check where the machine has no keychain. A secret that the test stores and forgets tells
static void keychain_required(void)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_err_msg_service_internal.keychain_store, CliErrMsgServiceCtx, .service = "plugin counter",
                    .account = "probe", .secret = "probe", .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("no keychain on this machine");
    }
    (void)EMBED_CALL(cli_err_msg_service_internal.keychain_forget, CliErrMsgServiceCtx, .service = "plugin counter",
                     .account = "probe", .err_msg = &err_msg);
}

void test_an_ask_starts_the_host_and_answers(void)
{
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("count", "3"), s_why);
    TEST_ASSERT_EQUAL_STRING("{\"count\":3}", s_answer);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts.running, CliScriptsCfg, .id = "counter"));
}

void test_the_stored_state_comes_back_after_a_stop(void)
{
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("count", "1"), s_why);
    EMBED_CALL(cli_scripts.stop, CliScriptsCfg, .id = "counter");
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts.running, CliScriptsCfg, .id = "counter"));
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("count", "2"), s_why);
    TEST_ASSERT_EQUAL_STRING("{\"count\":6}", s_answer);
}

void test_a_read_of_a_file_that_reads_does_not_list_is_refused(void)
{
    counter_answered(CLI_SCRIPTS_READS, CLI_SCRIPTS_ALLOWED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("readUnlisted", "null"), s_why);
    TEST_ASSERT_EQUAL_STRING("\"refused\"", s_answer);
}

void test_a_read_that_the_reader_refused_is_refused(void)
{
    counter_answered(CLI_SCRIPTS_READS, CLI_SCRIPTS_REFUSED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("read", "null"), s_why);
    TEST_ASSERT_EQUAL_STRING("\"refused\"", s_answer);
}

void test_a_read_that_the_reader_allowed_reads_the_file(void)
{
    counter_answered(CLI_SCRIPTS_READS, CLI_SCRIPTS_ALLOWED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("read", "null"), s_why);
    TEST_ASSERT_EQUAL_STRING("\"hello\"", s_answer);
}

void test_a_program_that_starts_lists_runs_with_each_byte_through_orior(void)
{
    counter_answered(CLI_SCRIPTS_STARTS, CLI_SCRIPTS_ALLOWED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("spawn", "\"node\""), s_why);
    TEST_ASSERT_EQUAL_STRING("\"ping:0\"", s_answer);
}

void test_a_child_of_a_program_that_a_plugin_started_runs_in_the_programs_box(void)
{
    counter_answered(CLI_SCRIPTS_STARTS, CLI_SCRIPTS_ALLOWED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("spawnChild", "\"node\""), s_why);
    TEST_ASSERT_EQUAL_STRING("\"ran:0\"", s_answer);
}

void test_a_program_that_starts_does_not_list_is_refused(void)
{
    counter_answered(CLI_SCRIPTS_STARTS, CLI_SCRIPTS_ALLOWED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("spawn", "\"python3\""), s_why);
    TEST_ASSERT_EQUAL_STRING("\"refused\"", s_answer);
}

// The tree's checks come before the write, because the write adds a file to the tree
void test_the_files_of_the_tree_are_those_that_reads_names_from_its_top(void)
{
    counter_answered(CLI_SCRIPTS_READS, CLI_SCRIPTS_ALLOWED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("files", "null"), s_why);
    TEST_ASSERT_EQUAL_STRING("[\"a.txt\"]", s_answer);
}

void test_the_files_of_the_tree_that_the_reader_refused_are_refused(void)
{
    counter_answered(CLI_SCRIPTS_READS, CLI_SCRIPTS_REFUSED);
    TEST_ASSERT_FALSE(counter_asked("files", "null"));
}

void test_a_whole_path_in_the_tree_gives_its_path_from_the_top(void)
{
    counter_written();
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "out/store.txt", .joined = path);
    char value[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea quoted = {value, sizeof(value), 0ULL};
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &quoted,
               .text_bytes = (const unsigned char *)path, .length = CLI_UNITY_LENGTH(path));
    (void)mmgr_line_finish(&quoted);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("relative", value), s_why);
    TEST_ASSERT_EQUAL_STRING("\"out/store.txt\"", s_answer);
}

void test_a_path_outside_the_tree_gives_null(void)
{
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("relative", "\"/elsewhere/x.txt\""), s_why);
    TEST_ASSERT_EQUAL_STRING("null", s_answer);
}

void test_a_secret_that_the_plugin_stores_reads_back(void)
{
    keychain_required();
    counter_answered(CLI_SCRIPTS_SECRETS, CLI_SCRIPTS_ALLOWED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("store", "\"kept token\""), s_why);
    TEST_ASSERT_EQUAL_STRING("\"kept token\"", s_answer);
}

void test_a_secret_that_the_plugin_forgets_reads_null(void)
{
    keychain_required();
    counter_answered(CLI_SCRIPTS_SECRETS, CLI_SCRIPTS_ALLOWED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("store", "\"kept token\""), s_why);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("forget", "null"), s_why);
    TEST_ASSERT_EQUAL_STRING("null", s_answer);
}

void test_a_secret_of_a_key_that_secrets_does_not_list_is_refused(void)
{
    counter_answered(CLI_SCRIPTS_SECRETS, CLI_SCRIPTS_ALLOWED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("storeUnlisted", "null"), s_why);
    TEST_ASSERT_EQUAL_STRING("\"refused\"", s_answer);
}

void test_the_settings_that_the_plugin_writes_read_back_and_none_read_null(void)
{
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("settings", "{\"theme\": \"dark\"}"), s_why);
    TEST_ASSERT_EQUAL_STRING("[null,{\"theme\":\"dark\"}]", s_answer);
}

void test_a_write_that_the_reader_allowed_writes_the_file(void)
{
    counter_answered(CLI_SCRIPTS_WRITES, CLI_SCRIPTS_ALLOWED);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("write", "null"), s_why);
    TEST_ASSERT_EQUAL_STRING("\"written\"", s_answer);
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "out/c.txt", .joined = path);
    unsigned long long size = 0ULL;
    const unsigned char *const text = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                 .size_pointer = &size, .owner = g_cli_scripts_owner);
    TEST_ASSERT_NOT_NULL(text);
    TEST_ASSERT_EQUAL_UINT64(4ULL, size);
    TEST_ASSERT_EQUAL_MEMORY("made", text, 4u);
    g_platform_guard->buf_release((void *)(embed_word)text, g_cli_scripts_owner);
}

void test_an_unknown_command_fails(void)
{
    TEST_ASSERT_FALSE(counter_asked("none", "null"));
}

void test_a_command_gets_the_fields_of_its_ask_and_an_empty_object_where_the_ask_has_none(void)
{
    counter_written();
    VerbaLinea answer = {s_answer, sizeof(s_answer), 0ULL};
    VerbaLinea why = {s_why, sizeof(s_why), 0ULL};
    static const char s_fields[] = "{\"url\":\"a\",\"token\":\"b\"}";
    const int asked = EMBED_CALL(cli_scripts.ask, CliScriptsCfg, .id = "counter", .source = CLI_SCRIPTS_COMMAND,
                                 .name = "fields", .value = "1", .length = 1ULL, .fields = s_fields,
                                 .fields_length = sizeof(s_fields) - 1u, .answer = &answer, .err_msg = &why);
    (void)mmgr_line_finish(&answer);
    (void)mmgr_line_finish(&why);
    TEST_ASSERT_TRUE_MESSAGE(asked, s_why);
    TEST_ASSERT_EQUAL_STRING("{\"value\":1,\"fields\":{\"url\":\"a\",\"token\":\"b\"}}", s_answer);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("fields", "2"), s_why);
    TEST_ASSERT_EQUAL_STRING("{\"value\":2,\"fields\":{}}", s_answer);
}

void test_a_host_past_its_memory_ends_and_the_next_ask_starts_it_again(void)
{
    notices_rested();
    TEST_ASSERT_FALSE(counter_asked("grow", "null"));
    TEST_ASSERT_TRUE_MESSAGE(ended_shown("counter"), "the end of the host past its memory shows its notice");
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("count", "1"), s_why);
    TEST_ASSERT_EQUAL_STRING("{\"count\":5}", s_answer);
}

void test_an_ask_past_its_seconds_ends_the_host_and_the_next_ask_starts_it_again(void)
{
    TEST_ASSERT_TRUE_MESSAGE(plugin_asked("stuck", "asks", "null"), s_why);
    TEST_ASSERT_EQUAL_STRING("1", s_answer);
    notices_rested();
    TEST_ASSERT_FALSE(plugin_asked("stuck", "hang", "null"));
    TEST_ASSERT_TRUE_MESSAGE(ended_shown("stuck"), "the end of the host past its seconds shows its notice");
    TEST_ASSERT_TRUE_MESSAGE(plugin_asked("stuck", "asks", "null"), s_why);
    TEST_ASSERT_EQUAL_STRING("1", s_answer);
}

void test_a_quiet_stops_the_host(void)
{
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("count", "0"), s_why);
    EMBED_CALL(cli_scripts.quiet, CliScriptsCfg, .now_ms = cli_clock_milliseconds() + CLI_SCRIPTS_QUIET_MS + 1ULL);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts.running, CliScriptsCfg, .id = "counter"));
}

// the record of the plugin `id` among `count` records of time, NULL where it has none
static const CliScriptsTimed *timed_of(const CliScriptsTimed *timed, unsigned int count, const char *id)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = timed[at].id, .other = id, .cap = CLI_NAME_MAX_LEN}))
        {
            return &timed[at];
        }
    }
    return NULL;
}

void test_each_ask_adds_to_its_plugins_time_and_the_read_gives_the_slowest_first(void)
{
    static CliScriptsTimed s_before[CLI_SCRIPTS_TIMED];
    static CliScriptsTimed s_after[CLI_SCRIPTS_TIMED];
    unsigned long long untimed = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("count", "0"), s_why);
    const unsigned int before =
        EMBED_CALL(cli_scripts.timed, CliScriptsCfg, .timed_out = s_before, .untimed_out = &untimed);
    const CliScriptsTimed *const first = timed_of(s_before, before, "counter");
    TEST_ASSERT_NOT_NULL_MESSAGE(first, "an ask makes a record of the plugin's time");
    const unsigned long long asks = first->asks;
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("count", "0"), s_why);
    TEST_ASSERT_TRUE_MESSAGE(counter_asked("count", "0"), s_why);
    const unsigned int after =
        EMBED_CALL(cli_scripts.timed, CliScriptsCfg, .timed_out = s_after, .untimed_out = &untimed);
    const CliScriptsTimed *const counter = timed_of(s_after, after, "counter");
    TEST_ASSERT_NOT_NULL(counter);
    TEST_ASSERT_EQUAL_UINT64(asks + 2ULL, counter->asks);
    TEST_ASSERT_TRUE_MESSAGE(counter->most_ms <= counter->spent_ms, "the slowest ask is inside the whole time");
    TEST_ASSERT_EQUAL_UINT64(0ULL, untimed);
    for (unsigned int at = 1u; at < after; at += 1u)
    {
        TEST_ASSERT_TRUE_MESSAGE(s_after[at - 1u].spent_ms >= s_after[at].spent_ms, "the slowest plugin comes first");
    }
}

// ---- the cases of the first suite test_scripts_server ----

// the server: it reads the protocol's frames from its input, and it sends each response and notification that the head
// of this file gives. It counts each open of the file opened.txt, and echo/opened gives the count
static const char s_server[] =
    "let held = Buffer.alloc(0); let next = 1000; let opened = 0;\n"
    "const send = (m) => { const b = Buffer.from(JSON.stringify(m));\n"
    "  process.stdout.write(`Content-Length: ${b.length}\\r\\n\\r\\n`); process.stdout.write(b); };\n"
    "const got = (m) => {\n"
    "  if (m.method === 'initialize') { send({ jsonrpc: '2.0', id: m.id, result: { capabilities: {} } }); }\n"
    "  else if (m.method === 'shutdown') { send({ jsonrpc: '2.0', id: m.id, result: null }); }\n"
    "  else if (m.method === 'exit') { process.exit(0); }\n"
    "  else if (m.method === 'textDocument/didOpen') {\n"
    "    opened += m.params.textDocument.uri.endsWith('/opened.txt') ? 1 : 0; }\n"
    "  else if (m.method === 'echo/opened') { send({ jsonrpc: '2.0', id: m.id, result: opened }); }\n"
    "  else if (m.method === 'echo/params') { send({ jsonrpc: '2.0', id: m.id, result: m.params }); }\n"
    "  else if (m.method === 'echo/request_client') {\n"
    "    send({ jsonrpc: '2.0', id: next++, method: 'echo/client_request', params: { value: m.params } }); }\n"
    "  else if ((m.id !== undefined) && (m.method === undefined)) {\n"
    "    send({ jsonrpc: '2.0', method: 'echo/result', params: m.result }); }\n"
    "};\n"
    "process.stdin.on('data', (piece) => { held = Buffer.concat([held, piece]);\n"
    "  for (;;) { const head = held.indexOf('\\r\\n\\r\\n'); if (head < 0) { return; }\n"
    "    const length = Number(/Content-Length: (\\d+)/i.exec(held.slice(0, head).toString())[1]);\n"
    "    if (held.length < head + 4 + length) { return; }\n"
    "    const body = held.slice(head + 4, head + 4 + length).toString(); held = held.slice(head + 4 + length);\n"
    "    got(JSON.parse(body)); } });\n";

// the plugin: its server started, a request, a notification, the result that echo/result carried, the server's count
// of opens, and the server stopped
static const char scripts_server_s_code[] =
    "let result = null;\n"
    "orior.server.on('echo/client_request', (params) => ({ value: params.value }));\n"
    "orior.server.on('echo/result', (params) => { result = params; return null; });\n"
    "orior.commands.on('start', async () => { await orior.server.start({ option: 1 }, []); return 'started'; });\n"
    "orior.commands.on('params', (value) => orior.server.request('echo/params', value));\n"
    "orior.commands.on('request_client', async (value) => {\n"
    "  await orior.server.notify('echo/request_client', value); return 'notified'; });\n"
    "orior.commands.on('result', () => result);\n"
    "orior.commands.on('opened', () => orior.server.request('echo/opened', null));\n"
    "orior.commands.on('stop', async () => { await orior.server.stop(); return 'stopped'; });\n";

static int scripts_server_s_written;

static char scripts_server_s_answer[4096];

static char scripts_server_s_why[CLI_ERR_MSG_MAX_LEN];

// the tree that the plugin's server works in
static char scripts_server_s_tree[CLI_PATH_MAX_LEN];

static void scripts_server_file_written(const char *folder, const char *name, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = name, .joined = path);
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

// The plugin and its server written once in a fresh ORIOR_HOME. Its plugin.json names Node by its whole path, and the
// server's program by its whole path in the tree
static void echoer_written(void)
{
    if (scripts_server_s_written)
    {
        return;
    }
    char home[CLI_PATH_MAX_LEN];
    char node[CLI_PATH_MAX_LEN];
    char server[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_unity_folder("scripts_server_home", home);
    cli_unity_folder("scripts_server_tree", scripts_server_s_tree);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = "node",
                                        .name = "node", .path = node, .err_msg = &err_msg),
                             "node is found");
    scripts_server_file_written(scripts_server_s_tree, "echo_server.js", s_server);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = scripts_server_s_tree, .relative = "echo_server.js",
               .joined = server);
    static char s_manifest[4096];
    VerbaLinea manifest = {s_manifest, sizeof(s_manifest), 0ULL};
    mmgr_line_put(&manifest, "{\"id\": \"echoer\", \"name\": \"Echoer\", \"version\": \"1.0.0\", \"type\": \"script\", "
                             "\"api\": 5, \"main\": \"plugin.js\", \"server\": {\"program\": ");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &manifest,
               .text_bytes = (const unsigned char *)node, .length = CLI_UNITY_LENGTH(node));
    mmgr_line_put(&manifest, ", \"args\": [");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &manifest,
               .text_bytes = (const unsigned char *)server, .length = CLI_UNITY_LENGTH(server));
    mmgr_line_put(&manifest,
                  "], \"languages\": [\"plaintext\"], \"methods\": [\"echo/client_request\", \"echo/result\"]}}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&manifest) != 0ULL);
    scripts_server_file_written(home, "plugins/echoer/plugin.json", s_manifest);
    scripts_server_file_written(home, "plugins/echoer/plugin.js", scripts_server_s_code);
    // the test calls the plugins module's change handler, as the folder watch calls it in the window
    cli_plugins_languages_changed();
    EMBED_CALL(cli_scripts_tree.set_tree, CliScriptsTreeCfg, .root = scripts_server_s_tree);
    scripts_server_s_written = 1;
}

// the plugin's command `name` run with the JSON `value`: 1 with its result in scripts_server_s_answer, or 0 with the
// error in scripts_server_s_why
static int echoer_command_run(const char *name, const char *value)
{
    echoer_written();
    VerbaLinea answer = {scripts_server_s_answer, sizeof(scripts_server_s_answer), 0ULL};
    VerbaLinea why = {scripts_server_s_why, sizeof(scripts_server_s_why), 0ULL};
    const int ran =
        EMBED_CALL(cli_scripts.ask, CliScriptsCfg, .id = "echoer", .source = CLI_SCRIPTS_COMMAND, .name = name,
                   .value = value, .length = CLI_UNITY_LENGTH(value), .answer = &answer, .err_msg = &why);
    (void)mmgr_line_finish(&answer);
    (void)mmgr_line_finish(&why);
    return ran;
}

static void scripts_server_set_up(void)
{
    cli_unity_begun();
}

static void scripts_server_tear_down(void)
{
}

void test_a_request_to_the_plugins_server_gets_a_response_with_its_result(void)
{
    TEST_ASSERT_TRUE_MESSAGE(echoer_command_run("start", "null"), scripts_server_s_why);
    TEST_ASSERT_EQUAL_STRING("\"started\"", scripts_server_s_answer);
    TEST_ASSERT_TRUE_MESSAGE(echoer_command_run("params", "{\"x\":1}"), scripts_server_s_why);
    TEST_ASSERT_EQUAL_STRING("{\"x\":1}", scripts_server_s_answer);
}

void test_the_plugin_sends_the_response_to_a_request_of_its_server(void)
{
    TEST_ASSERT_TRUE_MESSAGE(echoer_command_run("start", "null"), scripts_server_s_why);
    TEST_ASSERT_TRUE_MESSAGE(echoer_command_run("request_client", "7"), scripts_server_s_why);
    TEST_ASSERT_EQUAL_STRING("\"notified\"", scripts_server_s_answer);
    unsigned int tries = 0u;
    int received = 0;
    while (!received && (tries < 100u))
    {
        TEST_ASSERT_TRUE_MESSAGE(echoer_command_run("result", "null"), scripts_server_s_why);
        received = cellul.eq(&(CatenaFinitaCfg){
            .src = scripts_server_s_answer, .other = "{\"value\":7}", .cap = sizeof(scripts_server_s_answer)});
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = received ? 0u : 50u);
        tries += 1u;
    }
    TEST_ASSERT_EQUAL_STRING("{\"value\":7}", scripts_server_s_answer);
}

void test_a_stop_ends_the_plugins_server(void)
{
    TEST_ASSERT_TRUE_MESSAGE(echoer_command_run("start", "null"), scripts_server_s_why);
    TEST_ASSERT_TRUE_MESSAGE(echoer_command_run("stop", "null"), scripts_server_s_why);
    TEST_ASSERT_EQUAL_STRING("\"stopped\"", scripts_server_s_answer);
    TEST_ASSERT_FALSE(echoer_command_run("params", "{\"x\":2}"));
}

void test_a_file_that_the_editor_opened_before_the_plugins_server_started_reaches_the_server(void)
{
    echoer_written();
    // a server of an earlier case can still run, and it would take the open itself
    (void)echoer_command_run("stop", "null");
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = scripts_server_s_tree, .relative = "opened.txt",
               .joined = path);
    static const char s_opened_text[] = "a line\n";
    const CliServersSink sink = cli_servers_problems_sink(&(CliServersProblemsCfg){.root = scripts_server_s_tree});
    char why_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    int served = 0;
    (void)EMBED_CALL(cli_servers_root.open, CliServersRootCfg, .root = scripts_server_s_tree, .path = path,
                     .language = "plaintext", .text = s_opened_text, .size = sizeof(s_opened_text) - 1u, .sink = &sink,
                     .served = &served, .err_msg = &why);
    TEST_ASSERT_TRUE_MESSAGE(echoer_command_run("start", "null"), scripts_server_s_why);
    TEST_ASSERT_TRUE_MESSAGE(echoer_command_run("opened", "null"), scripts_server_s_why);
    why.at = 0ULL;
    (void)EMBED_CALL(cli_servers_close, CliServersPathOutErrMsgFromToCfg, .path = path, .err_msg = &why);
    TEST_ASSERT_EQUAL_STRING("1", scripts_server_s_answer);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_scripts[] = {
    "test_a_child_of_a_program_that_a_plugin_started_runs_in_the_programs_box",
    "test_a_command_gets_the_fields_of_its_ask_and_an_empty_object_where_the_ask_has_none",
    "test_a_host_past_its_memory_ends_and_the_next_ask_starts_it_again",
    "test_a_path_outside_the_tree_gives_null",
    "test_a_program_that_starts_does_not_list_is_refused",
    "test_a_program_that_starts_lists_runs_with_each_byte_through_orior",
    "test_a_quiet_stops_the_host",
    "test_a_read_of_a_file_that_reads_does_not_list_is_refused",
    "test_a_read_that_the_reader_allowed_reads_the_file",
    "test_a_read_that_the_reader_refused_is_refused",
    "test_a_secret_of_a_key_that_secrets_does_not_list_is_refused",
    "test_a_secret_that_the_plugin_forgets_reads_null",
    "test_a_secret_that_the_plugin_stores_reads_back",
    "test_a_whole_path_in_the_tree_gives_its_path_from_the_top",
    "test_a_write_that_the_reader_allowed_writes_the_file",
    "test_an_ask_starts_the_host_and_answers",
    "test_an_unknown_command_fails",
    "test_each_ask_adds_to_its_plugins_time_and_the_read_gives_the_slowest_first",
    "test_the_files_of_the_tree_are_those_that_reads_names_from_its_top",
    "test_the_files_of_the_tree_that_the_reader_refused_are_refused",
    "test_the_settings_that_the_plugin_writes_read_back_and_none_read_null",
    "test_the_stored_state_comes_back_after_a_stop",
    NULL};
static const char *const s_fixture_scripts_server[] = {
    "test_a_request_to_the_plugins_server_gets_a_response_with_its_result",
    "test_the_plugin_sends_the_response_to_a_request_of_its_server", "test_a_stop_ends_the_plugins_server",
    "test_a_file_that_the_editor_opened_before_the_plugins_server_started_reaches_the_server", NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = CLI_POOL_BYTES}))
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
    if (fixture_holds(s_fixture_scripts_server))
    {
        scripts_server_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_scripts))
    {
        scripts_tear_down();
    }
    if (fixture_holds(s_fixture_scripts_server))
    {
        scripts_server_tear_down();
    }
}
