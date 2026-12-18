// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sql.h: SQL as the database window reads it before it runs. The file sql.c reads tokens and statements, and sql_does.c
// what a statement does. That is the statements of a text, and the one that a place in it is in. Also whether one
// writes, and an UPDATE or a DELETE that reaches every row of its table. Last, the object that a statement that changes
// the schema names.
//
// The text's tokens are the leaves that the SQL grammar plugin's walk saves, begun in the state of the dialect that the
// database writes. That is PostgreSQL's dollar quotes, its `E''` strings, and its nested comments. Also MySQL's `#`
// comments, its backslash escapes and its backquoted names, and SQLite's names in brackets. A semicolon does not end a
// statement inside a string, a quoted name, a comment, or a dollar quote. Nor does it end one inside the BEGIN and END
// of a trigger's or a routine's body
#ifndef SQL_H
#define SQL_H
#include "../../../../includes/command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliSqlTextCfg CliSqlTextCfg;
typedef struct CliSqlTextLengthCfg CliSqlTextLengthCfg;
typedef struct CliSqlTextLengthDialectCfg CliSqlTextLengthDialectCfg;
typedef struct CliSqlLengthCfg CliSqlLengthCfg;
typedef struct CliSqlLengthDialectCfg CliSqlLengthDialectCfg;
typedef struct CliSqlCfg CliSqlCfg;

// the SQL each database writes
enum
{
    CLI_SQL_POSTGRES,
    CLI_SQL_MYSQL,
    CLI_SQL_SQLITE
};

// a token's types: a bare word, a quoted name, a string, a number, and any other mark
enum
{
    CLI_SQL_WORD,
    CLI_SQL_NAME,
    CLI_SQL_TEXT,
    CLI_SQL_NUMBER,
    CLI_SQL_MARK
};

// what a statement does: reads and changes nothing, changes rows, or changes the schema. Also begins, commits or rolls
// back a transaction, or anything else, as a setting or a database chosen
enum
{
    CLI_DOES_READS,
    CLI_DOES_WRITES,
    CLI_DOES_SHAPES,
    CLI_DOES_TRANSACTION,
    CLI_DOES_OTHER
};

// A token: its type and where it starts and ends in the text
typedef struct
{
    unsigned int type;
    unsigned long long start;
    unsigned long long end;
} CliSqlToken;

// A text's tokens, spaces and comments left out, in a cell of their count, and how many
typedef struct
{
    CliSqlToken *at;
    unsigned int count;
} CliSqlTokens;

// A statement of a text: where it starts and ends, past the spaces and comments around it and before its semicolon
typedef struct
{
    unsigned long long start;
    unsigned long long end;
} CliSqlSpan;

// The object that a statement that changes the schema names: what it does to it, and its type and its name as written.
// For an index or a trigger, also the table that it is on, where `has_on` is 1
typedef struct
{
    char verb[CLI_NAME_MAX_LEN];
    char type[CLI_NAME_MAX_LEN];
    char name[CLI_PATH_MAX_LEN];
    char on[CLI_PATH_MAX_LEN];
    int has_on;
} CliShaped;

// the dialect a database's name writes: mysql and mariadb, sqlite, and PostgreSQL's for any other
unsigned int cli_sql_dialect(const CliSqlCfg *args);
// the tokens of `length` bytes of `text`, read off the leaves of the SQL grammar's walk, begun in the dialect's state.
// They go into `tokens`, in a cell of their count. 1, or 0 where the grammar or the cells refuse the text
int cli_sql_tokens(const CliSqlTextLengthDialectCfg *args);
// the cell of the tokens given back
void cli_sql_tokens_free(const CliSqlTextLengthDialectCfg *args);
typedef struct
{
    void *context;
    CliSqlSpan span;
} CliEachSpanCfg;

// each statement of a text passed to `each` in order
void cli_sql_statements(const CliSqlTextLengthCfg *args);
// the statement of a text that the place `at` is in, into `span`. That is within it, at its semicolon, or after it on
// its last line with nothing but spaces and a comment between. 1, or 0 where the place is in no statement, on a blank
// line or in a comment of its own
int cli_sql_statement_at(const CliSqlTextCfg *args);
// what a statement does (sql_does.c)
unsigned int cli_sql_does(const CliSqlLengthCfg *args);
// whether a run of the statement changes anything that the database stores
int cli_sql_changes(const CliSqlLengthCfg *args);
// the query that counts the rows that the statement reaches, into `out`. That is where it is an UPDATE or a DELETE with
// no WHERE at its own level, or a TRUNCATE. 1, or 0 where it is none
int cli_sql_unbounded(const CliSqlLengthDialectCfg *args);
// the object that a statement that shapes one makes, changes or drops. 1, or 0 where it shapes none
int cli_sql_shape(const CliSqlLengthCfg *args);

struct CliSqlTextCfg
{
    const char *text;
    unsigned long long length;
    unsigned int dialect;
    unsigned long long at_value;
    CliSqlSpan *span;
};

struct CliSqlTextLengthCfg
{
    const char *text;
    unsigned long long length;
    unsigned int dialect;
    void (*each)(const CliEachSpanCfg *args);
    void *context;
};

struct CliSqlTextLengthDialectCfg
{
    const char *text;
    unsigned long long length;
    unsigned int dialect;
    CliSqlTokens *tokens;
};

struct CliSqlLengthCfg
{
    unsigned long long length;
    unsigned int dialect;
    const char *statement;
    CliShaped *shaped;
};

struct CliSqlLengthDialectCfg
{
    unsigned long long length;
    unsigned int dialect;
    const char *statement;
    VerbaLinea *out;
};

struct CliSqlCfg
{
    const char *name;
};

typedef struct
{
    unsigned int (*dialect)(const CliSqlCfg *args);
} CliSqlNs;
EMBED_TABLE_LAYOUT(CliSqlNs, dialect);
EMBED_TABLE_STORAGE CliSqlNs cli_sql EMBED_UNUSED = {
    .dialect = cli_sql_dialect,
};

typedef struct
{
    int (*tokens)(const CliSqlTextLengthDialectCfg *args);
    void (*tokens_free)(const CliSqlTextLengthDialectCfg *args);
} CliSqlTextLengthDialectNs;
EMBED_TABLE_LAYOUT(CliSqlTextLengthDialectNs, tokens, tokens_free);
EMBED_TABLE_STORAGE CliSqlTextLengthDialectNs cli_sql_text_length_dialect EMBED_UNUSED = {
    .tokens = cli_sql_tokens,
    .tokens_free = cli_sql_tokens_free,
};

typedef struct
{
    void (*statements)(const CliSqlTextLengthCfg *args);
} CliSqlTextLengthNs;
EMBED_TABLE_LAYOUT(CliSqlTextLengthNs, statements);
EMBED_TABLE_STORAGE CliSqlTextLengthNs cli_sql_text_length EMBED_UNUSED = {
    .statements = cli_sql_statements,
};

typedef struct
{
    int (*statement_at)(const CliSqlTextCfg *args);
} CliSqlTextNs;
EMBED_TABLE_LAYOUT(CliSqlTextNs, statement_at);
EMBED_TABLE_STORAGE CliSqlTextNs cli_sql_text EMBED_UNUSED = {
    .statement_at = cli_sql_statement_at,
};

typedef struct
{
    unsigned int (*does)(const CliSqlLengthCfg *args);
    int (*changes)(const CliSqlLengthCfg *args);
    int (*shape)(const CliSqlLengthCfg *args);
} CliSqlLengthNs;
EMBED_TABLE_LAYOUT(CliSqlLengthNs, does, changes, shape);
EMBED_TABLE_STORAGE CliSqlLengthNs cli_sql_length EMBED_UNUSED = {
    .does = cli_sql_does,
    .changes = cli_sql_changes,
    .shape = cli_sql_shape,
};

typedef struct
{
    int (*unbounded)(const CliSqlLengthDialectCfg *args);
} CliSqlLengthDialectNs;
EMBED_TABLE_LAYOUT(CliSqlLengthDialectNs, unbounded);
EMBED_TABLE_STORAGE CliSqlLengthDialectNs cli_sql_length_dialect EMBED_UNUSED = {
    .unbounded = cli_sql_unbounded,
};

#endif
