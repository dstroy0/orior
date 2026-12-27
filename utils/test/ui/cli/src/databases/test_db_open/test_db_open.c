// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_db_open.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/db_open.c
//
// Its cases come from the first suites test_db and test_db_servers.
//
// test_db.c: databases.json stores each connection by its name, the keychain stores a password and forgets it, a SQLite
// database runs, pages, guards and reads its schema, a slow SQLite statement is stopped, a password is wiped from every
// cell it passes through, and every connection closed is released to the cellblock. The cases on a SQLite database are
// ignored on a machine with no Python
#include "includes/text/messages/messages.h"
#include "ui/cli/src/databases/db.h"
#include "ui/cli/src/databases/db_internal.h"
#include "ui/cli/src/databases/db_pane.h"
#include "ui/cli/src/databases/pg.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 20u];

static char s_text[256];

static CliDbFailure s_failure;

static const Json *s_json;

static char s_error[256];

static int s_lite_tried;

static CliDbOpen *s_lite;

static char s_insert_done[64];

static char s_lite_root[PATH_MAX_LEN];

static int s_lite_version_named;

// the connection `name` of `type`, the rest empty, into `connection`
static void connection_set(CliDbConnection *connection, const char *name, const char *type)
{
    memor.set(&(MemoriaCfg){.dst = connection, .val = 0, .bytes = EMBED_SIZEOF(*connection)});
    memor.cpy(&(MemoriaCfg){.dst = connection->name, .src = name, .bytes = CLI_UNITY_LENGTH(name) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = connection->type, .src = type, .bytes = CLI_UNITY_LENGTH(type) + 1u});
}

// `text` copied into `out`, which is sized for its text and its 0
static void text_set(char *out, const char *text)
{
    memor.cpy(&(MemoriaCfg){.dst = out, .src = text, .bytes = CLI_UNITY_LENGTH(text) + 1u});
}

// `statement` run on `open`, its answer read into the shared tree: its node, JSON_NONE where it failed
static unsigned int statement_run(CliDbOpen *open, const char *statement, int answered, unsigned long long page)
{
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    if (!EMBED_CALL(cli_db_out_failure.run, CliDbOutFailureCfg, .open = open, .statement = statement,
                    .size = CLI_UNITY_LENGTH(statement), .answered = answered, .page = page, .out = &out,
                    .failure = &s_failure))
    {
        return JSON_NONE;
    }
    unsigned int found = JSON_NONE;
    s_json = cli_unity_parsed(s_out, out.at, &found);
    return found;
}

// a node's value written compact in s_text
static const char *node_written(unsigned int node)
{
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = s_json, .node = node, .out = &line,
               .indent = 0u, .sorted = 0);
    (void)mmgr_line_finish(&line);
    return s_text;
}

// the schema's level under `count` names, read into the shared tree: its node
static unsigned int children_read(const char *const *path, unsigned int count)
{
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    (void)EMBED_CALL(cli_db_out_count.children, CliDbOutCountCfg, .open = s_lite, .path_pointer = path, .count = count,
                     .out = &out, .failure = &s_failure);
    unsigned int found = JSON_NONE;
    s_json = cli_unity_parsed(s_out, out.at, &found);
    return found;
}

// a SQLite database of a table of a thousand rows opened once for the process, the case ignored with no Python
static void lite_ready(void)
{
    char python[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        TEST_IGNORE_MESSAGE("no Python on this machine: SQLite is not opened");
    }
    if (!s_lite_tried)
    {
        CliDbConnection connection;
        s_lite_tried = 1;
        cli_unity_folder("db_sqlite", s_lite_root);
        connection_set(&connection, "lite", "sqlite");
        text_set(connection.file, "app.db");
        s_lite = EMBED_CALL(cli_db_root.connect, CliDbRootCfg, .root = s_lite_root, .config = &connection,
                            .password = EMBED_NULL, .failure = &s_failure);
        if (s_lite != EMBED_NULL)
        {
            s_lite_version_named = EMBED_CALL(cli_db.version, CliDbCfg, .open_read = s_lite)[0] != '\0';
            (void)statement_run(
                s_lite, "CREATE TABLE t (n INTEGER PRIMARY KEY, name TEXT NOT NULL DEFAULT 'x', b BLOB)", 1, 100ULL);
            (void)statement_run(s_lite, "CREATE INDEX t_name ON t (name)", 1, 100ULL);
            const unsigned int found = statement_run(
                s_lite,
                "INSERT INTO t (n, name, b) WITH RECURSIVE k(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM k "
                "WHERE i < 1000) SELECT i, 'n' || i, x'00ff' FROM k",
                1, 100ULL);
            VerbaLinea done = {s_insert_done, EMBED_SIZEOF(s_insert_done), 0ULL};
            mmgr_line_put(&done, cli_unity_member_text(found, "done"));
            (void)mmgr_line_finish(&done);
        }
    }
    TEST_ASSERT_NOT_NULL(s_lite);
}

// a stop sent from a thread of its own once half a second passed
static void statement_stopped(void *context)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 500u);
    (void)EMBED_CALL(cli_db_err_msg.stop, CliDbErrMsgCfg, .open = (CliDbOpen *)context, .err_msg = &err_msg);
}

// whether `marked` lies anywhere among the pool's bytes
static int pool_contains(const char *marked)
{
    // the pool's bytes from its cellblock's record: a page short of each end
    const SeriesCellularum *const series = platform_pool_series();
    const unsigned char *const start = series->base + 4096ULL;
    const unsigned long long bytes = (unsigned long long)series->size - 8192ULL;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = marked, .cap = 64u});
    int holds = 0;
    for (unsigned long long at = 0ULL; !holds && ((at + length) < bytes); at += 1ULL)
    {
        // a character's bits, as a byte
        holds = (start[at] == (unsigned char)marked[0]) &&
                (memor.cmp(&(MemoriaCfg){.src = start + at, .other = marked, .bytes = (embed_word)length}) == 0);
    }
    return holds;
}

// the password made here, so that what the search through the pool finds is not the suite's own text
static void password_created(char *marked, unsigned long long capacity)
{
    VerbaLinea made = {marked, capacity, 0ULL};
    mmgr_line_put(&made, "marked-");
    mmgr_line_put(&made, "password-7f3a");
    (void)mmgr_line_finish(&made);
}

// a connection of `type` to a port nothing listens on, with a password, asserted refused and the password wiped
static void assert_password_wiped(const char *type)
{
    char root[PATH_MAX_LEN];
    char marked[32];
    CliDbConnection connection;
    cli_unity_folder("db_password_wiped", root);
    password_created(marked, EMBED_SIZEOF(marked));
    connection_set(&connection, "closed", type);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = connection.host, .src = "127.0.0.1", .cap = NAME_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = connection.user, .src = "app", .cap = NAME_MAX_LEN});
    connection.port = 1u;
    TEST_ASSERT_NULL(EMBED_CALL(cli_db_root.connect, CliDbRootCfg, .root = root, .config = &connection,
                                .password = marked, .failure = &s_failure));
    TEST_ASSERT_FALSE(pool_contains(marked));
}

static void db_set_up(void)
{
    cli_unity_begun();
}

static void db_tear_down(void)
{
}

void test_the_keychain_stores_a_password_and_forgets_it(void)
{
    char account[64];
    char read[64];
    VerbaLinea line = {account, EMBED_SIZEOF(account), 0ULL};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    mmgr_line_put(&line, "test://orior@");
    mmgr_line_decimal(&line, process_own(), 1u);
    (void)mmgr_line_finish(&line);
    if (!EMBED_CALL(err_msg_service_internal.keychain_store, ErrMsgServiceCtx, .service = "database",
                    .account = account, .secret = "stored secret", .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("no keychain on this machine");
    }
    const int was_read = EMBED_CALL(service_internal.keychain_read, ServiceCtx, .service = "database",
                                    .account = account, .out = read, .capacity = EMBED_SIZEOF(read));
    (void)EMBED_CALL(err_msg_service_internal.keychain_forget, ErrMsgServiceCtx, .service = "database",
                     .account = account, .err_msg = &err_msg);
    TEST_ASSERT_TRUE(was_read);
    TEST_ASSERT_EQUAL_STRING("stored secret", read);
    TEST_ASSERT_FALSE(EMBED_CALL(service_internal.keychain_read, ServiceCtx, .service = "database", .account = account,
                                 .out = read, .capacity = EMBED_SIZEOF(read)));
}

void test_a_sqlite_database_opens_with_its_version(void)
{
    lite_ready();
    TEST_ASSERT_TRUE(s_lite_version_named);
}

void test_an_insert_reports_what_it_did(void)
{
    lite_ready();
    TEST_ASSERT_EQUAL_STRING("1000 rows affected", s_insert_done);
}

void test_a_querys_first_page_comes_the_remainder_waiting(void)
{
    lite_ready();
    const unsigned int found = statement_run(s_lite, "SELECT n, name, b, NULL AS z FROM t ORDER BY n", 0, 100ULL);
    const unsigned int rows = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_json,
                                         .object = found, .name = "rows");
    TEST_ASSERT_EQUAL_UINT(100u, s_json->node[rows].count);
    TEST_ASSERT_TRUE(EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = s_json,
                                .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_json,
                                                   .object = found, .name = "done"),
                                .type = CFG_JSON_NULL));
}

void test_a_numbers_column_is_numeric(void)
{
    lite_ready();
    const unsigned int found = statement_run(s_lite, "SELECT n, name, b, NULL AS z FROM t ORDER BY n", 0, 100ULL);
    const unsigned int column = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = s_json,
                                           .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                               .json_read = s_json, .object = found, .name = "columns"),
                                           .index = 0u);
    TEST_ASSERT_EQUAL_STRING("true",
                             node_written(EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                     .json_read = s_json, .object = column, .name = "numeric")));
}

void test_each_value_is_written_as_the_window_shows_it(void)
{
    lite_ready();
    const unsigned int found = statement_run(s_lite, "SELECT n, name, b, NULL AS z FROM t ORDER BY n", 0, 100ULL);
    const unsigned int rows = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_json,
                                         .object = found, .name = "rows");
    TEST_ASSERT_EQUAL_STRING("[\"1\",\"n1\",\"0x00FF\",null]",
                             node_written(EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                     .json_read = s_json, .array = rows, .index = 0u)));
}

void test_a_later_page_is_read_from_the_run(void)
{
    unsigned int found = JSON_NONE;
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    lite_ready();
    (void)statement_run(s_lite, "SELECT n, name, b, NULL AS z FROM t ORDER BY n", 0, 100ULL);
    (void)EMBED_CALL(cli_db_out_failure_open.rows, CliDbOutFailureOpenCfg, .open = s_lite, .from = 950ULL,
                     .count_u64 = 100ULL, .out = &out, .failure = &s_failure);
    s_json = cli_unity_parsed(s_out, out.at, &found);
    const unsigned int later = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_json,
                                          .object = found, .name = "rows");
    TEST_ASSERT_EQUAL_UINT(50u, s_json->node[later].count);
    TEST_ASSERT_EQUAL_STRING(
        "951",
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = s_json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = s_json,
                                      .array = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                          .json_read = s_json, .array = later, .index = 0u),
                                      .index = 0u),
                   .length_pointer = EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("1000 rows read", cli_unity_member_text(found, "done"));
}

void test_a_delete_of_every_row_prompts_first_with_its_count_and_does_nothing(void)
{
    lite_ready();
    unsigned int found = statement_run(s_lite, "DELETE FROM t", 0, 100ULL);
    const unsigned int confirm_node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_json,
                                                 .object = found, .name = "confirm");
    TEST_ASSERT_EQUAL_STRING("every row", cli_unity_member_text(confirm_node, "why"));
    TEST_ASSERT_EQUAL_STRING("1000", cli_unity_member_text(confirm_node, "count"));
    found = statement_run(s_lite, "SELECT count(*) FROM t", 0, 10ULL);
    const unsigned int rows = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_json,
                                         .object = found, .name = "rows");
    TEST_ASSERT_EQUAL_STRING(
        "\"1000\"", node_written(EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = s_json,
                                            .array = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                                .json_read = s_json, .array = rows, .index = 0u),
                                            .index = 0u)));
}

void test_a_transaction_is_open_until_it_is_rolled_back(void)
{
    lite_ready();
    (void)statement_run(s_lite, "BEGIN", 1, 10ULL);
    (void)statement_run(s_lite, "DELETE FROM t WHERE n > 10", 0, 10ULL);
    const int open =
        cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_db_err_msg.transaction, CliDbErrMsgCfg, .open = s_lite),
                                     .other = "open",
                                     .cap = POOL_BYTES});
    (void)statement_run(s_lite, "ROLLBACK", 1, 10ULL);
    TEST_ASSERT_TRUE(open);
    TEST_ASSERT_EQUAL_STRING("idle", EMBED_CALL(cli_db_err_msg.transaction, CliDbErrMsgCfg, .open = s_lite));
}

void test_a_failure_reports_error(void)
{
    lite_ready();
    TEST_ASSERT_EQUAL_UINT(JSON_NONE, statement_run(s_lite, "SELECT * FROM none", 0, 10ULL));
    CLI_TEST_ASSERT_CONTAINS("no such table", s_failure.message);
}

void test_the_schema_is_main(void)
{
    lite_ready();
    const unsigned int found = children_read(EMBED_NULL, 0u);
    TEST_ASSERT_EQUAL_STRING("main",
                             cli_unity_member_text(EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                              .json_read = s_json, .array = found, .index = 0u),
                                                   "label"));
}

void test_the_schema_lists_its_objects(void)
{
    static const char *const s_main[1] = {"main"};
    lite_ready();
    const unsigned int found = children_read(s_main, 1u);
    TEST_ASSERT_EQUAL_UINT(1u, s_json->node[found].count);
    TEST_ASSERT_EQUAL_STRING("t",
                             cli_unity_member_text(EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                              .json_read = s_json, .array = found, .index = 0u),
                                                   "label"));
}

void test_a_table_lists_its_columns_and_indexes(void)
{
    static const char *const s_table[3] = {"main", "table", "t"};
    char displayed[256];
    VerbaLinea line = {displayed, EMBED_SIZEOF(displayed), 0ULL};
    lite_ready();
    const unsigned int found = children_read(s_table, 3u);
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = s_json,
                                          .array = found, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int part = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                             .json_read = s_json, .array = found, .index = at);
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, cli_unity_member_text(part, "type"));
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, cli_unity_member_text(part, "label"));
    }
    CLI_TEST_ASSERT_TEXT("column n|column name|column b|index t_name", displayed, line.at);
}

void test_each_column_has_its_type_and_default(void)
{
    static const char *const s_table[3] = {"main", "table", "t"};
    lite_ready();
    const unsigned int found = children_read(s_table, 3u);
    TEST_ASSERT_EQUAL_STRING("TEXT not null default 'x'",
                             cli_unity_member_text(EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                              .json_read = s_json, .array = found, .index = 1u),
                                                   "detail"));
}

void test_a_csv_export_writes_every_row_with_its_head(void)
{
    static char s_csv[1u << 16u];
    char path[PATH_MAX_LEN];
    unsigned int found = JSON_NONE;
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    lite_ready();
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_lite_root, .relative = "t.csv", .joined = path);
    (void)statement_run(s_lite, "SELECT n, name FROM t ORDER BY n", 0, 10ULL);
    (void)EMBED_CALL(cli_db_out.export, CliDbOutCfg, .open = s_lite, .path = path, .format = "csv",
                     .progress = EMBED_NULL, .context = EMBED_NULL, .out = &out, .failure = &s_failure);
    s_json = cli_unity_parsed(s_out, out.at, &found);
    TEST_ASSERT_EQUAL_STRING("1000", node_written(EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                             .json_read = s_json, .object = found, .name = "written")));
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_csv, EMBED_SIZEOF(s_csv) - 1u);
    s_csv[(size == QRY_MEMBER_UNREAD) ? 0u : size] = '\0';
    unsigned int lines = 0u;
    for (const char *at = s_csv; at[0] != '\0'; at += 1)
    {
        lines += (at[0] == '\n') ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(1001u, lines);
    TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){.src = s_csv, .other = "n,name\n1,n1\n", .cap = POOL_BYTES}));
}

void test_a_json_export_writes_each_row_an_object_of_its_columns(void)
{
    static char s_lines[1u << 16u];
    char path[PATH_MAX_LEN];
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    lite_ready();
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_lite_root, .relative = "t.jsonl", .joined = path);
    (void)statement_run(s_lite, "SELECT n, name FROM t ORDER BY n", 0, 10ULL);
    (void)EMBED_CALL(cli_db_out.export, CliDbOutCfg, .open = s_lite, .path = path, .format = "json",
                     .progress = EMBED_NULL, .context = EMBED_NULL, .out = &out, .failure = &s_failure);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_lines, EMBED_SIZEOF(s_lines) - 1u);
    s_lines[(size == QRY_MEMBER_UNREAD) ? 0u : size] = '\0';
    TEST_ASSERT_TRUE(cellul.starts(
        &(CatenaFinitaCfg){.src = s_lines, .other = "{\"n\":\"1\",\"name\":\"n1\"}\n", .cap = POOL_BYTES}));
}

void test_each_statement_is_recorded_in_the_history(void)
{
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    lite_ready();
    (void)statement_run(s_lite, "SELECT * FROM none", 0, 10ULL);
    EMBED_CALL(cli_db_out_count.history, CliDbOutCountCfg, .open = s_lite, .out = &out);
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("\"sql\":\"SELECT * FROM none\"", s_out);
}

void test_a_statement_that_shapes_the_schema_names_its_object(void)
{
    lite_ready();
    const unsigned int found = statement_run(s_lite, "ALTER TABLE t ADD COLUMN extra TEXT", 1, 10ULL);
    TEST_ASSERT_EQUAL_STRING("t",
                             cli_unity_member_text(EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = s_json, .object = found, .name = "shaped"),
                                                   "name"));
}

void test_a_slow_statement_is_stopped_at_once_and_the_connection_answers_after(void)
{
    static Thread s_thread;
    char python[PATH_MAX_LEN];
    char root[PATH_MAX_LEN];
    CliDbConnection connection;
    if (!EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        TEST_IGNORE_MESSAGE("no Python on this machine: SQLite is not opened");
    }
    cli_unity_folder("db_stop", root);
    connection_set(&connection, "lite", "sqlite");
    text_set(connection.file, "slow.db");
    CliDbOpen *const open = EMBED_CALL(cli_db_root.connect, CliDbRootCfg, .root = root, .config = &connection,
                                       .password = EMBED_NULL, .failure = &s_failure);
    TEST_ASSERT_NOT_NULL(open);
    s_thread = (Thread){statement_stopped, open};
    (void)EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_thread);
    const unsigned long long started = clock_milliseconds();
    TEST_ASSERT_EQUAL_UINT(
        JSON_NONE,
        statement_run(open, "WITH RECURSIVE k(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM k) SELECT count(*) FROM k", 0,
                      10ULL));
    CLI_TEST_ASSERT_CONTAINS("interrupt", s_failure.message);
    TEST_ASSERT_LESS_THAN_UINT64(10000ULL, clock_milliseconds() - started);
    const unsigned int found = statement_run(open, "SELECT 1", 0, 10ULL);
    const unsigned int rows = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_json,
                                         .object = found, .name = "rows");
    TEST_ASSERT_EQUAL_STRING(
        "\"1\"", node_written(EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = s_json,
                                         .array = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                             .json_read = s_json, .array = rows, .index = 0u),
                                         .index = 0u)));
    EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = open);
}

void test_a_refused_postgres_connection_stores_no_password_in_a_cell(void)
{
    assert_password_wiped("postgres");
}

void test_a_refused_mysql_connection_stores_no_password_in_a_cell(void)
{
    assert_password_wiped("mysql");
}

void test_every_connection_closed_is_released(void)
{
    char python[PATH_MAX_LEN];
    if (s_lite != EMBED_NULL)
    {
        EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = s_lite);
        s_lite = EMBED_NULL;
    }
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_db_owner));
    TEST_ASSERT_TRUE((mmgr_owner_high_water(g_db_owner) != 0ULL) ||
                     !EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python));
}

// ---- the cases of the first suite test_db_servers ----

static char db_servers_s_out[1u << 18u];

static char db_servers_s_text[512];

static CliDbFailure db_servers_s_failure;

static const Json *db_servers_s_json;

static char s_password[256];

static char s_root[PATH_MAX_LEN];

static CliDbConnection s_connection;

static CliDbOpen *s_open;

// `statement` run on `open`, its answer read into the shared tree: its node, JSON_NONE where it failed
static unsigned int db_servers_statement_run(CliDbOpen *open, const char *statement, int answered)
{
    VerbaLinea out = {db_servers_s_out, EMBED_SIZEOF(db_servers_s_out), 0ULL};
    if (!EMBED_CALL(cli_db_out_failure.run, CliDbOutFailureCfg, .open = open, .statement = statement,
                    .size = CLI_UNITY_LENGTH(statement), .answered = answered, .page = 10ULL, .out = &out,
                    .failure = &db_servers_s_failure))
    {
        return JSON_NONE;
    }
    unsigned int found = JSON_NONE;
    db_servers_s_json = cli_unity_parsed(db_servers_s_out, out.at, &found);
    return found;
}

// the schema's level under `count` names, `type label detail` of each joined by `|` into db_servers_s_text
static const char *children_of(const char *const *path, unsigned int count)
{
    VerbaLinea read = {db_servers_s_out, EMBED_SIZEOF(db_servers_s_out), 0ULL};
    (void)EMBED_CALL(cli_db_out_count.children, CliDbOutCountCfg, .open = s_open, .path_pointer = path, .count = count,
                     .out = &read, .failure = &db_servers_s_failure);
    unsigned int found = JSON_NONE;
    db_servers_s_json = cli_unity_parsed(db_servers_s_out, read.at, &found);
    VerbaLinea line = {db_servers_s_text, EMBED_SIZEOF(db_servers_s_text), 0ULL};
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                          .json_read = db_servers_s_json, .array = found, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int part = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                             .json_read = db_servers_s_json, .array = found, .index = at);
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, cli_unity_member_text(part, "type"));
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, cli_unity_member_text(part, "label"));
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, cli_unity_member_text(part, "detail"));
    }
    (void)mmgr_line_finish(&line);
    return db_servers_s_text;
}

// the connection `name` of `type` at the host and port ORIOR_<server>_ADDRESS names, into s_connection
static void connection_named(const char *name, const char *type, const char *server, unsigned int port,
                             const char *user, const char *database)
{
    memor.set(&(MemoriaCfg){.dst = &s_connection, .val = 0, .bytes = EMBED_SIZEOF(s_connection)});
    memor.cpy(&(MemoriaCfg){.dst = s_connection.name, .src = name, .bytes = CLI_UNITY_LENGTH(name) + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_connection.type, .src = type, .bytes = CLI_UNITY_LENGTH(type) + 1ULL});
    cli_unity_server(server, port, s_connection.host, &s_connection.port);
    memor.cpy(&(MemoriaCfg){.dst = s_connection.user, .src = user, .bytes = CLI_UNITY_LENGTH(user) + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_connection.database, .src = database, .bytes = CLI_UNITY_LENGTH(database) + 1ULL});
}

// PostgreSQL connected with a table of 42 rows, s_open the connection; the test ignored where no password is named or
// no server answers
static void postgres_connected(void)
{
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_PG_PASSWORD",
                    .value_out = s_password, .capacity = EMBED_SIZEOF(s_password)))
    {
        TEST_IGNORE_MESSAGE("ORIOR_PG_PASSWORD names no password");
    }
    cli_unity_folder("db_pg", s_root);
    connection_named("pg", "postgres", "PG", 5432u, "postgres", "postgres");
    s_open = EMBED_CALL(cli_db_root.connect, CliDbRootCfg, .root = s_root, .config = &s_connection,
                        .password = s_password, .failure = &db_servers_s_failure);
    if (s_open == EMBED_NULL)
    {
        TEST_IGNORE_MESSAGE("no PostgreSQL answers");
    }
    (void)db_servers_statement_run(s_open, "DROP TABLE IF EXISTS orior_guard", 1);
    (void)db_servers_statement_run(s_open, "CREATE TABLE orior_guard (n int)", 1);
    (void)db_servers_statement_run(s_open, "INSERT INTO orior_guard SELECT generate_series(1, 42)", 1);
}

// the connection closed and reopened with the guard `guard`
static void postgres_guarded(const char *guard)
{
    postgres_connected();
    EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = s_open);
    s_open = EMBED_NULL;
    s_connection.matters = 1;
    memor.cpy(&(MemoriaCfg){.dst = s_connection.guard, .src = guard, .bytes = CLI_UNITY_LENGTH(guard) + 1ULL});
    s_open = EMBED_CALL(cli_db_root.connect, CliDbRootCfg, .root = s_root, .config = &s_connection,
                        .password = s_password, .failure = &db_servers_s_failure);
    TEST_ASSERT_NOT_NULL(s_open);
}

// MySQL connected with a database of one table, s_open the connection; the test ignored where no password is named or
// no server answers
static void mysql_connected(void)
{
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_MYSQL_PASSWORD",
                    .value_out = s_password, .capacity = EMBED_SIZEOF(s_password)))
    {
        TEST_IGNORE_MESSAGE("ORIOR_MYSQL_PASSWORD names no password");
    }
    cli_unity_folder("db_mysql", s_root);
    connection_named("my", "mysql", "MYSQL", 3306u, "root", "");
    s_open = EMBED_CALL(cli_db_root.connect, CliDbRootCfg, .root = s_root, .config = &s_connection,
                        .password = s_password, .failure = &db_servers_s_failure);
    if (s_open == EMBED_NULL)
    {
        TEST_IGNORE_MESSAGE("no MySQL answers");
    }
    (void)db_servers_statement_run(s_open, "CREATE DATABASE IF NOT EXISTS orior_schema", 1);
    (void)db_servers_statement_run(
        s_open,
        "CREATE TABLE IF NOT EXISTS orior_schema.t (id INT PRIMARY KEY, name VARCHAR(20) NOT NULL, KEY by_name (name))",
        1);
}

static void db_servers_set_up(void)
{
    cli_unity_begun();
    s_open = EMBED_NULL;
}

static void db_servers_tear_down(void)
{
    if (s_open != EMBED_NULL)
    {
        EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = s_open);
    }
}

void test_postgres_reads_the_sessions_zone(void)
{
    postgres_connected();
    VerbaLinea zone = {db_servers_s_text, EMBED_SIZEOF(db_servers_s_text), 0ULL};
    EMBED_CALL(cli_db_out_count.zone, CliDbOutCountCfg, .open = s_open, .out = &zone);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, zone.at);
}

void test_postgres_reads_the_schemas(void)
{
    postgres_connected();
    CLI_TEST_ASSERT_CONTAINS(" public ", children_of(EMBED_NULL, 0u));
}

void test_postgres_reads_a_schemas_tables(void)
{
    static const char *const s_public[1] = {"public"};
    postgres_connected();
    CLI_TEST_ASSERT_CONTAINS("table orior_guard", children_of(s_public, 1u));
}

void test_postgres_reads_a_tables_columns(void)
{
    static const char *const s_table[3] = {"public", "table", "orior_guard"};
    postgres_connected();
    TEST_ASSERT_TRUE(cellul.starts(
        &(CatenaFinitaCfg){.src = children_of(s_table, 3u), .other = "column n integer", .cap = POOL_BYTES}));
}

void test_an_update_of_every_row_prompts_with_its_count(void)
{
    postgres_connected();
    const unsigned int found = db_servers_statement_run(s_open, "UPDATE orior_guard SET n = 0", 0);
    TEST_ASSERT_EQUAL_STRING(
        "42", cli_unity_member_text(EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                               .json_read = db_servers_s_json, .object = found, .name = "confirm"),
                                    "count"));
}

void test_a_connection_that_matters_prompts_before_a_write(void)
{
    postgres_guarded("confirm");
    const unsigned int found = db_servers_statement_run(s_open, "INSERT INTO orior_guard VALUES (1)", 0);
    TEST_ASSERT_EQUAL_STRING(
        "matters", cli_unity_member_text(EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                    .json_read = db_servers_s_json, .object = found, .name = "confirm"),
                                         "why"));
}

void test_a_connection_that_matters_does_not_prompt_before_a_read(void)
{
    postgres_guarded("confirm");
    const unsigned int found = db_servers_statement_run(s_open, "SELECT 1", 0);
    const unsigned int confirm = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                            .json_read = db_servers_s_json, .object = found, .name = "confirm");
    TEST_ASSERT_TRUE((confirm == JSON_NONE) ||
                     EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = db_servers_s_json,
                                .node = confirm, .type = CFG_JSON_NULL));
}

void test_a_read_only_connections_server_refuses_a_write(void)
{
    postgres_guarded("read-only");
    TEST_ASSERT_EQUAL_UINT(JSON_NONE, db_servers_statement_run(s_open, "INSERT INTO orior_guard VALUES (1)", 0));
    TEST_ASSERT_EQUAL_STRING("25006", db_servers_s_failure.code);
}

void test_mysql_reads_the_sessions_zone(void)
{
    mysql_connected();
    VerbaLinea zone = {db_servers_s_text, EMBED_SIZEOF(db_servers_s_text), 0ULL};
    EMBED_CALL(cli_db_out_count.zone, CliDbOutCountCfg, .open = s_open, .out = &zone);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, zone.at);
    (void)db_servers_statement_run(s_open, "DROP DATABASE orior_schema", 1);
}

void test_mysql_reads_the_databases(void)
{
    mysql_connected();
    CLI_TEST_ASSERT_CONTAINS(" orior_schema ", children_of(EMBED_NULL, 0u));
    (void)db_servers_statement_run(s_open, "DROP DATABASE orior_schema", 1);
}

void test_mysql_reads_a_tables_columns_and_indexes(void)
{
    static const char *const s_table[3] = {"orior_schema", "table", "t"};
    mysql_connected();
    const char *const children = children_of(s_table, 3u);
    TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){.src = children, .other = "column id ", .cap = POOL_BYTES}));
    CLI_TEST_ASSERT_CONTAINS("|column name ", children);
    CLI_TEST_ASSERT_CONTAINS("|index by_name ", children);
    CLI_TEST_ASSERT_CONTAINS("|index PRIMARY ", children);
    (void)db_servers_statement_run(s_open, "DROP DATABASE orior_schema", 1);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_db[] = {"test_a_csv_export_writes_every_row_with_its_head",
                                           "test_a_delete_of_every_row_prompts_first_with_its_count_and_does_nothing",
                                           "test_a_failure_reports_error",
                                           "test_a_json_export_writes_each_row_an_object_of_its_columns",
                                           "test_a_later_page_is_read_from_the_run",
                                           "test_a_numbers_column_is_numeric",
                                           "test_a_querys_first_page_comes_the_remainder_waiting",
                                           "test_a_refused_mysql_connection_stores_no_password_in_a_cell",
                                           "test_a_refused_postgres_connection_stores_no_password_in_a_cell",
                                           "test_a_slow_statement_is_stopped_at_once_and_the_connection_answers_after",
                                           "test_a_sqlite_database_opens_with_its_version",
                                           "test_a_statement_that_shapes_the_schema_names_its_object",
                                           "test_a_table_lists_its_columns_and_indexes",
                                           "test_a_transaction_is_open_until_it_is_rolled_back",
                                           "test_an_insert_reports_what_it_did",
                                           "test_each_column_has_its_type_and_default",
                                           "test_each_statement_is_recorded_in_the_history",
                                           "test_each_value_is_written_as_the_window_shows_it",
                                           "test_every_connection_closed_is_released",
                                           "test_the_keychain_stores_a_password_and_forgets_it",
                                           "test_the_schema_is_main",
                                           "test_the_schema_lists_its_objects",
                                           EMBED_NULL};
static const char *const s_fixture_db_servers[] = {"test_postgres_reads_the_sessions_zone",
                                                   "test_postgres_reads_the_schemas",
                                                   "test_postgres_reads_a_schemas_tables",
                                                   "test_postgres_reads_a_tables_columns",
                                                   "test_an_update_of_every_row_prompts_with_its_count",
                                                   "test_a_connection_that_matters_prompts_before_a_write",
                                                   "test_a_connection_that_matters_does_not_prompt_before_a_read",
                                                   "test_a_read_only_connections_server_refuses_a_write",
                                                   "test_mysql_reads_the_sessions_zone",
                                                   "test_mysql_reads_the_databases",
                                                   "test_mysql_reads_a_tables_columns_and_indexes",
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
    if (fixture_holds(s_fixture_db))
    {
        db_set_up();
    }
    if (fixture_holds(s_fixture_db_servers))
    {
        db_servers_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_db))
    {
        db_tear_down();
    }
    if (fixture_holds(s_fixture_db_servers))
    {
        db_servers_tear_down();
    }
}

void test_a_password_past_its_room_opens_nothing_and_says_why(void)
{
    char root[PATH_MAX_LEN];
    static char s_password[NAME_MAX_LEN + 1u];
    CliDbConnection connection;
    cli_unity_folder("db_password_long", root);
    connection_set(&connection, "long", "postgres");
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = connection.host, .src = "127.0.0.1", .cap = NAME_MAX_LEN});
    connection.port = 1u;
    memor.set(&(MemoriaCfg){.dst = s_password, .val = 'p', .bytes = NAME_MAX_LEN});
    TEST_ASSERT_NULL(EMBED_CALL(cli_db_root.connect, CliDbRootCfg, .root = root, .config = &connection,
                                .password = s_password, .failure = &s_failure));
    TEST_ASSERT_EQUAL_STRING(command_line_message("db-open.password-too-long"), s_failure.message);
    // one byte shorter goes on to the server, which port 1 refuses
    s_password[NAME_MAX_LEN - 1u] = '\0';
    TEST_ASSERT_NULL(EMBED_CALL(cli_db_root.connect, CliDbRootCfg, .root = root, .config = &connection,
                                .password = s_password, .failure = &s_failure));
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){
        .src = s_failure.message, .other = command_line_message("db-open.password-too-long"), .cap = POOL_BYTES}));
}
