// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_db_config.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/db_config.c
//
// Its cases come from the first suite test_db.
//
// test_db.c: databases.json stores each connection by its name, the keychain stores a password and forgets it, a SQLite
// database runs, pages, guards and reads its schema, a slow SQLite statement is stopped, a password is wiped from every
// cell it passes through, and every connection closed is released to the cellblock. The cases on a SQLite database are
// ignored on a machine with no Python
#include "includes/text/messages/messages.h"
#include "ui/cli/src/databases/db_internal.h"
#include "ui/cli/src/databases/db_pane.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 20u];

static CliDbConnection s_prod;

static char s_root[PATH_MAX_LEN];

static char s_names[256];

static char s_error[256];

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

// the names of the connections the tree names, `|` between them, in s_names
static const char *names_listing(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea list_entries = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    (void)EMBED_CALL(cli_db_out_root.list, CliDbOutRootCfg, .root = s_root, .opens = EMBED_NULL, .count = 0u,
                     .out = &list_entries, .err_msg = &err_msg);
    unsigned int list = JSON_NONE;
    const Json *const json = cli_unity_parsed(s_out, list_entries.at, &list);
    VerbaLinea line = {s_names, EMBED_SIZEOF(s_names), 0ULL};
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = list, .index = at) != JSON_NONE;
         at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, cli_unity_member_text(
                                 EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                                 .json_read = json, .array = list, .index = at),
                                            .name = "connection"),
                                 "name"));
    }
    (void)mmgr_line_finish(&line);
    return s_names;
}

// a tree with a SQLite and a Postgres connection stored, the Postgres one in s_prod
static void connections_stored(void)
{
    CliDbConnection lite;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    cli_unity_folder("db_json", s_root);
    connection_set(&lite, "local", "sqlite");
    text_set(lite.file, "data/app.db");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_connection.save, CliDbConnectionCfg, .root = s_root, .connection = &lite,
                                .was = EMBED_NULL, .err_msg = &err_msg));
    connection_set(&s_prod, "prod", "postgres");
    text_set(s_prod.host, "db.example");
    text_set(s_prod.user, "app");
    text_set(s_prod.database, "app");
    text_set(s_prod.ssh, "me@bastion");
    s_prod.matters = 1;
    text_set(s_prod.guard, "read-only");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_connection.save, CliDbConnectionCfg, .root = s_root, .connection = &s_prod,
                                .was = EMBED_NULL, .err_msg = &err_msg));
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_connections_are_stored_each_by_its_name(void)
{
    connections_stored();
    TEST_ASSERT_EQUAL_STRING("local|prod", names_listing());
}

void test_a_name_another_connection_has_is_refused(void)
{
    CliDbConnection renamed;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    connections_stored();
    renamed = s_prod;
    text_set(renamed.name, "local");
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_connection.save, CliDbConnectionCfg, .root = s_root, .connection = &renamed,
                                 .was = "prod", .err_msg = &err_msg));
}

void test_a_connection_renamed_stays_in_its_position(void)
{
    CliDbConnection renamed;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    connections_stored();
    renamed = s_prod;
    text_set(renamed.name, "live");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_connection.save, CliDbConnectionCfg, .root = s_root, .connection = &renamed,
                                .was = "prod", .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("local|live", names_listing());
}

void test_no_password_is_stored_in_the_file(void)
{
    char text[4096];
    char path[PATH_MAX_LEN];
    connections_stored();
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "databases.json", .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)text, EMBED_SIZEOF(text) - 1u);
    text[(size == QRY_MEMBER_UNREAD) ? 0u : size] = '\0';
    CLI_TEST_ASSERT_NOT_CONTAINS("password", text);
}

void test_a_connection_is_removed(void)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    connections_stored();
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_db_root_name.remove, CliDbRootNameCfg, .root = s_root, .name = "local", .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("prod", names_listing());
}

void test_a_connections_account_names_its_server_and_its_tunnel(void)
{
    char account[256];
    VerbaLinea line = {account, EMBED_SIZEOF(account), 0ULL};
    connections_stored();
    EMBED_CALL(cli_db_connection_out_type.account, CliDbConnectionOutTypeCfg, .connection = &s_prod, .out = &line);
    CLI_TEST_ASSERT_TEXT("postgres://app@db.example:5432/app via me@bastion", account, line.at);
}

// the connection that the JSON `text` writes read into `connection`: what the read returns, why into s_error
static int connection_read(const char *text, CliDbConnection *connection)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    unsigned int root = JSON_NONE;
    const Json *const json = cli_unity_parsed(text, CLI_UNITY_LENGTH(text), &root);
    const int got = EMBED_CALL(cli_db_connection_err_msg.connection_get, CliDbConnectionErrMsgCfg,
                               .connection_out = connection, .err_msg = &err_msg, .json = json, .node = root);
    (void)mmgr_line_finish(&err_msg);
    return got;
}

void test_a_connection_setting_past_its_room_is_refused_by_its_name_and_one_that_fits_is_kept(void)
{
    static CliDbConnection s_read;
    TEST_ASSERT_FALSE(connection_read("{\"name\":\"x\",\"type\":\"postgres-postgres\"}", &s_read));
    TEST_ASSERT_EQUAL_STRING("a connection's type is longer than impero holds", s_error);
    TEST_ASSERT_TRUE(connection_read("{\"name\":\"x\",\"type\":\"postgres-postgr\"}", &s_read));
    TEST_ASSERT_EQUAL_STRING("postgres-postgr", s_read.type);
    // a setting of the wrong type still says so
    TEST_ASSERT_FALSE(connection_read("{\"name\":\"x\",\"type\":\"postgres\",\"host\":7}", &s_read));
    TEST_ASSERT_EQUAL_STRING(command_line_message("db-config.connection-setting-wrong-type"), s_error);
    TEST_ASSERT_FALSE(
        connection_read("{\"name\":\"x\",\"type\":\"postgres\",\"guard\":\"read-only-but-longer\"}", &s_read));
    TEST_ASSERT_EQUAL_STRING("a connection's guard is longer than impero holds", s_error);
}
