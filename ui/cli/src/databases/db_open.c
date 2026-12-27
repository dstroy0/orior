// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_open.c: a connection opened as two links: the one that runs the reader's statements, and the one that reads the
// schema. That goes through an ssh tunnel where the connection goes through one. The call takes each link for its work,
// and makes it again, tunnel and all, where its connection broke. Also the session's zone, and the statement that each
// link runs, stopped from another thread.
//
// Each connection is a record of its place, a place of the places' ticket ring. The grant of a place takes the place as
// the connection opens, and its release gives it back as it closes. A stop goes inside a pass of the connection's
// turnstiles. A link's stop goes to 0 and the passes drain before the link closes. Thus no stop reaches a closed link
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"
#include "db_internal.h"

// The records of the connections, one for each connection open at once, and the stamp of each place's grant. A record
// holds its link and its password. Thus the records stay fixed outside the pool, where they punch no hole in the
// persistent tier. The holder of a place alone reads and writes its record and its stamp
static CliDbOpen s_places[CLI_DB_OPENS];
static embed_word s_stamps[CLI_DB_OPENS];

// The places as a ticket ring of embedded_types, one place for each record, behind its turnstiles. Then the next ticket
EMBED_STATIC_ASSERT((CLI_DB_OPENS & (CLI_DB_OPENS - 1u)) == 0u, "CLI_DB_OPENS must be a power of two");
static EmbedTicketRingSlot s_place_slots[CLI_DB_OPENS];
static EmbedTicketRing s_place_ring = {.mask = CLI_DB_OPENS - 1u, .slots = s_place_slots};
static EmbedTurnstiles s_place_turnstiles;
static embed_atomic_u32 s_place_ticket;

typedef struct
{
    CliDbOpen *open;
    CliDbLink *link;
    int runs;
    CliDbFailure *failure;
    CliDbStop *stop;
    embed_atomic_u32 *has_stop;
    int (*work)(const CliEachLinkFailureCfg *args);
    void *context;
} DbOpenCtx;
// a link to the database made, through the tunnel where the connection goes through ssh: 1, or 0 with the failure
// given
EMBED_INLINE int open_link(const DbOpenCtx *args)
{
    CliDbLink *link = args->link;
    int runs = args->runs;
    CliDbFailure *failure = args->failure;
    const CliDbConnection *const config = &args->open->config;
    const char *const host = (config->host[0] != '\0') ? config->host : "127.0.0.1";
    if ((config->ssh[0] == '\0') ||
        (cellul.eq(&(CatenaFinitaCfg){.src = config->type, .other = "sqlite", .cap = POOL_BYTES})))
    {
        return EMBED_CALL(
            cli_db_link_internal.link_open, CliDbLinkCtx, .link = link, .root = args->open->root, .config = config,
            .password = args->open->password, .host = host,
            .port = EMBED_CALL(cli_db_connection_out_type.port, CliDbConnectionOutTypeCfg, .connection = config),
            .runs = runs, .failure = failure);
    }
    if (!EMBED_CALL(cli_db_host_internal.tunnel_alive, CliDbHostCtx, .tunnel = &args->open->tunnel))
    {
        EMBED_CALL(cli_db_host_internal.tunnel_close, CliDbHostCtx, .tunnel = &args->open->tunnel);
        if (!EMBED_CALL(
                cli_db_host_internal.tunnel_open, CliDbHostCtx, .tunnel = &args->open->tunnel, .through = config->ssh,
                .host = host,
                .port = EMBED_CALL(cli_db_connection_out_type.port, CliDbConnectionOutTypeCfg, .connection = config),
                .failure = failure))
        {
            return 0;
        }
    }
    const unsigned int port = args->open->tunnel.port;
    return EMBED_CALL(cli_db_link_internal.link_open, CliDbLinkCtx, .link = link, .root = args->open->root,
                      .config = config, .password = args->open->password, .host = "127.0.0.1", .port = port,
                      .runs = runs, .failure = failure);
}

// the first value of the first row a question gives, retained
static int open_first(const CliDbRowCfg *args)
{
    VerbaLinea *const out = (VerbaLinea *)args->context;
    if ((out->at == 0ULL) && (args->count > 0u) && !args->values[0].null)
    {
        EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = out,
                   .text_bytes = (const unsigned char *)args->values[0].text, .length = args->values[0].size);
    }
    return 1;
}

void cli_db_zone_read(const CliDbFailureContextCtx *args)
{
    static const char s_zone[] = "SELECT IF(@@session.time_zone = 'SYSTEM', @@system_time_zone, @@session.time_zone)";
    char zone[NAME_MAX_LEN];
    VerbaLinea out = {zone, EMBED_SIZEOF(zone) - 1u, 0ULL};
    if (args->open->query.type == CLI_DB_LINK_PG)
    {
        const char *const tz_name =
            EMBED_CALL(cli_pg_name.parameter, CliPgNameCfg, .pg_read = args->open->query.pg, .name = "TimeZone");
        mmgr_line_put(&out, (tz_name != EMBED_NULL) ? tz_name : "");
    }
    else if (args->open->query.type == CLI_DB_LINK_MY)
    {
        CliDbFailure failure;
        (void)EMBED_CALL(cli_mysql_failure_sql.all, CliMysqlFailureSqlCfg, .mysql_out = args->open->query.my,
                         .sql = s_zone, .size = EMBED_SIZEOF(s_zone) - 1u, .each_row = open_first, .context = &out,
                         .failure = &failure);
    }
    zone[out.at] = '\0';
    memor.cpy(&(MemoriaCfg){.dst = args->open->zone,
                            .src = zone,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = zone, .cap = POOL_BYTES}) + 1u});
}

CliDbOpen *cli_db_connect(const CliDbRootCfg *args)
{
    const CliDbConnection *config = args->config;
    // a password typed or kept past its room would sign in as another, cut short. It opens nothing, and takes no place
    if ((args->password != EMBED_NULL) &&
        (cellul.len(&(CatenaFinitaCfg){.src = args->password, .cap = EMBED_SIZEOF(s_places[0].password)}) ==
         EMBED_SIZEOF(s_places[0].password)))
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure,
                   .message = command_line_message("db-open.password-too-long"));
        return EMBED_NULL;
    }
    CliDbOpen *open = EMBED_NULL;
    embed_word stamp = 0u;
    const unsigned int place = ticket_place_taken(&s_place_ring, &s_place_turnstiles, &s_place_ticket,
                                                  (unsigned char *)s_places, EMBED_SIZEOF(s_places[0]), &stamp);
    if (place < CLI_DB_OPENS)
    {
        open = &s_places[place];
        memor.set(&(MemoriaCfg){.dst = open, .val = 0, .bytes = EMBED_SIZEOF(*open)});
        s_stamps[place] = stamp;
    }
    if (open == EMBED_NULL)
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure,
                   .message = command_line_message("db-open.impero-many-database-connections"));
        return EMBED_NULL;
    }
    open->config = *config;
    memor.cpy(&(MemoriaCfg){.dst = open->root,
                            .src = args->root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES}) + 1u});
    if (args->password != EMBED_NULL)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = open->password,
                          .src = args->password,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->password, .cap = POOL_BYTES}) + 1u});
    }
    else
    {
        char account[PATH_MAX_LEN];
        VerbaLinea account_line = {account, EMBED_SIZEOF(account), 0ULL};
        EMBED_CALL(cli_db_connection_out_type.account, CliDbConnectionOutTypeCfg, .connection = config,
                   .out = &account_line);
        mmgr_line_finish(&account_line);
        if (!EMBED_CALL(service_internal.keychain_read, ServiceCtx, .service = "database", .account = account,
                        .out = open->password, .capacity = EMBED_SIZEOF(open->password)))
        {
            open->password[0] = '\0';
        }
    }
    open->busy = 0;
    open->zone[0] = '\0';
    memor.set(&(MemoriaCfg){.dst = &open->tunnel, .val = 0, .bytes = EMBED_SIZEOF(open->tunnel)});
    memor.set(&(MemoriaCfg){.dst = &open->results, .val = 0, .bytes = EMBED_SIZEOF(open->results)});
    if (!EMBED_CALL(open_link, DbOpenCtx, .open = open, .link = &open->query, .runs = 1, .failure = args->failure))
    {
        EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = open);
        return EMBED_NULL;
    }
    if (!EMBED_CALL(open_link, DbOpenCtx, .open = open, .link = &open->meta, .runs = 0, .failure = args->failure))
    {
        EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = open);
        return EMBED_NULL;
    }
    const char *version;
    if (open->query.type == CLI_DB_LINK_PG)
    {
        version = EMBED_CALL(cli_pg_name.parameter, CliPgNameCfg, .pg_read = open->query.pg, .name = "server_version");
    }
    else if (open->query.type == CLI_DB_LINK_MY)
    {
        version = EMBED_CALL(cli_mysql_cancel.version, CliMysqlCancelCfg, .mysql = open->query.my);
    }
    else
    {
        version = open->query.lite->version;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = open->version, .src = (version != EMBED_NULL) ? version : "", .cap = EMBED_SIZEOF(open->version)});
    // each stop is whole before its word reads 1
    EMBED_ATOMIC_STORE(&open->has_stop, (embed_u32)EMBED_CALL(cli_db_internal.link_cancel_thread, CliDbCtx,
                                                              .link_read = &open->query, .stop = &open->stop));
    EMBED_ATOMIC_STORE(&open->has_meta_stop, (embed_u32)EMBED_CALL(cli_db_internal.link_cancel_thread, CliDbCtx,
                                                                   .link_read = &open->meta, .stop = &open->meta_stop));
    EMBED_CALL(cli_db_failure_context_internal.zone_read, CliDbFailureContextCtx, .open = open);
    return open;
}

void cli_db_close(const CliDbErrMsgCfg *args)
{
    // no stop reaches the links once they close: one sent finishes first, and the call sends none after
    EMBED_ATOMIC_STORE(&args->open->has_stop, 0u);
    EMBED_ATOMIC_STORE(&args->open->has_meta_stop, 0u);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &args->open->stop_turnstiles);
    EMBED_CALL(cli_db_link_internal.link_close, CliDbLinkCtx, .link = &args->open->query);
    EMBED_CALL(cli_db_link_internal.link_close, CliDbLinkCtx, .link = &args->open->meta);
    EMBED_CALL(cli_db_host_internal.tunnel_close, CliDbHostCtx, .tunnel = &args->open->tunnel);
    if (args->open->results.path[0] != '\0')
    {
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = args->open->results.path);
    }
    // the record lies in the table of the places, at or past its start
    const unsigned int place = (unsigned int)(args->open - s_places);
    // the connection's password lies in its record, zeroed as it closes. Then its place goes free
    mmgr_buf_zero(args->open, EMBED_SIZEOF(*args->open));
    ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[place]);
}

// a link taken and passed to `work`, made first where it is none, and let go where its connection broke. The next
// statement connects again
static int open_with(const DbOpenCtx *args)
{
    CliDbLink *link = args->link;
    CliDbStop *stop = args->stop;
    embed_atomic_u32 *has_stop = args->has_stop;
    if (link->type == CLI_DB_LINK_NONE)
    {
        if (!EMBED_CALL(open_link, DbOpenCtx, .open = args->open, .link = link, .runs = args->runs,
                        .failure = args->failure))
        {
            return 0;
        }
        EMBED_ATOMIC_STORE(has_stop, (embed_u32)EMBED_CALL(cli_db_internal.link_cancel_thread, CliDbCtx,
                                                           .link_read = link, .stop = stop));
    }
    args->open->busy += args->runs ? 1 : 0;
    const int done =
        EMBED_CALL(args->work, CliEachLinkFailureCfg, .context = args->context, .link = link, .failure = args->failure);
    args->open->busy -= args->runs ? 1 : 0;
    if (!done && args->failure->broken)
    {
        // the link's stop let go and the passes drained before it closes: no stop reaches it closed
        EMBED_ATOMIC_STORE(has_stop, 0u);
        EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &args->open->stop_turnstiles);
        EMBED_CALL(cli_db_link_internal.link_close, CliDbLinkCtx, .link = link);
        if (args->runs)
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->failure->hint,
                                                 .src = command_line_message("db-open.reconnect-hint"),
                                                 .cap = EMBED_SIZEOF(args->failure->hint)});
        }
    }
    return done;
}

int cli_db_with_query(const CliDbFailureContextCtx *args)
{
    CliDbOpen *open = args->open;
    int (*work)(const CliEachLinkFailureCfg *) = args->work;
    void *context = args->context;
    CliDbFailure *failure = args->failure;
    return EMBED_CALL(open_with, DbOpenCtx, .open = open, .link = &open->query, .stop = &open->stop,
                      .has_stop = &open->has_stop, .runs = 1, .work = work, .context = context, .failure = failure);
}

int cli_db_with_meta(const CliDbFailureContextCtx *args)
{
    CliDbOpen *open = args->open;
    int (*work)(const CliEachLinkFailureCfg *) = args->work;
    void *context = args->context;
    CliDbFailure *failure = args->failure;
    return EMBED_CALL(open_with, DbOpenCtx, .open = open, .link = &open->meta, .stop = &open->meta_stop,
                      .has_stop = &open->has_meta_stop, .runs = 0, .work = work, .context = context,
                      .failure = failure);
}

const char *cli_db_name(const CliDbCfg *args)
{
    return args->open_read->config.name;
}

const char *cli_db_version(const CliDbCfg *args)
{
    return args->open_read->version;
}

const char *cli_db_transaction(const CliDbErrMsgCfg *args)
{
    const int busy = (args->open->busy > 0);
    if (busy)
    {
        return "busy";
    }
    const char *const state =
        (args->open->query.type == CLI_DB_LINK_NONE)
            ? "busy"
            : EMBED_CALL(cli_db_internal.link_transaction, CliDbCtx, .link_read = &args->open->query);
    return state;
}

void cli_db_zone(const CliDbOutCountCfg *args)
{
    mmgr_line_put(args->out, args->open->zone);
}

int cli_db_stop(const CliDbErrMsgCfg *args)
{
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &args->open->stop_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&args);
    // the word and the stop read, and the stop sent, inside one pass. A let-go drains the pass before it closes the
    // link
    const int has = (int)EMBED_ATOMIC_LOAD(&args->open->has_stop);
    const int sent = has && EMBED_CALL(cli_db_stop_internal.stop_send, CliDbStopCtx, .stop_read = &args->open->stop,
                                       .err_msg = args->err_msg);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &args->open->stop_turnstiles, place);
    if (!has)
    {
        mmgr_line_put(args->err_msg, command_line_message("db-open.nothing-runs"));
    }
    return sent;
}

int cli_db_stop_read_state(const CliDbErrMsgCfg *args)
{
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &args->open->stop_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&args);
    // the word and the stop read, and the stop sent, inside one pass. A let-go drains the pass before it closes the
    // link
    const int has = (int)EMBED_ATOMIC_LOAD(&args->open->has_meta_stop);
    const int sent = has && EMBED_CALL(cli_db_stop_internal.stop_send, CliDbStopCtx,
                                       .stop_read = &args->open->meta_stop, .err_msg = args->err_msg);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &args->open->stop_turnstiles, place);
    if (!has)
    {
        mmgr_line_put(args->err_msg, command_line_message("db-open.nothing-read"));
    }
    return sent;
}
