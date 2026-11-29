// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_mode.c: the near end of the remote mode. Its thread steps the ssh, the link and the programs on one owner.
// It joins the far host again where a connection ends (remote_mode.h)
#include "../command_line/serial.h"
#include "remote_mode.h"
#include "remote_programs.h"
#include "remote_tree.h"
#include "remote_symbols.h"
#include "remote_views.h"

// The mode: whether it runs, what it joins, its link, its ssh, the moment of its next join, and its thread
static struct
{
    int running;
    char host[256];
    char user[64];
    char command[512];
    unsigned long long rekey_bytes;
    CliRemoteLink link;
    CliRemoteSsh ssh;
    int joined;
    unsigned long long retry_ms;
    PlatformWorker worker;
    char key_path[CLI_PATH_MAX_LEN];
    char known_path[CLI_PATH_MAX_LEN];
} s_mode;

// A body of the link that came: the programs, the tree, the views and the symbols each take their own. A new session
// ends the programs before it, and the near end asks for the tree again
static void mode_recv(void *context, unsigned int channel, const unsigned char *bytes, unsigned long long size)
{
    (void)context;
    if (channel == CLI_REMOTE_PROGRAMS)
    {
        cli_remote_programs_taken(bytes, size);
    }
    else if (channel == CLI_REMOTE_TREE)
    {
        cli_remote_tree_taken(bytes, size);
    }
    else if (channel == CLI_REMOTE_VIEWS)
    {
        cli_remote_views_taken(bytes, size);
    }
    else if (channel == CLI_REMOTE_SYMBOLS)
    {
        cli_remote_symbols_taken(bytes, size);
    }
    else if (channel == CLI_REMOTE_FRESH)
    {
        cli_remote_programs_fresh();
        (void)cli_remote_tree_asked(&s_mode.link);
    }
}

// a new ssh to the far host begun and its channel given to the link: 1, or 0 where it could not begin
static int mode_joined(unsigned long long now_ms)
{
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_remote_ssh.begun, CliRemoteSshCfg, .ssh = &s_mode.ssh, .host = s_mode.host, .port = 22u,
                    .user = s_mode.user, .command = s_mode.command, .rekey_bytes = s_mode.rekey_bytes,
                    .key_path = s_mode.key_path, .known_hosts_path = s_mode.known_path, .now_ms = now_ms,
                    .err_msg = &err_msg))
    {
        return 0;
    }
    CliRemoteTransport transport;
    EMBED_CALL(cli_remote_ssh.transport, CliRemoteSshCfg, .ssh = &s_mode.ssh, .transport_out = &transport);
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &s_mode.link, .transport = &transport, .now_ms = now_ms);
    return 1;
}

// One turn of the thread, on the owner: a join where none holds the link, then a step of each part. 1 where it did
// work, and 0 where the mode ends
static int mode_turn(int *worked)
{
    const unsigned long long now_ms = cli_clock_milliseconds();
    const unsigned int ssh_state = s_mode.ssh.state;
    if (s_mode.joined && ((ssh_state == CLI_SSH_FAILED) || (ssh_state == CLI_SSH_ENDED) || !s_mode.link.attached))
    {
        EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_mode.ssh);
        EMBED_CALL(cli_remote.detached, CliRemoteCfg, .link = &s_mode.link, .now_ms = now_ms);
        s_mode.joined = 0;
        s_mode.retry_ms = now_ms + CLI_REMOTE_MODE_RETRY_MS;
    }
    if (!s_mode.joined && (now_ms >= s_mode.retry_ms))
    {
        s_mode.joined = mode_joined(now_ms);
        s_mode.retry_ms = now_ms + CLI_REMOTE_MODE_RETRY_MS;
    }
    *worked = 0;
    if (s_mode.joined)
    {
        *worked = EMBED_CALL(cli_remote_ssh.step, CliRemoteSshCfg, .ssh = &s_mode.ssh, .now_ms = now_ms);
    }
    *worked = EMBED_CALL(cli_remote.step, CliRemoteCfg, .link = &s_mode.link, .now_ms = now_ms) || *worked;
    *worked = cli_remote_programs_step() || *worked;
    return s_mode.running;
}

// one turn of the mode given to the owner: whether it did work, and whether the mode goes on
typedef struct
{
    int worked;
    int going;
} ModeTurn;

// the turn, on the thread of the owner
static void mode_turn_owned(void *context)
{
    // Explicit cast reads the context as the turn that the mode's thread gave
    ModeTurn *const turn = (ModeTurn *)context;
    turn->going = mode_turn(&turn->worked);
}

// the mode ends at the end of the turn under way, on the thread of the owner
static void mode_stopped_owned(void *context)
{
    (void)context;
    s_mode.running = 0;
}

// every part of the mode ended, on the thread of the owner, once the mode's thread ended
static void mode_parts_ended_owned(void *context)
{
    (void)context;
    cli_remote_programs_fresh();
    cli_remote_tree_ended();
    cli_remote_views_ended();
    cli_remote_symbols_ended();
}

// the thread of the mode: a turn on the owner, then a rest where no work waited, until the mode ends
static void mode_thread(void *context)
{
    (void)context;
    int going = 1;
    while (going)
    {
        ModeTurn turn = {0, 0};
        cli_serial_run(cli_remote_owner(), mode_turn_owned, &turn);
        going = turn.going;
        const int worked = turn.worked;
        if (!worked)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = CLI_REMOTE_MODE_REST_MS);
        }
    }
}

int cli_remote_mode_begun(const CliRemoteModeCfg *args)
{
    if (s_mode.running)
    {
        mmgr_line_put(args->err_msg, "the remote mode runs already");
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = &s_mode, .val = 0, .bytes = sizeof(s_mode)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_mode.host, .src = args->host, .cap = sizeof(s_mode.host)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_mode.user, .src = args->user, .cap = sizeof(s_mode.user)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_mode.command, .src = args->command, .cap = sizeof(s_mode.command)});
    s_mode.rekey_bytes = args->rekey_bytes;
    if (!EMBED_CALL(cli_remote_ssh.paths, CliRemoteSshCfg, .key_path_out = s_mode.key_path,
                    .known_hosts_path_out = s_mode.known_path))
    {
        mmgr_line_put(args->err_msg, "the system names no home of the reader for its ssh key");
        return 0;
    }
    char name[CLI_NAME_MAX_LEN];
    VerbaLinea named = {name, sizeof(name), 0ULL};
    mmgr_line_put(&named, s_mode.user);
    mmgr_line_ch(&named, '@');
    mmgr_line_put(&named, s_mode.host);
    (void)mmgr_line_finish(&named);
    if (!EMBED_CALL(cli_remote.begun, CliRemoteCfg, .link = &s_mode.link, .name = name, .far = 0, .recv = mode_recv,
                    .context = NULL, .err_msg = args->err_msg))
    {
        return 0;
    }
    char why[512];
    VerbaLinea first = {why, sizeof(why), 0ULL};
    // the first join reports why it failed, and the thread tries again after it
    if (!EMBED_CALL(cli_remote_ssh.begun, CliRemoteSshCfg, .ssh = &s_mode.ssh, .host = s_mode.host, .port = 22u,
                    .user = s_mode.user, .command = s_mode.command, .rekey_bytes = s_mode.rekey_bytes,
                    .key_path = s_mode.key_path, .known_hosts_path = s_mode.known_path,
                    .now_ms = cli_clock_milliseconds(), .err_msg = &first))
    {
        (void)mmgr_line_finish(&first);
        mmgr_line_put(args->err_msg, why);
        EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_mode.link);
        return 0;
    }
    CliRemoteTransport transport;
    EMBED_CALL(cli_remote_ssh.transport, CliRemoteSshCfg, .ssh = &s_mode.ssh, .transport_out = &transport);
    EMBED_CALL(cli_remote.attached, CliRemoteCfg, .link = &s_mode.link, .transport = &transport,
               .now_ms = cli_clock_milliseconds());
    s_mode.joined = 1;
    s_mode.running = 1;
    // the ask for the far tree waits in the link until the far host takes it
    (void)cli_remote_tree_asked(&s_mode.link);
    EMBED_CALL(cli_remote_programs_linked, CliRemoteProgramsCfg, .link = &s_mode.link);
    if (!platform_worker_started(&s_mode.worker, mode_thread, NULL))
    {
        s_mode.running = 0;
        EMBED_CALL(cli_remote_programs_linked, CliRemoteProgramsCfg, .link = NULL);
        EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_mode.ssh);
        EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_mode.link);
        mmgr_line_put(args->err_msg, "the thread of the remote mode did not start");
        return 0;
    }
    return 1;
}

void cli_remote_mode_ended(void)
{
    if (!s_mode.running)
    {
        return;
    }
    cli_serial_run(cli_remote_owner(), mode_stopped_owned, NULL);
    platform_worker_joined(&s_mode.worker);
    EMBED_CALL(cli_remote_programs_linked, CliRemoteProgramsCfg, .link = NULL);
    cli_serial_run(cli_remote_owner(), mode_parts_ended_owned, NULL);
    EMBED_CALL(cli_remote_ssh.ended, CliRemoteSshCfg, .ssh = &s_mode.ssh);
    EMBED_CALL(cli_remote.ended, CliRemoteCfg, .link = &s_mode.link);
}

unsigned int cli_remote_mode_state(void)
{
    return s_mode.running ? s_mode.link.state : CLI_REMOTE_NONE;
}

CliRemoteLink *cli_remote_mode_link(void)
{
    return s_mode.running ? &s_mode.link : NULL;
}
