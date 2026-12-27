// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_sql_does.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/sql_does.c
//
// Its cases come from the first suite test_sql.
//
// test_sql.c: SQL reading: a semicolon in a string, a comment or a dollar quote ends no statement, a trigger's body is
// one statement, the statement at a position is the one around it, what a statement does is read past its comments, a
// write with no where is counted, and a statement that changes the schema names its object
#include "ui/cli/src/databases/sql.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliShaped s_shaped;

// the count `statement` asks for is `required`, EMBED_NULL for none
static void assert_counted(const char *required, const char *statement, unsigned int dialect)
{
    char out[256];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    const int counted = EMBED_CALL(cli_sql_length_dialect.unbounded, CliSqlLengthDialectCfg, .statement = statement,
                                   .length = CLI_UNITY_LENGTH(statement), .dialect = dialect, .out = &line);
    if (required == EMBED_NULL)
    {
        TEST_ASSERT_FALSE(counted);
    }
    else
    {
        TEST_ASSERT_TRUE(counted);
        CLI_TEST_ASSERT_TEXT(required, out, line.at);
    }
}

// what `statement` does
static unsigned int does(const char *statement, unsigned int dialect)
{
    return EMBED_CALL(cli_sql_length.does, CliSqlLengthCfg, .statement = statement,
                      .length = CLI_UNITY_LENGTH(statement), .dialect = dialect);
}

// `statement` read as a change of the schema into s_shaped
static void shaped(const char *statement, unsigned int dialect)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_sql_length.shape, CliSqlLengthCfg, .statement = statement,
                                .length = CLI_UNITY_LENGTH(statement), .dialect = dialect, .shaped = &s_shaped));
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_read_end_its_comment_reads(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_DOES_READS, does("/* x */ SELECT * FROM t", CLI_SQL_POSTGRES));
}

void test_a_write_within_a_with_writes(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_DOES_WRITES,
                           does("with gone as (delete from t returning *) select * from gone", CLI_SQL_POSTGRES));
}

void test_explain_analyze_runs_its_statement(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_DOES_WRITES, does("explain analyze delete from t", CLI_SQL_POSTGRES));
}

void test_explain_alone_does_not_run_its_statement(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_DOES_READS, does("explain delete from t", CLI_SQL_POSTGRES));
}

void test_select_into_makes_a_table(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_DOES_SHAPES, does("select * into copy from t", CLI_SQL_POSTGRES));
}

void test_a_drop_changes_the_schema(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_DOES_SHAPES, does("drop table t", CLI_SQL_MYSQL));
}

void test_begin_opens_a_transaction(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_DOES_TRANSACTION, does("begin", CLI_SQL_SQLITE));
}

void test_a_pragma_that_queries_reads(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_DOES_READS, does("pragma table_info(t)", CLI_SQL_SQLITE));
}

void test_a_setting_is_other(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_DOES_OTHER, does("set search_path = a", CLI_SQL_POSTGRES));
}

void test_an_update_with_no_where_is_counted(void)
{
    assert_counted("SELECT count(*) FROM only t as x", "update only t as x set n = 1", CLI_SQL_POSTGRES);
}

void test_a_where_in_a_subquery_does_not_bound_the_update(void)
{
    assert_counted("SELECT count(*) FROM t", "update t set n = (select max(n) from u where u.k = 1)", CLI_SQL_POSTGRES);
}

void test_an_update_with_a_where_is_not_counted(void)
{
    assert_counted(EMBED_NULL, "update t set n = 1 where k = 2", CLI_SQL_POSTGRES);
}

void test_a_deletes_using_is_counted_with_it(void)
{
    assert_counted("SELECT count(*) FROM s.t, u", "delete from s.t using u returning *", CLI_SQL_POSTGRES);
}

void test_a_delete_with_no_where_is_counted_in_mysql(void)
{
    assert_counted("SELECT count(*) FROM t", "DELETE FROM t", CLI_SQL_MYSQL);
}

void test_a_joined_update_is_counted_in_mysql(void)
{
    assert_counted("SELECT count(*) FROM a join b on a.k = b.k", "update a join b on a.k = b.k set a.n = b.n",
                   CLI_SQL_MYSQL);
}

void test_a_truncate_is_counted(void)
{
    assert_counted("SELECT count(*) FROM t", "truncate table t restart identity", CLI_SQL_POSTGRES);
}

void test_a_truncate_of_many_tables_adds_their_counts(void)
{
    assert_counted("SELECT (SELECT count(*) FROM a) + (SELECT count(*) FROM b)", "truncate a, b", CLI_SQL_POSTGRES);
}

void test_a_where_adjacent_a_string_of_where_bounds_the_delete(void)
{
    assert_counted(EMBED_NULL, "delete from t where 'where' = ''", CLI_SQL_POSTGRES);
}

void test_a_read_is_not_counted(void)
{
    assert_counted(EMBED_NULL, "select 1", CLI_SQL_POSTGRES);
}

void test_a_created_table_is_named(void)
{
    shaped("CREATE TABLE IF NOT EXISTS public.\"Orders\" (id int)", CLI_SQL_POSTGRES);
    TEST_ASSERT_EQUAL_STRING("create", s_shaped.verb);
    TEST_ASSERT_EQUAL_STRING("table", s_shaped.type);
    TEST_ASSERT_EQUAL_STRING("public.\"Orders\"", s_shaped.name);
}

void test_a_created_index_names_its_table(void)
{
    shaped("create unique index concurrently ix on only s.t (a)", CLI_SQL_POSTGRES);
    TEST_ASSERT_EQUAL_STRING("index", s_shaped.type);
    TEST_ASSERT_EQUAL_STRING("ix", s_shaped.name);
    TEST_ASSERT_TRUE(s_shaped.has_on);
    TEST_ASSERT_EQUAL_STRING("s.t", s_shaped.on);
}

void test_a_created_view_is_named(void)
{
    shaped("create or replace materialized view v as select 1", CLI_SQL_POSTGRES);
    TEST_ASSERT_EQUAL_STRING("view", s_shaped.type);
    TEST_ASSERT_EQUAL_STRING("v", s_shaped.name);
}

void test_a_dropped_table_is_named(void)
{
    shaped("drop table if exists `db`.`t`", CLI_SQL_MYSQL);
    TEST_ASSERT_EQUAL_STRING("drop", s_shaped.verb);
    TEST_ASSERT_EQUAL_STRING("`db`.`t`", s_shaped.name);
}

void test_a_truncated_table_is_named(void)
{
    shaped("truncate t", CLI_SQL_POSTGRES);
    TEST_ASSERT_EQUAL_STRING("t", s_shaped.name);
}

void test_a_read_changes_no_schema(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_sql_length.shape, CliSqlLengthCfg, .statement = "select 1", .length = 8ULL,
                                 .dialect = CLI_SQL_POSTGRES, .shaped = &s_shaped));
}
