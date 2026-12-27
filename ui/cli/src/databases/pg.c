// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pg.c: a PostgreSQL connection's messages, read off the socket through a capacity of their own, and sent whole. Also a
// statement started by the simple query protocol, with its rows read a page at a time. Last, a running statement
// stopped by a cancel request
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/net.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "pg_internal.h"

// The records of the links, one for each link open at once, and the stamp of each place's grant. A record holds its
// socket and its password. Thus the records stay fixed outside the pool, where they punch no hole in the persistent
// tier. The holder of a place alone reads and writes its record and its stamp
static CliPg s_places[CLI_PG_LINKS];
static embed_word s_stamps[CLI_PG_LINKS];

// The places as a ticket ring of embedded_types, one place for each record, behind its turnstiles. Then the next ticket
EMBED_STATIC_ASSERT((CLI_PG_LINKS & (CLI_PG_LINKS - 1u)) == 0u, "CLI_PG_LINKS must be a power of two");
static EmbedTicketRingSlot s_place_slots[CLI_PG_LINKS];
static EmbedTicketRing s_place_ring = {.mask = CLI_PG_LINKS - 1u, .slots = s_place_slots};
static EmbedTurnstiles s_place_turnstiles;
static embed_atomic_u32 s_place_ticket;

typedef struct
{
    CliPg *pg;
    unsigned char *out;
    unsigned long long size;
} PgCtx;
// `size` bytes read whole off the connection, through its capacity: 1, or 0 where it broke
EMBED_INLINE int pg_read(const PgCtx *args)
{
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        if (args->pg->start == args->pg->end)
        {
            const long long got = EMBED_CALL(capacity_internal.socket_some, CapacityCtx, .sock = &args->pg->socket,
                                             .bytes_out = args->pg->in, .capacity = EMBED_SIZEOF(args->pg->in));
            if (got <= 0LL)
            {
                return 0;
            }
            args->pg->start = 0ULL;
            args->pg->end = (unsigned long long)got;
        }
        const unsigned long long have = args->pg->end - args->pg->start;
        const unsigned long long piece = (have < args->size - at) ? have : args->size - at;
        if (args->out != EMBED_NULL)
        {
            memor.cpy(&(MemoriaCfg){
                .dst = args->out + at, .src = args->pg->in + args->pg->start, .bytes = (embed_word)piece});
        }
        args->pg->start += piece;
        at += piece;
    }
    return 1;
}

int cli_pg_message(const CliPgTypeCtx *args)
{
    unsigned char *type = args->type;
    CliDbFailure *failure = args->failure;
    unsigned char head[5];
    if (!EMBED_CALL(pg_read, PgCtx, .pg = args->pg, .out = head, .size = EMBED_SIZEOF(head)))
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure, .broken = 1,
                   .message = command_line_message("mysql.connection-broke-server-closed"));
        return 0;
    }
    const unsigned long long length = ((unsigned long long)head[1] << 24u) | ((unsigned long long)head[2] << 16u) |
                                      ((unsigned long long)head[3] << 8u) | (unsigned long long)head[4];
    const unsigned long long size = (length > 4ULL) ? length - 4ULL : 0ULL;
    if (size > EMBED_SIZEOF(args->pg->message))
    {
        // the call reads past a message larger than the capacity. Thus the connection reads on from the next
        (void)EMBED_CALL(pg_read, PgCtx, .pg = args->pg, .out = EMBED_NULL, .size = size);
        char msg_buf[160];
        VerbaLinea line = {msg_buf, EMBED_SIZEOF(msg_buf), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "pg.message-bytes-past-capacity",
                                               .out = &line,
                                               .number_names = (const char *const[]){"size"},
                                               .numbers = (const unsigned long long[]){(unsigned long long)(size)},
                                               .number_count = 1u});
        mmgr_line_finish(&line);
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure, .message = msg_buf);
        return 0;
    }
    if (!EMBED_CALL(pg_read, PgCtx, .pg = args->pg, .out = args->pg->message, .size = size))
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure, .broken = 1,
                   .message = command_line_message("mysql.connection-broke-server-closed"));
        return 0;
    }
    *type = head[0];
    args->pg->size = size;
    return 1;
}

int cli_pg_send(const CliPgFailureTypeCtx *args)
{
    CliDbFailure *failure = args->failure;
    unsigned long long length = 4ULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        length += args->sizes[at];
    }
    const unsigned char head[5] = {args->type_value, (unsigned char)((length >> 24u) & 0xffu),
                                   (unsigned char)((length >> 16u) & 0xffu), (unsigned char)((length >> 8u) & 0xffu),
                                   (unsigned char)(length & 0xffu)};
    int sent = EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = &args->pg->socket, .bytes = head,
                          .size = EMBED_SIZEOF(head));
    for (unsigned int at = 0u; sent && (at < args->count); at += 1u)
    {
        sent = EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = &args->pg->socket,
                          .bytes = args->parts[at], .size = args->sizes[at]);
    }
    if (!sent)
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure, .broken = 1,
                   .message = command_line_message("mysql.connection-broke-server-closed-2"));
    }
    return sent;
}

void cli_pg_failure_get(const CliPgCtx *args)
{
    if (args->failure == EMBED_NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = args->failure, .val = 0, .bytes = EMBED_SIZEOF(*args->failure)});
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        const unsigned char *const nul =
            memor.chr(&(MemoriaCfg){.src = args->body + at, .val = 0, .bytes = (embed_word)(args->size - at)});
        const unsigned long long end = (nul != EMBED_NULL) ? (unsigned long long)(nul - args->body) : args->size;
        const unsigned long long type = at;
        at = end + 1ULL;
        if (end <= type)
        {
            continue;
        }
        char *field;
        switch (args->body[type])
        {
        case 'M': {
            field = args->failure->message;
            break;
        }
        case 'C': {
            field = args->failure->code;
            break;
        }
        case 'D': {
            field = args->failure->detail;
            break;
        }
        case 'H': {
            field = args->failure->hint;
            break;
        }
        default: {
            field = EMBED_NULL;
            break;
        }
        }
        const unsigned long long capacity =
            (args->body[type] == 'C') ? EMBED_SIZEOF(args->failure->code) : EMBED_SIZEOF(args->failure->message);
        if (field != EMBED_NULL)
        {
            VerbaLinea line = {field, capacity, 0ULL};
            EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = &line,
                       .text_bytes = args->body + type + 1u, .length = end - type - 1u);
            mmgr_line_finish(&line);
        }
        if (args->body[type] == 'P')
        {
            // the place, where the field is a number alone, else 0
            unsigned long long value = 0ULL;
            int whole = (end > type + 1u) && (end - type - 1u <= 19ULL);
            unsigned long long digit = type + 1u;
            while (whole && (digit < end))
            {
                // Explicit cast reads the byte as its code point
                whole = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->body[digit]});
                value = (value * 10ULL) + (unsigned long long)(args->body[digit] - '0');
                digit += 1ULL;
            }
            args->failure->position = whole ? value : 0ULL;
        }
    }
}

void cli_pg_parameter_store(const CliPgBodyCtx *args)
{
    const unsigned char *const nul =
        memor.chr(&(MemoriaCfg){.src = args->body, .val = 0, .bytes = (embed_word)args->size});
    if ((nul == EMBED_NULL) || (args->pg->parameters == CLI_PG_PARAMETERS))
    {
        return;
    }
    const unsigned long long key = (unsigned long long)(nul - args->body);
    const unsigned char *const value = nul + 1;
    const unsigned char *const value_end =
        memor.chr(&(MemoriaCfg){.src = value, .val = 0, .bytes = (embed_word)(args->size - key - 1u)});
    const unsigned long long value_size =
        (value_end != EMBED_NULL) ? (unsigned long long)(value_end - value) : args->size - key - 1u;
    unsigned int place = args->pg->parameters;
    for (unsigned int at = 0u; at < args->pg->parameters; at += 1u)
    {
        place =
            ((cellul.len(&(CatenaFinitaCfg){.src = args->pg->names[at], .cap = POOL_BYTES}) == key) &&
             (memor.cmp(&(MemoriaCfg){.src = args->pg->names[at], .other = args->body, .bytes = (embed_word)key}) == 0))
                ? at
                : place;
    }
    VerbaLinea name = {args->pg->names[place], CLI_PG_PARAMETER, 0ULL};
    EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = &name, .text_bytes = args->body, .length = key);
    mmgr_line_finish(&name);
    VerbaLinea value_line = {args->pg->values[place], CLI_PG_PARAMETER, 0ULL};
    EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = &value_line, .text_bytes = value,
               .length = value_size);
    mmgr_line_finish(&value_line);
    args->pg->parameters += (place == args->pg->parameters) ? 1u : 0u;
}

void cli_pg_notice_store(const CliPgFailurePasswordCtx *args)
{
    CliDbFailure notice;
    EMBED_CALL(cli_pg_internal.failure_get, CliPgCtx, .body = args->pg->message, .size = args->pg->size,
               .failure = &notice);
    if (args->pg->notice_count < CLI_PG_NOTICES)
    {
        VerbaLinea line = {args->pg->notices[args->pg->notice_count], CLI_PG_NOTICE, 0ULL};
        EMBED_CALL(cli_db_wire_out.db_failure_write, CliDbWireOutCfg, .failure_read = &notice, .out = &line);
        mmgr_line_finish(&line);
        args->pg->notice_count += 1u;
    }
}

CliPg *cli_pg_connect(const CliPgHostCfg *args)
{
    CliDbFailure *failure = args->failure;
    char address[NAME_MAX_LEN + 16u];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea named = {address, EMBED_SIZEOF(address), 0ULL};
    mmgr_line_put(&named, args->host);
    mmgr_line_ch(&named, ':');
    mmgr_line_decimal(&named, args->port, 1u);
    mmgr_line_finish(&named);
    if (!EMBED_CALL(net_address.reach, NetAddressCfg, .address = address, .purpose = command_line_message("pg.purpose"),
                    .err_msg = &err_msg))
    {
        mmgr_line_finish(&err_msg);
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure, .message = why);
        return EMBED_NULL;
    }
    CliPg *pg = EMBED_NULL;
    embed_word stamp = 0u;
    const unsigned int place = ticket_place_taken(&s_place_ring, &s_place_turnstiles, &s_place_ticket,
                                                  (unsigned char *)s_places, EMBED_SIZEOF(s_places[0]), &stamp);
    pg = (place < CLI_PG_LINKS) ? &s_places[place] : EMBED_NULL;
    if (pg != EMBED_NULL)
    {
        memor.set(&(MemoriaCfg){.dst = pg, .val = 0, .bytes = EMBED_SIZEOF(*pg)});
        pg->place = place;
        s_stamps[place] = stamp;
    }
    if (pg == EMBED_NULL)
    {
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure,
                   .message = command_line_message("pg.impero-many-postgresql-connections"));
        return EMBED_NULL;
    }
    pg->start = 0ULL;
    pg->end = 0ULL;
    pg->has_cancel = 0;
    pg->status = 'I';
    pg->parameters = 0u;
    pg->notice_count = 0u;
    pg->read_state = 0;
    pg->has_failed = 0;
    // the wait is at max what a socket's wait counts, in milliseconds
    const unsigned int within = (args->wait > 0xffffffffULL) ? 0xffffffffu : (unsigned int)args->wait;
    if (!EMBED_CALL(err_msg_internal.socket_connected_within, ErrMsgCtx, .sock_out = &pg->socket, .host = args->host,
                    .port = args->port, .milliseconds = within, .err_msg = &err_msg))
    {
        mmgr_line_finish(&err_msg);
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = failure, .message = why);
        // the password lies in the link's record, zeroed as it closes. Then its place goes free
        mmgr_buf_zero(pg, EMBED_SIZEOF(*pg));
        ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[place]);
        return EMBED_NULL;
    }
    EMBED_CALL(sock_internal.socket_wait, SockCtx, .sock = &pg->socket, .milliseconds = within);
    if (!EMBED_CALL(cli_pg_failure_password_internal.signed_in, CliPgFailurePasswordCtx, .pg = pg, .host = args->host,
                    .port = args->port, .user = args->user, .password = args->password, .database = args->database,
                    .failure = failure))
    {
        EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &pg->socket);
        // the password lies in the link's record, zeroed as it closes. Then its place goes free
        mmgr_buf_zero(pg, EMBED_SIZEOF(*pg));
        ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[place]);
        return EMBED_NULL;
    }
    EMBED_CALL(sock_internal.socket_wait, SockCtx, .sock = &pg->socket, .milliseconds = 0u);
    return pg;
}

void cli_pg_close(const CliPgFailureSqlCfg *args)
{
    CliDbFailure failure;
    (void)EMBED_CALL(cli_pg_failure_type_internal.send, CliPgFailureTypeCtx, .pg = args->pg, .type_value = 'X',
                     .parts = EMBED_NULL, .sizes = EMBED_NULL, .count = 0u, .failure = &failure);
    EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &args->pg->socket);
    // the password lies in the link's record, zeroed as it closes. Then its place goes free
    const unsigned int place = args->pg->place;
    mmgr_buf_zero(args->pg, EMBED_SIZEOF(*args->pg));
    ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[place]);
}
