// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_service.h: the system's tessera daemon as a service of the system (tessera_service.c). A job runs only where
// the reader asks for it by name, `file tessera <job>`. No build and no test runs one:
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
// as `tessera-raised`, with the rights that the system prompts the reader for. The build runs first, with the
// reader's own rights. The file of each system runs the job: systemd on Linux, launchd on macOS, and the service
// manager on Windows (linux_tessera_service.c, macos_tessera_service.c, windows_tessera_service.c)
#ifndef TESSERA_SERVICE_H
#define TESSERA_SERVICE_H
#include "../../base/system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct TesseraServiceCfg TesseraServiceCfg;
typedef struct TesseraServiceRunCfg TesseraServiceRunCfg;
typedef struct TesseraServicePathCfg TesseraServicePathCfg;

// the jobs, as the reader names them
#define TESSERA_SERVICE_JOBS "install, start, stop, reinstall or clean"
// the folder of the daemon's sources, and of its service's files, in orior's tree. Then the folder that the daemon's
// build puts it in
#define TESSERA_SERVICE_SOURCES "includes/compute/tessera"
#define TESSERA_SERVICE_FILES "includes/compute/tessera/service"
#define TESSERA_SERVICE_BUILT "build/tessera_host"
// the name that the service manager of Windows knows the daemon by, which tessera.h names TESSERA_SERVICE_NAME
#define PLATFORM_TESSERA_SERVICE_NAME "tessera"

// A job: its word, and orior's tree, whose build holds the daemon and whose sources hold the service's files. `say`
// hears each line of its account, with `context`. `bash` puts the path of bash into `path`, sized PATH_MAX_LEN, for the
// job that builds the daemon. It gives 1, or 0 with why into its `err_msg`. The reason of a failure goes into
// `err_msg`
struct TesseraServiceCfg
{
    const char *job;
    const char *root;
    void (*say)(void *context, const char *text);
    void *context;
    int (*bash)(char *path, VerbaLinea *err_msg);
    VerbaLinea *err_msg;
};

// A program that a job runs, and waits for: its words, the program first and EMBED_NULL after the last. Where `out` is
// EMBED_NULL, the job's account hears each line that it prints. Else its output goes into `out`, sized for `capacity`,
// with a 0 after it
struct TesseraServiceRunCfg
{
    const TesseraServiceCfg *job;
    const char *const *words;
    char *out;
    unsigned long long capacity;
};

// a path of orior's tree: `part` under the job's root, into `path`, sized PATH_MAX_LEN
struct TesseraServicePathCfg
{
    const TesseraServiceCfg *job;
    const char *part;
    char *path;
};

// the job asked for by the reader: 1, or 0 with why
int tessera_service_asked(const TesseraServiceCfg *args);
// The job run with the rights of the system, by the file of the system: 1, or 0 with why (linux_tessera_service.c,
// macos_tessera_service.c, windows_tessera_service.c)
int tessera_service_raised(const TesseraServiceCfg *args);
// `tessera-raised <job> <tree> <account>`: the job run, with the rights that the call before raised it with. Its
// account and its failure go into the file `account`, which the reader's process prints. `count` is 4 or more. The
// code to exit with
int tessera_service_program(const char *const *words, unsigned int count);
// the program run, and waited for: its exit code, or -1 where it could not start
long long tessera_service_ran(const TesseraServiceRunCfg *args);
// the path made: 1, or 0 with why where it does not fit
int tessera_service_path(const TesseraServicePathCfg *args);
// `text` said on the job's account
void tessera_service_said(const TesseraServiceCfg *job, const char *text);

typedef struct
{
    int (*asked)(const TesseraServiceCfg *args);
    int (*raised)(const TesseraServiceCfg *args);
} TesseraServiceNs;
EMBED_TABLE_LAYOUT(TesseraServiceNs, asked, raised);
EMBED_TABLE_STORAGE TesseraServiceNs tessera_service EMBED_UNUSED = {
    .asked = tessera_service_asked,
    .raised = tessera_service_raised,
};

#endif
