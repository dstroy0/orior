// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_tessera_service.c: the jobs of tessera's service on Windows, under the service manager, run with an
// administrator's rights (tessera_service.h). The daemon goes in its own folder of the system's programs,
// %ProgramFiles%\tessera. It runs as LocalService from the start of the system, with no idle end. Its own folder is
// %ProgramData%\tessera, open to the system, the administrators and LocalService alone
//
// A stop is the service manager's. The daemon admits no new job, and ends once the jobs that it holds end. On each beat
// it tells the manager that it still stops. The call waits until the manager reports the service stopped
#include "../../base/pool/pool.h"
#include "../../base/system_calls/query_calls.h"
#include "../../compute/tessera_service/tessera_service.h"
#include "../../text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(_WIN32)
#include <windows.h>
// sddl.h reads the types of windows.h, which come first. The service manager and the security of a folder are
// advapi32's
#include <sddl.h>
#pragma comment(lib, "advapi32.lib")

#include "platform_windows.h"

// the service's name and the name that the manager shows, and the account that it runs as
#define WINDOWS_TESSERA_SHOWN command_line_message("tessera-service.display-name")
#define WINDOWS_TESSERA_ACCOUNT "NT AUTHORITY\\LocalService"
// The security of the daemon's folder and all in it: the system and the administrators have every right, and
// LocalService reads, writes and deletes. No right comes down from the folder above it
#define WINDOWS_TESSERA_STATE_SECURITY "D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;0x001301bf;;;LS)"
// how long a wait for the service manager sleeps between looks, and how many looks between the lines that say it waits
#define WINDOWS_TESSERA_LOOK_MS 1000u
#define WINDOWS_TESSERA_LOOKS_SAID 10u

// The paths and the texts that the folders, the copy and the service manager take, as UTF-16 (platform_windows.h). The
// paths and the messages are UTF-8, and a message can be of any language
typedef struct
{
    wchar_t programs[PLATFORM_WIDE_PATH];
    wchar_t state[PLATFORM_WIDE_PATH];
    wchar_t built[PLATFORM_WIDE_PATH];
    wchar_t daemon[PLATFORM_WIDE_PATH];
    wchar_t name[PLATFORM_WIDE_PATH];
    wchar_t shown[PLATFORM_WIDE_PATH];
    wchar_t command[PLATFORM_WIDE_PATH];
    wchar_t account[PLATFORM_WIDE_PATH];
    wchar_t described[PLATFORM_WIDE_PATH];
} WindowsTesseraWide;

// the folders and the program of the service: under %ProgramFiles% and %ProgramData%
typedef struct
{
    char programs[PATH_MAX_LEN];
    char daemon[PATH_MAX_LEN];
    char state[PATH_MAX_LEN];
} WindowsTesseraPlaces;

// why a call of the system failed: the message `id` of the catalog, with the system's code
static void windows_tessera_failed(const TesseraServiceCfg *args, const char *id)
{
    const unsigned long long error = GetLastError();
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = args->err_msg,
                                           .number_names = (const char *const[]){"code"},
                                           .numbers = &error,
                                           .number_count = 1u});
}

// `name` of the environment with `part` after it into `path`: 1, or 0 with why
static int windows_tessera_place(const TesseraServiceCfg *args, const char *name, const char *part, char *path)
{
    char value[PATH_MAX_LEN];
    VerbaLinea line = {path, PATH_MAX_LEN, 0ULL};
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = name, .value_out = value,
                    .capacity = EMBED_SIZEOF(value)))
    {
        command_line_message_put(&(MessageCfg){.id = "tessera-service.variable-not-set",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = &name,
                                               .count = 1u});
        return 0;
    }
    mmgr_line_put(&line, value);
    mmgr_line_put(&line, part);
    return mmgr_line_finish(&line) != 0ULL;
}

static int windows_tessera_places(const TesseraServiceCfg *args, WindowsTesseraPlaces *places)
{
    return windows_tessera_place(args, "ProgramFiles", "\\tessera", places->programs) &&
           windows_tessera_place(args, "ProgramFiles", "\\tessera\\tessera_daemon.exe", places->daemon) &&
           windows_tessera_place(args, "ProgramData", "\\tessera", places->state);
}

// the service opened with `access`, or EMBED_NULL where the system has none of that name
static SC_HANDLE windows_tessera_opened(SC_HANDLE manager, DWORD access)
{
    return OpenServiceA(manager, PLATFORM_TESSERA_SERVICE_NAME, access);
}

// the state that the manager reports for `service`, or 0 where it reports none
static DWORD windows_tessera_state(SC_HANDLE service)
{
    SERVICE_STATUS status;
    return QueryServiceStatus(service, &status) ? status.dwCurrentState : 0u;
}

// The service stopped where it runs, and waited for. The daemon ends once the jobs that it holds end. 1, or 0 with why
static int windows_tessera_stopped(const TesseraServiceCfg *args, SC_HANDLE manager)
{
    const SC_HANDLE service = windows_tessera_opened(manager, SERVICE_STOP | SERVICE_QUERY_STATUS);
    if (service == EMBED_NULL)
    {
        return 1;
    }
    DWORD state = windows_tessera_state(service);
    if ((state != SERVICE_STOPPED) && (state != 0u))
    {
        tessera_service_said(args, command_line_message("tessera-service.stopping"));
        SERVICE_STATUS status;
        if ((state != SERVICE_STOP_PENDING) && !ControlService(service, SERVICE_CONTROL_STOP, &status))
        {
            windows_tessera_failed(args, "tessera-service.stop-failed");
            CloseServiceHandle(service);
            return 0;
        }
        for (unsigned int looks = 1u; (state = windows_tessera_state(service)) != SERVICE_STOPPED; looks += 1u)
        {
            if ((looks % WINDOWS_TESSERA_LOOKS_SAID) == 0u)
            {
                tessera_service_said(args, command_line_message("tessera-service.still-waiting"));
            }
            if (state == 0u)
            {
                windows_tessera_failed(args, "tessera-service.status-failed");
                CloseServiceHandle(service);
                return 0;
            }
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx,
                       .milliseconds = WINDOWS_TESSERA_LOOK_MS);
        }
    }
    CloseServiceHandle(service);
    return 1;
}

// the service started, where it does not run already
static int windows_tessera_started(const TesseraServiceCfg *args, SC_HANDLE service)
{
    if (!StartServiceA(service, 0u, EMBED_NULL) && (GetLastError() != ERROR_SERVICE_ALREADY_RUNNING))
    {
        windows_tessera_failed(args, "tessera-service.start-failed");
        return 0;
    }
    tessera_service_said(args, command_line_message("tessera-service.started"));
    return 1;
}

// The daemon of the tree's build put in its folder, and its own folder made. Then the service made or changed to run it
// as LocalService, and started. `made` is 1 where the service is new
static int windows_tessera_placed(const TesseraServiceCfg *args, SC_HANDLE manager, int made)
{
    WindowsTesseraPlaces places;
    char built[PATH_MAX_LEN];
    if (!windows_tessera_places(args, &places) ||
        !EMBED_CALL(tessera_service_path, TesseraServicePathCfg, .job = args,
                    .part = TESSERA_SERVICE_BUILT "/tessera_daemon.exe", .path = built))
    {
        return 0;
    }
    if (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = built))
    {
        const char *const path = built;
        command_line_message_put(&(MessageCfg){.id = "tessera-service.no-daemon",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = &path,
                                               .count = 1u});
        return 0;
    }
    WindowsTesseraWide wide;
    if (!platform_wide(places.programs, wide.programs, PLATFORM_WIDE_PATH) ||
        !platform_wide(places.state, wide.state, PLATFORM_WIDE_PATH) ||
        !platform_wide(built, wide.built, PLATFORM_WIDE_PATH) ||
        !platform_wide(places.daemon, wide.daemon, PLATFORM_WIDE_PATH))
    {
        windows_tessera_failed(args, "tessera-service.folder-failed");
        return 0;
    }
    SECURITY_ATTRIBUTES security = {EMBED_SIZEOF(SECURITY_ATTRIBUTES), EMBED_NULL, FALSE};
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorA(WINDOWS_TESSERA_STATE_SECURITY, SDDL_REVISION_1,
                                                              &security.lpSecurityDescriptor, EMBED_NULL))
    {
        windows_tessera_failed(args, "tessera-service.folder-security-failed");
        return 0;
    }
    const int folders = (CreateDirectoryW(wide.programs, EMBED_NULL) || (GetLastError() == ERROR_ALREADY_EXISTS)) &&
                        (CreateDirectoryW(wide.state, &security) || (GetLastError() == ERROR_ALREADY_EXISTS));
    LocalFree(security.lpSecurityDescriptor);
    if (!folders)
    {
        windows_tessera_failed(args, "tessera-service.folder-failed");
        return 0;
    }
    if (!CopyFileW(wide.built, wide.daemon, FALSE))
    {
        windows_tessera_failed(args, "tessera-service.copy-failed");
        return 0;
    }
    tessera_service_said(args, places.daemon);
    char command[(3u * PATH_MAX_LEN) + 64u];
    VerbaLinea line = {command, EMBED_SIZEOF(command), 0ULL};
    mmgr_line_ch(&line, '"');
    mmgr_line_put(&line, places.daemon);
    mmgr_line_put(&line, "\" --service --idle never --state \"");
    mmgr_line_put(&line, places.state);
    mmgr_line_ch(&line, '"');
    if ((mmgr_line_finish(&line) == 0ULL) || !platform_wide(command, wide.command, PLATFORM_WIDE_PATH))
    {
        mmgr_line_put(args->err_msg, command_line_message("tessera-service.command-too-long"));
        return 0;
    }
    if (!platform_wide(PLATFORM_TESSERA_SERVICE_NAME, wide.name, PLATFORM_WIDE_PATH) ||
        !platform_wide(WINDOWS_TESSERA_SHOWN, wide.shown, PLATFORM_WIDE_PATH) ||
        !platform_wide(WINDOWS_TESSERA_ACCOUNT, wide.account, PLATFORM_WIDE_PATH) ||
        !platform_wide(command_line_message("tessera-service.description"), wide.described, PLATFORM_WIDE_PATH))
    {
        windows_tessera_failed(args, made ? "tessera-service.create-failed" : "tessera-service.configure-failed");
        return 0;
    }
    const SC_HANDLE service =
        made ? CreateServiceW(manager, wide.name, wide.shown, SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS,
                              SERVICE_AUTO_START, SERVICE_ERROR_NORMAL, wide.command, EMBED_NULL, EMBED_NULL,
                              EMBED_NULL, wide.account, EMBED_NULL)
             : windows_tessera_opened(manager, SERVICE_ALL_ACCESS);
    if (service == EMBED_NULL)
    {
        windows_tessera_failed(args, made ? "tessera-service.create-failed" : "tessera-service.open-failed");
        return 0;
    }
    SERVICE_DESCRIPTIONW described = {wide.described};
    const int changed =
        (made || ChangeServiceConfigW(service, SERVICE_NO_CHANGE, SERVICE_AUTO_START, SERVICE_NO_CHANGE, wide.command,
                                      EMBED_NULL, EMBED_NULL, EMBED_NULL, wide.account, EMBED_NULL, wide.shown)) &&
        ChangeServiceConfig2W(service, SERVICE_CONFIG_DESCRIPTION, &described);
    if (!changed)
    {
        windows_tessera_failed(args, "tessera-service.configure-failed");
    }
    const int started = changed && windows_tessera_started(args, service);
    CloseServiceHandle(service);
    return started;
}

// The service and everything of it removed, once it stops: the service, the daemon's folder and its own folder. 1, or 0
// with why
static int windows_tessera_cleaned(const TesseraServiceCfg *args, SC_HANDLE manager)
{
    WindowsTesseraPlaces places;
    if (!windows_tessera_places(args, &places) || !windows_tessera_stopped(args, manager))
    {
        return 0;
    }
    const SC_HANDLE service = windows_tessera_opened(manager, DELETE);
    if (service != EMBED_NULL)
    {
        const int deleted = DeleteService(service);
        CloseServiceHandle(service);
        if (!deleted)
        {
            windows_tessera_failed(args, "tessera-service.remove-failed");
            return 0;
        }
        char removed[PATH_MAX_LEN];
        VerbaLinea removed_line = {removed, EMBED_SIZEOF(removed), 0ULL};
        const char *const name = PLATFORM_TESSERA_SERVICE_NAME;
        command_line_message_put(&(MessageCfg){.id = "tessera-service.removed",
                                               .out = &removed_line,
                                               .names = (const char *const[]){"name"},
                                               .values = &name,
                                               .count = 1u});
        tessera_service_said(args, (mmgr_line_finish(&removed_line) != 0ULL) ? removed : name);
    }
    const char *const folders[2] = {places.programs, places.state};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = folders[at]))
        {
            EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = folders[at]);
            tessera_service_said(args, folders[at]);
        }
    }
    return 1;
}

int tessera_service_raised(const TesseraServiceCfg *args)
{
    const SC_HANDLE manager = OpenSCManagerA(EMBED_NULL, EMBED_NULL, SC_MANAGER_ALL_ACCESS);
    if (manager == EMBED_NULL)
    {
        windows_tessera_failed(args, "tessera-service.manager-failed");
        return 0;
    }
    const SC_HANDLE present = windows_tessera_opened(manager, SERVICE_QUERY_STATUS | SERVICE_START);
    int done = 0;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "install", .cap = POOL_BYTES}))
    {
        if (present != EMBED_NULL)
        {
            mmgr_line_put(args->err_msg, command_line_message("tessera-service.already-installed"));
        }
        done = (present == EMBED_NULL) && windows_tessera_placed(args, manager, 1);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "reinstall", .cap = POOL_BYTES}))
    {
        done = windows_tessera_stopped(args, manager) && windows_tessera_placed(args, manager, present == EMBED_NULL);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "clean", .cap = POOL_BYTES}))
    {
        done = windows_tessera_cleaned(args, manager);
    }
    else if (present == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("tessera-service.not-installed"));
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "start", .cap = POOL_BYTES}))
    {
        done = windows_tessera_started(args, present);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "stop", .cap = POOL_BYTES}))
    {
        done = windows_tessera_stopped(args, manager);
    }
    else
    {
        const char *const jobs = TESSERA_SERVICE_JOBS;
        command_line_message_put(&(MessageCfg){.id = "tessera-service.jobs",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"jobs"},
                                               .values = &jobs,
                                               .count = 1u});
    }
    if (present != EMBED_NULL)
    {
        CloseServiceHandle(present);
    }
    CloseServiceHandle(manager);
    return done;
}
#endif
