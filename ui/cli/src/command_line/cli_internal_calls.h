// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_internal_calls.h: the records that the calls of the command line's modules take, and the tables that reach those
// calls (cli_internal.h)
#ifndef CLI_INTERNAL_CALLS_H
#define CLI_INTERNAL_CALLS_H
#include "cli_internal.h"

struct CliOwnerCtx
{
    const CellOwner *owner;
    const unsigned char *bytes_bytes_other;
};

struct CliFileStageCtx
{
    CliFileWriting *file;
    char *stage;
};

struct CliLineCtx
{
    VerbaLinea *line;
    CliFileWriting *file;
};

struct CliWordsWordsCtx
{
    CliWords *words_words_pointer;
    const char *word_text;
};

typedef struct
{
    unsigned int (*arguments)(const CliCapacityCountCtx *args);
} CliCapacityCountNs;
EMBED_TABLE_LAYOUT(CliCapacityCountNs, arguments);
EMBED_TABLE_STORAGE CliCapacityCountNs cli_capacity_count_internal EMBED_UNUSED = {
    .arguments = cli_arguments,
};

typedef struct
{
    void (*logon_by_name)(const CliCapacityLogonCtx *args);
} CliCapacityLogonNs;
EMBED_TABLE_LAYOUT(CliCapacityLogonNs, logon_by_name);
EMBED_TABLE_STORAGE CliCapacityLogonNs cli_capacity_logon_internal EMBED_UNUSED = {
    .logon_by_name = cli_logon_by_name,
};

typedef struct
{
    unsigned long long (*tree_bytes)(const CliPathRootCtx *args);
    void (*relative)(const CliPathRootCtx *args);
} CliPathRootNs;
EMBED_TABLE_LAYOUT(CliPathRootNs, tree_bytes, relative);
EMBED_TABLE_STORAGE CliPathRootNs cli_path_root_internal EMBED_UNUSED = {
    .tree_bytes = cli_tree_bytes,
    .relative = cli_relative,
};

typedef struct
{
    void (*onto)(const CliPathJoinCtx *args);
} CliPathJoinNs;
EMBED_TABLE_LAYOUT(CliPathJoinNs, onto);
EMBED_TABLE_STORAGE CliPathJoinNs cli_path_join_internal EMBED_UNUSED = {
    .onto = cli_path_onto,
};

typedef struct
{
    void (*system_reason)(const CliErrorCtx *args);
} CliErrorNs;
EMBED_TABLE_LAYOUT(CliErrorNs, system_reason);
EMBED_TABLE_STORAGE CliErrorNs cli_error_internal EMBED_UNUSED = {
    .system_reason = cli_system_reason,
};

typedef struct
{
    int (*keychain_store)(const CliErrMsgServiceCtx *args);
    int (*keychain_forget)(const CliErrMsgServiceCtx *args);
} CliErrMsgServiceNs;
EMBED_TABLE_LAYOUT(CliErrMsgServiceNs, keychain_store, keychain_forget);
EMBED_TABLE_STORAGE CliErrMsgServiceNs cli_err_msg_service_internal EMBED_UNUSED = {
    .keychain_store = cli_keychain_store,
    .keychain_forget = cli_keychain_forget,
};

typedef struct
{
    int (*keychain_read)(const CliServiceCtx *args);
} CliServiceNs;
EMBED_TABLE_LAYOUT(CliServiceNs, keychain_read);
EMBED_TABLE_STORAGE CliServiceNs cli_service_internal EMBED_UNUSED = {
    .keychain_read = cli_keychain_read,
};

typedef struct
{
    int (*raised_platform)(const CliErrMsgFromCtx *args);
    int (*move)(const CliErrMsgFromCtx *args);
} CliErrMsgFromNs;
EMBED_TABLE_LAYOUT(CliErrMsgFromNs, raised_platform, move);
EMBED_TABLE_STORAGE CliErrMsgFromNs cli_err_msg_from_internal EMBED_UNUSED = {
    .raised_platform = cli_raised_platform,
    .move = cli_move,
};

typedef struct
{
    void (*words_append)(const CliWordsWordsCtx *args);
} CliWordsWordsNs;
EMBED_TABLE_LAYOUT(CliWordsWordsNs, words_append);
EMBED_TABLE_STORAGE CliWordsWordsNs cli_words_words_internal EMBED_UNUSED = {
    .words_append = cli_words_append,
};

typedef struct
{
    int (*spawn)(const CliWordsErrMsgCtx *args);
    int (*spawn_as)(const CliWordsErrMsgCtx *args);
    int (*spawn_feed)(const CliWordsErrMsgCtx *args);
    int (*spawn_piped_as)(const CliWordsErrMsgCtx *args);
    void (*priority_own)(const CliWordsErrMsgCtx *args);
    int (*private_folder_init)(const CliWordsErrMsgCtx *args);
    int (*is_tree_root)(const CliWordsErrMsgCtx *args);
} CliWordsErrMsgNs;
EMBED_TABLE_LAYOUT(CliWordsErrMsgNs, spawn, spawn_as, spawn_feed, spawn_piped_as, priority_own, private_folder_init,
                   is_tree_root);
EMBED_TABLE_STORAGE CliWordsErrMsgNs cli_words_err_msg_internal EMBED_UNUSED = {
    .spawn = cli_spawn,
    .spawn_as = cli_spawn_as,
    .spawn_feed = cli_spawn_feed,
    .spawn_piped_as = cli_spawn_piped_as,
    .priority_own = cli_priority_own,
    .private_folder_init = cli_private_folder_init,
    .is_tree_root = cli_is_tree_root,
};

typedef struct
{
    int (*spawn_write)(const CliPipeHandleCtx *args);
} CliPipeHandleNs;
EMBED_TABLE_LAYOUT(CliPipeHandleNs, spawn_write);
EMBED_TABLE_STORAGE CliPipeHandleNs cli_pipe_handle_internal EMBED_UNUSED = {
    .spawn_write = cli_spawn_write,
};

typedef struct
{
    int (*spawn_terminal)(const CliWordsErrMsgSpawnedCtx *args);
} CliWordsErrMsgSpawnedNs;
EMBED_TABLE_LAYOUT(CliWordsErrMsgSpawnedNs, spawn_terminal);
EMBED_TABLE_STORAGE CliWordsErrMsgSpawnedNs cli_words_err_msg_spawned_internal EMBED_UNUSED = {
    .spawn_terminal = cli_spawn_terminal,
};

typedef struct
{
    void (*spawn_terminal_close)(const CliSpawnedCtx *args);
    void (*spawn_input_close)(const CliSpawnedCtx *args);
    long long (*spawn_wait)(const CliSpawnedCtx *args);
    int (*spawn_poll)(const CliSpawnedCtx *args);
    void (*spawn_close)(const CliSpawnedCtx *args);
} CliSpawnedNs;
EMBED_TABLE_LAYOUT(CliSpawnedNs, spawn_terminal_close, spawn_input_close, spawn_wait, spawn_poll, spawn_close);
EMBED_TABLE_STORAGE CliSpawnedNs cli_spawned_internal EMBED_UNUSED = {
    .spawn_terminal_close = cli_spawn_terminal_close,
    .spawn_input_close = cli_spawn_input_close,
    .spawn_wait = cli_spawn_wait,
    .spawn_poll = cli_spawn_poll,
    .spawn_close = cli_spawn_close,
};

typedef struct
{
    int (*spawn_share)(const CliWordsErrMsgSettingsCtx *args);
} CliWordsErrMsgSettingsNs;
EMBED_TABLE_LAYOUT(CliWordsErrMsgSettingsNs, spawn_share);
EMBED_TABLE_STORAGE CliWordsErrMsgSettingsNs cli_words_err_msg_settings_internal EMBED_UNUSED = {
    .spawn_share = cli_spawn_share,
};

typedef struct
{
    int (*file_put_write)(const CliPathPutCtx *args);
} CliPathPutNs;
EMBED_TABLE_LAYOUT(CliPathPutNs, file_put_write);
EMBED_TABLE_STORAGE CliPathPutNs cli_path_put_internal EMBED_UNUSED = {
    .file_put_write = cli_file_put_write,
};

typedef struct
{
    int (*file_end)(const CliFileCtx *args);
} CliFileNs;
EMBED_TABLE_LAYOUT(CliFileNs, file_end);
EMBED_TABLE_STORAGE CliFileNs cli_file_internal EMBED_UNUSED = {
    .file_end = cli_file_end,
};

typedef struct
{
    VerbaLinea (*file_line)(const CliFileStageCtx *args);
} CliFileStageNs;
EMBED_TABLE_LAYOUT(CliFileStageNs, file_line);
EMBED_TABLE_STORAGE CliFileStageNs cli_file_stage_internal EMBED_UNUSED = {
    .file_line = cli_file_line,
};

typedef struct
{
    int (*file_line_end)(const CliLineCtx *args);
} CliLineNs;
EMBED_TABLE_LAYOUT(CliLineNs, file_line_end);
EMBED_TABLE_STORAGE CliLineNs cli_line_internal EMBED_UNUSED = {
    .file_line_end = cli_file_line_end,
};

typedef struct
{
    int (*file_append)(const CliPathBytesCtx *args);
    int (*private_file_write)(const CliPathBytesCtx *args);
} CliPathBytesNs;
EMBED_TABLE_LAYOUT(CliPathBytesNs, file_append, private_file_write);
EMBED_TABLE_STORAGE CliPathBytesNs cli_path_bytes_internal EMBED_UNUSED = {
    .file_append = cli_file_append,
    .private_file_write = cli_private_file_write,
};

typedef struct
{
    int (*temporary_file_init)(const CliFileTemporaryFileCtx *args);
    void (*temporary_file_let_go)(const CliFileTemporaryFileCtx *args);
} CliFileTemporaryFileNs;
EMBED_TABLE_LAYOUT(CliFileTemporaryFileNs, temporary_file_init, temporary_file_let_go);
EMBED_TABLE_STORAGE CliFileTemporaryFileNs cli_file_temporary_file_internal EMBED_UNUSED = {
    .temporary_file_init = cli_temporary_file_init,
    .temporary_file_let_go = cli_temporary_file_let_go,
};

typedef struct
{
    int (*temporary_file_write)(const CliBytesCtx *args);
} CliBytesNs;
EMBED_TABLE_LAYOUT(CliBytesNs, temporary_file_write);
EMBED_TABLE_STORAGE CliBytesNs cli_bytes_internal EMBED_UNUSED = {
    .temporary_file_write = cli_temporary_file_write,
};

typedef struct
{
    int (*temporary_file_read)(const CliSizeCtx *args);
} CliSizeNs;
EMBED_TABLE_LAYOUT(CliSizeNs, temporary_file_read);
EMBED_TABLE_STORAGE CliSizeNs cli_size_internal EMBED_UNUSED = {
    .temporary_file_read = cli_temporary_file_read,
};

typedef struct
{
    int (*clipboard_text_read)(const CliCtx *args);
} CliNs;
EMBED_TABLE_LAYOUT(CliNs, clipboard_text_read);
EMBED_TABLE_STORAGE CliNs cli_internal_table EMBED_UNUSED = {
    .clipboard_text_read = cli_clipboard_text_read,
};

typedef struct
{
    int (*clipboard_text_write)(const CliSizeTextCtx *args);
} CliSizeTextNs;
EMBED_TABLE_LAYOUT(CliSizeTextNs, clipboard_text_write);
EMBED_TABLE_STORAGE CliSizeTextNs cli_size_text_internal EMBED_UNUSED = {
    .clipboard_text_write = cli_clipboard_text_write,
};

typedef struct
{
    int (*clipboard_files_append)(const CliCountCtx *args);
} CliCountNs;
EMBED_TABLE_LAYOUT(CliCountNs, clipboard_files_append);
EMBED_TABLE_STORAGE CliCountNs cli_count_internal EMBED_UNUSED = {
    .clipboard_files_append = cli_clipboard_files_append,
};

typedef struct
{
    unsigned int (*clipboard_files_read)(const CliEachCtx *args);
} CliEachNs;
EMBED_TABLE_LAYOUT(CliEachNs, clipboard_files_read);
EMBED_TABLE_STORAGE CliEachNs cli_each_internal EMBED_UNUSED = {
    .clipboard_files_read = cli_clipboard_files_read,
};

typedef struct
{
    unsigned long long (*spawn_read)(const CliCapacityPipeHandleCtx *args);
    unsigned long long (*spawn_waiting)(const CliCapacityPipeHandleCtx *args);
} CliCapacityPipeHandleNs;
EMBED_TABLE_LAYOUT(CliCapacityPipeHandleNs, spawn_read, spawn_waiting);
EMBED_TABLE_STORAGE CliCapacityPipeHandleNs cli_capacity_pipe_handle_internal EMBED_UNUSED = {
    .spawn_read = cli_spawn_read,
    .spawn_waiting = cli_spawn_waiting,
};

typedef struct
{
    void (*read)(const CliSpawnLinesCtx *args);
} CliSpawnLinesNs;
EMBED_TABLE_LAYOUT(CliSpawnLinesNs, read);
EMBED_TABLE_STORAGE CliSpawnLinesNs cli_spawn_lines_internal EMBED_UNUSED = {
    .read = cli_spawn_lines_read,
};

typedef struct
{
    int (*registry_machine_path)(const CliOutCtx *args);
    void (*registry_expand)(const CliOutCtx *args);
} CliOutNs;
EMBED_TABLE_LAYOUT(CliOutNs, registry_machine_path, registry_expand);
EMBED_TABLE_STORAGE CliOutNs cli_out_internal EMBED_UNUSED = {
    .registry_machine_path = cli_registry_machine_path,
    .registry_expand = cli_registry_expand,
};

typedef struct
{
    int (*registry_user_value)(const CliOutCapacityCtx *args);
} CliOutCapacityNs;
EMBED_TABLE_LAYOUT(CliOutCapacityNs, registry_user_value);
EMBED_TABLE_STORAGE CliOutCapacityNs cli_out_capacity_internal EMBED_UNUSED = {
    .registry_user_value = cli_registry_user_value,
};

typedef struct
{
    int (*registry_set_user_value)(const CliErrMsgNameCtx *args);
    void (*unmount)(const CliErrMsgNameCtx *args);
} CliErrMsgNameNs;
EMBED_TABLE_LAYOUT(CliErrMsgNameNs, registry_set_user_value, unmount);
EMBED_TABLE_STORAGE CliErrMsgNameNs cli_err_msg_name_internal EMBED_UNUSED = {
    .registry_set_user_value = cli_registry_set_user_value,
    .unmount = cli_unmount,
};

typedef struct
{
    void (*spawn_group_end)(const CliGroupCtx *args);
} CliGroupNs;
EMBED_TABLE_LAYOUT(CliGroupNs, spawn_group_end);
EMBED_TABLE_STORAGE CliGroupNs cli_group_internal EMBED_UNUSED = {
    .spawn_group_end = cli_spawn_group_end,
};

typedef struct
{
    unsigned int (*path_folders)(const CliCapacityFoldersCtx *args);
} CliCapacityFoldersNs;
EMBED_TABLE_LAYOUT(CliCapacityFoldersNs, path_folders);
EMBED_TABLE_STORAGE CliCapacityFoldersNs cli_capacity_folders_internal EMBED_UNUSED = {
    .path_folders = cli_path_folders,
};

typedef struct
{
    void (*path_join)(const CliPathCountSizeCtx *args);
} CliPathCountSizeNs;
EMBED_TABLE_LAYOUT(CliPathCountSizeNs, path_join);
EMBED_TABLE_STORAGE CliPathCountSizeNs cli_path_count_size_internal EMBED_UNUSED = {
    .path_join = cli_path_join,
};

typedef struct
{
    int (*watch_system_start)(const CliRootContextCtx *args);
} CliRootContextNs;
EMBED_TABLE_LAYOUT(CliRootContextNs, watch_system_start);
EMBED_TABLE_STORAGE CliRootContextNs cli_root_context_internal EMBED_UNUSED = {
    .watch_system_start = cli_watch_system_start,
};

typedef struct
{
    int (*start)(const CliFolderWatchCtx *args);
} CliFolderWatchNs;
EMBED_TABLE_LAYOUT(CliFolderWatchNs, start);
EMBED_TABLE_STORAGE CliFolderWatchNs cli_folder_watch_internal EMBED_UNUSED = {
    .start = cli_folder_watch_start,
};

typedef struct
{
    void (*socket_wait)(const CliSockCtx *args);
    void (*socket_write_wait)(const CliSockCtx *args);
    void (*socket_end)(const CliSockCtx *args);
} CliSockNs;
EMBED_TABLE_LAYOUT(CliSockNs, socket_wait, socket_write_wait, socket_end);
EMBED_TABLE_STORAGE CliSockNs cli_sock_internal EMBED_UNUSED = {
    .socket_wait = cli_socket_wait,
    .socket_write_wait = cli_socket_write_wait,
    .socket_end = cli_socket_end,
};

typedef struct
{
    int (*port_free)(const CliErrMsgPortCtx *args);
    int (*socket_listening)(const CliErrMsgPortCtx *args);
} CliErrMsgPortNs;
EMBED_TABLE_LAYOUT(CliErrMsgPortNs, port_free, socket_listening);
EMBED_TABLE_STORAGE CliErrMsgPortNs cli_err_msg_port_internal EMBED_UNUSED = {
    .port_free = cli_port_free,
    .socket_listening = cli_socket_listening,
};

typedef struct
{
    int (*socket_accept)(const CliListenerCtx *args);
} CliListenerNs;
EMBED_TABLE_LAYOUT(CliListenerNs, socket_accept);
EMBED_TABLE_STORAGE CliListenerNs cli_listener_internal EMBED_UNUSED = {
    .socket_accept = cli_socket_accept,
};

typedef struct
{
    void (*processes_each)(const CliContextCtx *args);
} CliContextNs;
EMBED_TABLE_LAYOUT(CliContextNs, processes_each);
EMBED_TABLE_STORAGE CliContextNs cli_context_internal EMBED_UNUSED = {
    .processes_each = cli_processes_each,
};

typedef struct
{
    int (*process_running)(const CliPidCtx *args);
    int (*process_memory)(const CliPidCtx *args);
} CliPidNs;
EMBED_TABLE_LAYOUT(CliPidNs, process_running, process_memory);
EMBED_TABLE_STORAGE CliPidNs cli_pid_internal EMBED_UNUSED = {
    .process_running = cli_process_running,
    .process_memory = cli_process_memory,
};

typedef struct
{
    int (*process_by_name)(const CliCapacityPidCtx *args);
} CliCapacityPidNs;
EMBED_TABLE_LAYOUT(CliCapacityPidNs, process_by_name);
EMBED_TABLE_STORAGE CliCapacityPidNs cli_capacity_pid_internal EMBED_UNUSED = {
    .process_by_name = cli_process_by_name,
};

typedef struct
{
    int (*tree_at)(const CliPathErrMsgFullCtx *args);
} CliPathErrMsgFullNs;
EMBED_TABLE_LAYOUT(CliPathErrMsgFullNs, tree_at);
EMBED_TABLE_STORAGE CliPathErrMsgFullNs cli_path_err_msg_full_internal EMBED_UNUSED = {
    .tree_at = cli_tree_at,
};

typedef struct
{
    int (*tree_find)(const CliTreeCtx *args);
} CliTreeNs;
EMBED_TABLE_LAYOUT(CliTreeNs, tree_find);
EMBED_TABLE_STORAGE CliTreeNs cli_tree_internal EMBED_UNUSED = {
    .tree_find = cli_tree_on_find,
};

typedef struct
{
    int (*mount)(const CliPathErrMsgNameCtx *args);
    int (*home_reveal)(const CliPathErrMsgNameCtx *args);
} CliPathErrMsgNameNs;
EMBED_TABLE_LAYOUT(CliPathErrMsgNameNs, mount, home_reveal);
EMBED_TABLE_STORAGE CliPathErrMsgNameNs cli_path_err_msg_name_internal EMBED_UNUSED = {
    .mount = cli_mount,
    .home_reveal = cli_home_reveal,
};

typedef struct
{
    CliMounts (*mounts)(void);
} CliCapacityNamesNs;
EMBED_TABLE_LAYOUT(CliCapacityNamesNs, mounts);
EMBED_TABLE_STORAGE CliCapacityNamesNs cli_capacity_names_internal EMBED_UNUSED = {
    .mounts = cli_mounts,
};

typedef struct
{
    int (*path_parent)(const CliPathOutTypeCtx *args);
} CliPathOutTypeNs;
EMBED_TABLE_LAYOUT(CliPathOutTypeNs, path_parent);
EMBED_TABLE_STORAGE CliPathOutTypeNs cli_path_out_type_internal EMBED_UNUSED = {
    .path_parent = cli_path_parent,
};

typedef struct
{
    int (*home_user_css)(const CliPathErrMsgTypeCtx *args);
    int (*home_menus)(const CliPathErrMsgTypeCtx *args);
    int (*home_ensure_menus)(const CliPathErrMsgTypeCtx *args);
    int (*home_ensure_user_css)(const CliPathErrMsgTypeCtx *args);
    int (*settings_ensure)(const CliPathErrMsgTypeCtx *args);
} CliPathErrMsgTypeNs;
EMBED_TABLE_LAYOUT(CliPathErrMsgTypeNs, home_user_css, home_menus, home_ensure_menus, home_ensure_user_css,
                   settings_ensure);
EMBED_TABLE_STORAGE CliPathErrMsgTypeNs cli_path_err_msg_type_internal EMBED_UNUSED = {
    .home_user_css = cli_home_user_css,
    .home_menus = cli_home_menus,
    .home_ensure_menus = cli_home_ensure_menus,
    .home_ensure_user_css = cli_home_ensure_user_css,
    .settings_ensure = cli_settings_ensure,
};

typedef struct
{
    int (*home_file_ensure)(const CliPathTextErrMsgCtx *args);
} CliPathTextErrMsgNs;
EMBED_TABLE_LAYOUT(CliPathTextErrMsgNs, home_file_ensure);
EMBED_TABLE_STORAGE CliPathTextErrMsgNs cli_path_text_err_msg_internal EMBED_UNUSED = {
    .home_file_ensure = cli_home_file_ensure,
};

#endif
