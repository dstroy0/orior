// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_text.c: a plugin arranged as its file arranges it, a sample in its language, and the plugin written to a
// folder of its own
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/messages/messages.h"

// the widest line of a plugin's file as the call lays it out
#define CLI_WIDE 110ULL

typedef struct
{
    const char *text;
    unsigned long long length;
    const Json *json;
    unsigned int node;
    VerbaLinea *out;
    unsigned long long indent;
    unsigned int plugin;
    const char *name;
    const char *dir;
    int replace;
    char *folder;
    VerbaLinea *err_msg;
} PluginsTextCtx;
// the bytes a string takes written as JSON, its quotes with it
EMBED_INLINE unsigned long long cli_quoted_length(const PluginsTextCtx *args)
{
    const char *text = args->text;
    unsigned long long length = args->length;
    char buf[4096];
    VerbaLinea line = {buf, EMBED_SIZEOF(buf), 0ULL};
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &line, .text = text, .length = length);
    if (mmgr_line_ok(&line))
    {
        return line.at;
    }
    // a text too long for the capacity is longer than any line it would fit
    return CLI_WIDE + 1ULL;
}

static void json_tree_write(const PluginsTextCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    VerbaLinea *out = args->out;
    unsigned long long indent = args->indent;
    const unsigned long long begun = out->at;
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = node, .out = out,
               .indent = 0u, .sorted = 0);
    const unsigned long long flat = out->at - begun;
    const CfgJsonType type = json->node[node].type;
    if ((mmgr_line_ok(out) && ((flat + indent) <= CLI_WIDE)) || ((type != CFG_JSON_ARRAY) && (type != CFG_JSON_OBJECT)))
    {
        return;
    }
    out->at = begun;
    const unsigned long long inner = indent + 2ULL;
    int strings = type == CFG_JSON_ARRAY;
    for (unsigned int item = json->node[node].first; strings && (item != JSON_NONE); item = json->node[item].next)
    {
        strings = json->node[item].type == CFG_JSON_STRING;
    }
    mmgr_line_put(out, (type == CFG_JSON_OBJECT) ? "{\n" : "[\n");
    unsigned long long line = 0ULL;
    int first = 1;
    for (unsigned int item = json->node[node].first; item != JSON_NONE; item = json->node[item].next)
    {
        const int last = json->node[item].next == JSON_NONE;
        if (strings)
        {
            // the words packed onto lines, a line broken where the next would pass the width
            const unsigned long long word_text =
                EMBED_CALL(cli_quoted_length, PluginsTextCtx, .text = json->text + json->node[item].text,
                           .length = json->node[item].length);
            if (!first && ((inner + line + word_text + 2ULL) > CLI_WIDE))
            {
                mmgr_line_put(out, ",\n");
                line = 0ULL;
            }
            else if (!first)
            {
                mmgr_line_put(out, ", ");
                line += 2ULL;
            }
            for (unsigned long long space = 0ULL; (line == 0ULL) && (space < inner); space += 1ULL)
            {
                mmgr_line_ch(out, ' ');
            }
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out,
                       .text = json->text + json->node[item].text, .length = json->node[item].length);
            line += word_text;
            first = 0;
            if (last)
            {
                mmgr_line_ch(out, '\n');
            }
            continue;
        }
        for (unsigned long long space = 0ULL; space < inner; space += 1ULL)
        {
            mmgr_line_ch(out, ' ');
        }
        if (type == CFG_JSON_OBJECT)
        {
            const char *const key = json->text + json->node[item].key;
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = key,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}));
            mmgr_line_put(out, ": ");
        }
        EMBED_CALL(json_tree_write, PluginsTextCtx, .json = json, .node = item, .out = out, .indent = inner);
        mmgr_line_put(out, last ? "\n" : ",\n");
    }
    for (unsigned long long space = 0ULL; space < indent; space += 1ULL)
    {
        mmgr_line_ch(out, ' ');
    }
    mmgr_line_ch(out, (type == CFG_JSON_OBJECT) ? '}' : ']');
}

void plugins_text_get(const PluginsJsonOutCfg *args)
{
    EMBED_CALL(json_tree_write, PluginsTextCtx, .json = args->json, .node = args->plugin, .out = args->out,
               .indent = 0ULL);
    mmgr_line_ch(args->out, '\n');
}

// the first word of the grammar's list `name`, EMBED_NULL where it has none
EMBED_INLINE const char *executables_first(const PluginsTextCtx *args)
{
    const Json *json = args->json;
    const char *name = args->name;
    return EMBED_CALL(
        json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
        .node = EMBED_CALL(
            json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
            .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                     .object = args->plugin, .name = "grammar"),
                                .name = name),
            .index = 0u),
        .length_pointer = EMBED_NULL);
}

// A few lines in the new language to open and try: a comment, a keyword, a type, a constant, a string and a number.
// Each is there where the plugin has one
void plugins_sample_get(const PluginsJsonOutCfg *args)
{
    const unsigned int comments = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                             .object = args->plugin, .name = "comments");
    const char *const line =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = comments, .name = "line"),
                   .length_pointer = EMBED_NULL);
    const char *const name =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->plugin, .name = "name"),
                   .length_pointer = EMBED_NULL);
    if (line != EMBED_NULL)
    {
        mmgr_line_put(args->out, line);
        mmgr_line_ch(args->out, ' ');
        command_line_message_put(
            &(MessageCfg){.id = (name != EMBED_NULL) ? "plugins-text.sample-opens-named" : "plugins-text.sample-opens",
                          .out = args->out,
                          .names = (const char *const[]){"name"},
                          .values = (const char *const[]){(name != EMBED_NULL) ? name : ""},
                          .count = 1u});
        mmgr_line_ch(args->out, '\n');
    }
    const unsigned int block = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                          .object = comments, .name = "block");
    const char *const open =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                                      .array = block, .index = 0u),
                   .length_pointer = EMBED_NULL);
    const char *const close =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                                      .array = block, .index = 1u),
                   .length_pointer = EMBED_NULL);
    if ((open != EMBED_NULL) && (close != EMBED_NULL))
    {
        mmgr_line_put(args->out, open);
        mmgr_line_ch(args->out, ' ');
        mmgr_line_put(args->out, command_line_message("plugins-text.sample-block-comment"));
        mmgr_line_ch(args->out, ' ');
        mmgr_line_put(args->out, close);
        mmgr_line_ch(args->out, '\n');
    }
    const char *keyword =
        EMBED_CALL(executables_first, PluginsTextCtx, .json = args->json, .plugin = args->plugin, .name = "keywords");
    keyword = (keyword != EMBED_NULL) ? keyword
                                      : EMBED_CALL(executables_first, PluginsTextCtx, .json = args->json,
                                                   .plugin = args->plugin, .name = "words");
    keyword = (keyword != EMBED_NULL) ? keyword : "word";
    const char *const type =
        (EMBED_CALL(executables_first, PluginsTextCtx, .json = args->json, .plugin = args->plugin, .name = "types") !=
         EMBED_NULL)
            ? EMBED_CALL(executables_first, PluginsTextCtx, .json = args->json, .plugin = args->plugin, .name = "types")
            : "Type";
    const char *const constant = (EMBED_CALL(executables_first, PluginsTextCtx, .json = args->json,
                                             .plugin = args->plugin, .name = "constants") != EMBED_NULL)
                                     ? EMBED_CALL(executables_first, PluginsTextCtx, .json = args->json,
                                                  .plugin = args->plugin, .name = "constants")
                                     : "42";
    const char *const quoted = EMBED_CALL(
        json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
        .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                           .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                               .object = args->plugin, .name = "quotes"),
                           .index = 0u),
        .length_pointer = EMBED_NULL);
    const char *const quote = (quoted != EMBED_NULL) ? quoted : "\"";
    mmgr_line_put(args->out, keyword);
    mmgr_line_ch(args->out, ' ');
    mmgr_line_put(args->out, type);
    mmgr_line_put(args->out, " name = ");
    mmgr_line_put(args->out, constant);
    mmgr_line_put(args->out, ";\n");
    mmgr_line_put(args->out, keyword);
    mmgr_line_put(args->out, " text = ");
    mmgr_line_put(args->out, quote);
    mmgr_line_put(args->out, command_line_message("plugins-text.sample-string"));
    mmgr_line_put(args->out, quote);
    mmgr_line_put(args->out, ", count = 0x2a + 1.5e3;\n");
}

int plugins_json_write(const PluginsJsonWriteCfg *args)
{
    const Json *json = args->json;
    unsigned int plugin = args->plugin;
    char *folder = args->folder;
    const char *const id = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                         .json_read = json, .object = plugin, .name = "id"),
                                      .length_pointer = EMBED_NULL);
    char file[PATH_MAX_LEN];
    VerbaLinea line = {folder, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->dir);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, (id != EMBED_NULL) ? id : "");
    const int folder_fits = mmgr_line_finish(&line) != 0ULL;
    VerbaLinea named = {file, EMBED_SIZEOF(file), 0ULL};
    mmgr_line_put(&named, folder);
    mmgr_line_put(&named, "/plugin.json");
    if (!folder_fits || (mmgr_line_finish(&named) == 0ULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("plugins-text.path-plugin-folder-too"));
        return 0;
    }
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = file) && !args->replace)
    {
        command_line_message_put(&(MessageCfg){.id = "plugins-text.plugin-already-give-another",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"id", "folder"},
                                               .values = (const char *const[]){id, folder},
                                               .count = 2u});
        return 0;
    }
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder))
    {
        command_line_message_put(&(MessageCfg){.id = "history.cannot-make",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"folder"},
                                               .values = (const char *const[]){folder},
                                               .count = 1u});
        return 0;
    }
    PlatformText text;
    platform_text_begun(&text, PLUGIN_TEXT_CAPACITY, platform_place_g_plugins_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(plugins_json_out.text_get, PluginsJsonOutCfg, .json = json, .plugin = plugin, .out = &text.line);
    const int written =
        mmgr_line_ok(&text.line) && EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                               .path = file, .bytes = text.cell, .size = platform_text_size(&text));
    platform_text_ended(&text);
    if (!written)
    {
        command_line_message_put(&(MessageCfg){.id = "plugins-text.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){file},
                                               .count = 1u});
    }
    return written;
}

// The plugin `plugin` of `json` written under `dir` as plugins_create_in writes one: its plugin.json, then a sample
// file beside it. 1, or 0 with why given
EMBED_INLINE int plugins_write(const PluginsTextCtx *args)
{
    const Json *json = args->json;
    unsigned int plugin = args->plugin;
    char *folder = args->folder;
    if (!EMBED_CALL(plugins_json_write_table.write, PluginsJsonWriteCfg, .json = json, .plugin = plugin,
                    .dir = args->dir, .replace = args->replace, .folder = folder, .err_msg = args->err_msg))
    {
        return 0;
    }
    const char *const extension =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                      .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                          .json_read = json, .object = plugin, .name = "extensions"),
                                      .index = 0u),
                   .length_pointer = EMBED_NULL);
    char sample[PATH_MAX_LEN];
    VerbaLinea sample_name = {sample, EMBED_SIZEOF(sample), 0ULL};
    mmgr_line_put(&sample_name, folder);
    mmgr_line_put(&sample_name, "/sample.");
    mmgr_line_put(&sample_name, (extension != EMBED_NULL) ? extension : "txt");
    PlatformText sample_text;
    platform_text_begun(&sample_text, PLUGIN_TEXT_CAPACITY, platform_place_g_plugins_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(plugins_json_out.sample_get, PluginsJsonOutCfg, .json = json, .plugin = plugin,
               .out = &sample_text.line);
    const int sampled = (mmgr_line_finish(&sample_name) != 0ULL) && mmgr_line_ok(&sample_text.line) &&
                        EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = sample,
                                   .bytes = sample_text.cell, .size = platform_text_size(&sample_text));
    platform_text_ended(&sample_text);
    if (!sampled)
    {
        command_line_message_put(&(MessageCfg){.id = "plugins-text.cannot-write-2",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"sample"},
                                               .values = (const char *const[]){sample},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

int plugins_create_in(const PluginsErrMsgCfg *args)
{
    Json draft = {0};
    const unsigned int answers =
        EMBED_CALL(plugins_err_msg_json_spec.draft_tree, PluginsErrMsgJsonSpecCfg, .draft = &draft, .json = args->json,
                   .spec = args->spec, .err_msg = args->err_msg);
    const unsigned int plugin = (answers != JSON_NONE)
                                    ? EMBED_CALL(plugins_err_msg_json_spec_type.draft, PluginsErrMsgJsonSpecTypeCfg,
                                                 .json_out = &draft, .spec = answers, .err_msg = args->err_msg)
                                    : JSON_NONE;
    const int written = (plugin != JSON_NONE) &&
                        EMBED_CALL(plugins_write, PluginsTextCtx, .dir = args->dir, .json = &draft, .plugin = plugin,
                                   .replace = args->replace, .folder = args->folder, .err_msg = args->err_msg);
    g_platform_guard->buf_release(draft.node, mmgr_owner_of_buf(platform_pool_series(), draft.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&draft),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return written;
}

int plugins_create(const PluginsErrMsgCfg *args)
{
    char dir[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_plugins, FolderCtx, .folder_out = dir))
    {
        mmgr_line_put(args->err_msg, command_line_message("plugins-text.impero-cannot-find-settings"));
        return 0;
    }
    return EMBED_CALL(plugins_err_msg.create_in, PluginsErrMsgCfg, .dir = dir, .json = args->json, .spec = args->spec,
                      .replace = args->replace, .folder = args->folder, .err_msg = args->err_msg);
}
