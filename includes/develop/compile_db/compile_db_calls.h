// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compile_db_calls.h: the part of compile_db.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef COMPILE_DB_CALLS_H
#define COMPILE_DB_CALLS_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

// Visual Studio's environment, as its vcvars64.bat sets it: each name and its value
typedef struct
{
    const char *name[1024];
    const char *value[1024];
    unsigned int count;
    char text[1u << 18u];
} VsEnvironment;

// Visual Studio's environment for a program that runs as cl does, read once, from the newest Visual Studio with its C++
// tools that vswhere finds. Returns EMBED_NULL off Windows or where vswhere finds none (windows_compile_db.c,
// posix_compile_db.c)
const VsEnvironment *compile_db_vs_environment(void);

#endif
