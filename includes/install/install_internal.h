// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// install_internal.h: what install.c shares with each system's install, windows_install.c and posix_install.c. The
// install's lines said and recorded, and its paths joined and compared, are in install.c. The platform files hold how a
// system names a program and finds its default folder. They also hold how it puts a name on its PATH, and removes the
// folder of a running program
#ifndef INSTALL_INTERNAL_H
#define INSTALL_INTERNAL_H
#include "install_calls.h"
#include "install.h"

typedef struct
{
    int (*default_found)(const InstallCfg *args);
    int (*runnable)(const InstallCtx *args);
    int (*place)(InstallCtx *args);
    void (*answers)(const InstallCtx *args);
    void (*home)(const InstallCtx *args);
    int (*removed_later)(const InstallCtx *args);
} InstallSystemNs;
EMBED_TABLE_LAYOUT(InstallSystemNs, default_found, runnable, place, answers, home, removed_later);
EMBED_TABLE_STORAGE InstallSystemNs install_system EMBED_UNUSED = {
    .default_found = install_default_found,
    .runnable = install_runnable,
    .place = install_place,
    .answers = install_answers,
    .home = install_home,
    .removed_later = install_removed_later,
};

#endif
