// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// host.c: impero in a Flatpak's sandbox runs the machine's own programs on the machine. Inside the sandbox, none of the
// machine's compilers, SDKs and tools are there. Each program on the machine's PATH gets a stand-in of the same name in
// a folder of orior's own. That folder goes first on the PATH of impero and of all that it starts. The stand-in is a
// script that runs the program on the machine through `flatpak-spawn --host`, in the folder that it started in. It
// passes the terminal's type, the language, and each variable that ORIOR_HOST_ENV names.
//
// A job, a tool, a language server, git and the terminal's shell all reach the machine's own that way. Outside a
// sandbox nothing changes
#include "host.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the programs that stay running inside the sandbox: the one that reaches the machine, and orior
static const char *const s_inside[3] = {"flatpak-spawn", "orior", "imp"};

// the variables that every stand-in passes to the machine's program, where the environment sets them
static const char *const s_passed[4] = {"TERM", "COLORTERM", "LANG", "LC_ALL"};

// whether impero runs inside a Flatpak's sandbox
int cli_sandbox(void)
{
    return system_facts()->on_linux &&
           EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = "/.flatpak-info");
}

typedef struct
{
    VerbaLinea *line;
    const char *text;
    char *folder;
} HostCtx;
// `text` in single quotes as the shell reads one word, each quote of it closed, escaped and opened again
EMBED_INLINE void cli_shell_word(const HostCtx *args)
{
    const char *text = args->text;
    mmgr_line_ch(args->line, '\'');
    EMBED_CALL(text_set_table.append_replace, TextSetCfg, .out = args->line, .text = text, .set = "'", .with = "'\\''");
    mmgr_line_ch(args->line, '\'');
}

// The stand-in for the machine's program `name`, into `line`. That is the program and its words, after each variable
// passed to it, run on the machine in the folder that the stand-in started in
void cli_are_in(const CliHostCfg *args)
{
    mmgr_line_put(args->line, "#!/bin/sh\n");
    mmgr_line_put(args->line, "set -- ");
    EMBED_CALL(cli_shell_word, HostCtx, .line = args->line, .text = args->name);
    mmgr_line_put(args->line, " \"$@\"\n");
    mmgr_line_put(args->line, "for name in $ORIOR_HOST_ENV; do\n");
    mmgr_line_put(args->line, "  eval \"value=\\${$name-}\"\n");
    mmgr_line_put(args->line, "  set -- \"--env=$name=$value\" \"$@\"\n");
    mmgr_line_put(args->line, "done\n");
    mmgr_line_put(args->line, "exec flatpak-spawn --host --watch-bus --directory=\"$PWD\"");
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        mmgr_line_put(args->line, " ${");
        mmgr_line_put(args->line, s_passed[at]);
        mmgr_line_put(args->line, "+\"--env=");
        mmgr_line_put(args->line, s_passed[at]);
        mmgr_line_put(args->line, "=$");
        mmgr_line_put(args->line, s_passed[at]);
        mmgr_line_put(args->line, "\"}");
    }
    mmgr_line_put(args->line, " \"$@\"\n");
}

// the folder the stand-ins are in, into `folder`
EMBED_INLINE int cli_host_folder(const HostCtx *args)
{
    char base[PATH_MAX_LEN];
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = base);
    VerbaLinea line = {args->folder, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, base);
    mmgr_line_put(&line, "/orior-host");
    return mmgr_line_finish(&line) != 0ULL;
}

// A stand-in written in `into` for each program of `names`, one a line, but those that stay running inside: how many,
// or -1 with why given
long long cli_are_ins_write(const CliHostIntoCfg *args)
{
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = args->into))
    {
        command_line_message_put(&(MessageCfg){.id = "host.cannot-make",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"into"},
                                               .values = (const char *const[]){args->into},
                                               .count = 1u});
        return -1LL;
    }
    long long count = 0LL;
    const char *line = args->names;
    while (*line != '\0')
    {
        const embed_word length = EMBED_CALL(text_set_table.upto, TextSetCfg, .text = line, .set = "\r\n");
        char name[NAME_MAX_LEN];
        int valid_name = (length != 0u) && (length < EMBED_SIZEOF(name));
        if (valid_name)
        {
            memor.cpy(&(MemoriaCfg){.dst = name, .src = line, .bytes = length});
            name[length] = '\0';
            valid_name = (name[EMBED_CALL(text_set_table.upto, TextSetCfg, .text = name, .set = "/\\")] == '\0') &&
                         (!cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "..", .cap = POOL_BYTES}));
        }
        {
            unsigned int at = 0u;
            while (valid_name && (at < 3u))
            {
                valid_name = !cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_inside[at], .cap = POOL_BYTES});
                at += 1u;
            }
        }
        if (valid_name)
        {
            char path[PATH_MAX_LEN];
            char text_text[4096];
            VerbaLinea path_line = {path, EMBED_SIZEOF(path), 0ULL};
            mmgr_line_put(&path_line, args->into);
            mmgr_line_ch(&path_line, '/');
            mmgr_line_put(&path_line, name);
            VerbaLinea text = {text_text, EMBED_SIZEOF(text_text), 0ULL};
            EMBED_CALL(cli_host.are_in, CliHostCfg, .name = name, .line = &text);
            if ((mmgr_line_finish(&path_line) == 0ULL) || !mmgr_line_ok(&text) ||
                !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                            .bytes = text_text, .size = text.at) ||
                !EMBED_CALL(path_file_internal.file_runnable, PathFileCtx, .path = path))
            {
                command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                                       .out = args->err_msg,
                                                       .names = (const char *const[]){"path"},
                                                       .values = (const char *const[]){path},
                                                       .count = 1u});
                return -1LL;
            }
            count += 1LL;
        }
        line += length;
        line += EMBED_CALL(text_set_table.over, TextSetCfg, .text = line, .set = "\r\n");
    }
    return count;
}

// What one call of cli_host_prepare works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char names[1u << 22u];
    char old[QUERY_ENVIRONMENT_MAX_LEN];
} CliHostPrepareCell;

// cli_host_prepare, working in `cell`
static long long cli_host_prepare_with(const CliHostIntoCfg *args, CliHostPrepareCell *cell)
{
    if (!cli_sandbox())
    {
        return -2LL;
    }
    const char *const listing[5] = {"flatpak-spawn", "--host", "sh", "-c",
                                    "IFS=:; for dir in $PATH; do ls -1 \"$dir\" 2>/dev/null; done"};
    const char *const words[6] = {listing[0], listing[1], listing[2], listing[3], listing[4], EMBED_NULL};
    PlatformProgram list_entries;
    if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &list_entries, .words = words,
                    .folder = EMBED_NULL, .output = QUERY_OUTPUT_PIPED))
    {
        mmgr_line_put(args->err_msg, command_line_message("host.flatpak-spawn-cannot-start"));
        return -1LL;
    }
    unsigned long long length = 0ULL;
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(query_process_piece_internal.process_read, QueryProcessPieceCtx, .process = &list_entries,
                       .piece = cell->names + length, .capacity_u64 = EMBED_SIZEOF(cell->names) - 1u - length);
        if (got == 0ULL)
        {
            break;
        }
        length += got;
    }
    cell->names[length] = '\0';
    if (EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &list_entries) != 0LL)
    {
        mmgr_line_put(args->err_msg, command_line_message("host.flatpak-spawn-host-did"));
        return -1LL;
    }
    char into[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_host_folder, HostCtx, .folder = into))
    {
        mmgr_line_put(args->err_msg, command_line_message("host.stand-ins-no-folder"));
        return -1LL;
    }
    const long long made = EMBED_CALL(cli_host_into.are_ins_write, CliHostIntoCfg, .into = into, .names = cell->names,
                                      .err_msg = args->err_msg);
    if (made >= 0LL)
    {
        char path_text[32768];
        VerbaLinea path = {path_text, EMBED_SIZEOF(path_text), 0ULL};
        mmgr_line_put(&path, into);
        if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PATH",
                       .value_out = cell->old, .capacity = EMBED_SIZEOF(cell->old)))
        {
            mmgr_line_ch(&path, ':');
            mmgr_line_put(&path, cell->old);
        }
        // impero starts nothing before this, and no thread of its own runs yet
        if (mmgr_line_finish(&path) != 0ULL)
        {
            EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "PATH", .value = path_text);
        }
    }
    return made;
}

// Inside a sandbox, a stand-in made for each program on the machine's PATH. Their folder goes first on orior's own
// PATH, which all that it starts take. How many it made, -1 with why given, or -2 outside a sandbox. It runs as impero
// starts, before it starts anything else
long long cli_host_prepare(const CliHostIntoCfg *args)
{
    CliHostPrepareCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_machine_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const long long done = cli_host_prepare_with(args, cell);
    g_platform_guard->buf_release(cell, g_machine_owner);
    return done;
}
