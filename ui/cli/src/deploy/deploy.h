// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deploy.h: deployments: a build's files sent to the places that a tree names, to several at once. The tree names them
// in deploy.json at its top folder. Each deployment has its name, the folder whose files go, and the patterns of the
// files that stay. Also the places, and how many releases each place keeps:
//
//   {"deployments": [{"name": "site", "from": "dist", "exclude": ["*.map"], "to": ["me@web1:/srv/site"], "retain": 5}]}
//
// A place is an address of a machine as impero reaches one. That is user@host:folder over ssh with the keys of the
// system's agent. Or docker:container:folder, wsl:distribution:folder, or a folder on this machine. Its files go as
// a tar stream, which keeps each file's bytes, line ends and all. The stream also keeps its mode, as git's index gives
// it where the tree is in git.
//
// On a machine, each deployment goes to a new folder under releases/. The code turns `current` to it only once every
// place has the new release. A place that fails leaves each place on the release that it had. Roll back turns each
// place's `current` to the release before it. A deployment `inPosition` sends its files into the folder itself, as a
// folder on Windows takes them.
//
// Before a file goes, the code compares the copy that the place has with the copy last sent there. The code shows a
// copy changed there since with its differences, to keep or to replace. It lists the place's files that the tree does
// not have, to keep or to delete (deploy_read.c, deploy_gather.c, deploy_walk.c, deploy_tar.c, deploy_there.c,
// deploy_existing.c, deploy_run.c, deploy_send.c, deploy_jobs.c)
#ifndef DEPLOY_H
#define DEPLOY_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliDeployRootCfg CliDeployRootCfg;
typedef struct CliDeployCfg CliDeployCfg;

// what a deployment does, as the job's `do` specifies
#define CLI_DEPLOY_PREVIEW 0
#define CLI_DEPLOY_SEND 1
#define CLI_DEPLOY_ROLL_BACK 2

// a line a deployment prints as it goes, `size` bytes of it
typedef void (*CliDeployPrintFn)(const EachLineSizeCfg *args);

// the act a job's `do` names: CLI_DEPLOY_PREVIEW, CLI_DEPLOY_SEND or CLI_DEPLOY_ROLL_BACK, or -1 where it names none
// (deploy_jobs.c)
int cli_deploy_act_get(const CliDeployCfg *args);

// the deployment `name` of the tree at `root` previewed, sent or rolled back as `act` specifies. Files changed at a
// place since the last send stay there unless `replace`. Files there that the tree no longer has stay unless `delete`.
// The code prints each step to `print` as it goes. 1, or 0 with why given (deploy_run.c)
int cli_deploy_run(const CliDeployRootCfg *args);

struct CliDeployRootCfg
{
    const char *root;
    const char *name;
    int act;
    int replace;
    int remove;
    CliDeployPrintFn print;
    void *context;
    VerbaLinea *err_msg;
};

struct CliDeployCfg
{
    const char *word_text;
};

typedef struct
{
    int (*act_get)(const CliDeployCfg *args);
} CliDeployNs;
EMBED_TABLE_LAYOUT(CliDeployNs, act_get);
EMBED_TABLE_STORAGE CliDeployNs cli_deploy_table EMBED_UNUSED = {
    .act_get = cli_deploy_act_get,
};

typedef struct
{
    int (*run)(const CliDeployRootCfg *args);
} CliDeployRootNs;
EMBED_TABLE_LAYOUT(CliDeployRootNs, run);
EMBED_TABLE_STORAGE CliDeployRootNs cli_deploy_root EMBED_UNUSED = {
    .run = cli_deploy_run,
};

#endif
