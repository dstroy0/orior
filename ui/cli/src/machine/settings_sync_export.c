// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings_sync_export.c: what travels, written to one file or set out in a folder. Where the folder is a repository,
// the call commits and pushes it
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../code/git.h"
#include "settings_sync_internal.h"

// The capacity that a send takes: what travels, and the files that the folder contains that travel. The call gives
// their cells back as the send ends
typedef struct
{
    CliTransferred packed;
    CliTransferred there;
} CliSending;

static CliSending s_send;

typedef struct
{
    VerbaLinea *out;
    unsigned int count;
    const char *how;
    const char *to;
    VerbaLinea *err_msg;
    const char *folder;
    const char *const *request;
} SettingsSyncExportCtx;
// that `count` files went to `to`, reported, with how
EMBED_INLINE void cli_send(const SettingsSyncExportCtx *args)
{
    // `how` is the catalog ID of the sentence, with the count as `{count}` and `to` as `{folder}`
    command_line_message_put(&(MessageCfg){.id = args->how,
                                           .out = args->out,
                                           .names = (const char *const[]){"folder"},
                                           .values = (const char *const[]){args->to},
                                           .count = 1u,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){args->count},
                                           .number_count = 1u});
}

// what travels written as one file at `to`: 1, or 0 with why given
EMBED_INLINE int cli_file_send(const SettingsSyncExportCtx *args)
{
    // the file written in a cell sized to what travels
    const unsigned long long file_capacity =
        EMBED_CALL(cli_settings_sync_transferred_internal.transferred_sent_capacity, CliSettingsSyncTransferredCtx,
                   .synced = &s_send.packed);
    char *const file_cell = g_platform_guard->temporary_buf_alloc(file_capacity, g_machine_owner);
    VerbaLinea file = mmgr_line_over(file_cell, file_capacity);
    if (file.out == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "settings-sync-export.not-enough-memory-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"to"},
                                               .values = (const char *const[]){args->to},
                                               .count = 1u});
        return 0;
    }
    mmgr_line_put(&file, "{\n  \"orior\": \"" CLI_SETTINGS_SYNC_MARK "\",\n  \"files\": {");
    for (unsigned int at = 0u; at < s_send.packed.count; at += 1u)
    {
        const char *const place = EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_position,
                                             CliSettingsSyncTransferredAtCtx, .synced = &s_send.packed, .at = at);
        mmgr_line_put(&file, (at != 0u) ? ",\n    " : "\n    ");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &file, .text = place,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = place, .cap = POOL_BYTES}));
        mmgr_line_put(&file, ": ");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &file,
                   .text = EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_value,
                                      CliSettingsSyncTransferredAtCtx, .synced = &s_send.packed, .at = at),
                   .length = s_send.packed.size[at]);
    }
    mmgr_line_put(&file, (s_send.packed.count != 0u) ? "\n  }\n}\n" : "}\n}\n");
    const int written =
        mmgr_line_ok(&file) && EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                          .path = args->to, .bytes = file.out, .size = file.at);
    g_platform_guard->buf_release(file.out, g_machine_owner);
    if (!written)
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-send.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"to"},
                                               .values = (const char *const[]){args->to},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

// git run in the folder with `args`: 1 where it succeeded, its words into `out`
EMBED_INLINE int cli_git_in(const SettingsSyncExportCtx *args)
{
    const char *const *arguments = args->request;
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    char words[NAME_MAX_LEN * 4u];
    VerbaLinea out = {words, EMBED_SIZEOF(words), 0ULL};
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = args->folder,
                      .request = arguments, .count = count, .out = &out, .err_msg = err_msg);
}

// whether the repository at `folder` has a remote
EMBED_INLINE int cli_has_remote(const SettingsSyncExportCtx *args)
{
    static const char *const s_remote[1] = {"remote"};
    char remotes[NAME_MAX_LEN * 4u];
    char why[NAME_MAX_LEN];
    VerbaLinea out = {remotes, EMBED_SIZEOF(remotes), 0ULL};
    VerbaLinea unrun = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = args->folder,
                      .request = s_remote, .count = 1u, .out = &out, .err_msg = &unrun) &&
           (out.at > 0ULL);
}

// the folder `to` made to contain exactly what travels: 1, or 0 with why given
EMBED_INLINE int cli_folder_layout(const SettingsSyncExportCtx *args)
{
    EMBED_CALL(cli_settings_sync_folder_internal.files, CliSettingsSyncFolderCtx, .folder = args->to,
               .found = &s_send.there);
    for (unsigned int at = 0u; at < s_send.there.count; at += 1u)
    {
        const char *const path = EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_value,
                                            CliSettingsSyncTransferredAtCtx, .synced = &s_send.there, .at = at);
        if ((EMBED_CALL(cli_settings_sync_transferred_internal.transferred_find, CliSettingsSyncTransferredCtx,
                        .synced = &s_send.packed,
                        .place = EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_position,
                                            CliSettingsSyncTransferredAtCtx, .synced = &s_send.there, .at = at)) ==
             s_send.packed.count) &&
            !EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path))
        {
            command_line_message_put(&(MessageCfg){.id = "deploy-send.cannot-remove",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"path"},
                                                   .values = (const char *const[]){path},
                                                   .count = 1u});
            return 0;
        }
    }
    for (unsigned int at = 0u; at < s_send.packed.count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        char parent[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->to,
                   .relative = EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_position,
                                          CliSettingsSyncTransferredAtCtx, .synced = &s_send.packed, .at = at),
                   .joined = path);
        const int made = !EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = parent) ||
                         EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = parent);
        if (!made ||
            !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                        .bytes = EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_value,
                                            CliSettingsSyncTransferredAtCtx, .synced = &s_send.packed, .at = at),
                        .size = s_send.packed.size[at]))
        {
            command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"path"},
                                                   .values = (const char *const[]){path},
                                                   .count = 1u});
            return 0;
        }
    }
    return 1;
}

// the folder `to`, a repository, committed, and pushed where it has a remote: 1 with what it did reported, or 0
EMBED_INLINE int cli_commit(const SettingsSyncExportCtx *args)
{
    VerbaLinea *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    static const char *const s_add[4] = {"add", "-A", "--", "."};
    static const char *const s_diff[3] = {"diff", "--cached", "--quiet"};
    if (!EMBED_CALL(cli_git_in, SettingsSyncExportCtx, .folder = args->to, .request = s_add, .count = 4u,
                    .err_msg = err_msg))
    {
        return 0;
    }
    char why[NAME_MAX_LEN];
    VerbaLinea quiet = {why, EMBED_SIZEOF(why), 0ULL};
    if (EMBED_CALL(cli_git_in, SettingsSyncExportCtx, .folder = args->to, .request = s_diff, .count = 3u,
                   .err_msg = &quiet))
    {
        command_line_message_put(&(MessageCfg){.id = "settings-sync-export.contains-these-settings-already",
                                               .out = out,
                                               .names = (const char *const[]){"to"},
                                               .values = (const char *const[]){args->to},
                                               .count = 1u});
        return 1;
    }
    char name[NAME_MAX_LEN];
    const int named =
        EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = system_facts()->host_variable,
                   .value_out = name, .capacity = EMBED_SIZEOF(name));
    char message[NAME_MAX_LEN * 2u];
    VerbaLinea line = {message, EMBED_SIZEOF(message), 0ULL};
    command_line_message_put(&(MessageCfg){
        .id = "settings-sync-export.orior-s-settings",
        .out = &line,
        .names = (const char *const[]){"name"},
        .values = (const char *const[]){named ? name : command_line_message("settings-sync-export.machine")},
        .count = 1u});
    mmgr_line_finish(&line);
    const char *const commit[3] = {"commit", "-m", message};
    if (!EMBED_CALL(cli_git_in, SettingsSyncExportCtx, .folder = args->to, .request = commit, .count = 3u,
                    .err_msg = err_msg))
    {
        return 0;
    }
    if (EMBED_CALL(cli_has_remote, SettingsSyncExportCtx, .folder = args->to))
    {
        char words[NAME_MAX_LEN * 4u];
        VerbaLinea pushed = {words, EMBED_SIZEOF(words), 0ULL};
        if (!EMBED_CALL(cli_git_root_out_count_err_msg.push, CliGitRootOutCountErrMsgCfg, .root = args->to,
                        .out = &pushed, .err_msg = err_msg))
        {
            return 0;
        }
        EMBED_CALL(cli_send, SettingsSyncExportCtx, .out = out, .count = s_send.packed.count,
                   .how = "settings-sync-export.committed-pushed", .to = args->to);
        return 1;
    }
    EMBED_CALL(cli_send, SettingsSyncExportCtx, .out = out, .count = s_send.packed.count,
               .how = "settings-sync-export.committed", .to = args->to);
    return 1;
}

int cli_settings_sync_send(const CliSettingsSyncHomeToCfg *args)
{
    int sent = EMBED_CALL(cli_settings_sync.pack, CliSettingsSyncCfg, .home = args->home, .packed = &s_send.packed,
                          .err_msg = args->err_msg);
    if (sent && !EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->to))
    {
        sent = EMBED_CALL(cli_file_send, SettingsSyncExportCtx, .to = args->to, .err_msg = args->err_msg);
        if (sent)
        {
            EMBED_CALL(cli_send, SettingsSyncExportCtx, .out = args->out, .count = s_send.packed.count,
                       .how = "settings-sync-export.written", .to = args->to);
        }
        EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_clear,
                   CliSettingsSyncTransferredPositionCtx, .transferred_out = &s_send.packed);
        return sent;
    }
    char git[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->to, .relative = ".git", .joined = git);
    const int repository = EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = git) ||
                           EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git);
    if (sent && repository && EMBED_CALL(cli_has_remote, SettingsSyncExportCtx, .folder = args->to))
    {
        char words[NAME_MAX_LEN * 4u];
        VerbaLinea pulled = {words, EMBED_SIZEOF(words), 0ULL};
        sent = EMBED_CALL(cli_git_root_out_count_err_msg.pull, CliGitRootOutCountErrMsgCfg, .root = args->to,
                          .out = &pulled, .err_msg = args->err_msg);
    }
    sent = sent && EMBED_CALL(cli_folder_layout, SettingsSyncExportCtx, .to = args->to, .err_msg = args->err_msg);
    if (sent && !repository)
    {
        EMBED_CALL(cli_send, SettingsSyncExportCtx, .out = args->out, .count = s_send.packed.count,
                   .how = "settings-sync-export.written", .to = args->to);
    }
    else if (sent)
    {
        sent =
            EMBED_CALL(cli_commit, SettingsSyncExportCtx, .to = args->to, .out = args->out, .err_msg = args->err_msg);
    }
    EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_clear, CliSettingsSyncTransferredPositionCtx,
               .transferred_out = &s_send.there);
    EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_clear, CliSettingsSyncTransferredPositionCtx,
               .transferred_out = &s_send.packed);
    return sent;
}
