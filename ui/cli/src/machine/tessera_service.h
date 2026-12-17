// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_service.h: the system's tessera daemon as a service of the system (tessera_service.c). A job runs only where
// the reader asks for it by name, `imp file tessera <job>`. No build and no test runs one:
//
// - install: the daemon built in orior's tree and put in the system's folder of programs, then its service started
// - start: the service started
// - stop: the service stopped. The stop is graceful. The daemon admits no new job, and ends once the jobs that it
//   holds end. The call waits for that end
// - reinstall: the service stopped as stop stops it, the daemon built again and put in its place, then the service
//   started
// - clean: the service stopped as stop stops it, then its files, its user and the daemon's folder removed
//
// install, reinstall and clean act only once the daemon ends: each stops the service first and waits. The rights of
// the system are the reader's to give. Where this process does not hold them, the call runs orior's own program again
// as `imp tessera-raised`, with the rights that the system prompts the reader for. The build runs first, with the
// reader's own rights. The file of each system runs the job: systemd on Linux, launchd on macOS, and the service
// manager on Windows (linux_tessera_service.c, macos_tessera_service.c, windows_tessera_service.c)
#ifndef CLI_TESSERA_SERVICE_H
#define CLI_TESSERA_SERVICE_H
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliTesseraServiceCfg CliTesseraServiceCfg;
typedef struct CliTesseraServiceRunCfg CliTesseraServiceRunCfg;
typedef struct CliTesseraServicePathCfg CliTesseraServicePathCfg;

// the jobs, as the reader names them
#define CLI_TESSERA_SERVICE_JOBS "install, start, stop, reinstall or clean"
// the folder of the daemon's sources, and of its service's files, in orior's tree. Then the folder that the daemon's
// build puts it in
#define CLI_TESSERA_SERVICE_SOURCES "src/cu/engine/runtime/daemon"
#define CLI_TESSERA_SERVICE_FILES "src/cu/engine/runtime/daemon/service"
#define CLI_TESSERA_SERVICE_BUILT "build/tessera_host"
// the name that the service manager of Windows knows the daemon by, which tessera.h names TESSERA_SERVICE_NAME
#define CLI_TESSERA_SERVICE_NAME "tessera"

// A job: its word, and orior's tree, whose build holds the daemon and whose sources hold the service's files. `say`
// hears each line of its account, with `context`. The reason of a failure goes into `err_msg`
struct CliTesseraServiceCfg
{
    const char *job;
    const char *root;
    void (*say)(void *context, const char *text);
    void *context;
    VerbaLinea *err_msg;
};

// A program that a job runs, and waits for: its words, the program first and NULL after the last. Where `out` is NULL,
// the job's account hears each line that it prints. Else its output goes into `out`, sized for `capacity`, with a 0
// after it
struct CliTesseraServiceRunCfg
{
    const CliTesseraServiceCfg *job;
    const char *const *words;
    char *out;
    unsigned long long capacity;
};

// a path of orior's tree: `part` under the job's root, into `path`, sized CLI_PATH_MAX_LEN
struct CliTesseraServicePathCfg
{
    const CliTesseraServiceCfg *job;
    const char *part;
    char *path;
};

// the job asked for by the reader: 1, or 0 with why
int cli_tessera_service_asked(const CliTesseraServiceCfg *args);
// The job run with the rights of the system, by the file of the system: 1, or 0 with why (linux_tessera_service.c,
// macos_tessera_service.c, windows_tessera_service.c)
int cli_tessera_service_raised(const CliTesseraServiceCfg *args);
// `imp tessera-raised <job> <tree> <account>`: the job run, with the rights that the call before raised it with. Its
// account and its failure go into the file `account`, which the reader's process prints. `count` is 4 or more. The
// code to exit with
int cli_tessera_service_program(const char *const *words, unsigned int count);
// the program run, and waited for: its exit code, or -1 where it could not start
long long cli_tessera_service_ran(const CliTesseraServiceRunCfg *args);
// the path made: 1, or 0 with why where it does not fit
int cli_tessera_service_path(const CliTesseraServicePathCfg *args);
// `text` said on the job's account
void cli_tessera_service_said(const CliTesseraServiceCfg *job, const char *text);

typedef struct
{
    int (*asked)(const CliTesseraServiceCfg *args);
    int (*raised)(const CliTesseraServiceCfg *args);
} CliTesseraServiceNs;
EMBED_TABLE_LAYOUT(CliTesseraServiceNs, asked, raised);
EMBED_TABLE_STORAGE CliTesseraServiceNs cli_tessera_service EMBED_UNUSED = {
    .asked = cli_tessera_service_asked,
    .raised = cli_tessera_service_raised,
};

#endif
