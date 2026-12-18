// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_plugins_program.c: what a plugin's server starts as. That is the program that its toolchain finds, and the
// arguments and options that it starts with. In each, `{folder}` is the folder that holds the program
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "../../../../includes/servers/servers_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

// the program that a plugin's server starts as, found by its toolchain where `server` names one, into `program`. The
// folder that holds it goes into `folder`, each sized for CLI_PATH_MAX_LEN. 1, or 0 with why
int cli_servers_plugin_program(const CliServersErrMsgJsonCtx *args)
{
    const CliJson *json = args->json;
    VerbaLinea *err_msg = args->err_msg;
    const char *const name =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                      .object = args->server_u32, .name = "program"),
                   .length_pointer = NULL);
    const char *const toolchain =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                      .object = args->server_u32, .name = "toolchain"),
                   .length_pointer = NULL);
    args->folder_out[0] = '\0';
    if (name == NULL)
    {
        mmgr_line_put(err_msg, cli_message("servers-plugins-program.plugin-server-no-program"));
        return 0;
    }
    if (toolchain == NULL)
    {
        VerbaLinea integer = {args->program, CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&integer, name);
        return mmgr_line_finish(&integer) != 0ULL;
    }
    CliJson manifest_json;
    const unsigned int tool =
        EMBED_CALL(cli_toolchains_json_manifest.tool, CliToolchainsJsonManifestCfg, .json_out = &manifest_json,
                   .manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                          .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = toolchain, .err_msg = err_msg);
    CliFound found = {"missing", {0}, {0}, 0};
    if (tool != CLI_JSON_NONE)
    {
        unsigned int count = 0u;
        char (*const folders)[CLI_PATH_MAX_LEN] = cli_toolchains_path_allocated(&count, g_cli_servers_owner);
        EMBED_CALL(cli_toolchains_json.find, CliToolchainsJsonCfg, .json = &manifest_json, .tool = tool,
                   .path_callback = (const char (*)[CLI_PATH_MAX_LEN])folders, .count = count, .found = &found);
        g_platform_guard->buf_release(folders, g_cli_servers_owner);
    }
    g_platform_guard->buf_release(manifest_json.node, mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&manifest_json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const char *const names[1] = {name};
    if ((tool == CLI_JSON_NONE) || (found.folder[0] == '\0') ||
        !EMBED_CALL(cli_toolchains_dir.program_in, CliToolchainsDirCfg, .dir = found.folder, .names = names,
                    .count = 1u, .path = args->program))
    {
        cli_message_put(&(CliMessageCfg){.id = "servers-plugins-program.not-found-file-toolchains",
                                         .out = err_msg,
                                         .names = (const char *const[]){"name", "toolchain"},
                                         .values = (const char *const[]){name, toolchain},
                                         .count = 2u});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->folder_out, .src = found.folder, .bytes = CLI_PATH_MAX_LEN});
    return 1;
}

// the `length` bytes of `text` written into `written`, each `{folder}` in them written as `folder`, escaped for a JSON
// string where `escaped`
void cli_servers_plugin_folder_append(const CliServersTextCtx *args)
{
    const unsigned long long folder_length = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = CLI_POOL_BYTES});
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        const int named =
            ((args->length - at) >= 8ULL) &&
            cellul.starts(&(CatenaFinitaCfg){.src = args->text + at, .other = "{folder}", .cap = CLI_POOL_BYTES});
        if (named && args->escaped)
        {
            EMBED_CALL(cli_json_tree_length_out.json_escaped_lossy, CliJsonTreeLengthOutCfg, .out = args->written,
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
void cli_servers_plugin_args(const CliServersJsonServerCtx *args)
{
    const unsigned int arguments = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = args->json, .object = args->server_u32, .name = "args");
    for (unsigned int item = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                        .json_read = args->json, .node = arguments, .type = CFG_JSON_ARRAY)
                                 ? args->json->node[arguments].first
                                 : CLI_JSON_NONE;
         item != CLI_JSON_NONE; item = args->json->node[item].next)
    {
        const char *const arg = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                           .json_read = args->json, .node = item, .length_pointer = NULL);
        const char *const text = (arg != NULL) ? arg : "";
        char word_text[CLI_PATH_MAX_LEN * 2u];
        VerbaLinea written = {word_text, sizeof(word_text), 0ULL};
        EMBED_CALL(cli_servers_text_internal.plugin_folder_append, CliServersTextCtx, .written = &written, .text = text,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES}), .folder = args->folder,
                   .escaped = 0);
        if (mmgr_line_finish(&written) != 0ULL)
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = args->words,
                       .word_text = word_text);
        }
    }
}
