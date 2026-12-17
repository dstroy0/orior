// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_sql.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/sql.c
//
// Its cases come from the first suite test_sql.
//
// test_sql.c: SQL reading: a semicolon in a string, a comment or a dollar quote ends no statement, a trigger's body is
// one statement, the statement at a position is the one around it, what a statement does is read past its comments, a
// write with no where is counted, and a statement that changes the schema names its object
#include "ui/cli/src/databases/sql.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_positions[] = "select 1;\n\n-- note\nselect 2; -- after\nselect\n  3";

// The statements of a text, `|` between them
typedef struct
{
    const char *text;
    VerbaLinea line;
    unsigned int count;
} SqlStatements;

// a statement appended to the others
static void statement_recorded(const CliEachSpanCfg *args)
{
    SqlStatements *const statements = args->context;
    mmgr_line_put(&statements->line, (statements->count > 0u) ? "|" : "");
    mmgr_line_put_n(&statements->line, statements->text + args->span.start, args->span.end - args->span.start);
    statements->count += 1u;
}

// the statements of `text` in `dialect` are `required`
static void assert_statements(const char *required, const char *text, unsigned int dialect)
{
    char out[512];
    SqlStatements statements = {text, {out, sizeof(out), 0ULL}, 0u};
    EMBED_CALL(cli_sql_text_length.statements, CliSqlTextLengthCfg, .text = text, .length = CLI_UNITY_LENGTH(text),
               .dialect = dialect, .each = statement_recorded, .context = &statements);
    CLI_TEST_ASSERT_TEXT(required, out, statements.line.at);
}

// the statement at `at` of the sample is `required`, the empty string for none
static void assert_statement_at(const char *required, unsigned long long at)
{
    char out[64];
    CliSqlSpan span;
    VerbaLinea line = {out, sizeof(out), 0ULL};
    if (EMBED_CALL(cli_sql_text.statement_at, CliSqlTextCfg, .text = s_positions, .length = sizeof(s_positions) - 1u,
                   .at_value = at, .dialect = CLI_SQL_POSTGRES, .span = &span))
    {
        mmgr_line_put_n(&line, s_positions + span.start, span.end - span.start);
    }
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(required, out);
}

// the position of `needle` in the sample
static unsigned long long position_of(const char *needle)
{
    // the needle lies in the sample, at or past its start
    return (unsigned long long)(cellul.find(&(CatenaFinitaCfg){.src = s_positions,
                                                               .cap = CLI_POOL_BYTES,
                                                               .other = needle,
                                                               .other_cap = CLI_POOL_BYTES}) -
                                s_positions);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_semicolon_in_a_string_a_comment_or_a_dollar_quote_ends_no_statement(void)
{
    assert_statements("select ';'|select $f$ a; b $f$|select E'it\\'s; ok'",
                      "select ';' -- a; comment\n; /* x; /* y; */ z; */ select $f$ a; b $f$ ; select E'it\\'s; ok'",
                      CLI_SQL_POSTGRES);
}

void test_a_semicolon_in_mysqls_quotes_and_comments_ends_no_statement(void)
{
    assert_statements("select 'it\\'s; ok'|select `a;b` from t",
                      "select 'it\\'s; ok' # a; comment\n; select `a;b` from t", CLI_SQL_MYSQL);
}

void test_a_semicolon_in_sqlites_quotes_ends_no_statement(void)
{
    assert_statements("select [a;b] from t|select \"c;d\"", "select [a;b] from t; select \"c;d\"", CLI_SQL_SQLITE);
}

void test_a_triggers_body_is_one_statement(void)
{
    assert_statements(
        "create trigger t after insert on a begin insert into b values (1); update c set n = n + 1; end|select 1",
        "create trigger t after insert on a begin insert into b values (1); update c set n = n + 1; end; select 1",
        CLI_SQL_SQLITE);
}

void test_a_routines_body_is_one_statement(void)
{
    static const char s_text[] =
        "CREATE PROCEDURE p() BEGIN IF 1 THEN SELECT 1; END IF; SELECT CASE WHEN 1 THEN 2 END; END; SELECT 2";
    char out[512];
    SqlStatements statements = {s_text, {out, sizeof(out), 0ULL}, 0u};
    EMBED_CALL(cli_sql_text_length.statements, CliSqlTextLengthCfg, .text = s_text, .length = sizeof(s_text) - 1u,
               .dialect = CLI_SQL_MYSQL, .each = statement_recorded, .context = &statements);
    TEST_ASSERT_EQUAL_UINT(2u, statements.count);
}

void test_the_statement_at_a_position(void)
{
    assert_statement_at("select 1", position_of("1"));
}

void test_the_statement_just_end_its_end(void)
{
    assert_statement_at("select 1", position_of("1;") + 2u);
}

void test_no_statement_on_a_blank_line(void)
{
    assert_statement_at("", position_of("\n\n") + 1u);
}

void test_no_statement_in_a_comment_of_its_own(void)
{
    assert_statement_at("", position_of("note"));
}

void test_a_comment_after_a_statement_belongs_to_it(void)
{
    assert_statement_at("select 2", position_of("after"));
}

void test_the_last_statement_at_the_texts_end(void)
{
    assert_statement_at("select\n  3", sizeof(s_positions) - 1u);
}

void test_a_statements_tokens_are_read_into_a_cell_of_their_count_and_the_cell_given_back(void)
{
    CliSqlTokens tokens = {NULL, 0u};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_sql_text_length_dialect.tokens, CliSqlTextLengthDialectCfg,
                                .text = "select 1 from t", .length = 15ULL, .dialect = CLI_SQL_POSTGRES,
                                .tokens = &tokens));
    TEST_ASSERT_NOT_NULL(tokens.at);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(4u, tokens.count);
    TEST_ASSERT_EQUAL_UINT64(0ULL, tokens.at[0].start);
    EMBED_CALL(cli_sql_text_length_dialect.tokens_free, CliSqlTextLengthDialectCfg, .tokens = &tokens);
    TEST_ASSERT_NULL(tokens.at);
}
