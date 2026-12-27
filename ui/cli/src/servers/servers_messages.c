// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_messages.c: the calls of servers_messages.h, with the steps that only they take
#include "servers_messages.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/container/container.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/overseer.h"
#include "../../../../includes/program/machine/settings.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/keyed.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../builds/builds.h"
#include "../builds/compile_db.h"
#include "../code/python_paths.h"
#include "../code/schema.h"
#include "../machine/trust.h"
#include "../toolchains/checkers.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "embed_types.h"
#include "servers_changed.h"

// the max folders that the analysis gets
#define CLI_SERVERS_EXTRA_PATHS 256u

// One folder of the analysis written: where the call writes it, and whether it wrote one
typedef struct
{
    VerbaLinea *answer;
    int written;
} CliRecvPaths;

// the bytes of a text stored as an entry that the code reads at a time, as it looks through the text's lines
#define SERVERS_EMIT_WINDOW 256u

static void recv_path(const EachPathCfg *args);
EMBED_INLINE void recv_analysis(const ServersRecvCtx *args);
EMBED_INLINE unsigned long long emit_line_end(const ServersEmitCtx *args);

// whether `length` bytes of JSON contain an array with no items
int servers_recv_empty_array(const ServersRecvCtx *args)
{
    const char *text = args->text;
    unsigned long long at =
        EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = text, .size = args->length);
    if ((at == args->length) || (text[at] != '['))
    {
        return 0;
    }
    at += 1ULL;
    at += EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = text + at, .size = args->length - at);
    return (at < args->length) && (text[at] == ']');
}

// an edit the server requests passed on as each file's edits
void servers_recv_edit(const ServersRecvCtx *args)
{
    // what the call receives, read into a tree of this call
    ServersReadState read_state_record;
    memor.set(&(MemoriaCfg){.dst = &read_state_record, .val = 0, .bytes = EMBED_SIZEOF(read_state_record)});
    ServersReadState *const read_state_read = &read_state_record;
    unsigned long long size = args->size;
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx,
               .read_state = read_state_read);
    const unsigned int root = EMBED_CALL(servers_read_state_internal.read, ServersReadStateCtx,
                                         .read_state = read_state_read, .text = args->params, .size = size);
    PlatformText edits;
    platform_text_begun(&edits, SERVERS_ANSWER, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(servers_json_tree_out_internal.workspace_edit_get, ServersJsonTreeOutCtx, .json = &read_state_read->json,
               .edit = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &read_state_read->json,
                                  .object = root, .name = "edit"),
               .tree = args->sink->tree, .out = &edits.line);
    if (mmgr_line_ok(&edits.line) && (args->sink->emit != EMBED_NULL))
    {
        EMBED_CALL(args->sink->emit, EachEventJsonSizeCfg, .context = args->sink->context, .event = "lsp-edits",
                   .json = edits.cell, .size = platform_text_size(&edits));
    }
    platform_text_ended(&edits);
    g_platform_guard->buf_release(read_state_read->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), read_state_read->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&read_state_read->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

// a folder the tree's scripts put on `sys.path` written as a JSON string after those written
static void recv_path(const EachPathCfg *args)
{
    CliRecvPaths *const paths = args->context;
    mmgr_line_put(paths->answer, paths->written ? "," : "");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = paths->answer,
               .text_bytes = (const unsigned char *)args->path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}));
    paths->written = 1;
}

// Python's analysis for the item `item` requests of: the folders the scripts of its tree put on `sys.path`
EMBED_INLINE void recv_analysis(const ServersRecvCtx *args)
{
    const Json *json = args->json;
    unsigned long long length = 0ULL;
    const char *const scope =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->item, .name = "scopeUri"),
                   .length_pointer = &length);
    char root[PATH_MAX_LEN];
    mmgr_line_put(args->answer, "{\"autoImportCompletions\":true,\"autoSearchPaths\":true,\"extraPaths\":[");
    CliRecvPaths paths = {args->answer, 0};
    if ((scope != EMBED_NULL) &&
        EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = scope, .length = length, .path_out = root))
    {
        (void)EMBED_CALL(cli_python_paths_table.python_paths, CliPythonPathsCfg, .root = root,
                         .max = CLI_SERVERS_EXTRA_PATHS, .each = recv_path, .context = &paths);
    }
    mmgr_line_put(args->answer, "],\"useLibraryCodeForTypes\":true}");
}

// each setting the server requests: Python's and its analysis given, every other left to its own default
void servers_recv_configuration(const ServersRecvCtx *args)
{
    // what the call receives, read into a tree of this call
    ServersReadState read_state_record;
    memor.set(&(MemoriaCfg){.dst = &read_state_record, .val = 0, .bytes = EMBED_SIZEOF(read_state_record)});
    ServersReadState *const read_state_read = &read_state_record;
    unsigned long long size = args->size;
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx,
               .read_state = read_state_read);
    const Json *const json = &read_state_read->json;
    const unsigned int items =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                   .object = EMBED_CALL(servers_read_state_internal.read, ServersReadStateCtx,
                                        .read_state = read_state_read, .text = args->params, .size = size),
                   .name = "items");
    TreeEnvironment environment_read;
    const int python = EMBED_CALL(toolchains_table.environment, ToolchainsCfg, .environment_out = &environment_read) &&
                       environment_read.has_python;
    mmgr_line_ch(args->answer, '[');
    int first = 1;
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = items, .type = CFG_JSON_ARRAY)
                                 ? json->node[items].first
                                 : JSON_NONE;
         item != JSON_NONE; item = json->node[item].next)
    {
        mmgr_line_put(args->answer, first ? "" : ",");
        first = 0;
        unsigned long long length = 0ULL;
        const char *const section =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = item, .name = "section"),
                       .length_pointer = &length);
        if ((section != EMBED_NULL) && (length == 6ULL) &&
            (memor.cmp(&(MemoriaCfg){.src = section, .other = "python", .bytes = 6u}) == 0))
        {
            mmgr_line_put(args->answer, "{\"analysis\":");
            EMBED_CALL(recv_analysis, ServersRecvCtx, .json = json, .item = item, .answer = args->answer);
            if (python)
            {
                mmgr_line_put(args->answer, ",\"defaultInterpreterPath\":");
                EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->answer,
                           .text_bytes = (const unsigned char *)environment_read.python,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = environment_read.python, .cap = POOL_BYTES}));
                mmgr_line_put(args->answer, ",\"pythonPath\":");
                EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->answer,
                           .text_bytes = (const unsigned char *)environment_read.python,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = environment_read.python, .cap = POOL_BYTES}));
            }
            mmgr_line_ch(args->answer, '}');
        }
        else if ((section != EMBED_NULL) && (length == 15ULL) &&
                 (memor.cmp(&(MemoriaCfg){.src = section, .other = "python.analysis", .bytes = 15u}) == 0))
        {
            EMBED_CALL(recv_analysis, ServersRecvCtx, .json = json, .item = item, .answer = args->answer);
        }
        else
        {
            mmgr_line_put(args->answer, "null");
        }
    }
    mmgr_line_ch(args->answer, ']');
    g_platform_guard->buf_release(read_state_read->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), read_state_read->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&read_state_read->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

// the message of a server's report, EMBED_NULL where it has none
const char *servers_emit_message_get(const ServersEmitCtx *args)
{
    const Json *json = args->json;
    const unsigned int message = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = args->item, .name = "message");
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = message, .length_pointer = args->size_pointer);
    return (text != EMBED_NULL)
               ? text
               : EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                               .object = message, .name = "value"),
                            .length_pointer = args->size_pointer);
}

// the end of the line from `at` of the text stored as `entry`: where its break is, or the text's end
EMBED_INLINE unsigned long long emit_line_end(const ServersEmitCtx *args)
{
    unsigned long long at = args->at;
    while (at < args->entry.text_size)
    {
        char window[SERVERS_EMIT_WINDOW];
        const unsigned long long left = args->entry.text_size - at;
        const unsigned long long bytes = (left < EMBED_SIZEOF(window)) ? left : EMBED_SIZEOF(window);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                     .offset = (embed_word)(args->entry.text_at + at),
                                                                     .dst = window,
                                                                     .bytes = (embed_word)bytes});
        const char *const found =
            memor.chr(&(MemoriaCfg){.src = window, .bytes = (embed_word)bytes, .val = (unsigned char)'\n'});
        if (found != EMBED_NULL)
        {
            return at + (unsigned long long)(found - window);
        }
        at += bytes;
    }
    return args->entry.text_size;
}

// whether the text stored as `entry`, names one to a line, contains a certain line. That line is `length` bytes of
// `required`, then `also` where the caller gives it, read in its cell
int servers_emit_has_line(const ServersEmitCtx *args)
{
    unsigned long long at = 0ULL;
    while (at < args->entry.text_size)
    {
        const unsigned long long end = EMBED_CALL(emit_line_end, ServersEmitCtx, .entry = args->entry, .at = at);
        const unsigned long long start = args->entry.text_at + at;
        if ((end - at == args->length + args->also_length) &&
            (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                       .offset = (embed_word)start,
                                                                       .src = args->required,
                                                                       .bytes = (embed_word)args->length}) == 0) &&
            ((args->also_length == 0ULL) ||
             (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                        .offset = (embed_word)(start + args->length),
                                                                        .src = args->also,
                                                                        .bytes = (embed_word)args->also_length}) == 0)))
        {
            return 1;
        }
        at = end + 1ULL;
    }
    return 0;
}

int servers_attribute_get(const ServersLengthCtx *args)
{
    const char **name = args->name_pointer;
    unsigned long long *name_size = args->name_size;
    const char **class_name = args->class_name;
    unsigned long long *class_size = args->class_size;
    static const char s_head[] = "Cannot access attribute \"";
    static const char s_middle[] = "\" for class \"";
    if ((args->message == EMBED_NULL) || !EMBED_CALL(text_size_prefix.starts, TextSizePrefixCfg, .text = args->message,
                                                     .size = args->length, .prefix = s_head))
    {
        return 0;
    }
    *name = args->message + EMBED_SIZEOF(s_head) - 1u;
    const unsigned long long rest = args->length - (EMBED_SIZEOF(s_head) - 1u);
    *name_size = 0ULL;
    *name_size = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = (*name), .at = *name_size,
                            .size = rest, .set = "\"");
    if ((*name_size == rest) || !EMBED_CALL(text_size_prefix.starts, TextSizePrefixCfg, .text = *name + *name_size,
                                            .size = rest - *name_size, .prefix = s_middle))
    {
        return 0;
    }
    *class_name = *name + *name_size + EMBED_SIZEOF(s_middle) - 1u;
    const unsigned long long class_remainder = rest - *name_size - (EMBED_SIZEOF(s_middle) - 1u);
    *class_size = 0ULL;
    *class_size = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = (*class_name),
                             .at = *class_size, .size = class_remainder, .set = "\"");
    if (*class_size == class_remainder)
    {
        return 0;
    }
    {
        const unsigned long long lead = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                   .text = *class_name, .at = 0ULL, .size = *class_size, .set = "*");
        *class_name += lead;
        *class_size -= lead;
    }
    *class_size = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = (*class_name),
                             .at = *class_size, .set = "*");
    return 1;
}

// whether a server's report that a name has no definition names one of `names`, as pyright writes it:
// `"name" is not defined`
int servers_emit_free(const ServersEmitCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const message = EMBED_CALL(servers_emit_message_get, ServersEmitCtx, .json = args->json,
                                           .item = args->item, .size_pointer = &length);
    static const char s_tail[] = "\" is not defined";
    if ((message == EMBED_NULL) || (length < EMBED_SIZEOF(s_tail)) || (message[0] != '"') ||
        !EMBED_CALL(text_size_suffix.ends, TextSizeSuffixCfg, .text = message, .size = length, .suffix = s_tail))
    {
        return 0;
    }
    return EMBED_CALL(servers_emit_has_line, ServersEmitCtx, .entry = args->entry, .required = message + 1u,
                      .length = length - EMBED_SIZEOF(s_tail), .also = "", .also_length = 0ULL);
}

// a name a build tool gives a file counted with the break after it
void servers_emit_name_measured(const EachNameSizeCfg *args)
{
    unsigned long long *const bytes = args->context;
    *bytes += args->size + 1ULL;
}

// a name a build tool gives a file put on its own line
void servers_emit_name_append(const EachNameSizeCfg *args)
{
    VerbaLinea *const names = args->context;
    mmgr_line_put_n(names, args->name, args->size);
    mmgr_line_ch(names, '\n');
}

// the diagnostics in the array `array` of `json`: its count, 0 where it is no array
unsigned int servers_emit_array_count(const ServersEmitCtx *args)
{
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = args->array,
                      .type = CFG_JSON_ARRAY)
               ? args->json->node[args->array].count
               : 0u;
}

// a file recorded among those whose server reports an attribute, where it does. The code puts its key, then its URI,
// each ended by a 0, on the line that is `context`
void servers_emit_reporting(const EachKeyedEntryCfg *args)
{
    VerbaLinea *const reporting = args->context;
    static const char s_report[] = "Cannot access attribute \\\"";
    const unsigned long long needle = EMBED_SIZEOF(s_report) - 1u;
    // the report looked for at each place of the text, in its cell
    int found = 0;
    for (unsigned long long at = 0ULL; !found && (at + needle <= args->entry.text_size); at += 1ULL)
    {
        found =
            g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                      .offset = (embed_word)(args->entry.text_at + at),
                                                                      .src = s_report,
                                                                      .bytes = (embed_word)needle}) == 0;
    }
    if (found)
    {
        // the key and the URI beside it, each a path's length at max, read out of the cell with their 0
        char key[PATH_MAX_LEN];
        char uri[PATH_MAX_LEN];
        const unsigned long long key_bytes =
            (args->entry.key_size < EMBED_SIZEOF(key)) ? (args->entry.key_size + 1ULL) : EMBED_SIZEOF(key);
        const unsigned long long uri_bytes =
            (args->entry.adjacent_size < EMBED_SIZEOF(uri)) ? (args->entry.adjacent_size + 1ULL) : EMBED_SIZEOF(uri);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->entry.cell, .offset = 0u, .dst = key, .bytes = (embed_word)key_bytes});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                     .offset = (embed_word)args->entry.key_size + 1u,
                                                                     .dst = uri,
                                                                     .bytes = (embed_word)uri_bytes});
        key[key_bytes - 1ULL] = '\0';
        uri[uri_bytes - 1ULL] = '\0';
        mmgr_line_put_n(reporting, key, key_bytes);
        mmgr_line_put_n(reporting, uri, uri_bytes);
    }
}
