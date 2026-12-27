// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_config.c: the connections that a tree names in databases.json at its top folder. The call reads them, and stores
// one in place of one of the same name or renamed. It takes one out with the password that the keychain stored for it.
// It writes each as the window reads it, with whether it is open
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "db_internal.h"
#include "embed_types.h"

// The writing of one connection: where it goes, whether it goes a member to a line, and the indent of its braces. Also
// whether the call wrote a member yet
typedef struct
{
    VerbaLinea *out;
    int pretty;
    const char *indent;
    int written;
} CliDbConfigWriting;
// the max connections that a tree names that the call reads, and the bytes that it writes databases.json in
#define CLI_DB_CONNECTIONS 256u
#define CLI_DB_CONFIG_CAPACITY (1ULL << 20u)

unsigned int cli_db_port(const CliDbConnectionOutTypeCfg *args)
{
    if (args->connection->port != 0u)
    {
        return args->connection->port;
    }
    return (cellul.eq(&(CatenaFinitaCfg){.src = args->connection->type, .other = "mysql", .cap = POOL_BYTES})) ? 3306u
                                                                                                               : 5432u;
}

void cli_db_account(const CliDbConnectionOutTypeCfg *args)
{
    mmgr_line_put(args->out, args->connection->type);
    mmgr_line_put(args->out, "://");
    mmgr_line_put(args->out, args->connection->user);
    mmgr_line_ch(args->out, '@');
    mmgr_line_put(args->out, args->connection->host);
    mmgr_line_ch(args->out, ':');
    mmgr_line_decimal(args->out, cli_db_connection_out_type.port(args), 1u);
    mmgr_line_ch(args->out, '/');
    mmgr_line_put(args->out, args->connection->database);
    if (args->connection->ssh[0] != '\0')
    {
        mmgr_line_put(args->out, " via ");
        mmgr_line_put(args->out, args->connection->ssh);
    }
}

typedef struct
{
    const Json *json;
    unsigned int node;
    const char *name;
    char *out;
    unsigned long long capacity;
    const char *root;
    VerbaLinea *err_msg;
    CliDbConfigWriting *writing;
    const char *text;
    int always;
    const CliDbConnection *connection;
    int pretty;
    const char *indent;
    VerbaLinea *out_verba_linea_pointer;
    unsigned int count;
    CliDbConnection **connections;
} DbConfigCtx;
// A string member of the connection into `out`, sized for `capacity`, empty where it is none. 0 where it is there and
// is no string, or with why given where it is longer than `out` holds
EMBED_INLINE int config_text(const DbConfigCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    const char *name = args->name;
    char *out = args->out;
    const unsigned int member =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = node, .name = name);
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = member, .length_pointer = EMBED_NULL);
    // a setting cut short would name another server, user or file
    if ((text != EMBED_NULL) && (cellul.len(&(CatenaFinitaCfg){.src = text, .cap = args->capacity}) == args->capacity))
    {
        command_line_message_put(&(MessageCfg){.id = "db-config.connection-setting-too-long",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"setting"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = out, .src = (text != EMBED_NULL) ? text : "", .cap = args->capacity});
    return (member == JSON_NONE) || (text != EMBED_NULL);
}

int cli_db_connection_get(const CliDbConnectionErrMsgCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = args->connection_out, .val = 0, .bytes = EMBED_SIZEOF(*args->connection_out)});
    if ((EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                    .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                       .object = args->node, .name = "name"),
                    .length_pointer = EMBED_NULL) == EMBED_NULL) ||
        (EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                    .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                       .object = args->node, .name = "type"),
                    .length_pointer = EMBED_NULL) == EMBED_NULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("db-config.connection-no-name-no"));
        return 0;
    }
    const unsigned int port = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->node, .name = "port");
    const char *const digits = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                          .node = port, .type = CFG_JSON_NUMBER)
                                   ? args->json->text + args->json->node[port].text
                                   : EMBED_NULL;
    unsigned long long value = 0ULL;
    int whole = (port == JSON_NONE) || ((digits != EMBED_NULL) && (args->json->node[port].length <= 5ULL));
    for (unsigned long long at = 0ULL; (digits != EMBED_NULL) && whole && (at < args->json->node[port].length);
         at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        whole = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)digits[at]});
        value = (value * 10ULL) + (unsigned long long)(digits[at] - '0');
    }
    const unsigned int matters = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                            .object = args->node, .name = "matters");
    // the texts say why where one is too long, and the wrong type goes out where none of them did
    const unsigned long long said = args->err_msg->at;
    const int texts = EMBED_CALL(config_text, DbConfigCtx, .json = args->json, .node = args->node, .name = "name",
                                 .out = args->connection_out->name,
                                 .capacity = EMBED_SIZEOF(args->connection_out->name), .err_msg = args->err_msg) &&
                      EMBED_CALL(config_text, DbConfigCtx, .json = args->json, .node = args->node, .name = "type",
                                 .out = args->connection_out->type,
                                 .capacity = EMBED_SIZEOF(args->connection_out->type), .err_msg = args->err_msg) &&
                      EMBED_CALL(config_text, DbConfigCtx, .json = args->json, .node = args->node, .name = "host",
                                 .out = args->connection_out->host,
                                 .capacity = EMBED_SIZEOF(args->connection_out->host), .err_msg = args->err_msg) &&
                      EMBED_CALL(config_text, DbConfigCtx, .json = args->json, .node = args->node, .name = "user",
                                 .out = args->connection_out->user,
                                 .capacity = EMBED_SIZEOF(args->connection_out->user), .err_msg = args->err_msg) &&
                      EMBED_CALL(config_text, DbConfigCtx, .json = args->json, .node = args->node, .name = "database",
                                 .out = args->connection_out->database,
                                 .capacity = EMBED_SIZEOF(args->connection_out->database), .err_msg = args->err_msg) &&
                      EMBED_CALL(config_text, DbConfigCtx, .json = args->json, .node = args->node, .name = "file",
                                 .out = args->connection_out->file,
                                 .capacity = EMBED_SIZEOF(args->connection_out->file), .err_msg = args->err_msg) &&
                      EMBED_CALL(config_text, DbConfigCtx, .json = args->json, .node = args->node, .name = "ssh",
                                 .out = args->connection_out->ssh, .capacity = EMBED_SIZEOF(args->connection_out->ssh),
                                 .err_msg = args->err_msg) &&
                      EMBED_CALL(config_text, DbConfigCtx, .json = args->json, .node = args->node, .name = "guard",
                                 .out = args->connection_out->guard,
                                 .capacity = EMBED_SIZEOF(args->connection_out->guard), .err_msg = args->err_msg);
    if (!texts || !whole || (value > 65535ULL) ||
        ((matters != JSON_NONE) &&
         !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = matters,
                     .type = CFG_JSON_TRUE) &&
         !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = matters,
                     .type = CFG_JSON_FALSE)))
    {
        if (args->err_msg->at == said)
        {
            mmgr_line_put(args->err_msg, command_line_message("db-config.connection-setting-wrong-type"));
        }
        return 0;
    }
    args->connection_out->port = (unsigned int)value;
    args->connection_out->matters = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                               .json_read = args->json, .node = matters, .type = CFG_JSON_TRUE);
    return 1;
}

// the connections that databases.json at the tree's top folder names, in a cell of their count and one more, into
// `connections`. The caller gives it back either way. Their count, 0 where it is not there. Or -1 with why
// given where it does not read or the cellblock could not meet them
static int config_read(const DbConfigCtx *args)
{
    const char *root = args->root;
    VerbaLinea *err_msg = args->err_msg;
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = "databases.json", .joined = path);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_db_owner);
    Json json = {0};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea read_err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // the file's bytes read as the text they are
    const unsigned int root_node =
        (bytes != EMBED_NULL) ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                           .json = &json, .text = (const char *)bytes, .size = size, .nodes_more = 0u,
                                           .text_more = 0ULL, .err_msg = &read_err_msg, .owner = g_db_owner)
                              : JSON_NONE;
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_db_owner);
    const unsigned int connections = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                                .object = root_node, .name = "connections");
    unsigned int named = 0u;
    while ((root_node != JSON_NONE) && (named < CLI_DB_CONNECTIONS) &&
           (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json, .array = connections,
                       .index = named) != JSON_NONE))
    {
        named += 1u;
    }
    *args->connections =
        g_platform_guard->temporary_buf_alloc((named + 1ULL) * EMBED_SIZEOF(*(*args->connections)), g_db_owner);
    if ((*args->connections) == EMBED_NULL)
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        mmgr_line_put(err_msg, command_line_message("db-config.databases-json-not-enough"));
        return -1;
    }
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    int count = 0;
    for (unsigned int at = 0u;
         (root_node != JSON_NONE) && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                 .json_read = &json, .array = connections, .index = at) != JSON_NONE);
         at += 1u)
    {
        if ((count < (int)CLI_DB_CONNECTIONS) &&
            !EMBED_CALL(cli_db_connection_err_msg.connection_get, CliDbConnectionErrMsgCfg, .json = &json,
                        .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                           .array = connections, .index = at),
                        .connection_out = &(*args->connections)[count], .err_msg = &read_err_msg))
        {
            break;
        }
        count += (count < (int)CLI_DB_CONNECTIONS) ? 1 : 0;
    }
    const int object =
        (root_node != JSON_NONE) &&
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = root_node,
                   .type = CFG_JSON_OBJECT) &&
        ((connections == JSON_NONE) || EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                                  .node = connections, .type = CFG_JSON_ARRAY));
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    if (!object || (read_err_msg.at > 0ULL))
    {
        mmgr_line_put(err_msg, command_line_message("db-config.databases-json"));
        mmgr_line_put_n(err_msg, read_err_msg.out, read_err_msg.at);
        if (read_err_msg.at == 0ULL)
        {
            mmgr_line_put(err_msg, command_line_message("db-config.not-object-connections"));
        }
        return -1;
    }
    return count;
}

// a member's name written, after the one before it
EMBED_INLINE void config_member(const DbConfigCtx *args)
{
    const char *const after_value = args->writing->pretty ? ",\n" : ",";
    const char *const after_open = args->writing->pretty ? "\n" : "";
    mmgr_line_put(args->writing->out, args->writing->written ? after_value : after_open);
    mmgr_line_put(args->writing->out, args->writing->pretty ? args->writing->indent : "");
    mmgr_line_put(args->writing->out, args->writing->pretty ? "  \"" : "\"");
    mmgr_line_put(args->writing->out, args->name);
    mmgr_line_put(args->writing->out, args->writing->pretty ? "\": " : "\":");
    args->writing->written = 1;
}

// a text member written where the connection sets it, or always where `always`
EMBED_INLINE void config_text_write(const DbConfigCtx *args)
{
    const char *text = args->text;
    if (args->always || (text[0] != '\0'))
    {
        config_member(args);
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->writing->out, .text = text,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}));
    }
}

// a connection written as databases.json stores it, in the order of its settings, with those that it leaves unset left
// out. Where `pretty`, it goes a member to a line at `indent` spaces in, else on one line
EMBED_INLINE void config_on_write(const DbConfigCtx *args)
{
    CliDbConfigWriting writing = {args->out_verba_linea_pointer, args->pretty, args->indent, 0};
    mmgr_line_ch(args->out_verba_linea_pointer, '{');
    EMBED_CALL(config_text_write, DbConfigCtx, .writing = &writing, .name = "name", .text = args->connection->name,
               .always = 1);
    EMBED_CALL(config_text_write, DbConfigCtx, .writing = &writing, .name = "type", .text = args->connection->type,
               .always = 1);
    EMBED_CALL(config_text_write, DbConfigCtx, .writing = &writing, .name = "host", .text = args->connection->host,
               .always = 0);
    if (args->connection->port != 0u)
    {
        EMBED_CALL(config_member, DbConfigCtx, .writing = &writing, .name = "port");
        mmgr_line_decimal(args->out_verba_linea_pointer, args->connection->port, 1u);
    }
    EMBED_CALL(config_text_write, DbConfigCtx, .writing = &writing, .name = "user", .text = args->connection->user,
               .always = 0);
    EMBED_CALL(config_text_write, DbConfigCtx, .writing = &writing, .name = "database",
               .text = args->connection->database, .always = 0);
    EMBED_CALL(config_text_write, DbConfigCtx, .writing = &writing, .name = "file", .text = args->connection->file,
               .always = 0);
    EMBED_CALL(config_text_write, DbConfigCtx, .writing = &writing, .name = "ssh", .text = args->connection->ssh,
               .always = 0);
    if (args->connection->matters)
    {
        EMBED_CALL(config_member, DbConfigCtx, .writing = &writing, .name = "matters");
        mmgr_line_put(args->out_verba_linea_pointer, "true");
    }
    EMBED_CALL(config_text_write, DbConfigCtx, .writing = &writing, .name = "guard", .text = args->connection->guard,
               .always = 0);
    mmgr_line_put(args->out_verba_linea_pointer, args->pretty ? "\n" : "");
    mmgr_line_put(args->out_verba_linea_pointer, args->pretty ? args->indent : "");
    mmgr_line_ch(args->out_verba_linea_pointer, '}');
}

// the connections of `connections`, `count` of them, written to databases.json as serde_json's pretty writer
// positions them out: 1, or 0 with why given
EMBED_INLINE int config_write(const DbConfigCtx *args)
{
    const char *root = args->root;
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = "databases.json", .joined = path);
    PlatformText out_grown;
    platform_text_begun(&out_grown, CLI_DB_CONFIG_CAPACITY, platform_place_g_db_owner, PLATFORM_TIER_TEMPORARY);
    VerbaLinea *const out_line = &out_grown.line;
    mmgr_line_put(out_line, (args->count == 0u) ? "{\n  \"connections\": []\n}\n" : "{\n  \"connections\": [\n");
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(out_line, "    ");
        EMBED_CALL(config_on_write, DbConfigCtx, .connection = &(*args->connections)[at], .pretty = 1, .indent = "    ",
                   .out_verba_linea_pointer = out_line);
        mmgr_line_put(out_line, (at + 1u < args->count) ? ",\n" : "\n  ]\n}\n");
    }
    const int written = mmgr_line_ok(out_line) &&
                        EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                   .bytes = out_grown.cell, .size = platform_text_size(&out_grown));
    platform_text_ended(&out_grown);
    if (!written)
    {
        mmgr_line_put(args->err_msg, command_line_message("db-config.databases-json-cannot-write"));
        return 0;
    }
    return 1;
}

int cli_db_by_name(const CliDbRootNameCfg *args)
{
    CliDbConnection *connections = EMBED_NULL;
    CliDbConnection *connection = args->connection_out;
    const int count =
        EMBED_CALL(config_read, DbConfigCtx, .connections = &connections, .root = args->root, .err_msg = args->err_msg);
    for (int at = 0; at < count; at += 1)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = connections[at].name, .other = args->name, .cap = POOL_BYTES}))
        {
            *connection = connections[at];
            g_platform_guard->buf_release(connections, g_db_owner);
            return 1;
        }
    }
    g_platform_guard->buf_release(connections, g_db_owner);
    if (count >= 0)
    {
        command_line_message_put(&(MessageCfg){.id = "db-config.databases-json-no-connection",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
    }
    return 0;
}

int cli_db_save(const CliDbConnectionCfg *args)
{
    CliDbConnection *connections = EMBED_NULL;
    unsigned long long start = 0ULL;
    unsigned long long end = cellul.len(&(CatenaFinitaCfg){.src = args->connection->name, .cap = POOL_BYTES});
    while ((start < end) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = args->connection->name[start]}) != EMBED_NULL))
    {
        start += 1ULL;
    }
    if (start == end)
    {
        mmgr_line_put(args->err_msg, command_line_message("db-config.connection-needs-name"));
        return 0;
    }
    if ((!cellul.eq(&(CatenaFinitaCfg){.src = args->connection->type, .other = "postgres", .cap = POOL_BYTES})) &&
        (!cellul.eq(&(CatenaFinitaCfg){.src = args->connection->type, .other = "mysql", .cap = POOL_BYTES})) &&
        (!cellul.eq(&(CatenaFinitaCfg){.src = args->connection->type, .other = "sqlite", .cap = POOL_BYTES})))
    {
        command_line_message_put(&(MessageCfg){.id = "db-config.not-supported-database-type",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"type"},
                                               .values = (const char *const[]){args->connection->type},
                                               .count = 1u});
        return 0;
    }
    const int count =
        EMBED_CALL(config_read, DbConfigCtx, .connections = &connections, .root = args->root, .err_msg = args->err_msg);
    if (count < 0)
    {
        g_platform_guard->buf_release(connections, g_db_owner);
        return 0;
    }
    const char *const old = (args->was != EMBED_NULL) ? args->was : args->connection->name;
    int found = -1;
    for (int at = 0; at < count; at += 1)
    {
        if ((!cellul.eq(&(CatenaFinitaCfg){.src = old, .other = args->connection->name, .cap = POOL_BYTES})) &&
            (cellul.eq(
                &(CatenaFinitaCfg){.src = connections[at].name, .other = args->connection->name, .cap = POOL_BYTES})))
        {
            g_platform_guard->buf_release(connections, g_db_owner);
            command_line_message_put(&(MessageCfg){.id = "db-config.project-connection-already",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){args->connection->name},
                                                   .count = 1u});
            return 0;
        }
        found = ((found < 0) &&
                 (cellul.eq(&(CatenaFinitaCfg){.src = connections[at].name, .other = old, .cap = POOL_BYTES})))
                    ? at
                    : found;
    }
    if ((found < 0) && (count == (int)CLI_DB_CONNECTIONS))
    {
        g_platform_guard->buf_release(connections, g_db_owner);
        mmgr_line_put(args->err_msg, command_line_message("db-config.databases-json-maximum-number"));
        return 0;
    }
    connections[(found >= 0) ? found : count] = *args->connection;
    const int written =
        EMBED_CALL(config_write, DbConfigCtx, .connections = &connections, .root = args->root,
                   .count = (found >= 0) ? (unsigned int)count : (unsigned int)count + 1u, .err_msg = args->err_msg);
    g_platform_guard->buf_release(connections, g_db_owner);
    return written;
}

int cli_db_remove(const CliDbRootNameCfg *args)
{
    CliDbConnection *connections = EMBED_NULL;
    const int count =
        EMBED_CALL(config_read, DbConfigCtx, .connections = &connections, .root = args->root, .err_msg = args->err_msg);
    if (count < 0)
    {
        g_platform_guard->buf_release(connections, g_db_owner);
        return 0;
    }
    unsigned int remaining = 0u;
    for (int at = 0; at < count; at += 1)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = connections[at].name, .other = args->name, .cap = POOL_BYTES}))
        {
            char account[PATH_MAX_LEN];
            char why[ERR_MSG_MAX_LEN];
            VerbaLinea account_line = {account, EMBED_SIZEOF(account), 0ULL};
            VerbaLinea forgot = {why, EMBED_SIZEOF(why), 0ULL};
            EMBED_CALL(cli_db_connection_out_type.account, CliDbConnectionOutTypeCfg, .connection = &connections[at],
                       .out = &account_line);
            mmgr_line_finish(&account_line);
            (void)EMBED_CALL(err_msg_service_internal.keychain_forget, ErrMsgServiceCtx, .service = "database",
                             .account = account, .err_msg = &forgot);
            continue;
        }
        connections[remaining] = connections[at];
        remaining += 1u;
    }
    const int written = EMBED_CALL(config_write, DbConfigCtx, .connections = &connections, .root = args->root,
                                   .count = remaining, .err_msg = args->err_msg);
    g_platform_guard->buf_release(connections, g_db_owner);
    return written;
}

int cli_db_list(const CliDbOutRootCfg *args)
{
    CliDbConnection *connections = EMBED_NULL;
    const int read =
        EMBED_CALL(config_read, DbConfigCtx, .connections = &connections, .root = args->root, .err_msg = args->err_msg);
    if (read < 0)
    {
        g_platform_guard->buf_release(connections, g_db_owner);
        return 0;
    }
    mmgr_line_ch(args->out, '[');
    for (int at = 0; at < read; at += 1)
    {
        const CliDbConnection *const connection = &connections[at];
        CliDbOpen *opened = EMBED_NULL;
        for (unsigned int one = 0u; (one < args->count) && (opened == EMBED_NULL); one += 1u)
        {
            opened =
                (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_db.name, CliDbCfg, .open_read = args->opens[one]),
                                              .other = connection->name,
                                              .cap = POOL_BYTES}))
                    ? args->opens[one]
                    : EMBED_NULL;
        }
        char account[PATH_MAX_LEN];
        char password[NAME_MAX_LEN];
        VerbaLinea account_line = {account, EMBED_SIZEOF(account), 0ULL};
        EMBED_CALL(cli_db_connection_out_type.account, CliDbConnectionOutTypeCfg, .connection = connection,
                   .out = &account_line);
        mmgr_line_finish(&account_line);
        const int list_entries =
            (!cellul.eq(&(CatenaFinitaCfg){.src = connection->type, .other = "sqlite", .cap = POOL_BYTES})) &&
            EMBED_CALL(service_internal.keychain_read, ServiceCtx, .service = "database", .account = account,
                       .out = password, .capacity = EMBED_SIZEOF(password));
        mmgr_line_put(args->out, (at > 0) ? ",{\"connection\":" : "{\"connection\":");
        EMBED_CALL(config_on_write, DbConfigCtx, .connection = connection, .pretty = 0, .indent = "",
                   .out_verba_linea_pointer = args->out);
        mmgr_line_put(args->out,
                      (opened != EMBED_NULL) ? ",\"open\":true,\"version\":" : ",\"open\":false,\"version\":null");
        if (opened != EMBED_NULL)
        {
            const char *const version = EMBED_CALL(cli_db.version, CliDbCfg, .open_read = opened);
            const char *const transaction = EMBED_CALL(cli_db_err_msg.transaction, CliDbErrMsgCfg, .open = opened);
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = version,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = version, .cap = POOL_BYTES}));
            mmgr_line_put(args->out, ",\"transaction\":");
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = transaction,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = transaction, .cap = POOL_BYTES}));
            mmgr_line_put(args->out, ",\"zone\":");
            char zone[NAME_MAX_LEN];
            VerbaLinea zone_line = {zone, EMBED_SIZEOF(zone), 0ULL};
            EMBED_CALL(cli_db_out_count.zone, CliDbOutCountCfg, .open = opened, .out = &zone_line);
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = zone_line.out,
                       .length = zone_line.at);
        }
        else
        {
            mmgr_line_put(args->out, ",\"transaction\":null,\"zone\":null");
        }
        mmgr_line_put(args->out, list_entries ? ",\"passwordKept\":true}" : ",\"passwordKept\":false}");
    }
    mmgr_line_ch(args->out, ']');
    g_platform_guard->buf_release(connections, g_db_owner);
    return 1;
}
