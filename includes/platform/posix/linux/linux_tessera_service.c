// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_tessera_service.c: the jobs of tessera's service on Linux, under systemd, run with root's rights
// (tessera_service.h). The daemon goes in /usr/local/bin, which the unit names. The units go in systemd's folder of
// the system's own units. The unit asks systemd to make the daemon's user and its folder, /var/lib/tessera
//
// A stop is systemctl's. The daemon hears SIGTERM, admits no new job and ends once the jobs that it holds end, and
// systemctl waits for that (TimeoutStopSec=infinity). The clean removes the daemon's folder through systemctl clean,
// which acts only on a unit that stopped
#include "../../../base/pool/pool.h"
#include "../../../base/system_calls/query_calls.h"
#include "../../../compute/tessera_service/tessera_service.h"
#include "../../../text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(__linux__)

// where the daemon goes, which the unit's ExecStart names, and systemd's folder of the system's own units
#define LINUX_TESSERA_DAEMON "/usr/local/bin/tessera_daemon"
#define LINUX_TESSERA_UNITS "/etc/systemd/system"
#define LINUX_TESSERA_SOCKET LINUX_TESSERA_UNITS "/tessera.socket"
#define LINUX_TESSERA_SERVICE LINUX_TESSERA_UNITS "/tessera.service"

// the words run: 1 where they ended 0, else 0 with why
static int linux_tessera_ran(const TesseraServiceCfg *args, const char *const *words)
{
    const long long code = EMBED_CALL(tessera_service_ran, TesseraServiceRunCfg, .job = args, .words = words);
    if (code != 0LL)
    {
        mmgr_line_put(args->err_msg, words[0]);
        mmgr_line_put(args->err_msg, " ended ");
        mmgr_line_decimal(args->err_msg, (code < 0LL) ? 0ULL : (unsigned long long)code, 0u);
        return 0;
    }
    return 1;
}

// whether the service's units are in place
static int linux_tessera_installed(void)
{
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = LINUX_TESSERA_SOCKET);
}

// The service stopped where its units are in place, and waited for. The socket stops first, and no connection then
// starts the daemon again. Then the daemon stops, once its jobs end. 1, or 0 with why
static int linux_tessera_stopped(const TesseraServiceCfg *args)
{
    if (!linux_tessera_installed())
    {
        return 1;
    }
    tessera_service_said(args, command_line_message("tessera-service.stopping"));
    const char *const words[5] = {"systemctl", "stop", "tessera.socket", "tessera.service", EMBED_NULL};
    return linux_tessera_ran(args, words);
}

// the daemon of the tree's build and the service's units put in place, root's, and the socket enabled and started
static int linux_tessera_placed(const TesseraServiceCfg *args)
{
    char daemon[PATH_MAX_LEN];
    char socket[PATH_MAX_LEN];
    char service[PATH_MAX_LEN];
    if (!EMBED_CALL(tessera_service_path, TesseraServicePathCfg, .job = args,
                    .part = TESSERA_SERVICE_BUILT "/tessera_daemon", .path = daemon) ||
        !EMBED_CALL(tessera_service_path, TesseraServicePathCfg, .job = args,
                    .part = TESSERA_SERVICE_FILES "/tessera.socket", .path = socket) ||
        !EMBED_CALL(tessera_service_path, TesseraServicePathCfg, .job = args,
                    .part = TESSERA_SERVICE_FILES "/tessera.service", .path = service))
    {
        return 0;
    }
    if (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = daemon))
    {
        const char *const named_path = daemon;
        command_line_message_put(&(MessageCfg){.id = "tessera-service.no-daemon-root",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = &named_path,
                                               .count = 1u});
        return 0;
    }
    const char *const program[10] = {"install", "-m", "0755", "-o", "root", "-g", "root", daemon, LINUX_TESSERA_DAEMON,
                                     EMBED_NULL};
    const char *const units[12] = {"install",           "-m",   "0644",  "-o",      "root", "-g", "root", "-t",
                                   LINUX_TESSERA_UNITS, socket, service, EMBED_NULL};
    const char *const reloaded[3] = {"systemctl", "daemon-reload", EMBED_NULL};
    const char *const enabled[5] = {"systemctl", "enable", "--now", "tessera.socket", EMBED_NULL};
    return linux_tessera_ran(args, program) && linux_tessera_ran(args, units) && linux_tessera_ran(args, reloaded) &&
           linux_tessera_ran(args, enabled);
}

// The service and everything of it removed, once it stops: the socket disabled, the daemon's folder cleaned
// away, then the units and the daemon. 1, or 0 with why
static int linux_tessera_cleaned(const TesseraServiceCfg *args)
{
    if (!linux_tessera_stopped(args))
    {
        return 0;
    }
    if (linux_tessera_installed())
    {
        const char *const disabled[4] = {"systemctl", "disable", "tessera.socket", EMBED_NULL};
        const char *const cleaned[5] = {"systemctl", "clean", "--what=state", "tessera.service", EMBED_NULL};
        if (!linux_tessera_ran(args, disabled) || !linux_tessera_ran(args, cleaned))
        {
            return 0;
        }
    }
    const char *const removed[3] = {LINUX_TESSERA_SOCKET, LINUX_TESSERA_SERVICE, LINUX_TESSERA_DAEMON};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = removed[at]))
        {
            EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = removed[at]);
            char said[PATH_MAX_LEN];
            VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
            mmgr_line_put(&line, "  removed ");
            mmgr_line_put(&line, removed[at]);
            if (mmgr_line_finish(&line) != 0ULL)
            {
                tessera_service_said(args, said);
            }
        }
    }
    const char *const reloaded[3] = {"systemctl", "daemon-reload", EMBED_NULL};
    return linux_tessera_ran(args, reloaded);
}

int tessera_service_raised(const TesseraServiceCfg *args)
{
    const int installed = linux_tessera_installed();
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "install", .cap = POOL_BYTES}))
    {
        if (installed)
        {
            mmgr_line_put(args->err_msg, command_line_message("tessera-service.already-installed"));
            return 0;
        }
        return linux_tessera_placed(args);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "reinstall", .cap = POOL_BYTES}))
    {
        return linux_tessera_stopped(args) && linux_tessera_placed(args);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "clean", .cap = POOL_BYTES}))
    {
        return linux_tessera_cleaned(args);
    }
    if (!installed)
    {
        mmgr_line_put(args->err_msg, command_line_message("tessera-service.not-installed"));
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "start", .cap = POOL_BYTES}))
    {
        const char *const started[4] = {"systemctl", "start", "tessera.socket", EMBED_NULL};
        return linux_tessera_ran(args, started);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "stop", .cap = POOL_BYTES}))
    {
        return linux_tessera_stopped(args);
    }
    const char *const jobs = TESSERA_SERVICE_JOBS;
    command_line_message_put(&(MessageCfg){.id = "tessera-service.jobs",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"jobs"},
                                           .values = &jobs,
                                           .count = 1u});
    return 0;
}
#endif
