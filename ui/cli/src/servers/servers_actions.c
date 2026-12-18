// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_actions.c: the quick fixes and refactorings for a span of a file. First come the checkers' fixes of the
// findings that touch it. Then come what its server offers, and what each plugin server that has it open offers. Each
// gets the diagnostics that it gave that touch it. A fix offered for a diagnostic and again for its note shows once.
// The fixes that can run come first, and the preferred fixes before the rest.
//
// An action of a plugin's server carries the plugin's id. Thus that server carries it out (servers_act.c). A server
// that gets the file as a slice gets the ask about the slice's lines, with the diagnostics on them.
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/servers/servers_internal.h"

typedef struct
{
    CliKeyed *keyed;
    const char *key;
    unsigned int array;
    CliTextPosition from;
    CliTextPosition to;
    int *written;
    VerbaLinea *out;
    unsigned int all;
    const char *path;
    const char *uri;
    VerbaLinea *params;
    const CliJson *json;
    unsigned int one;
    const char *plugin;
    CliLsp *server;
    VerbaLinea *err_msg;
    CliServersReadState *read_state;
    unsigned int *root_out;
} ServersActionsCtx;

// The answer of the last ask, kept for its act. It holds the file that it is for. It also holds the tree of its actions
// in a store, with the place of its array. The window's thread alone asks and acts
static char s_actions_path[CLI_PATH_MAX_LEN];
static CliJsonStored s_actions;
static unsigned int s_actions_array;

// the place `place` written as the protocol's `{"line", "character"}` after `out`
EMBED_INLINE void actions_place_put(const ServersActionsCtx *args)
{
    mmgr_line_put(args->out, "{\"line\":");
    mmgr_line_decimal(args->out, args->from.line, 1u);
    mmgr_line_put(args->out, ",\"character\":");
    mmgr_line_decimal(args->out, args->from.col, 1u);
    mmgr_line_ch(args->out, '}');
}

// The server of the file at `path`, referenced for the caller. A server that gets the file as a slice starts where the
// watcher let it go. NULL where none has the file open and none starts
EMBED_INLINE CliLsp *actions_server(const ServersActionsCtx *args)
{
    return EMBED_CALL(cli_servers_path_lsp_internal.slice, CliServersPathLspCtx, .path = args->path)
               ? EMBED_CALL(cli_servers_path_lsp_internal.owner_start, CliServersPathLspCtx, .path = args->path)
               : EMBED_CALL(cli_servers_path_lsp_internal.owner_answering, CliServersPathLspCtx, .path = args->path);
}

// the line `from.line` of the file at `path` moved onto the line of its slice where its server gets it as a slice,
// into `root_out`. 1, or 0 with why given where the slice holds none of the line
EMBED_INLINE int actions_line_in(const ServersActionsCtx *args)
{
    *args->root_out = args->from.line;
    if (!EMBED_CALL(cli_servers_path_lsp_internal.slice, CliServersPathLspCtx, .path = args->path) ||
        EMBED_CALL(cli_servers_path_line_internal.slice_in, CliServersPathLineCtx, .path = args->path,
                   .line = args->from.line, .into = args->root_out))
    {
        return 1;
    }
    mmgr_line_put(args->err_msg, cli_message("servers-actions.line-outside-part-file"));
    return 0;
}

int cli_servers_actions(const CliServersActionsCfg *args)
{
    CliLsp *const server = EMBED_CALL(actions_server, ServersActionsCtx, .path = args->path);
    if (server == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "servers-actions.no-language-server-open",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){args->path},
                                         .count = 1u});
        return -1;
    }
    // the span's lines as the server reads them: the slice's, where it gets the file as a slice
    CliTextPosition from = args->from;
    CliTextPosition to = args->to;
    if (!EMBED_CALL(actions_line_in, ServersActionsCtx, .path = args->path, .from = args->from, .root_out = &from.line,
                    .err_msg = args->err_msg) ||
        !EMBED_CALL(actions_line_in, ServersActionsCtx, .path = args->path, .from = args->to, .root_out = &to.line,
                    .err_msg = args->err_msg))
    {
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
        return -1;
    }
    EMBED_CALL(cli_servers_internal.request_begin, CliServersCtx, .server_read = server);
    char uri[CLI_PATH_MAX_LEN * 3u];
    EMBED_CALL(cli_lsp_capacity_path.uri_get, CliLspCapacityPathCfg, .path = args->path, .uri_out = uri,
               .capacity = sizeof(uri));
    // the context's diagnostics are those that the server last published for the file, as it wrote them
    unsigned long long published_size = 0ULL;
    char *const published =
        EMBED_CALL(cli_servers_path_size_internal.published_alloc, CliServersPathSizeCtx, .path = args->path,
                   .owner = g_cli_servers_owner, .mapped_size = &published_size);
    PlatformText params;
    platform_text_begun(&params, CLI_SERVERS_ANSWER, platform_place_g_cli_servers_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&params.line, "{\"textDocument\":{\"uri\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &params.line, .text = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = sizeof(uri)}));
    mmgr_line_put(&params.line, "},\"range\":{\"start\":");
    EMBED_CALL(actions_place_put, ServersActionsCtx, .out = &params.line, .from = from);
    mmgr_line_put(&params.line, ",\"end\":");
    EMBED_CALL(actions_place_put, ServersActionsCtx, .out = &params.line, .from = to);
    mmgr_line_put(&params.line, "},\"context\":{\"diagnostics\":");
    if (published != NULL)
    {
        mmgr_line_put_n(&params.line, published, published_size);
        g_platform_guard->buf_release(published, g_cli_servers_owner);
    }
    else
    {
        mmgr_line_put(&params.line, "[]");
    }
    if (args->only != NULL)
    {
        mmgr_line_put(&params.line, ",\"only\":[");
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &params.line,
                   .text = args->only,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->only, .cap = CLI_NAME_MAX_LEN}));
        mmgr_line_ch(&params.line, ']');
    }
    mmgr_line_put(&params.line, "}}");
    CliLspAnswer answer;
    const int requested =
        mmgr_line_ok(&params.line) &&
        EMBED_CALL(cli_servers_err_msg_internal.request, CliServersErrMsgCtx, .server = server,
                   .method = "textDocument/codeAction", .params = &params.line, .wait = CLI_SERVERS_REQUEST_TIMEOUT_MS,
                   .answer = &answer, .err_msg = args->err_msg);
    EMBED_CALL(cli_servers_internal.request_end, CliServersCtx, .server_read = server);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
    platform_text_ended(&params);
    if (!requested)
    {
        return -1;
    }
    // the answer read into a tree of this call, its titles written, and the tree kept for the act
    CliServersReadState read_state;
    memor.set(&(MemoriaCfg){.dst = &read_state, .val = 0, .bytes = sizeof(read_state)});
    EMBED_CALL(cli_servers_read_state_answer_internal.read_state_begin, CliServersReadStateAnswerCtx,
               .read_state = &read_state);
    const unsigned int array = EMBED_CALL(cli_servers_read_state_answer_internal.answer_read,
                                          CliServersReadStateAnswerCtx, .read_state = &read_state, .answer = &answer);
    int titles = 0;
    for (unsigned int at = 0u; (array != CLI_JSON_NONE) &&
                               EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                          .json_read = &read_state.json, .node = array, .type = CFG_JSON_ARRAY) &&
                               (at < read_state.json.node[array].count);
         at += 1u)
    {
        const unsigned int item = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                             .json_read = &read_state.json, .array = array, .index = at);
        unsigned long long length = 0ULL;
        const char *const title =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &read_state.json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                          .json_read = &read_state.json, .object = item, .name = "title"),
                       .length_pointer = &length);
        const int disabled =
            EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &read_state.json,
                       .object = item, .name = "disabled") != CLI_JSON_NONE;
        if ((title != NULL) && !disabled)
        {
            mmgr_line_put_n(args->out, title, length);
            mmgr_line_ch(args->out, '\n');
            titles += 1;
        }
    }
    const int retained = (array != CLI_JSON_NONE) &&
                         EMBED_CALL(cli_json_tree_stored.json_stored, CliJsonTreeStoredCfg,
                                    .json_read = &read_state.json, .stored = &s_actions, .owner = g_cli_servers_owner);
    s_actions_array = array;
    VerbaLinea actions_path_line = {s_actions_path, sizeof(s_actions_path), 0ULL};
    mmgr_line_put(&actions_path_line, args->path);
    (void)mmgr_line_finish(&actions_path_line);
    g_platform_guard->buf_release(read_state.json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), read_state.json.node));
    return retained ? titles : 0;
}

// `method` sent to the server of the file of the last ask with the node `edit` of `json` written as its params. 1, or
// 0 with why given. The answer goes into `read_state`, its root into `array`
EMBED_INLINE int actions_node_sent(const ServersActionsCtx *args)
{
    CliLsp *const server = EMBED_CALL(actions_server, ServersActionsCtx, .path = s_actions_path);
    if (server == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("servers-actions.language-server-file-gone"));
        return 0;
    }
    PlatformText params;
    platform_text_begun(&params, CLI_SERVERS_ANSWER, platform_place_g_cli_servers_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = args->json, .node = args->one,
               .out = &params.line, .indent = 0u, .sorted = 0);
    CliLspAnswer answer;
    EMBED_CALL(cli_servers_internal.request_begin, CliServersCtx, .server_read = server);
    const int requested =
        mmgr_line_ok(&params.line) &&
        EMBED_CALL(cli_servers_err_msg_internal.request, CliServersErrMsgCtx, .server = server, .method = args->key,
                   .params = &params.line, .wait = CLI_SERVERS_REQUEST_TIMEOUT_MS, .answer = &answer,
                   .err_msg = args->err_msg);
    EMBED_CALL(cli_servers_internal.request_end, CliServersCtx, .server_read = server);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
    platform_text_ended(&params);
    if (requested && (args->read_state != NULL))
    {
        *args->root_out = EMBED_CALL(cli_servers_read_state_answer_internal.answer_read, CliServersReadStateAnswerCtx,
                                     .read_state = args->read_state, .answer = &answer);
    }
    return requested;
}

int cli_servers_act(const CliServersActionsCfg *args)
{
    CliJson json;
    if ((s_actions.cell == NULL) || !EMBED_CALL(cli_json_tree_stored.json_pinned, CliJsonTreeStoredCfg, .json = &json,
                                                .stored_read = &s_actions, .owner = g_cli_servers_owner))
    {
        mmgr_line_put(args->err_msg, cli_message("servers-actions.no-quick-fixes-asked"));
        return 0;
    }
    // the action of the last ask that has the title
    unsigned int item = CLI_JSON_NONE;
    for (unsigned int at = 0u; (item == CLI_JSON_NONE) && (at < json.node[s_actions_array].count); at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &json, .array = s_actions_array, .index = at);
        unsigned long long length = 0ULL;
        const char *const title =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = one, .name = "title"),
                       .length_pointer = &length);
        item = ((title != NULL) &&
                (length == cellul.len(&(CatenaFinitaCfg){.src = args->title, .cap = CLI_PATH_MAX_LEN})) &&
                (memor.cmp(&(MemoriaCfg){.src = title, .other = args->title, .bytes = (embed_word)length}) == 0))
                   ? one
                   : CLI_JSON_NONE;
    }
    int done = 0;
    if (item == CLI_JSON_NONE)
    {
        cli_message_put(&(CliMessageCfg){.id = "servers-actions.no-quick-fix-titled",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"title"},
                                         .values = (const char *const[]){args->title},
                                         .count = 1u});
    }
    else
    {
        // An action with no edit asks its server to fill the edit in first. One that the server fills in with none
        // runs its command, whose edits the server asks the window to write on its own
        const unsigned int command_node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                     .json_read = &json, .object = item, .name = "command");
        const int bare_command = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                            .node = command_node, .type = CFG_JSON_STRING);
        unsigned int edit = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                       .object = item, .name = "edit");
        CliServersReadState resolved;
        memor.set(&(MemoriaCfg){.dst = &resolved, .val = 0, .bytes = sizeof(resolved)});
        EMBED_CALL(cli_servers_read_state_answer_internal.read_state_begin, CliServersReadStateAnswerCtx,
                   .read_state = &resolved);
        unsigned int resolved_root = CLI_JSON_NONE;
        const CliJson *edit_json = &json;
        if ((edit == CLI_JSON_NONE) && !bare_command &&
            EMBED_CALL(actions_node_sent, ServersActionsCtx, .key = "codeAction/resolve", .json = &json, .one = item,
                       .read_state = &resolved, .root_out = &resolved_root, .err_msg = args->err_msg) &&
            (resolved_root != CLI_JSON_NONE))
        {
            edit = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &resolved.json,
                              .object = resolved_root, .name = "edit");
            edit_json = &resolved.json;
        }
        if (edit != CLI_JSON_NONE)
        {
            EMBED_CALL(cli_servers_json_tree_out_internal.workspace_edit_get, CliServersJsonTreeOutCtx,
                       .json = edit_json, .edit = edit, .tree = args->root, .out = args->out);
            done = 1;
        }
        else if (command_node != CLI_JSON_NONE)
        {
            // a bare command is the action itself, and an action's command is its own object
            done = EMBED_CALL(actions_node_sent, ServersActionsCtx, .key = "workspace/executeCommand", .json = &json,
                              .one = bare_command ? item : command_node, .read_state = NULL, .err_msg = args->err_msg);
        }
        else
        {
            mmgr_line_put(args->err_msg, cli_message("servers-actions.quick-fix-no-edit"));
        }
        g_platform_guard->buf_release(resolved.json.node,
                                      mmgr_owner_of_buf(platform_pool_series(), resolved.json.node));
    }
    g_platform_guard->buf_release(json.node, g_cli_servers_owner);
    return done;
}
