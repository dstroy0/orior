// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// envs.h: the tree's environments: the places in the tree that hold a Python environment, at any depth. Each
// becomes the tree's own environment once the reader chooses it.
//
// A virtual environment is a folder that contains `pyvenv.cfg`. A Pipfile's folder is a Pipenv environment, and the
// call asks Pipenv where it stores it. A folder with `shell.nix`, `flake.nix` or `default.nix` is a Nix environment,
// and the call asks Nix for the PATH of its development shell. The folder's path in the tree names each, as the
// recorded name, and one that moves with the tree. The call reads the packages that a `setup.cfg`, a Pipfile or a
// `requirements.txt` beside it requires. A chosen environment reports which of them it did not install.
//
// The chosen environment is the toolchains' own while the reader keeps it. Its folders come first on the PATH of
// everything that impero starts, and its Python is the tree's Python (envs.c, envs_find.c, envs_resolve.c)
#ifndef ENVS_H
#define ENVS_H
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "embed_dispatch_layout.h"

typedef struct CliEnvsRootCfg CliEnvsRootCfg;
typedef struct CliEnvsCfg CliEnvsCfg;
typedef struct CliEnvsOutFolderCfg CliEnvsOutFolderCfg;

// the cells that the call finds the environments and reads their requirements through, counted, each given back before
// the call

// the environment at `place` in the tree at `root`, of `type`, made ready to use, into `environment`. For Pipenv, that
// is the virtual environment that Pipenv stores for the folder. For Nix, it is the folders that its development shell
// puts on the PATH. 1, or 0 with why given, as where `place` passes the room of a path
int cli_envs_resolve(const CliEnvsRootCfg *args);

struct CliEnvsRootCfg
{
    const char *root;
    const char *type;
    const char *place;
    TreeEnvironment *environment;
    VerbaLinea *err_msg;
};

struct CliEnvsCfg
{
    const char *root;
    VerbaLinea *out;
};

struct CliEnvsOutFolderCfg
{
    VerbaLinea *out;
    const char *folder;
};

typedef struct
{
    int (*resolve)(const CliEnvsRootCfg *args);
} CliEnvsRootNs;
EMBED_TABLE_LAYOUT(CliEnvsRootNs, resolve);
EMBED_TABLE_STORAGE CliEnvsRootNs cli_envs_root EMBED_UNUSED = {
    .resolve = cli_envs_resolve,
};

#endif
