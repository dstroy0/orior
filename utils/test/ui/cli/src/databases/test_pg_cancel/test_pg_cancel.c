// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pg_cancel.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/pg_cancel.c
//
// Its cases come from the first suite test_pg.
//
// test_pg.c: PostgreSQL: SCRAM gives RFC 7677's proof and signature, a query's rows come a page at a time, a cancel
// stops a statement, and md5 and cleartext passwords sign in where the server requests them. The server tests run where
// PostgreSQL answers at ORIOR_PG_ADDRESS, else on 127.0.0.1:5432, with the password ORIOR_PG_PASSWORD names for the
// user postgres
#include "ui/cli/src/databases/pg.h"
#include "ui/cli/src/databases/pg_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_host[NAME_MAX_LEN];

static unsigned int s_port;

static char s_password[256];

static CliDbFailure s_failure;

static unsigned int s_rows;

static CliPg *s_pg;

static int s_done;

// the connection of the tests, as the user postgres, in s_pg. The call ignores the test where no password exists or
// no server answers
static void server_required(void)
{
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_PG_PASSWORD",
                    .value_out = s_password, .capacity = EMBED_SIZEOF(s_password)))
    {
        TEST_IGNORE_MESSAGE("ORIOR_PG_PASSWORD names no password");
    }
    cli_unity_server("PG", 5432u, s_host, &s_port);
    s_pg = EMBED_CALL(cli_pg_host.connect, CliPgHostCfg, .host = s_host, .port = s_port, .user = "postgres",
                      .password = s_password, .database = "postgres", .wait = 5000ULL, .failure = &s_failure);
    if (s_pg == EMBED_NULL)
    {
        TEST_IGNORE_MESSAGE("no PostgreSQL answers");
    }
}

// the column `at` of the head is `name` of `type`, a number where `numeric`
static void assert_column(unsigned int at, const char *name, const char *type, int numeric)
{
    const CliDbHead *const head = EMBED_CALL(cli_pg_cancel.head, CliPgCancelCfg, .pg_read = s_pg);
    TEST_ASSERT_EQUAL_STRING(name, head->columns[at].name);
    TEST_ASSERT_EQUAL_STRING(type, head->columns[at].type);
    TEST_ASSERT_EQUAL_INT(numeric, head->columns[at].numeric);
}

// a query of 2500 rows of four columns started on the server
static void query_started(void)
{
    static const char s_query[] = "select n, n::text as t, null::int as z, now() as at from generate_series(1, 2500) n";
    server_required();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pg_failure_sql.start, CliPgFailureSqlCfg, .pg = s_pg, .sql = s_query,
                                .size = EMBED_SIZEOF(s_query) - 1u, .failure = &s_failure));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pg_cancel.head, CliPgCancelCfg, .pg_read = s_pg)->rows);
}

void setUp(void)
{
    cli_unity_begun();
    s_pg = EMBED_NULL;
    s_rows = 0u;
    s_done = 0;
}

void tearDown(void)
{
    if (s_pg != EMBED_NULL)
    {
        EMBED_CALL(cli_pg_failure_sql.close, CliPgFailureSqlCfg, .pg = s_pg);
    }
}

void test_the_server_reports_its_version(void)
{
    server_required();
    TEST_ASSERT_NOT_NULL(EMBED_CALL(cli_pg_name.parameter, CliPgNameCfg, .pg_read = s_pg, .name = "server_version"));
}

void test_a_query_releases_its_columns_each_of_its_type(void)
{
    query_started();
    TEST_ASSERT_EQUAL_UINT(4u, EMBED_CALL(cli_pg_cancel.head, CliPgCancelCfg, .pg_read = s_pg)->column_count);
    assert_column(0u, "n", "int4", 1);
    assert_column(1u, "t", "text", 0);
    assert_column(2u, "z", "int4", 1);
    assert_column(3u, "at", "timestamptz", 0);
}

void test_an_open_transaction_is_reported(void)
{
    server_required();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pg_failure_sql.start, CliPgFailureSqlCfg, .pg = s_pg, .sql = "begin", .size = 5ULL,
                                .failure = &s_failure));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_pg_cancel.head, CliPgCancelCfg, .pg_read = s_pg)->rows);
    TEST_ASSERT_EQUAL_CHAR('T', EMBED_CALL(cli_pg_cancel.status, CliPgCancelCfg, .pg_read = s_pg));
}
