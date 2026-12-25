// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugin_catalog_internal.h: what the catalog's sources share. That is the max bytes of a catalog or a package read.
// Also the report of a value that is not the wanted type (plugin_catalog.c, plugin_catalog_install.c)
#ifndef PLUGIN_CATALOG_INTERNAL_H
#define PLUGIN_CATALOG_INTERNAL_H
#include "../../../../includes/base/pool/pool.h"
#include "embed_dispatch_layout.h"
#include "plugin_catalog.h"

typedef struct CliPluginCatalogWhereCtx CliPluginCatalogWhereCtx;

// the max bytes a catalog or a package read takes
#define CLI_CATALOG_BYTES (32u << 20u)

// that a value is not the wanted type, reported after `where`, as serde reports it
void cli_plugin_catalog_invalid(const CliPluginCatalogWhereCtx *args);

struct CliPluginCatalogWhereCtx
{
    VerbaLinea *err_msg;
    const char *where;
    const Json *json;
    unsigned int node;
    const char *required;
};

typedef struct
{
    void (*invalid)(const CliPluginCatalogWhereCtx *args);
} CliPluginCatalogWhereNs;
EMBED_TABLE_LAYOUT(CliPluginCatalogWhereNs, invalid);
EMBED_TABLE_STORAGE CliPluginCatalogWhereNs cli_plugin_catalog_where_internal EMBED_UNUSED = {
    .invalid = cli_plugin_catalog_invalid,
};

#endif
