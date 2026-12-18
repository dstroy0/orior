// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db.h: the connections of the database window. That is the ones that a tree names in databases.json at its top folder,
// each a PostgreSQL, a MySQL or MariaDB, or a SQLite database. Each opens as two links: one runs the reader's
// statements, and one reads the schema, and neither waits on the other.
//
// The files pg.h and mysql.h hold PostgreSQL and MySQL. The code reads SQLite through the sqlite3 module of the tree's
// Python, in a process of its own. That process takes one statement at a time, and stops one on request. A password
// goes to the system's keychain, and never to a file.
//
// A connection through ssh goes through the system's ssh with the reader's own config, keys and agent, or the ssh that
// ORIOR_SSH names. A tree on another machine does the same. The code makes a link whose connection broke again,
// tunnel and all, at the next statement.
//
// The code buffers a statement's rows as it reads them, a page at a time as the grid asks for them. The rest wait in
// the server. An export writes the rows buffered, and reads the rest from the same run. Before a statement runs, an
// UPDATE or a DELETE with no WHERE, or a TRUNCATE, asks to confirm. It gives the count of the rows that it would reach,
// on every connection.
//
// On a connection marked as one that matters, a statement that writes asks to confirm. Else, as the reader sets it, the
// connection opens read-only and the server refuses a write. The code records each statement run in its connection's
// history in orior's own folder. The code writes what a call gives as JSON, as the window reads it. The sources are
// these (db_config.c, db_open.c, db_link.c, db_lite.c, db_lite_shim.c, db_tunnel.c, db_run.c, db_results.c,
// db_export.c, db_children.c, db_history.c, windows_keychain.c, posix_keychain.c, linux_keychain.c, macos_keychain.c)
#ifndef DB_H
#define DB_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "db_wire.h"
#include "embed_dispatch_layout.h"

typedef struct CliDbOutCfg CliDbOutCfg;
typedef struct CliDbOutFailureCfg CliDbOutFailureCfg;
typedef struct CliDbOutCountCfg CliDbOutCountCfg;
typedef struct CliDbOutRootCfg CliDbOutRootCfg;
typedef struct CliDbOutFailureOpenCfg CliDbOutFailureOpenCfg;
typedef struct CliDbOutSizeCfg CliDbOutSizeCfg;
typedef struct CliDbRootCfg CliDbRootCfg;
typedef struct CliDbConnectionErrMsgCfg CliDbConnectionErrMsgCfg;
typedef struct CliDbRootNameCfg CliDbRootNameCfg;
typedef struct CliDbConnectionCfg CliDbConnectionCfg;
typedef struct CliDbConnectionOutTypeCfg CliDbConnectionOutTypeCfg;
typedef struct CliDbErrMsgCfg CliDbErrMsgCfg;
typedef struct CliDbCfg CliDbCfg;

// A connection that a tree names: its name, its type, postgres, mysql or sqlite, and its host, port, user and database.
// Also a SQLite database's file, by its path in the tree or whole. Also the machine that a tunnel to the server goes
// through, as ssh names it. Also whether it is one that matters, whose writes have a guard, and how, read-only or
// confirm
typedef struct
{
    char name[CLI_NAME_MAX_LEN];
    char type[16];
    char host[CLI_NAME_MAX_LEN];
    unsigned int port;
    char user[CLI_NAME_MAX_LEN];
    char database[CLI_NAME_MAX_LEN];
    char file[CLI_PATH_MAX_LEN];
    char ssh[CLI_NAME_MAX_LEN];
    int matters;
    char guard[16];
} CliDbConnection;

// A connection open: its links, its tunnel and the rows it buffers
typedef struct CliDbOpen CliDbOpen;

// the port that a connection's server listens at, its type's own where it names none (db_config.c)
unsigned int cli_db_port(const CliDbConnectionOutTypeCfg *args);
// the account that the keychain stores its password by, into `out` (db_config.c)
void cli_db_account(const CliDbConnectionOutTypeCfg *args);
// the connection that a tree names `name`, into `connection`: 1, or 0 with why given (db_config.c)
int cli_db_by_name(const CliDbRootNameCfg *args);
// the connection object `node` of `json`, read into `connection`: 1, or 0 with why given (db_config.c)
int cli_db_connection_get(const CliDbConnectionErrMsgCfg *args);
// the connection stored in databases.json in place of the one of its name, or of `was` where the reader renames it: 1,
// or 0 with why given (db_config.c)
int cli_db_save(const CliDbConnectionCfg *args);
// the connection `name` taken out of databases.json, and its password out of the keychain: 1, or 0 with why given
// (db_config.c)
int cli_db_remove(const CliDbRootNameCfg *args);
// what the window shows of each connection, written into `out`: its settings and whether it is open, with its
// transaction's state and its session's zone. The open connections are `opens`, `count` of them. 1, or 0 with why given
// (db_config.c)
int cli_db_list(const CliDbOutRootCfg *args);

// the two links of `config` opened, signed in with `password`, or with the one that the keychain stores where it is
// NULL. Returns the connection, or NULL with the failure into `failure` (db_open.c)
CliDbOpen *cli_db_connect(const CliDbRootCfg *args);
// the connection's links and its tunnel ended, and the connection let go (db_open.c)
void cli_db_close(const CliDbErrMsgCfg *args);
// the connection's name (db_open.c)
const char *cli_db_name(const CliDbCfg *args);
// its server's version (db_open.c)
const char *cli_db_version(const CliDbCfg *args);
// its transaction's state on the query link, busy where a statement holds it (db_open.c)
const char *cli_db_transaction(const CliDbErrMsgCfg *args);
// the zone that the session reads times in, into `out` (db_open.c)
void cli_db_zone(const CliDbOutCountCfg *args);

// the `size` bytes of `statement` run, with a confirm first where it must and the reader has not `answered`. Its first
// `page` rows or what it did go into `out`. 1, or 0 with the failure into `failure` (db_run.c)
int cli_db_run(const CliDbOutFailureCfg *args);
// the rows buffered from `from`, `count` of them, read from the run where the code did not buffer them yet. 1, or 0
// with the failure into `failure` (db_results.c)
int cli_db_rows(const CliDbOutFailureOpenCfg *args);
// the rows buffered, then the rest that the run gives, written to `path` as csv, tsv or json lines. The code passes
// `progress` how many it wrote after each 4096 that it reads on. 1, or 0 with the failure into `failure` (db_export.c)
int cli_db_export(const CliDbOutCfg *args);

// the statement that runs, stopped: 1, or 0 with why given (db_open.c)
int cli_db_stop(const CliDbErrMsgCfg *args);
// the read of the schema, stopped: 1, or 0 with why given (db_open.c)
int cli_db_stop_read_state(const CliDbErrMsgCfg *args);

// the level of the schema under `path`, `count` names, written into `out`. That is the schemas or databases at the top,
// a schema's objects under it, and a table's columns, indexes, keys and triggers under it. 1, or 0 with the failure
// into `failure` (db_children.c)
int cli_db_children(const CliDbOutCountCfg *args);

// the statements run on the connection, the newest first, written into `out` (db_history.c)
void cli_db_history(const CliDbOutCountCfg *args);
// the span that the statement of `size` bytes of `text` takes at `offset`, counted in characters as the editor counts
// them, as [start, end]. That is null where the place is in no statement (db_history.c)
void cli_db_statement_at(const CliDbOutSizeCfg *args);
// each statement of `text` by its span in characters (db_history.c)
void cli_db_statements(const CliDbOutSizeCfg *args);

struct CliDbOutCfg
{
    VerbaLinea *out;
    CliDbFailure *failure;
    CliDbOpen *open;
    const char *path;
    const char *format;
    void (*progress)(const CliEachWrittenCfg *args);
    void *context;
};

struct CliDbOutFailureCfg
{
    VerbaLinea *out;
    CliDbFailure *failure;
    CliDbOpen *open;
    const char *statement;
    unsigned long long size;
    int answered;
    unsigned long long page;
};

struct CliDbOutCountCfg
{
    VerbaLinea *out;
    unsigned int count;
    CliDbFailure *failure;
    CliDbOpen *open;
    const char *const *path_pointer;
};

struct CliDbOutRootCfg
{
    VerbaLinea *out;
    const char *root;
    VerbaLinea *err_msg;
    CliDbOpen *const *opens;
    unsigned int count;
};

struct CliDbOutFailureOpenCfg
{
    VerbaLinea *out;
    CliDbFailure *failure;
    CliDbOpen *open;
    unsigned long long from;
    unsigned long long count_u64;
};

struct CliDbOutSizeCfg
{
    VerbaLinea *out;
    unsigned long long size;
    const char *text;
    unsigned long long offset;
    const char *type;
};

struct CliDbRootCfg
{
    const char *root;
    const CliDbConnection *config;
    const char *password;
    CliDbFailure *failure;
};

struct CliDbConnectionErrMsgCfg
{
    CliDbConnection *connection_out;
    VerbaLinea *err_msg;
    const CliJson *json;
    unsigned int node;
};

struct CliDbRootNameCfg
{
    const char *root;
    const char *name;
    CliDbConnection *connection_out;
    VerbaLinea *err_msg;
};

struct CliDbConnectionCfg
{
    const CliDbConnection *connection;
    const char *root;
    VerbaLinea *err_msg;
    const char *was;
};

struct CliDbConnectionOutTypeCfg
{
    const CliDbConnection *connection;
    VerbaLinea *out;
};

struct CliDbErrMsgCfg
{
    VerbaLinea *err_msg;
    CliDbOpen *open;
};

struct CliDbCfg
{
    const CliDbOpen *open_read;
};

typedef struct
{
    unsigned int (*port)(const CliDbConnectionOutTypeCfg *args);
    void (*account)(const CliDbConnectionOutTypeCfg *args);
} CliDbConnectionOutTypeNs;
EMBED_TABLE_LAYOUT(CliDbConnectionOutTypeNs, port, account);
EMBED_TABLE_STORAGE CliDbConnectionOutTypeNs cli_db_connection_out_type EMBED_UNUSED = {
    .port = cli_db_port,
    .account = cli_db_account,
};

typedef struct
{
    int (*by_name)(const CliDbRootNameCfg *args);
    int (*remove)(const CliDbRootNameCfg *args);
} CliDbRootNameNs;
EMBED_TABLE_LAYOUT(CliDbRootNameNs, by_name, remove);
EMBED_TABLE_STORAGE CliDbRootNameNs cli_db_root_name EMBED_UNUSED = {
    .by_name = cli_db_by_name,
    .remove = cli_db_remove,
};

typedef struct
{
    int (*connection_get)(const CliDbConnectionErrMsgCfg *args);
} CliDbConnectionErrMsgNs;
EMBED_TABLE_LAYOUT(CliDbConnectionErrMsgNs, connection_get);
EMBED_TABLE_STORAGE CliDbConnectionErrMsgNs cli_db_connection_err_msg EMBED_UNUSED = {
    .connection_get = cli_db_connection_get,
};

typedef struct
{
    int (*save)(const CliDbConnectionCfg *args);
} CliDbConnectionNs;
EMBED_TABLE_LAYOUT(CliDbConnectionNs, save);
EMBED_TABLE_STORAGE CliDbConnectionNs cli_db_connection EMBED_UNUSED = {
    .save = cli_db_save,
};

typedef struct
{
    int (*list)(const CliDbOutRootCfg *args);
} CliDbOutRootNs;
EMBED_TABLE_LAYOUT(CliDbOutRootNs, list);
EMBED_TABLE_STORAGE CliDbOutRootNs cli_db_out_root EMBED_UNUSED = {
    .list = cli_db_list,
};

typedef struct
{
    CliDbOpen *(*connect)(const CliDbRootCfg *args);
} CliDbRootNs;
EMBED_TABLE_LAYOUT(CliDbRootNs, connect);
EMBED_TABLE_STORAGE CliDbRootNs cli_db_root EMBED_UNUSED = {
    .connect = cli_db_connect,
};

typedef struct
{
    void (*close)(const CliDbErrMsgCfg *args);
    const char *(*transaction)(const CliDbErrMsgCfg *args);
    int (*stop)(const CliDbErrMsgCfg *args);
    int (*stop_read_state)(const CliDbErrMsgCfg *args);
} CliDbErrMsgNs;
EMBED_TABLE_LAYOUT(CliDbErrMsgNs, close, transaction, stop, stop_read_state);
EMBED_TABLE_STORAGE CliDbErrMsgNs cli_db_err_msg EMBED_UNUSED = {
    .close = cli_db_close,
    .transaction = cli_db_transaction,
    .stop = cli_db_stop,
    .stop_read_state = cli_db_stop_read_state,
};

typedef struct
{
    const char *(*name)(const CliDbCfg *args);
    const char *(*version)(const CliDbCfg *args);
} CliDbNs;
EMBED_TABLE_LAYOUT(CliDbNs, name, version);
EMBED_TABLE_STORAGE CliDbNs cli_db EMBED_UNUSED = {
    .name = cli_db_name,
    .version = cli_db_version,
};

typedef struct
{
    void (*zone)(const CliDbOutCountCfg *args);
    int (*children)(const CliDbOutCountCfg *args);
    void (*history)(const CliDbOutCountCfg *args);
} CliDbOutCountNs;
EMBED_TABLE_LAYOUT(CliDbOutCountNs, zone, children, history);
EMBED_TABLE_STORAGE CliDbOutCountNs cli_db_out_count EMBED_UNUSED = {
    .zone = cli_db_zone,
    .children = cli_db_children,
    .history = cli_db_history,
};

typedef struct
{
    int (*run)(const CliDbOutFailureCfg *args);
} CliDbOutFailureNs;
EMBED_TABLE_LAYOUT(CliDbOutFailureNs, run);
EMBED_TABLE_STORAGE CliDbOutFailureNs cli_db_out_failure EMBED_UNUSED = {
    .run = cli_db_run,
};

typedef struct
{
    int (*rows)(const CliDbOutFailureOpenCfg *args);
} CliDbOutFailureOpenNs;
EMBED_TABLE_LAYOUT(CliDbOutFailureOpenNs, rows);
EMBED_TABLE_STORAGE CliDbOutFailureOpenNs cli_db_out_failure_open EMBED_UNUSED = {
    .rows = cli_db_rows,
};

typedef struct
{
    int (*export)(const CliDbOutCfg *args);
} CliDbOutNs;
EMBED_TABLE_LAYOUT(CliDbOutNs, export);
EMBED_TABLE_STORAGE CliDbOutNs cli_db_out EMBED_UNUSED = {
    .export = cli_db_export,
};

typedef struct
{
    void (*statement_at)(const CliDbOutSizeCfg *args);
    void (*statements)(const CliDbOutSizeCfg *args);
} CliDbOutSizeNs;
EMBED_TABLE_LAYOUT(CliDbOutSizeNs, statement_at, statements);
EMBED_TABLE_STORAGE CliDbOutSizeNs cli_db_out_size EMBED_UNUSED = {
    .statement_at = cli_db_statement_at,
    .statements = cli_db_statements,
};

#endif
