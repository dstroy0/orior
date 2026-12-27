// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_link.c: one link to a database, PostgreSQL's, MySQL's or SQLite's, each with the same calls. It opens, read-only
// where the connection matters and has that guard. A statement starts, and the call reads its rows. Also its
// transaction's state, what stops it, what the server noted, and the link ended
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/text/messages/messages.h"
#include "db_internal.h"

typedef struct
{
    const char *path;
} DbLinkCtx;

// whether a path is whole, from a root or a drive, and not by its place in the tree
EMBED_INLINE int link_path_is_absolute(const DbLinkCtx *args)
{
    // a drive with no separator after it is no root
    const unsigned long long top = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = args->path);
    return (top != 0ULL) && (top != 2ULL);
}

// a row passed over, as a setting's answer is
static int link_pass(const CliDbRowCfg *args)
{
    (void)args;
    return 1;
}

int cli_db_link_open(const CliDbLinkCtx *args)
{
    const int read_only =
        args->config->matters &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->config->guard, .other = "read-only", .cap = POOL_BYTES}));
    memor.set(&(MemoriaCfg){.dst = args->link, .val = 0, .bytes = EMBED_SIZEOF(*args->link)});
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->config->type, .other = "postgres", .cap = POOL_BYTES}))
    {
        static const char s_read_only[] = "SET SESSION CHARACTERISTICS AS TRANSACTION READ ONLY";
        const char *const database = (args->config->database[0] != '\0') ? args->config->database : args->config->user;
        args->link->pg = EMBED_CALL(cli_pg_host.connect, CliPgHostCfg, .host = args->host, .port = args->port,
                                    .user = args->config->user, .password = args->password, .database = database,
                                    .wait = CLI_DB_WAIT, .failure = args->failure);
        if (args->link->pg == EMBED_NULL)
        {
            return 0;
        }
        args->link->type = CLI_DB_LINK_PG;
        if (args->runs && read_only &&
            !EMBED_CALL(cli_pg_failure_sql.all, CliPgFailureSqlCfg, .pg = args->link->pg, .sql = s_read_only,
                        .size = EMBED_SIZEOF(s_read_only) - 1u, .each_row = link_pass, .context = EMBED_NULL,
                        .failure = args->failure))
        {
            cli_db_link_internal.link_close(args);
            return 0;
        }
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->config->type, .other = "mysql", .cap = POOL_BYTES}))
    {
        static const char s_read_only[] = "SET SESSION TRANSACTION READ ONLY";
        args->link->my = EMBED_CALL(cli_mysql_host.connect, CliMysqlHostCfg, .host = args->host, .port = args->port,
                                    .user = args->config->user, .password = args->password,
                                    .database = args->config->database, .wait = CLI_DB_WAIT, .failure = args->failure);
        if (args->link->my == EMBED_NULL)
        {
            return 0;
        }
        args->link->type = CLI_DB_LINK_MY;
        if (args->runs && read_only &&
            !EMBED_CALL(cli_mysql_failure_sql.all, CliMysqlFailureSqlCfg, .mysql_out = args->link->my,
                        .sql = s_read_only, .size = EMBED_SIZEOF(s_read_only) - 1u, .each_row = link_pass,
                        .context = EMBED_NULL, .failure = args->failure))
        {
            cli_db_link_internal.link_close(args);
            return 0;
        }
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->config->type, .other = "sqlite", .cap = POOL_BYTES}))
    {
        char file[PATH_MAX_LEN];
        if (EMBED_CALL(link_path_is_absolute, DbLinkCtx, .path = args->config->file))
        {
            memor.cpy(&(MemoriaCfg){
                .dst = file,
                .src = args->config->file,
                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->config->file, .cap = POOL_BYTES}) + 1u});
        }
        else
        {
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->config->file,
                       .joined = file);
        }
        // the schema's link reads alone, and the one that runs the reader's statements reads alone where the setting
        // says so
        args->link->lite = EMBED_CALL(cli_db_failure_file_internal.lite_open, CliDbFailureFileCtx, .file = file,
                                      .read_only = (args->runs && read_only) || !args->runs, .failure = args->failure);
        args->link->type = (args->link->lite != EMBED_NULL) ? CLI_DB_LINK_LITE : CLI_DB_LINK_NONE;
        return args->link->lite != EMBED_NULL;
    }
    char warned[NAME_MAX_LEN + 64u];
    VerbaLinea line = {warned, EMBED_SIZEOF(warned), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "db-link.no-type-database-impero",
                                           .out = &line,
                                           .names = (const char *const[]){"type"},
                                           .values = (const char *const[]){args->config->type},
                                           .count = 1u});
    mmgr_line_finish(&line);
    EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure, .message = warned);
    return 0;
}

int cli_db_link_start(const CliDbLinkFailureStatementCtx *args)
{
    if (args->link->type == CLI_DB_LINK_PG)
    {
        return EMBED_CALL(cli_pg_failure_sql.start, CliPgFailureSqlCfg, .pg = args->link->pg, .sql = args->statement,
                          .size = args->size, .failure = args->failure);
    }
    if (args->link->type == CLI_DB_LINK_MY)
    {
        return EMBED_CALL(cli_mysql_failure_sql.start, CliMysqlFailureSqlCfg, .mysql_out = args->link->my,
                          .sql = args->statement, .size = args->size, .failure = args->failure);
    }
    return EMBED_CALL(cli_db_failure_statement_internal.lite_start, CliDbFailureStatementCtx, .lite = args->link->lite,
                      .statement = args->statement, .size = args->size, .failure = args->failure);
}

const CliDbHead *cli_db_link_head(const CliDbCtx *args)
{
    if (args->link_read->type == CLI_DB_LINK_PG)
    {
        return EMBED_CALL(cli_pg_cancel.head, CliPgCancelCfg, .pg_read = args->link_read->pg);
    }
    if (args->link_read->type == CLI_DB_LINK_MY)
    {
        return EMBED_CALL(cli_mysql_cancel.head, CliMysqlCancelCfg, .mysql = args->link_read->my);
    }
    return &args->link_read->lite->head;
}

int cli_db_link_rows(const CliDbLinkFailureCtx *args)
{
    if (args->link->type == CLI_DB_LINK_PG)
    {
        return EMBED_CALL(cli_pg_failure.rows, CliPgFailureCfg, .pg = args->link->pg, .count = args->count,
                          .each_row = args->each_row, .context = args->context, .done = args->done, .tag = args->tag,
                          .failure = args->failure);
    }
    if (args->link->type == CLI_DB_LINK_MY)
    {
        return EMBED_CALL(cli_mysql_failure.rows, CliMysqlFailureCfg, .mysql_out = args->link->my, .count = args->count,
                          .each_row = args->each_row, .context = args->context, .done = args->done, .tag = args->tag,
                          .failure = args->failure);
    }
    return EMBED_CALL(cli_db_failure_internal.lite_rows, CliDbFailureCtx, .lite = args->link->lite,
                      .count = args->count, .each_row = args->each_row, .context = args->context, .done = args->done,
                      .tag = args->tag, .failure = args->failure);
}

int cli_db_link_all(const CliDbLinkFailureStatementCtx *args)
{
    char tag[CLI_DB_TAG];
    if (!cli_db_link_failure_statement_internal.link_start(args))
    {
        return 0;
    }
    for (int done = !EMBED_CALL(cli_db_internal.link_head, CliDbCtx, .link_read = args->link)->rows; !done;)
    {
        if (!EMBED_CALL(cli_db_link_failure_internal.link_rows, CliDbLinkFailureCtx, .link = args->link,
                        .count = 4096ULL, .each_row = args->each_row, .context = args->context, .done = &done,
                        .tag = tag, .failure = args->failure))
        {
            return 0;
        }
    }
    return 1;
}

const char *cli_db_link_transaction(const CliDbCtx *args)
{
    if (args->link_read->type == CLI_DB_LINK_PG)
    {
        const char status = EMBED_CALL(cli_pg_cancel.status, CliPgCancelCfg, .pg_read = args->link_read->pg);
        if (status == 'T')
        {
            return "open";
        }
        if (status == 'E')
        {
            return "failed";
        }
        return "idle";
    }
    if (args->link_read->type == CLI_DB_LINK_MY)
    {
        return EMBED_CALL(cli_mysql_cancel.in_transaction, CliMysqlCancelCfg, .mysql = args->link_read->my) ? "open"
                                                                                                            : "idle";
    }
    return args->link_read->lite->in_transaction ? "open" : "idle";
}

int cli_db_link_cancel_thread(const CliDbCtx *args)
{
    memor.set(&(MemoriaCfg){.dst = args->stop, .val = 0, .bytes = EMBED_SIZEOF(*args->stop)});
    args->stop->type = args->link_read->type;
    if (args->link_read->type == CLI_DB_LINK_PG)
    {
        return EMBED_CALL(cli_pg_cancel.canceller, CliPgCancelCfg, .pg_read = args->link_read->pg,
                          .cancel = &args->stop->pg);
    }
    if (args->link_read->type == CLI_DB_LINK_MY)
    {
        EMBED_CALL(cli_mysql_cancel.canceller, CliMysqlCancelCfg, .mysql = args->link_read->my,
                   .cancel = &args->stop->my);
        return 1;
    }
    args->stop->lite = args->link_read->lite;
    return args->link_read->type == CLI_DB_LINK_LITE;
}

int cli_db_stop_send(const CliDbStopCtx *args)
{
    if (args->stop_read->type == CLI_DB_LINK_PG)
    {
        return EMBED_CALL(cli_pg.cancel_send, CliPgCfg, .cancel_read = &args->stop_read->pg, .err_msg = args->err_msg);
    }
    if (args->stop_read->type == CLI_DB_LINK_MY)
    {
        return EMBED_CALL(cli_mysql.cancel_send, CliMysqlCfg, .cancel_read = &args->stop_read->my,
                          .err_msg = args->err_msg);
    }
    return EMBED_CALL(cli_db_err_msg_internal.lite_interrupt, CliDbErrMsgCtx, .lite = args->stop_read->lite,
                      .err_msg = args->err_msg);
}

// The warnings MySQL gave, written each a row's values joined by spaces, and how many there are
typedef struct
{
    void (*each)(const EachNoticeCfg *args);
    void *context;
    unsigned int warned;
} CliDbLinkWarnings;

static int link_warning(const CliDbRowCfg *args)
{
    CliDbLinkWarnings *const warnings = (CliDbLinkWarnings *)args->context;
    char notice[CLI_DB_FIELD];
    VerbaLinea line = {notice, EMBED_SIZEOF(notice), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (!args->values[at].null)
        {
            mmgr_line_put(&line, (line.at > 0ULL) ? " " : "");
            EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = &line,
                       .text_bytes = (const unsigned char *)args->values[at].text, .length = args->values[at].size);
        }
    }
    mmgr_line_finish(&line);
    EMBED_CALL(warnings->each, EachNoticeCfg, .context = warnings->context, .notice = notice);
    warnings->warned += 1u;
    return 1;
}

void cli_db_link_notices(const CliDbLinkContextCtx *args)
{
    void *context = args->context;
    if (args->link->type == CLI_DB_LINK_PG)
    {
        for (unsigned int at = 0u;
             EMBED_CALL(cli_pg_at.notice, CliPgAtCfg, .pg_read = args->link->pg, .at = at) != EMBED_NULL; at += 1u)
        {
            EMBED_CALL(args->each, EachNoticeCfg, .context = context,
                       .notice = EMBED_CALL(cli_pg_at.notice, CliPgAtCfg, .pg_read = args->link->pg, .at = at));
        }
        return;
    }
    if ((args->link->type != CLI_DB_LINK_MY) ||
        (EMBED_CALL(cli_mysql_cancel.warnings, CliMysqlCancelCfg, .mysql = args->link->my) == 0u))
    {
        return;
    }
    static const char s_show[] = "SHOW WARNINGS";
    const unsigned int count = EMBED_CALL(cli_mysql_cancel.warnings, CliMysqlCancelCfg, .mysql = args->link->my);
    CliDbLinkWarnings warnings = {args->each, context, 0u};
    CliDbFailure failure;
    (void)EMBED_CALL(cli_mysql_failure_sql.all, CliMysqlFailureSqlCfg, .mysql_out = args->link->my, .sql = s_show,
                     .size = EMBED_SIZEOF(s_show) - 1u, .each_row = link_warning, .context = &warnings,
                     .failure = &failure);
    if (warnings.warned == 0u)
    {
        char notice[64];
        VerbaLinea line = {notice, EMBED_SIZEOF(notice), 0ULL};
        mmgr_line_decimal(&line, count, 1u);
        mmgr_line_put(&line, (count == 1u) ? " warning" : " warnings");
        mmgr_line_finish(&line);
        EMBED_CALL(args->each, EachNoticeCfg, .context = context, .notice = notice);
    }
}

void cli_db_link_close(const CliDbLinkCtx *args)
{
    if (args->link->type == CLI_DB_LINK_PG)
    {
        EMBED_CALL(cli_pg_failure_sql.close, CliPgFailureSqlCfg, .pg = args->link->pg);
    }
    else if (args->link->type == CLI_DB_LINK_MY)
    {
        EMBED_CALL(cli_mysql_failure_sql.close, CliMysqlFailureSqlCfg, .mysql_out = args->link->my);
    }
    else if (args->link->type == CLI_DB_LINK_LITE)
    {
        EMBED_CALL(cli_db_err_msg_internal.lite_close, CliDbErrMsgCtx, .lite = args->link->lite);
    }
    memor.set(&(MemoriaCfg){.dst = args->link, .val = 0, .bytes = EMBED_SIZEOF(*args->link)});
}
