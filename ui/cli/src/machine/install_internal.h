// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// install_internal.h: what install.c shares with each system's install, windows_install.c and posix_install.c. The
// install's lines said and recorded, and its paths joined and compared, are in install.c. The platform files hold how a
// system names a program and finds its default folder. They also hold how it puts a name on its PATH, and removes the
// folder of a running program
#ifndef CLI_INSTALL_INTERNAL_H
#define CLI_INSTALL_INTERNAL_H
#include "../../../../includes/install/install_calls.h"
#include "install.h"

typedef struct
{
    int (*default_found)(const CliInstallCfg *args);
    int (*runnable)(const InstallCtx *args);
    int (*place)(InstallCtx *args);
    void (*answers)(const InstallCtx *args);
    void (*home)(const InstallCtx *args);
    int (*removed_later)(const InstallCtx *args);
} CliInstallSystemNs;
EMBED_TABLE_LAYOUT(CliInstallSystemNs, default_found, runnable, place, answers, home, removed_later);
EMBED_TABLE_STORAGE CliInstallSystemNs cli_install_system EMBED_UNUSED = {
    .default_found = cli_install_default_found,
    .runnable = cli_install_runnable,
    .place = cli_install_place,
    .answers = cli_install_answers,
    .home = cli_install_home,
    .removed_later = cli_install_removed_later,
};

#endif
