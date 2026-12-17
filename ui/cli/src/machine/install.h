// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// install.h: orior installed from the folder that its programs are in, and taken out again (install.c). The install
// shows the license and takes the reader's answer. It copies impero and tabvla with the license texts into the install
// folder. It puts `imp` and `tab` on the PATH where neither name is in use, writes the defaults, and keeps a record of
// what it made. The uninstall reads the record and removes exactly that, and with --files the reader's orior folder
// too.
//
// `imp` and `tab` reach the PATH as links in ~/.local/bin, or as shell aliases with --aliases. On Windows they are .cmd
// shims in the install folder's bin, which the install puts on the reader's Path. The install leaves to its program a
// name that already answers to another program on the PATH, and says so. The option --no-imp or --no-tab leaves a name
// out by choice
#ifndef CLI_INSTALL_H
#define CLI_INSTALL_H
#include "../../../../includes/install/install_calls.h"
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

// the setting the install writes the Linux host the window's checks run on under, which Preferences edits
#define CLI_INSTALL_CHECKS_HOST_KEY "checks.host"

// the names of the two programs on the command line, impero's then tabvla's
extern const char *const g_cli_install_names[CLI_INSTALL_PROGRAMS];

typedef struct
{
    int (*options)(const CliInstallCfg *args);
    int (*default_folder)(const CliInstallCfg *args);
    unsigned int (*collision)(const CliInstallCfg *args);
    int (*install)(const CliInstallCfg *args);
    int (*uninstall)(const CliInstallCfg *args);
} CliInstallNs;
EMBED_TABLE_LAYOUT(CliInstallNs, options, default_folder, collision, install, uninstall);
EMBED_TABLE_STORAGE CliInstallNs cli_install EMBED_UNUSED = {
    .options = cli_install_options,
    .default_folder = cli_install_default_folder,
    .collision = cli_install_collision,
    .install = cli_install_run,
    .uninstall = cli_uninstall_run,
};

#endif
