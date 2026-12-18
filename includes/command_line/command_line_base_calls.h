// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_base_calls.h: the records that the calls of the command line's modules take, and the tables that reach
// those calls (command_line_base.h)
#ifndef COMMAND_LINE_BASE_CALLS_H
#define COMMAND_LINE_BASE_CALLS_H
#include "../system_calls/system_calls.h"
#include "command_line_base.h"

typedef struct
{
    unsigned int (*arguments)(const CapacityCountCtx *args);
} CapacityCountNs;
EMBED_TABLE_LAYOUT(CapacityCountNs, arguments);
EMBED_TABLE_STORAGE CapacityCountNs capacity_count_internal EMBED_UNUSED = {
    .arguments = command_line_arguments,
};

typedef struct
{
    void (*logon_by_name)(const CapacityLogonCtx *args);
} CapacityLogonNs;
EMBED_TABLE_LAYOUT(CapacityLogonNs, logon_by_name);
EMBED_TABLE_STORAGE CapacityLogonNs capacity_logon_internal EMBED_UNUSED = {
    .logon_by_name = command_line_logon_by_name,
};

typedef struct
{
    unsigned long long (*tree_bytes)(const PathRootCtx *args);
    void (*relative)(const PathRootCtx *args);
} PathRootNs;
EMBED_TABLE_LAYOUT(PathRootNs, tree_bytes, relative);
EMBED_TABLE_STORAGE PathRootNs path_root_internal EMBED_UNUSED = {
    .tree_bytes = command_line_tree_bytes,
    .relative = command_line_relative,
};

typedef struct
{
    void (*onto)(const PathJoinCtx *args);
} PathJoinNs;
EMBED_TABLE_LAYOUT(PathJoinNs, onto);
EMBED_TABLE_STORAGE PathJoinNs path_join_internal EMBED_UNUSED = {
    .onto = path_onto,
};

typedef struct
{
    void (*system_reason)(const ErrorCtx *args);
} ErrorNs;
EMBED_TABLE_LAYOUT(ErrorNs, system_reason);
EMBED_TABLE_STORAGE ErrorNs error_internal EMBED_UNUSED = {
    .system_reason = command_line_system_reason,
};

typedef struct
{
    int (*keychain_store)(const ErrMsgServiceCtx *args);
    int (*keychain_forget)(const ErrMsgServiceCtx *args);
} ErrMsgServiceNs;
EMBED_TABLE_LAYOUT(ErrMsgServiceNs, keychain_store, keychain_forget);
EMBED_TABLE_STORAGE ErrMsgServiceNs err_msg_service_internal EMBED_UNUSED = {
    .keychain_store = command_line_keychain_store,
    .keychain_forget = command_line_keychain_forget,
};

typedef struct
{
    int (*keychain_read)(const ServiceCtx *args);
} ServiceNs;
EMBED_TABLE_LAYOUT(ServiceNs, keychain_read);
EMBED_TABLE_STORAGE ServiceNs service_internal EMBED_UNUSED = {
    .keychain_read = command_line_keychain_read,
};

typedef struct
{
    int (*raised_platform)(const ErrMsgFromCtx *args);
    int (*move)(const ErrMsgFromCtx *args);
} ErrMsgFromNs;
EMBED_TABLE_LAYOUT(ErrMsgFromNs, raised_platform, move);
EMBED_TABLE_STORAGE ErrMsgFromNs err_msg_from_internal EMBED_UNUSED = {
    .raised_platform = command_line_raised_platform,
    .move = command_line_move,
};

typedef struct
{
    void (*words_append)(const WordsWordsCtx *args);
} WordsWordsNs;
EMBED_TABLE_LAYOUT(WordsWordsNs, words_append);
EMBED_TABLE_STORAGE WordsWordsNs words_words_internal EMBED_UNUSED = {
    .words_append = command_line_words_append,
};

typedef struct
{
    int (*spawn)(const WordsErrMsgCtx *args);
    int (*spawn_as)(const WordsErrMsgCtx *args);
    int (*spawn_feed)(const WordsErrMsgCtx *args);
    int (*spawn_piped_as)(const WordsErrMsgCtx *args);
    void (*priority_own)(const WordsErrMsgCtx *args);
    int (*private_folder_init)(const WordsErrMsgCtx *args);
    int (*is_tree_root)(const WordsErrMsgCtx *args);
} WordsErrMsgNs;
EMBED_TABLE_LAYOUT(WordsErrMsgNs, spawn, spawn_as, spawn_feed, spawn_piped_as, priority_own, private_folder_init,
                   is_tree_root);
EMBED_TABLE_STORAGE WordsErrMsgNs words_err_msg_internal EMBED_UNUSED = {
    .spawn = command_line_spawn,
    .spawn_as = command_line_spawn_as,
    .spawn_feed = command_line_spawn_feed,
    .spawn_piped_as = command_line_spawn_piped_as,
    .priority_own = command_line_priority_own,
    .private_folder_init = command_line_private_folder_init,
    .is_tree_root = command_line_is_tree_root,
};

typedef struct
{
    int (*spawn_write)(const PipeHandleCtx *args);
} PipeHandleNs;
EMBED_TABLE_LAYOUT(PipeHandleNs, spawn_write);
EMBED_TABLE_STORAGE PipeHandleNs pipe_handle_internal EMBED_UNUSED = {
    .spawn_write = command_line_spawn_write,
};

typedef struct
{
    int (*spawn_terminal)(const WordsErrMsgSpawnedCtx *args);
} WordsErrMsgSpawnedNs;
EMBED_TABLE_LAYOUT(WordsErrMsgSpawnedNs, spawn_terminal);
EMBED_TABLE_STORAGE WordsErrMsgSpawnedNs words_err_msg_spawned_internal EMBED_UNUSED = {
    .spawn_terminal = command_line_spawn_terminal,
};

typedef struct
{
    void (*spawn_terminal_close)(const SpawnedCtx *args);
    void (*spawn_input_close)(const SpawnedCtx *args);
    long long (*spawn_wait)(const SpawnedCtx *args);
    int (*spawn_poll)(const SpawnedCtx *args);
    void (*spawn_close)(const SpawnedCtx *args);
} SpawnedNs;
EMBED_TABLE_LAYOUT(SpawnedNs, spawn_terminal_close, spawn_input_close, spawn_wait, spawn_poll, spawn_close);
EMBED_TABLE_STORAGE SpawnedNs spawned_internal EMBED_UNUSED = {
    .spawn_terminal_close = command_line_spawn_terminal_close,
    .spawn_input_close = command_line_spawn_input_close,
    .spawn_wait = command_line_spawn_wait,
    .spawn_poll = command_line_spawn_poll,
    .spawn_close = command_line_spawn_close,
};

typedef struct
{
    int (*spawn_share)(const WordsErrMsgSettingsCtx *args);
} WordsErrMsgSettingsNs;
EMBED_TABLE_LAYOUT(WordsErrMsgSettingsNs, spawn_share);
EMBED_TABLE_STORAGE WordsErrMsgSettingsNs words_err_msg_settings_internal EMBED_UNUSED = {
    .spawn_share = command_line_spawn_share,
};

typedef struct
{
    int (*file_put_write)(const PathPutCtx *args);
} PathPutNs;
EMBED_TABLE_LAYOUT(PathPutNs, file_put_write);
EMBED_TABLE_STORAGE PathPutNs path_put_internal EMBED_UNUSED = {
    .file_put_write = command_line_file_put_write,
};

typedef struct
{
    int (*file_end)(const FileCtx *args);
} FileNs;
EMBED_TABLE_LAYOUT(FileNs, file_end);
EMBED_TABLE_STORAGE FileNs file_internal EMBED_UNUSED = {
    .file_end = command_line_file_end,
};

typedef struct
{
    VerbaLinea (*file_line)(const FileStageCtx *args);
} FileStageNs;
EMBED_TABLE_LAYOUT(FileStageNs, file_line);
EMBED_TABLE_STORAGE FileStageNs file_stage_internal EMBED_UNUSED = {
    .file_line = command_line_file_line,
};

typedef struct
{
    int (*file_line_end)(const LineCtx *args);
} LineNs;
EMBED_TABLE_LAYOUT(LineNs, file_line_end);
EMBED_TABLE_STORAGE LineNs line_internal EMBED_UNUSED = {
    .file_line_end = command_line_file_line_end,
};

typedef struct
{
    int (*file_append)(const PathBytesCtx *args);
    int (*private_file_write)(const PathBytesCtx *args);
} PathBytesNs;
EMBED_TABLE_LAYOUT(PathBytesNs, file_append, private_file_write);
EMBED_TABLE_STORAGE PathBytesNs path_bytes_internal EMBED_UNUSED = {
    .file_append = command_line_file_append,
    .private_file_write = command_line_private_file_write,
};

typedef struct
{
    int (*temporary_file_init)(const FileTemporaryFileCtx *args);
    void (*temporary_file_let_go)(const FileTemporaryFileCtx *args);
} FileTemporaryFileNs;
EMBED_TABLE_LAYOUT(FileTemporaryFileNs, temporary_file_init, temporary_file_let_go);
EMBED_TABLE_STORAGE FileTemporaryFileNs file_temporary_file_internal EMBED_UNUSED = {
    .temporary_file_init = command_line_temporary_file_init,
    .temporary_file_let_go = command_line_temporary_file_let_go,
};

typedef struct
{
    int (*temporary_file_write)(const BytesCtx *args);
} BytesNs;
EMBED_TABLE_LAYOUT(BytesNs, temporary_file_write);
EMBED_TABLE_STORAGE BytesNs bytes_internal EMBED_UNUSED = {
    .temporary_file_write = command_line_temporary_file_write,
};

typedef struct
{
    int (*temporary_file_read)(const SizeCtx *args);
} SizeNs;
EMBED_TABLE_LAYOUT(SizeNs, temporary_file_read);
EMBED_TABLE_STORAGE SizeNs size_internal EMBED_UNUSED = {
    .temporary_file_read = command_line_temporary_file_read,
};

typedef struct
{
    int (*clipboard_text_read)(const Ctx *args);
} ClipboardTextNs;
EMBED_TABLE_LAYOUT(ClipboardTextNs, clipboard_text_read);
EMBED_TABLE_STORAGE ClipboardTextNs internal_table EMBED_UNUSED = {
    .clipboard_text_read = command_line_clipboard_text_read,
};

typedef struct
{
    int (*clipboard_text_write)(const SizeTextCtx *args);
} SizeTextNs;
EMBED_TABLE_LAYOUT(SizeTextNs, clipboard_text_write);
EMBED_TABLE_STORAGE SizeTextNs size_text_internal EMBED_UNUSED = {
    .clipboard_text_write = command_line_clipboard_text_write,
};

typedef struct
{
    int (*clipboard_files_append)(const CountCtx *args);
} CountNs;
EMBED_TABLE_LAYOUT(CountNs, clipboard_files_append);
EMBED_TABLE_STORAGE CountNs count_internal EMBED_UNUSED = {
    .clipboard_files_append = command_line_clipboard_files_append,
};

typedef struct
{
    unsigned int (*clipboard_files_read)(const EachCtx *args);
} EachNs;
EMBED_TABLE_LAYOUT(EachNs, clipboard_files_read);
EMBED_TABLE_STORAGE EachNs each_internal EMBED_UNUSED = {
    .clipboard_files_read = command_line_clipboard_files_read,
};

typedef struct
{
    unsigned long long (*spawn_read)(const CapacityPipeHandleCtx *args);
    unsigned long long (*spawn_waiting)(const CapacityPipeHandleCtx *args);
} CapacityPipeHandleNs;
EMBED_TABLE_LAYOUT(CapacityPipeHandleNs, spawn_read, spawn_waiting);
EMBED_TABLE_STORAGE CapacityPipeHandleNs capacity_pipe_handle_internal EMBED_UNUSED = {
    .spawn_read = command_line_spawn_read,
    .spawn_waiting = command_line_spawn_waiting,
};

typedef struct
{
    void (*read)(const SpawnLinesCtx *args);
} SpawnLinesNs;
EMBED_TABLE_LAYOUT(SpawnLinesNs, read);
EMBED_TABLE_STORAGE SpawnLinesNs spawn_lines_internal EMBED_UNUSED = {
    .read = spawn_lines_read,
};

typedef struct
{
    int (*registry_machine_path)(const OutCtx *args);
    void (*registry_expand)(const OutCtx *args);
} OutNs;
EMBED_TABLE_LAYOUT(OutNs, registry_machine_path, registry_expand);
EMBED_TABLE_STORAGE OutNs out_internal EMBED_UNUSED = {
    .registry_machine_path = command_line_registry_machine_path,
    .registry_expand = command_line_registry_expand,
};

typedef struct
{
    int (*registry_user_value)(const OutCapacityCtx *args);
} OutCapacityNs;
EMBED_TABLE_LAYOUT(OutCapacityNs, registry_user_value);
EMBED_TABLE_STORAGE OutCapacityNs out_capacity_internal EMBED_UNUSED = {
    .registry_user_value = command_line_registry_user_value,
};

typedef struct
{
    int (*registry_set_user_value)(const ErrMsgNameCtx *args);
    void (*unmount)(const ErrMsgNameCtx *args);
} ErrMsgNameNs;
EMBED_TABLE_LAYOUT(ErrMsgNameNs, registry_set_user_value, unmount);
EMBED_TABLE_STORAGE ErrMsgNameNs err_msg_name_internal EMBED_UNUSED = {
    .registry_set_user_value = command_line_registry_set_user_value,
    .unmount = command_line_unmount,
};

typedef struct
{
    void (*spawn_group_end)(const GroupCtx *args);
} GroupNs;
EMBED_TABLE_LAYOUT(GroupNs, spawn_group_end);
EMBED_TABLE_STORAGE GroupNs group_internal EMBED_UNUSED = {
    .spawn_group_end = command_line_spawn_group_end,
};

typedef struct
{
    unsigned int (*path_folders)(const CapacityFoldersCtx *args);
} CapacityFoldersNs;
EMBED_TABLE_LAYOUT(CapacityFoldersNs, path_folders);
EMBED_TABLE_STORAGE CapacityFoldersNs capacity_folders_internal EMBED_UNUSED = {
    .path_folders = command_line_path_folders,
};

typedef struct
{
    void (*path_join)(const PathCountSizeCtx *args);
} PathCountSizeNs;
EMBED_TABLE_LAYOUT(PathCountSizeNs, path_join);
EMBED_TABLE_STORAGE PathCountSizeNs path_count_size_internal EMBED_UNUSED = {
    .path_join = command_line_path_join,
};

typedef struct
{
    int (*watch_system_start)(const RootContextCtx *args);
} RootContextNs;
EMBED_TABLE_LAYOUT(RootContextNs, watch_system_start);
EMBED_TABLE_STORAGE RootContextNs root_context_internal EMBED_UNUSED = {
    .watch_system_start = command_line_watch_system_start,
};

typedef struct
{
    void (*socket_wait)(const SockCtx *args);
    void (*socket_write_wait)(const SockCtx *args);
    void (*socket_end)(const SockCtx *args);
} SockNs;
EMBED_TABLE_LAYOUT(SockNs, socket_wait, socket_write_wait, socket_end);
EMBED_TABLE_STORAGE SockNs sock_internal EMBED_UNUSED = {
    .socket_wait = command_line_socket_wait,
    .socket_write_wait = command_line_socket_write_wait,
    .socket_end = command_line_socket_end,
};

typedef struct
{
    int (*port_free)(const ErrMsgPortCtx *args);
    int (*socket_listening)(const ErrMsgPortCtx *args);
} ErrMsgPortNs;
EMBED_TABLE_LAYOUT(ErrMsgPortNs, port_free, socket_listening);
EMBED_TABLE_STORAGE ErrMsgPortNs err_msg_port_internal EMBED_UNUSED = {
    .port_free = command_line_port_free,
    .socket_listening = command_line_socket_listening,
};

typedef struct
{
    int (*socket_accept)(const ListenerCtx *args);
} ListenerNs;
EMBED_TABLE_LAYOUT(ListenerNs, socket_accept);
EMBED_TABLE_STORAGE ListenerNs listener_internal EMBED_UNUSED = {
    .socket_accept = command_line_socket_accept,
};

typedef struct
{
    void (*processes_each)(const ContextCtx *args);
} ContextNs;
EMBED_TABLE_LAYOUT(ContextNs, processes_each);
EMBED_TABLE_STORAGE ContextNs context_internal EMBED_UNUSED = {
    .processes_each = command_line_processes_each,
};

typedef struct
{
    int (*process_running)(const PidCtx *args);
    int (*process_memory)(const PidCtx *args);
} PidNs;
EMBED_TABLE_LAYOUT(PidNs, process_running, process_memory);
EMBED_TABLE_STORAGE PidNs pid_internal EMBED_UNUSED = {
    .process_running = command_line_process_running,
    .process_memory = command_line_process_memory,
};

typedef struct
{
    int (*process_by_name)(const CapacityPidCtx *args);
} CapacityPidNs;
EMBED_TABLE_LAYOUT(CapacityPidNs, process_by_name);
EMBED_TABLE_STORAGE CapacityPidNs capacity_pid_internal EMBED_UNUSED = {
    .process_by_name = command_line_process_by_name,
};

typedef struct
{
    int (*tree_at)(const PathErrMsgFullCtx *args);
} PathErrMsgFullNs;
EMBED_TABLE_LAYOUT(PathErrMsgFullNs, tree_at);
EMBED_TABLE_STORAGE PathErrMsgFullNs path_err_msg_full_internal EMBED_UNUSED = {
    .tree_at = command_line_tree_at,
};

typedef struct
{
    int (*tree_find)(const TreeCtx *args);
} TreeNs;
EMBED_TABLE_LAYOUT(TreeNs, tree_find);
EMBED_TABLE_STORAGE TreeNs tree_internal EMBED_UNUSED = {
    .tree_find = tree_on_find,
};

typedef struct
{
    int (*mount)(const PathErrMsgNameCtx *args);
    int (*home_reveal)(const PathErrMsgNameCtx *args);
} PathErrMsgNameNs;
EMBED_TABLE_LAYOUT(PathErrMsgNameNs, mount, home_reveal);
EMBED_TABLE_STORAGE PathErrMsgNameNs path_err_msg_name_internal EMBED_UNUSED = {
    .mount = command_line_mount,
    .home_reveal = command_line_home_reveal,
};

typedef struct
{
    Mounts (*mounts)(void);
} CapacityNamesNs;
EMBED_TABLE_LAYOUT(CapacityNamesNs, mounts);
EMBED_TABLE_STORAGE CapacityNamesNs capacity_names_internal EMBED_UNUSED = {
    .mounts = command_line_mounts,
};

typedef struct
{
    int (*path_parent)(const PathOutTypeCtx *args);
} PathOutTypeNs;
EMBED_TABLE_LAYOUT(PathOutTypeNs, path_parent);
EMBED_TABLE_STORAGE PathOutTypeNs path_out_type_internal EMBED_UNUSED = {
    .path_parent = command_line_path_parent,
};

typedef struct
{
    int (*home_user_css)(const PathErrMsgTypeCtx *args);
    int (*home_menus)(const PathErrMsgTypeCtx *args);
    int (*home_ensure_menus)(const PathErrMsgTypeCtx *args);
    int (*home_ensure_user_css)(const PathErrMsgTypeCtx *args);
    int (*settings_ensure)(const PathErrMsgTypeCtx *args);
} PathErrMsgTypeNs;
EMBED_TABLE_LAYOUT(PathErrMsgTypeNs, home_user_css, home_menus, home_ensure_menus, home_ensure_user_css,
                   settings_ensure);
EMBED_TABLE_STORAGE PathErrMsgTypeNs path_err_msg_type_internal EMBED_UNUSED = {
    .home_user_css = command_line_home_user_css,
    .home_menus = command_line_home_menus,
    .home_ensure_menus = command_line_home_ensure_menus,
    .home_ensure_user_css = command_line_home_ensure_user_css,
    .settings_ensure = command_line_settings_ensure,
};

typedef struct
{
    int (*home_file_ensure)(const PathTextErrMsgCtx *args);
} PathTextErrMsgNs;
EMBED_TABLE_LAYOUT(PathTextErrMsgNs, home_file_ensure);
EMBED_TABLE_STORAGE PathTextErrMsgNs path_text_err_msg_internal EMBED_UNUSED = {
    .home_file_ensure = command_line_home_file_ensure,
};

#endif
