// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// home.c: orior's own folder, for what it stores between runs and what a reader adds to it. That is the settings, the
// reader's plugins under `plugins/`. Also `menus.json`, the reader's menus and toolbar. It is `orior` in the system's
// folder for settings, %APPDATA% on Windows and $XDG_CONFIG_HOME or ~/.config elsewhere, or the folder ORIOR_HOME names
#include "../../base/system_calls/command_line_base.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"

// what a new menus.json contains: a note on what each part is for, and nothing arranged
#define MENUS                                                                                                          \
    "{\n  \"about\": \"Each item is a command's name, as <menu> <command> names it, or { \\\"command\\\": "            \
    "name, "                                                                                                           \
    "\\\"label\\\": text, \\\"icon\\\": name }, or \\\"-\\\" for a line; { \\\"label\\\": text, \\\"items\\\": [...] " \
    "} "                                                                                                               \
    "contains more. A menu named as one of orior's is in its place, the others are before Help, and hide takes "       \
    "orior's away by name.\",\n  \"menus\": [],\n  \"hide\": [],\n  \"toolbar\": []\n}\n"

int machine_home_folder(const FolderCtx *args)
{
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_HOME",
                   .value_out = args->folder_out, .capacity = PATH_MAX_LEN))
    {
        return 1;
    }
    // the first of the system's settings folders whose variable the system sets
    char base[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < system_facts()->config_folder_count; at += 1u)
    {
        const SystemFolder *const folder = &system_facts()->config_folders[at];
        if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = folder->variable,
                       .value_out = base, .capacity = EMBED_SIZEOF(base)))
        {
            VerbaLinea line = {args->folder_out, PATH_MAX_LEN, 0ULL};
            mmgr_line_put(&line, base);
            mmgr_line_put(&line, folder->path);
            mmgr_line_put(&line, "/orior");
            return mmgr_line_finish(&line) != 0ULL;
        }
    }
    return 0;
}

typedef struct
{
    const char *name;
    char *path;
} HomeCtx;
// `name` in orior's own folder into `path`: 1, or 0 where the system names no folder for it
EMBED_INLINE int home_by_name(const HomeCtx *args)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return 0;
    }
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    return mmgr_line_finish(&line) != 0ULL;
}

int machine_home_plugins(const FolderCtx *args)
{
    return EMBED_CALL(home_by_name, HomeCtx, .name = "plugins", .path = args->folder_out);
}

int command_line_home_menus(const PathErrMsgTypeCtx *args)
{
    return EMBED_CALL(home_by_name, HomeCtx, .name = "menus.json", .path = args->path_out);
}

// the folder of the reader's language files, `<tag>.json` each, which give the window's texts in the reader's language
// (the window's language.js)
int machine_home_languages(const FolderCtx *args)
{
    return EMBED_CALL(home_by_name, HomeCtx, .name = "languages", .path = args->folder_out);
}

int command_line_home_file_ensure(const PathTextErrMsgCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path))
    {
        return 1;
    }
    char folder[PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){
        .dst = folder, .src = path, .bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u});
    const char *const slash =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = folder,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES}), .byte = '/');
    if (slash != EMBED_NULL)
    {
        folder[slash - folder] = '\0';
        if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder))
        {
            command_line_message_put(&(MessageCfg){.id = "history.cannot-make",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"folder"},
                                                   .values = (const char *const[]){folder},
                                                   .count = 1u});
            return 0;
        }
    }
    if (!EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                    .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})))
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

int command_line_home_ensure_menus(const PathErrMsgTypeCtx *args)
{
    if (!path_err_msg_type_internal.home_menus(args))
    {
        mmgr_line_put(args->err_msg, command_line_message("home.cannot-find-settings"));
        return 0;
    }
    return EMBED_CALL(path_text_err_msg_internal.home_file_ensure, PathTextErrMsgCtx, .path = args->path_out,
                      .text = MENUS, .err_msg = args->err_msg);
}

int command_line_settings_ensure(const PathErrMsgTypeCtx *args)
{
    return EMBED_CALL(path_text_err_msg_internal.home_file_ensure, PathTextErrMsgCtx, .path = args->path_out,
                      .text = "{\n}\n", .err_msg = args->err_msg);
}

int command_line_home_reveal(const PathErrMsgNameCtx *args)
{
    const char *const words[3] = {system_facts()->file_opener, args->path, EMBED_NULL};
    // the file manager or the program it opens in is the reader's, and stays as the program ends
    unsigned int id = 0u;
    if (!EMBED_CALL(words_id_internal.started_outside, WordsIdCtx, .words = words, .id = &id))
    {
        command_line_message_put(&(MessageCfg){.id = "home.cannot-open",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    return 1;
}
