// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_tunnel.c: a tunnel to a database's server through ssh. It is the system's ssh, or the one that ORIOR_SSH names,
// with the reader's config, keys and agent. It forwards a port of this machine's loopback, and the call waits until the
// port answers
#include "../../../../includes/develop/runner/runner.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"
#include "db_internal.h"

// What one call of cli_db_tunnel_open works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    Words words;
    char path[PATH_TEXT];
} CliDbTunnelOpenCell;

// cli_db_tunnel_open, working in `cell`
static int cli_db_tunnel_open_with(const CliDbHostCtx *args, CliDbTunnelOpenCell *cell)
{
    unsigned int port = args->port;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned int local = 0u;
    memor.set(&(MemoriaCfg){.dst = args->tunnel, .val = 0, .bytes = EMBED_SIZEOF(*args->tunnel)});
    if (!EMBED_CALL(err_msg_port_internal.port_free, ErrMsgPortCtx, .port_pointer = &local, .err_msg = &err_msg))
    {
        mmgr_line_finish(&err_msg);
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure, .message = why);
        return 0;
    }
    char forward[NAME_MAX_LEN * 2u];
    VerbaLinea forward_line = {forward, EMBED_SIZEOF(forward), 0ULL};
    mmgr_line_put(&forward_line, "127.0.0.1:");
    mmgr_line_decimal(&forward_line, local, 1u);
    mmgr_line_ch(&forward_line, ':');
    mmgr_line_put(&forward_line, args->host);
    mmgr_line_ch(&forward_line, ':');
    mmgr_line_decimal(&forward_line, port, 1u);
    mmgr_line_finish(&forward_line);
    const char *const words[11] = {"-N",
                                   "-L",
                                   forward,
                                   "-o",
                                   "ExitOnForwardFailure=yes",
                                   "-o",
                                   "BatchMode=yes",
                                   "-o",
                                   "ServerAliveInterval=15",
                                   "-o",
                                   "ServerAliveCountMax=3"};
    cell->words.count = 0u;
    cell->words.used = 0u;
    cell->words.full = 0;
    if (!EMBED_CALL(runner_variable.program_words, RunnerVariableCfg, .variable = "ORIOR_SSH", .words = &cell->words))
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = "ssh");
    }
    for (unsigned int at = 0u; at < 11u; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = words[at]);
    }
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
               .word_text = args->through);
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = cell->path,
               .size = EMBED_SIZEOF(cell->path));
    const PlatformSetting settings[1] = {{"PATH", cell->path}};
    const int started = EMBED_CALL(words_err_msg_internal.spawn, WordsErrMsgCtx, .spawned = &args->tunnel->child,
                                   .words = cell->words.word_text, .folder = EMBED_NULL, .settings = settings,
                                   .count = 1u, .detached = 1, .err_msg = &err_msg);
    if (!started)
    {
        char message[ERR_MSG_MAX_LEN + 64u];
        VerbaLinea line = {message, EMBED_SIZEOF(message), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "db-tunnel.ssh-failed",
                                               .out = &line,
                                               .names = (const char *const[]){"why"},
                                               .values = (const char *const[]){err_msg.out},
                                               .sizes = (const unsigned long long[]){err_msg.at},
                                               .count = 1u});
        mmgr_line_finish(&line);
        EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure, .message = message);
        return 0;
    }
    const unsigned long long until = clock_milliseconds() + CLI_DB_WAIT;
    for (;;)
    {
        long long code = 0LL;
        if (EMBED_CALL(spawned_internal.spawn_poll, SpawnedCtx, .spawned = &args->tunnel->child, .code = &code) != 0)
        {
            // what ssh printed to its errors as it ended, trimmed
            char errors[CLI_DB_FIELD];
            unsigned long long used = 0ULL;
            for (unsigned long long got = 1ULL; (got > 0ULL) && (used < EMBED_SIZEOF(errors));)
            {
                got = EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                                 .pipe_handle = args->tunnel->child.err, .piece = errors + used,
                                 .capacity = EMBED_SIZEOF(errors) - used);
                used += got;
            }
            while ((used > 0u) &&
                   (cellul.chr(&(CatenaFinitaCfg){
                        .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = errors[used - 1u]}) != EMBED_NULL))
            {
                used -= 1u;
            }
            EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &args->tunnel->child);
            memor.set(&(MemoriaCfg){.dst = args->failure, .val = 0, .bytes = EMBED_SIZEOF(*args->failure)});
            VerbaLinea message = {args->failure->message, EMBED_SIZEOF(args->failure->message), 0ULL};
            mmgr_line_put(&message, "ssh ");
            mmgr_line_put(&message, args->through);
            mmgr_line_put(&message, " ended: ");
            unsigned long long start = 0ULL;
            while ((start < used) &&
                   (cellul.chr(&(CatenaFinitaCfg){.src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = errors[start]}) !=
                    EMBED_NULL))
            {
                start += 1u;
            }
            EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = &message,
                       .text_bytes = (const unsigned char *)errors + start, .length = used - start);
            mmgr_line_finish(&message);
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->failure->hint,
                                                 .src = command_line_message("db-tunnel.key-hint"),
                                                 .cap = EMBED_SIZEOF(args->failure->hint)});
            return 0;
        }
        Socket probe;
        if (EMBED_CALL(err_msg_internal.socket_connected_within, ErrMsgCtx, .sock_out = &probe, .host = "127.0.0.1",
                       .port = local, .milliseconds = 200u, .err_msg = &err_msg))
        {
            EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &probe);
            args->tunnel->port = local;
            args->tunnel->open = 1;
            return 1;
        }
        err_msg.at = 0ULL;
        if (clock_milliseconds() > until)
        {
            EMBED_CALL(cols_internal.spawn_kill, ColsCtx, .spawned_read = &args->tunnel->child);
            (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &args->tunnel->child);
            EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &args->tunnel->child);
            char message[CLI_DB_FIELD];
            VerbaLinea line = {message, EMBED_SIZEOF(message), 0ULL};
            command_line_message_put(&(MessageCfg){.id = "db-tunnel.timed-out",
                                                   .out = &line,
                                                   .names = (const char *const[]){"host"},
                                                   .values = (const char *const[]){args->through},
                                                   .count = 1u,
                                                   .number_names = (const char *const[]){"seconds"},
                                                   .numbers = (const unsigned long long[]){CLI_DB_WAIT / 1000ULL},
                                                   .number_count = 1u});
            mmgr_line_finish(&line);
            EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = args->failure, .message = message);
            return 0;
        }
        // the pause is the system's wait on ssh, and its end ends the pause at once
        (void)platform_program_ended_within(&args->tunnel->child, 100000ULL);
    }
}

int cli_db_tunnel_open(const CliDbHostCtx *args)
{
    CliDbTunnelOpenCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_db_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_db_tunnel_open_with(args, cell);
    g_platform_guard->buf_release(cell, g_db_owner);
    return done;
}

int cli_db_tunnel_alive(const CliDbHostCtx *args)
{
    long long code = 0LL;
    return args->tunnel->open &&
           (EMBED_CALL(spawned_internal.spawn_poll, SpawnedCtx, .spawned = &args->tunnel->child, .code = &code) == 0);
}

void cli_db_tunnel_close(const CliDbHostCtx *args)
{
    if (args->tunnel->open)
    {
        EMBED_CALL(cols_internal.spawn_kill, ColsCtx, .spawned_read = &args->tunnel->child);
        (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &args->tunnel->child);
        EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &args->tunnel->child);
    }
    memor.set(&(MemoriaCfg){.dst = args->tunnel, .val = 0, .bytes = EMBED_SIZEOF(*args->tunnel)});
}
