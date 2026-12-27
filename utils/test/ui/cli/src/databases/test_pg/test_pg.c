// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pg.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/pg.c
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

// the rows of a page recorded, the first values of each, and the bytes they use
#define PG_ROWS 1000u

#define PG_VALUES 4u

#define PG_VALUE 64u

static char s_host[NAME_MAX_LEN];

static unsigned int s_port;

static char s_password[256];

static CliDbFailure s_failure;

static char s_value[PG_ROWS][PG_VALUES][PG_VALUE];

static int s_null[PG_ROWS][PG_VALUES];

static unsigned int s_rows;

static CliPg *s_pg;

static int s_done;

// a row recorded, its first PG_VALUES values
static int row_recorded(const CliDbRowCfg *args)
{
    for (unsigned int at = 0u; (s_rows < PG_ROWS) && (at < args->count) && (at < PG_VALUES); at += 1u)
    {
        s_null[s_rows][at] = args->values[at].null;
        const unsigned long long size = args->values[at].null ? 0ULL : args->values[at].size;
        const unsigned long long copied = (size < PG_VALUE - 1u) ? size : PG_VALUE - 1u;
        memor.cpy(&(MemoriaCfg){
            .dst = s_value[s_rows][at], .src = args->values[at].null ? "" : args->values[at].text, .bytes = copied});
        s_value[s_rows][at][copied] = '\0';
    }
    s_rows += (s_rows < PG_ROWS) ? 1u : 0u;
    return 1;
}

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

// the roles orior_md5 and orior_plain made on the server, and its connection closed
static void roles_created(void)
{
    static const char *const s_setup[6] = {
        "drop role if exists orior_md5",   "drop role if exists orior_plain",
        "set password_encryption = 'md5'", "create role orior_md5 login password 'md5 secret'",
        "reset password_encryption",       "create role orior_plain login password 'plain secret'"};
    server_required();
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        (void)EMBED_CALL(cli_pg_failure_sql.all, CliPgFailureSqlCfg, .pg = s_pg, .sql = s_setup[at],
                         .size = CLI_UNITY_LENGTH(s_setup[at]), .each_row = row_recorded, .context = EMBED_NULL,
                         .failure = &s_failure);
    }
    EMBED_CALL(cli_pg_failure_sql.close, CliPgFailureSqlCfg, .pg = s_pg);
    s_pg = EMBED_NULL;
}

// `user` signs in with `password` and not with another
static void assert_signs_in(const char *user, const char *password)
{
    roles_created();
    CliPg *const signed_in =
        EMBED_CALL(cli_pg_host.connect, CliPgHostCfg, .host = s_host, .port = s_port, .user = user,
                   .password = password, .database = "postgres", .wait = 5000ULL, .failure = &s_failure);
    TEST_ASSERT_NOT_NULL(signed_in);
    EMBED_CALL(cli_pg_failure_sql.close, CliPgFailureSqlCfg, .pg = signed_in);
    CliPg *const wrong =
        EMBED_CALL(cli_pg_host.connect, CliPgHostCfg, .host = s_host, .port = s_port, .user = user,
                   .password = "not it", .database = "postgres", .wait = 5000ULL, .failure = &s_failure);
    if (wrong != EMBED_NULL)
    {
        EMBED_CALL(cli_pg_failure_sql.close, CliPgFailureSqlCfg, .pg = wrong);
    }
    TEST_ASSERT_NULL(wrong);
    TEST_ASSERT_EQUAL_STRING("28P01", s_failure.code);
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

void test_an_md5_user_signs_in_with_its_password_and_not_another(void)
{
    assert_signs_in("orior_md5", "md5 secret");
}

void test_a_cleartext_user_signs_in_with_its_password_and_not_another(void)
{
    assert_signs_in("orior_plain", "plain secret");
}
