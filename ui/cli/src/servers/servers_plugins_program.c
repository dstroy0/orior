// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_plugins_program.c: what a plugin's server starts as. That is the program that its toolchain finds, and the
// arguments and options that it starts with. In each, `{folder}` is the folder that holds the program
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"

// the program that a plugin's server starts as, found by its toolchain where `server` names one, into `program`. The
// folder that holds it goes into `folder`, each sized for PATH_MAX_LEN. 1, or 0 with why
int servers_plugin_program(const ServersErrMsgJsonCtx *args)
{
    const Json *json = args->json;
    VerbaLinea *err_msg = args->err_msg;
    const char *const name =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->server_u32, .name = "program"),
                   .length_pointer = EMBED_NULL);
    const char *const toolchain =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->server_u32, .name = "toolchain"),
                   .length_pointer = EMBED_NULL);
    args->folder_out[0] = '\0';
    if (name == EMBED_NULL)
    {
        mmgr_line_put(err_msg, command_line_message("servers-plugins-program.plugin-server-no-program"));
        return 0;
    }
    if (toolchain == EMBED_NULL)
    {
        VerbaLinea integer = {args->program, PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&integer, name);
        return mmgr_line_finish(&integer) != 0ULL;
    }
    Json manifest_json;
    const unsigned int tool =
        EMBED_CALL(toolchains_json_manifest.tool, ToolchainsJsonManifestCfg, .json_out = &manifest_json,
                   .manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                          .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = toolchain, .err_msg = err_msg);
    Found found = {"missing", {0}, {0}, 0};
    if (tool != JSON_NONE)
    {
        unsigned int count = 0u;
        char (*const folders)[PATH_MAX_LEN] = toolchains_path_allocated(&count, g_servers_owner);
        EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = &manifest_json, .tool = tool,
                   .path_callback = (const char (*)[PATH_MAX_LEN])folders, .count = count, .found = &found);
        g_platform_guard->buf_release(folders, g_servers_owner);
    }
    g_platform_guard->buf_release(manifest_json.node, mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&manifest_json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const char *const names[1] = {name};
    if ((tool == JSON_NONE) || (found.folder[0] == '\0') ||
        !EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = found.folder, .found = found.program,
                    .names = names, .count = 1u, .path = args->program))
    {
        command_line_message_put(&(MessageCfg){.id = "servers-plugins-program.not-found-file-toolchains",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name", "toolchain"},
                                               .values = (const char *const[]){name, toolchain},
                                               .count = 2u});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->folder_out, .src = found.folder, .bytes = PATH_MAX_LEN});
    return 1;
}

// the `length` bytes of `text` written into `written`, each `{folder}` in them written as `folder`, escaped for a JSON
// string where `escaped`
void servers_plugin_folder_append(const ServersTextCtx *args)
{
    const unsigned long long folder_length = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = POOL_BYTES});
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        const int named =
            ((args->length - at) >= 8ULL) &&
            cellul.starts(&(CatenaFinitaCfg){.src = args->text + at, .other = "{folder}", .cap = POOL_BYTES});
        if (named && args->escaped)
        {
            EMBED_CALL(json_tree_length_out.json_escaped_lossy, JsonTreeLengthOutCfg, .out = args->written,
                       .text_bytes = (const unsigned char *)args->folder, .length = folder_length);
        }
        else if (named)
        {
            mmgr_line_put_n(args->written, args->folder, folder_length);
        }
        else
        {
            mmgr_line_ch(args->written, args->text[at]);
        }
        at += named ? 7ULL : 0ULL;
    }
}

// the arguments of `server` put into `words`, each `{folder}` in one written as `folder`
void servers_plugin_args(const ServersJsonServerCtx *args)
{
    const unsigned int arguments = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                              .object = args->server_u32, .name = "args");
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = arguments, .type = CFG_JSON_ARRAY)
                                 ? args->json->node[arguments].first
                                 : JSON_NONE;
         item != JSON_NONE; item = args->json->node[item].next)
    {
        const char *const arg = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                           .json_read = args->json, .node = item, .length_pointer = EMBED_NULL);
        const char *const text = (arg != EMBED_NULL) ? arg : "";
        char word_text[PATH_MAX_LEN * 2u];
        VerbaLinea written = {word_text, EMBED_SIZEOF(word_text), 0ULL};
        EMBED_CALL(servers_text_internal.plugin_folder_append, ServersTextCtx, .written = &written, .text = text,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}), .folder = args->folder,
                   .escaped = 0);
        if (mmgr_line_finish(&written) != 0ULL)
        {
            EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = args->words,
                       .word_text = word_text);
        }
    }
}
