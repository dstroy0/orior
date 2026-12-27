// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_shapes.c: a server's answer read, and what it reports written in orior's own shapes. That is a place, a path,
// a hover as Markdown, a completion as the editor's item, a diagnostic and a location. No request about a place reaches
// a server that gets the tree's slices. Thus a place goes and comes back on the file's own lines
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../text/measured.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

void servers_read_state_begin(const ServersReadStateAnswerCtx *args)
{
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &args->read_state->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

unsigned int servers_read(const ServersReadStateCtx *args)
{
    g_platform_guard->buf_release(args->read_state->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), args->read_state->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&args->read_state->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char quiet[256];
    VerbaLinea err_msg = {quiet, EMBED_SIZEOF(quiet), 0ULL};
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                      .json = &args->read_state->json, .text = args->text, .size = args->size, .nodes_more = 0u,
                      .text_more = 0ULL, .err_msg = &err_msg, .owner = g_servers_owner);
}

unsigned int servers_answer_read(const ServersReadStateAnswerCtx *args)
{
    const unsigned int root =
        EMBED_CALL(servers_read_state_internal.read, ServersReadStateCtx, .read_state = args->read_state,
                   .text = args->answer->text, .size = args->answer->size);
    g_platform_guard->buf_release(args->answer->message, g_servers_owner);
    args->answer->message = EMBED_NULL;
    return root;
}

int servers_request(const ServersErrMsgCtx *args)
{
    const char *method = args->method;
    const VerbaLinea *params = args->params;
    unsigned long long wait = args->wait;
    LspAnswer *answer = args->answer;
    VerbaLinea *err_msg = args->err_msg;
    *answer = (LspAnswer){EMBED_NULL, EMBED_NULL, 0ULL};
    if (!mmgr_line_ok(params))
    {
        mmgr_line_put(err_msg, command_line_message("servers-shapes.parameters-request-too-large"));
        return 0;
    }
    // the call waits on a server that gets the tree's slices until it answers
    EMBED_CALL(servers_internal.request_begin, ServersCtx, .server_read = args->server);
    const int requested =
        EMBED_CALL(lsp_err_msg_length.request, LspErrMsgLengthCfg, .lsp = args->server, .method = method,
                   .params = params->out, .length = params->at, .wait = wait, .answer = answer, .err_msg = err_msg);
    EMBED_CALL(servers_internal.request_end, ServersCtx, .server_read = args->server);
    return requested;
}

int servers_request_at(const ServersPathCtx *args)
{
    const char *path = args->path;
    unsigned int line = args->line;
    unsigned int col = args->col;
    const char *added = args->added;
    char text[SERVERS_PARAMS];
    VerbaLinea params = {text, EMBED_SIZEOF(text), 0ULL};
    EMBED_CALL(lsp_path.at, LspPathCfg, .path = path, .line = line, .col = col, .added = added,
               .params_verba_linea_pointer = &params);
    return EMBED_CALL(servers_err_msg_internal.request, ServersErrMsgCtx, .server = args->server,
                      .method = args->method, .params = &params, .wait = args->wait, .answer = args->answer,
                      .err_msg = args->err_msg);
}

unsigned long long servers_json_integer(const ServersJsonNodeOtherwiseCtx *args)
{
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = args->node,
                    .type = CFG_JSON_NUMBER) ||
        (args->json->node[args->node].length == 0ULL))
    {
        return args->otherwise;
    }
    const char *const digits = args->json->text + args->json->node[args->node].text;
    unsigned long long value = 0ULL;
    for (unsigned long long at = 0ULL; at < args->json->node[args->node].length; at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)digits[at]})) ||
            (value > (~0ULL - 9ULL) / 10ULL))
        {
            return args->otherwise;
        }
        value = (value * 10ULL) + (unsigned long long)(digits[at] - '0');
    }
    return value;
}

TextPosition servers_position(const ServersJsonNodeOtherwiseCtx *args)
{
    // the call cuts a place past 2^32 units to its low word, as it reads the protocol's unsigned integer
    const TextPosition place = {
        (unsigned int)EMBED_CALL(servers_json_node_otherwise_internal.integer, ServersJsonNodeOtherwiseCtx,
                                 .json = args->json,
                                 .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                    .json_read = args->json, .object = args->node, .name = "line"),
                                 .otherwise = 0ULL),
        (unsigned int)EMBED_CALL(servers_json_node_otherwise_internal.integer, ServersJsonNodeOtherwiseCtx,
                                 .json = args->json,
                                 .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                    .json_read = args->json, .object = args->node, .name = "character"),
                                 .otherwise = 0ULL)};
    return place;
}

void servers_path_write(const ServersPathErrMsgCtx *args)
{
    char written[PATH_MAX_LEN];
    VerbaLinea displayed = {written, EMBED_SIZEOF(written), 0ULL};
    EMBED_CALL(servers_path_err_msg_internal.tree_path, ServersPathErrMsgCtx, .tree = args->tree, .path = args->path,
               .out = &displayed);
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)written, .length = mmgr_line_ok(&displayed) ? displayed.at : 0ULL);
}

void servers_markdown_get(const ServersJsonOutCtx *args)
{
    unsigned long long size = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = args->contents, .length_pointer = &size);
    if (text != EMBED_NULL)
    {
        mmgr_line_put_n(args->out, text, size);
        return;
    }
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = args->contents,
                   .type = CFG_JSON_ARRAY))
    {
        // the call leaves out a part that writes nothing, with the break before it. It measures each before it writes
        // it
        int written = 0;
        for (unsigned int part = args->json->node[args->contents].first; part != JSON_NONE;
             part = args->json->node[part].next)
        {
            char piece[64];
            VerbaLinea measure;
            EMBED_CALL(cli_measured_piece.measure_begin, CliMeasuredPieceCfg, .line = &measure, .piece = piece,
                       .piece_size = EMBED_SIZEOF(piece));
            EMBED_CALL(servers_json_out_internal.markdown_get, ServersJsonOutCtx, .json = args->json, .contents = part,
                       .out = &measure);
            if (EMBED_CALL(cli_measured_table.measure, CliMeasuredCfg, .line_read = &measure) == 0ULL)
            {
                continue;
            }
            mmgr_line_put(args->out, written ? "\n\n" : "");
            EMBED_CALL(servers_json_out_internal.markdown_get, ServersJsonOutCtx, .json = args->json, .contents = part,
                       .out = args->out);
            written = 1;
        }
        return;
    }
    unsigned long long language_size = 0ULL;
    const char *const language =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->contents, .name = "language"),
                   .length_pointer = &language_size);
    unsigned long long value_size = 0ULL;
    const char *const value =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->contents, .name = "value"),
                   .length_pointer = &value_size);
    if (value == EMBED_NULL)
    {
        return;
    }
    if (language != EMBED_NULL)
    {
        mmgr_line_put(args->out, "```");
        mmgr_line_put_n(args->out, language, language_size);
        mmgr_line_ch(args->out, '\n');
        mmgr_line_put_n(args->out, value, value_size);
        mmgr_line_put(args->out, "\n```");
        return;
    }
    mmgr_line_put_n(args->out, value, value_size);
}

typedef struct
{
    unsigned long long type;
    const Json *json;
    unsigned int one;
    const char *name;
    unsigned long long *size;
    VerbaLinea *out;
} ServersShapesCtx;
// the type the editor shows for the protocol's type of a completion
EMBED_INLINE const char *shapes_type_get(const ServersShapesCtx *args)
{
    switch (args->type)
    {
    case 2ULL:
    case 3ULL:
    case 4ULL:
        return "function";
    case 5ULL:
    case 10ULL:
        return "field";
    case 6ULL:
        return "variable";
    case 7ULL:
    case 8ULL:
    case 13ULL:
    case 22ULL:
    case 25ULL:
        return "type";
    case 9ULL:
        return "module";
    case 12ULL:
    case 20ULL:
    case 21ULL:
        return "constant";
    case 14ULL:
        return "keyword";
    case 15ULL:
        return "snippet";
    case 24ULL:
        return "operator";
    default:
        return "word";
    }
}

// a string member of `one`, EMBED_NULL where it has none
EMBED_INLINE const char *shapes_member(const ServersShapesCtx *args)
{
    const Json *json = args->json;
    const char *name = args->name;
    return EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                         .object = args->one, .name = name),
                      .length_pointer = args->size);
}

// What one call of servers_item_get works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char detail[COMPLETIONS_TEXT];
} CliServersItemGetCell;

// servers_item_get, working in `cell`
static void cli_servers_item_get_with(const ServersJsonOneCtx *args, CliServersItemGetCell *cell)
{
    unsigned long long label_size = 0ULL;
    const char *label = EMBED_CALL(shapes_member, ServersShapesCtx, .json = args->json, .one = args->one,
                                   .name = "label", .size = &label_size);
    label = (label != EMBED_NULL) ? label : "";
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = label, .size = label_size, .from_u64s = &from,
               .to_u64s = &to);
    while ((to - from >= 3ULL) &&
           (memor.cmp(&(MemoriaCfg){.src = label + from, .other = "\xe2\x80\xa2", .bytes = 3u}) == 0))
    {
        from += 3ULL;
    }
    unsigned long long inner_from = 0ULL;
    unsigned long long inner_to = 0ULL;
    EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = label + from, .size = to - from,
               .from_u64s = &inner_from, .to_u64s = &inner_to);
    const char *const displayed = label + from + inner_from;
    const unsigned long long displayed_size = inner_to - inner_from;
    unsigned long long name_size = 0ULL;
    const char *name = EMBED_CALL(shapes_member, ServersShapesCtx, .json = args->json, .one = args->one,
                                  .name = "filterText", .size = &name_size);
    if (name == EMBED_NULL)
    {
        name = displayed;
        name_size = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = displayed, .at = name_size,
                               .size = displayed_size, .set = "( ");
    }
    unsigned long long insert_size = 0ULL;
    const char *insert = EMBED_CALL(
        json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                           .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                .json_read = args->json, .object = args->one, .name = "textEdit"),
                           .name = "newText"),
        .length_pointer = &insert_size);
    insert = (insert != EMBED_NULL) ? insert
                                    : EMBED_CALL(shapes_member, ServersShapesCtx, .json = args->json, .one = args->one,
                                                 .name = "insertText", .size = &insert_size);
    if (insert == EMBED_NULL)
    {
        insert = name;
        insert_size = name_size;
    }
    VerbaLinea detail = {cell->detail, EMBED_SIZEOF(cell->detail), 0ULL};
    unsigned long long detail_src_size = 0ULL;
    const char *const detail_src = EMBED_CALL(shapes_member, ServersShapesCtx, .json = args->json, .one = args->one,
                                              .name = "detail", .size = &detail_src_size);
    if (detail_src != EMBED_NULL)
    {
        mmgr_line_put_n(&detail, detail_src, detail_src_size);
        mmgr_line_ch(&detail, ' ');
    }
    mmgr_line_put_n(&detail, displayed, displayed_size);
    const unsigned long long detail_size = mmgr_line_ok(&detail) ? detail.at : 0ULL;
    unsigned long long detail_from = 0ULL;
    unsigned long long detail_to = 0ULL;
    EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = cell->detail, .size = detail_size,
               .from_u64s = &detail_from, .to_u64s = &detail_to);
    const char *const type =
        EMBED_CALL(shapes_type_get, ServersShapesCtx,
                   .type = EMBED_CALL(servers_json_node_otherwise_internal.integer, ServersJsonNodeOtherwiseCtx,
                                      .json = args->json,
                                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                         .json_read = args->json, .object = args->one, .name = "type"),
                                      .otherwise = 1ULL));
    (void)EMBED_CALL(edits_items.completion_append, EditsItemsCfg, .items = args->items, .label = name,
                     .label_size = name_size, .type = type, .detail = cell->detail + detail_from,
                     .detail_size = detail_to - detail_from, .insert = insert, .insert_size = insert_size,
                     .snippet = 0);
}

void servers_item_get(const ServersJsonOneCtx *args)
{
    CliServersItemGetCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_servers_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    cli_servers_item_get_with(args, cell);
    g_platform_guard->buf_release(cell, g_servers_owner);
}

void servers_diagnostic_get(const ServersJsonCtx *args)
{
    const unsigned int range = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                          .object = args->one, .name = "range");
    const TextPosition from =
        EMBED_CALL(servers_json_node_otherwise_internal.place, ServersJsonNodeOtherwiseCtx, .json = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = range, .name = "start"));
    const TextPosition to =
        EMBED_CALL(servers_json_node_otherwise_internal.place, ServersJsonNodeOtherwiseCtx, .json = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = range, .name = "end"));
    const unsigned int message = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                            .object = args->one, .name = "message");
    unsigned long long size = 0ULL;
    const char *text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                                  .node = message, .length_pointer = &size);
    text = (text != EMBED_NULL) ? text
                                : EMBED_CALL(shapes_member, ServersShapesCtx, .json = args->json, .one = message,
                                             .name = "value", .size = &size);
    // the call cuts the severity to its low byte, as the protocol's 1 to 4 always fits
    const unsigned int severity =
        (unsigned int)(EMBED_CALL(servers_json_node_otherwise_internal.integer, ServersJsonNodeOtherwiseCtx,
                                  .json = args->json,
                                  .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                     .json_read = args->json, .object = args->one, .name = "severity"),
                                  .otherwise = 1ULL) &
                       0xffULL);
    *args->diagnostic =
        (ServerDiagnostic){from.line, from.col, to.line, to.col, severity, (text != EMBED_NULL) ? text : "", size};
}
