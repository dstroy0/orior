// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// install.h: orior installed from the folder that its programs are in, and taken out again (install.c). The install
// shows the license and takes the reader's answer. It copies impero, tabvla and r2d with the license texts into the
// install folder. It puts `imp` and `tab` on the PATH where neither name is in use, writes the defaults, and keeps a
// record of what it made. The uninstall reads the record and removes exactly that, and with --files the reader's orior
// folder too.
//
// `imp` and `tab` reach the PATH as links in ~/.local/bin, or as shell aliases with --aliases. On Windows they are .cmd
// shims in the install folder's bin, which the install puts on the reader's Path. The install leaves to its program a
// name that already answers to another program on the PATH, and says so. The option --no-imp or --no-tab leaves a name
// out by choice
#ifndef INSTALL_H
#define INSTALL_H
#include "../command_line/command_line_base.h"
#include "embed_dispatch_layout.h"
#include "install_calls.h"

// the setting the install writes the Linux host the window's checks run on under, which Preferences edits
#define INSTALL_CHECKS_HOST_KEY "checks.host"

// the names of the two programs on the command line, impero's then tabvla's
extern const char *const g_install_names[INSTALL_PROGRAMS];
// the names of the programs that tab starts from its own folder: r2d, the skeleton editor
extern const char *const g_install_companions[INSTALL_COMPANIONS];

typedef struct
{
    int (*options)(const InstallCfg *args);
    int (*default_folder)(const InstallCfg *args);
    unsigned int (*collision)(const InstallCfg *args);
    int (*install)(const InstallCfg *args);
    int (*uninstall)(const InstallCfg *args);
} InstallNs;
EMBED_TABLE_LAYOUT(InstallNs, options, default_folder, collision, install, uninstall);
EMBED_TABLE_STORAGE InstallNs install_install EMBED_UNUSED = {
    .options = install_options,
    .default_folder = install_default_folder,
    .collision = install_collision,
    .install = install_install_run,
    .uninstall = uninstall_run,
};

#endif
