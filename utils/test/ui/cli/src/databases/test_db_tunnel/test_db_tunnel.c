// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_db_tunnel.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/db_tunnel.c
//
// Its cases come from the first suite test_db_servers.
//
// test_db_servers.c: database connections on real servers: a PostgreSQL connection that matters guards its writes, a
// tunnel through ssh reaches the server and is down once its ssh ends, and a MySQL connection reads its schema and its
// zone. Each runs where its server and its password are named
#include "ui/cli/src/databases/db.h"
#include "ui/cli/src/databases/db_internal.h"
#include "ui/cli/src/databases/pg.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliDbFailure s_failure;

static char s_password[256];

static CliDbOpen *s_open;

// a row's first value recorded
static int first_value_recorded(const CliDbRowCfg *args)
{
    VerbaLinea *const line = args->context;
    if ((args->count > 0u) && !args->values[0].null)
    {
        mmgr_line_put_n(line, args->values[0].text, args->values[0].size);
    }
    return 1;
}

void setUp(void)
{
    cli_unity_begun();
    s_open = NULL;
}

void tearDown(void)
{
    if (s_open != NULL)
    {
        EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = s_open);
    }
}

void test_a_tunnel_through_ssh_reaches_the_server_and_is_down_once_its_ssh_ends(void)
{
    static CliDbTunnel s_tunnel;
    char ssh[CLI_PATH_MAX_LEN];
    char through[CLI_NAME_MAX_LEN];
    char to[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_PG_PASSWORD",
                    .value_out = s_password, .capacity = sizeof(s_password)) ||
        !EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_TEST_SSH",
                    .value_out = ssh, .capacity = sizeof(ssh)) ||
        !EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_TEST_SSH_HOST",
                    .value_out = through, .capacity = sizeof(through)) ||
        !EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_TEST_SSH_TO",
                    .value_out = to, .capacity = sizeof(to)))
    {
        TEST_IGNORE_MESSAGE("no ssh or password is named for the tests");
    }
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_SSH", .value = ssh));
    char host[CLI_NAME_MAX_LEN];
    unsigned int port = 0u;
    cli_unity_server("PG", 5432u, host, &port);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_host_internal.tunnel_open, CliDbHostCtx, .tunnel = &s_tunnel, .through = through,
                                .host = to, .port = port, .failure = &s_failure));
    CliPg *const pg =
        EMBED_CALL(cli_pg_host.connect, CliPgHostCfg, .host = "127.0.0.1", .port = s_tunnel.port, .user = "postgres",
                   .password = s_password, .database = "postgres", .wait = 5000ULL, .failure = &s_failure);
    TEST_ASSERT_NOT_NULL(pg);
    char value[64];
    VerbaLinea line = {value, sizeof(value), 0ULL};
    static const char s_through[] = "select 'through ssh'";
    const int answered = EMBED_CALL(cli_pg_failure_sql.all, CliPgFailureSqlCfg, .pg = pg, .sql = s_through,
                                    .size = sizeof(s_through) - 1u, .each_row = first_value_recorded, .context = &line,
                                    .failure = &s_failure);
    EMBED_CALL(cli_pg_failure_sql.close, CliPgFailureSqlCfg, .pg = pg);
    TEST_ASSERT_TRUE_MESSAGE(answered, s_failure.message);
    CLI_TEST_ASSERT_TEXT("through ssh", value, line.at);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_host_internal.tunnel_alive, CliDbHostCtx, .tunnel = &s_tunnel));
    EMBED_CALL(cli_cols_internal.spawn_kill, CliColsCtx, .spawned_read = &s_tunnel.child);
    (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &s_tunnel.child);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_host_internal.tunnel_alive, CliDbHostCtx, .tunnel = &s_tunnel));
    EMBED_CALL(cli_db_host_internal.tunnel_close, CliDbHostCtx, .tunnel = &s_tunnel);
    char nobody[CLI_NAME_MAX_LEN + 8u];
    VerbaLinea named = {nobody, sizeof(nobody), 0ULL};
    mmgr_line_put(&named, "nobody@");
    mmgr_line_put(&named, through);
    (void)mmgr_line_finish(&named);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_host_internal.tunnel_open, CliDbHostCtx, .tunnel = &s_tunnel, .through = nobody,
                                 .host = to, .port = port, .failure = &s_failure));
    CLI_TEST_ASSERT_CONTAINS("ended", s_failure.message);
}
