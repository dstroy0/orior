// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_wire.h: the data that the PostgreSQL and MySQL connections share. A failure that a server reports, and the
// columns of a result. Also the start of a statement, and the values of each row as the server writes them (db_wire.c)
#ifndef DB_WIRE_H
#define DB_WIRE_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliDbWireCfg CliDbWireCfg;
typedef struct CliDbWireOutCfg CliDbWireOutCfg;

// the bytes of each field of a failure, and the max columns that a result has, as PostgreSQL's 1664 targets. Also the
// bytes of a column's type name, and of the tag that a statement ended with
#define CLI_DB_FIELD 2048u
#define CLI_DB_COLUMNS 1664u
#define CLI_DB_TYPE 64u
#define CLI_DB_TAG 512u

// What a server reported went wrong, in its own fields: the place in the statement it names, counted in characters from
// 1, or 0. `broken` is 1 where the connection broke, and the next statement must open a new connection
typedef struct
{
    char message[CLI_DB_FIELD];
    char code[64];
    char detail[CLI_DB_FIELD];
    char hint[CLI_DB_FIELD];
    unsigned long long position;
    int broken;
} CliDbFailure;

// A column of a result: its name, its type's name, and whether its values are numbers, drawn to the right
typedef struct
{
    char name[NAME_MAX_LEN];
    char type[CLI_DB_TYPE];
    int numeric;
} CliDbColumn;

// How a statement began: with rows to read in its columns, or done with the tag the server gave
typedef struct
{
    int rows;
    CliDbColumn columns[CLI_DB_COLUMNS];
    unsigned int column_count;
    char tag[CLI_DB_TAG];
} CliDbHead;

// A value of a row, `size` bytes of its text as the server wrote it, or EMBED_NULL
typedef struct
{
    const char *text;
    unsigned long long size;
    int null;
} CliDbValue;

typedef struct
{
    void *context;
    const CliDbValue *values;
    unsigned int count;
} CliDbRowCfg;

// a row read, `count` values of it, passed on: 1 to read on, 0 to stop
typedef int (*CliDbRowFn)(const CliDbRowCfg *args);

// a failure of nothing but `message`, cut to the bytes of the field, and `broken`
void cli_db_failure_set(const CliDbWireCfg *args);
// a failure written as the reader reads it: its message, and its code after it. Then its detail and its hint, each on a
// line of its own
void cli_db_failure_write(const CliDbWireOutCfg *args);

struct CliDbWireCfg
{
    CliDbFailure *failure;
    const char *message;
    int broken;
};

struct CliDbWireOutCfg
{
    const CliDbFailure *failure_read;
    VerbaLinea *out;
};

typedef struct
{
    void (*db_failure_set)(const CliDbWireCfg *args);
} CliDbWireNs;
EMBED_TABLE_LAYOUT(CliDbWireNs, db_failure_set);
EMBED_TABLE_STORAGE CliDbWireNs cli_db_wire EMBED_UNUSED = {
    .db_failure_set = cli_db_failure_set,
};

typedef struct
{
    void (*db_failure_write)(const CliDbWireOutCfg *args);
} CliDbWireOutNs;
EMBED_TABLE_LAYOUT(CliDbWireOutNs, db_failure_write);
EMBED_TABLE_STORAGE CliDbWireOutNs cli_db_wire_out EMBED_UNUSED = {
    .db_failure_write = cli_db_failure_write,
};

#endif
