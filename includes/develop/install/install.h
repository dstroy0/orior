// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// install.h: programs installed from the folder that they are in, and taken out again (install.c). The caller gives the
// programs. The install shows the license and takes the reader's answer. It copies the programs with the license texts
// into the install folder. It puts each name on the PATH where nothing else has it, writes the defaults, and keeps a
// record of what it made. The uninstall reads the record and removes exactly that, and with --files the reader's own
// folder too.
//
// The names reach the PATH as links in ~/.local/bin, or as shell aliases with --aliases. On Windows they are .cmd shims
// in the install folder's bin, which the install puts on the reader's Path. The install leaves to its program a name
// that already answers to another program on the PATH, and says so
#ifndef INSTALL_H
#define INSTALL_H
#include "../../base/system_calls/command_line_base.h"
#include "embed_dispatch_layout.h"
#include "install_calls.h"

// the setting the install writes the Linux host the window's checks run on under, which Preferences edits
#define INSTALL_CHECKS_HOST_KEY "checks.host"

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
