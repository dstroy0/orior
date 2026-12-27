// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pg_rows.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/pg_rows.c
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

// What stops a statement, sent from its own thread once 400 milliseconds passed, and whether it was sent
typedef struct
{
    CliPgCancel cancel;
    int sent;
} PgStopper;

static char s_host[NAME_MAX_LEN];

static unsigned int s_port;

static char s_password[256];

static CliDbFailure s_failure;

static char s_value[PG_ROWS][PG_VALUES][PG_VALUE];

static int s_null[PG_ROWS][PG_VALUES];

static unsigned int s_rows;

static CliPg *s_pg;

static int s_done;

static char s_tag[CLI_DB_TAG];

static PgStopper s_cancel_thread = {{"", 0u, 0u, {0u}, 0u}, 0};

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

// a query of 2500 rows of four columns started on the server
static void query_started(void)
{
    static const char s_query[] = "select n, n::text as t, null::int as z, now() as at from generate_series(1, 2500) n";
    server_required();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pg_failure_sql.start, CliPgFailureSqlCfg, .pg = s_pg, .sql = s_query,
                                .size = EMBED_SIZEOF(s_query) - 1u, .failure = &s_failure));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pg_cancel.head, CliPgCancelCfg, .pg_read = s_pg)->rows);
}

// the next page of a thousand rows read
static void page_read(void)
{
    s_rows = 0u;
    (void)EMBED_CALL(cli_pg_failure.rows, CliPgFailureCfg, .pg = s_pg, .count = 1000ULL, .each_row = row_recorded,
                     .context = EMBED_NULL, .done = &s_done, .tag = s_tag, .failure = &s_failure);
}

// the cancel sent after 400 milliseconds
static void cancel_sent(void *context)
{
    PgStopper *const cancel_thread = context;
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 400u);
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int sent =
        EMBED_CALL(cli_pg.cancel_send, CliPgCfg, .cancel_read = &cancel_thread->cancel, .err_msg = &err_msg);
    cancel_thread->sent = sent ? 1 : -1;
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

void test_a_page_of_rows_comes_and_the_remainder_wait(void)
{
    query_started();
    page_read();
    TEST_ASSERT_EQUAL_UINT(1000u, s_rows);
    TEST_ASSERT_FALSE(s_done);
}

void test_a_pages_rows_come_in_order(void)
{
    query_started();
    page_read();
    TEST_ASSERT_EQUAL_STRING("1000", s_value[999][0]);
}

void test_a_null_is_read_as_null(void)
{
    query_started();
    page_read();
    TEST_ASSERT_TRUE(s_null[0][2]);
}

void test_a_time_with_a_zone_has_its_offset(void)
{
    query_started();
    page_read();
    const int plus = cellul.chr(&(CatenaFinitaCfg){.src = s_value[0][3], .cap = POOL_BYTES, .byte = '+'}) != EMBED_NULL;
    const int minus =
        cellul.chr(&(CatenaFinitaCfg){.src = s_value[0][3], .cap = POOL_BYTES, .byte = '-'}) != EMBED_NULL;
    TEST_ASSERT_TRUE(plus || minus);
}

void test_the_next_page_follows_on(void)
{
    query_started();
    page_read();
    page_read();
    TEST_ASSERT_EQUAL_STRING("1001", s_value[0][0]);
}

void test_the_last_page_ends_with_the_statements_tag(void)
{
    query_started();
    page_read();
    page_read();
    page_read();
    TEST_ASSERT_TRUE(s_done);
    TEST_ASSERT_EQUAL_STRING("SELECT 2500", s_tag);
}

void test_a_failure_releases_the_servers_code(void)
{
    server_required();
    TEST_ASSERT_FALSE(EMBED_CALL(cli_pg_failure_sql.start, CliPgFailureSqlCfg, .pg = s_pg, .sql = "select 1/0",
                                 .size = 10ULL, .failure = &s_failure));
    TEST_ASSERT_EQUAL_STRING("22012", s_failure.code);
}

void test_a_closed_transaction_is_reported(void)
{
    server_required();
    (void)EMBED_CALL(cli_pg_failure_sql.start, CliPgFailureSqlCfg, .pg = s_pg, .sql = "begin", .size = 5ULL,
                     .failure = &s_failure);
    (void)EMBED_CALL(cli_pg_failure_sql.start, CliPgFailureSqlCfg, .pg = s_pg, .sql = "rollback", .size = 8ULL,
                     .failure = &s_failure);
    TEST_ASSERT_EQUAL_CHAR('I', EMBED_CALL(cli_pg_cancel.status, CliPgCancelCfg, .pg_read = s_pg));
}

void test_a_cancel_stops_a_statement_and_the_connection_answers_after_it(void)
{
    static Thread s_thread = {cancel_sent, &s_cancel_thread};
    server_required();
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_pg_cancel.canceller, CliPgCancelCfg, .pg_read = s_pg, .cancel = &s_cancel_thread.cancel));
    TEST_ASSERT_TRUE(EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_thread));
    (void)EMBED_CALL(cli_pg_failure_sql.start, CliPgFailureSqlCfg, .pg = s_pg, .sql = "select pg_sleep(30)",
                     .size = 19ULL, .failure = &s_failure);
    const int rows = EMBED_CALL(cli_pg_cancel.head, CliPgCancelCfg, .pg_read = s_pg)->rows;
    const int stopped =
        rows && !EMBED_CALL(cli_pg_failure.rows, CliPgFailureCfg, .pg = s_pg, .count = 10ULL, .each_row = row_recorded,
                            .context = EMBED_NULL, .done = &s_done, .tag = s_tag, .failure = &s_failure);
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    int sent = 0;
    while ((sent == 0) && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
        sent = s_cancel_thread.sent;
    }
    TEST_ASSERT_TRUE(stopped);
    TEST_ASSERT_EQUAL_INT(1, sent);
    TEST_ASSERT_EQUAL_STRING("57014", s_failure.code);
    s_rows = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pg_failure_sql.all, CliPgFailureSqlCfg, .pg = s_pg, .sql = "select 'it''s'",
                                .size = 14ULL, .each_row = row_recorded, .context = EMBED_NULL, .failure = &s_failure));
    TEST_ASSERT_EQUAL_UINT(1u, s_rows);
    TEST_ASSERT_EQUAL_STRING("it's", s_value[0][0]);
}
