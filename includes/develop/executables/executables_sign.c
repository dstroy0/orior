// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_sign.c: what each system's signing shares. That is the settings that say how to sign the programs that a
// build makes, and a printed line of a signature. Each system's steps and its report of a signature are in its platform
// file, windows_sign.c and posix_sign.c
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../text/json_tree/json_tree.h"
#include "executables_internal.h"

void executables_sign_print(const ExecutablesSignCtx *args)
{
    EMBED_CALL(args->sink.print, EachLineSizeCfg, .context = args->sink.context, .line = args->text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}));
}

int executables_signing(const ExecutablesSignCtx *args)
{
    char *out = args->out;
    char home[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home) ||
        !EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx, .folder = home,
                    .name = "settings.json", .out = path))
    {
        return 0;
    }
    // settings.json read into a tree sized to it. The tree goes back after the setting's copy
    Json json = {0};
    char why[NAME_MAX_LEN];
    VerbaLinea reason = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_err_msg.json_file_alloc, JsonTreeErrMsgCfg, .json = &json, .path = path, .nodes_more = 0u,
                   .text_more = 0ULL, .err_msg = &reason, .owner = g_programs_owner);
    char named[NAME_MAX_LEN];
    VerbaLinea line = {named, EMBED_SIZEOF(named), 0ULL};
    mmgr_line_put(&line, "signing.");
    mmgr_line_put(&line, args->key);
    mmgr_line_finish(&line);
    unsigned long long length = 0ULL;
    const char *value = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                      .json_read = &json, .object = root, .name = named),
                                   .length_pointer = &length);
    if (value != EMBED_NULL)
    {
        EMBED_CALL(executables_text_length_internal.scan_trim, ExecutablesTextLengthCtx, .text_pointer = &value,
                   .length_pointer = &length);
        EMBED_CALL(executables_length_text_internal.scan_copy, ExecutablesLengthTextCtx, .text = value,
                   .length = length, .out = out, .capacity = PATH_MAX_LEN);
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return (value != EMBED_NULL) && (length != 0ULL);
}
