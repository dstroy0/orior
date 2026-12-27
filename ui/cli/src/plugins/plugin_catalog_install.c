// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugin_catalog_install.c: a plugin of a catalog installed. The call fetches its package, and checks its hash where
// the catalog gives one. It checks its plugin.json against the entry's id and version. It writes its files into a
// folder of its own beside the one they take the place of, then moves them into place
#include "../../../../includes/text/digest.h"
#include "plugin_catalog_internal.h"

#include "../../../../includes/text/text.h"

typedef struct
{
    const char *name;
    const char *from;
    const char *id;
    const char *version;
    const char *sha256;
    VerbaLinea *err_msg;
    const char *staged;
    unsigned int files;
} PluginCatalogInstallCtx;
