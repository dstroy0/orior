// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_owners.c: the calls of servers_owners.h, with the steps that only they take
#include "servers_owners.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/container/container.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/overseer.h"
#include "../../../../includes/program/machine/settings.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/keyed.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../builds/builds.h"
#include "../builds/compile_db.h"
#include "../code/python_paths.h"
#include "../code/schema.h"
#include "../machine/trust.h"
#include "../toolchains/checkers.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "embed_types.h"
#include "servers_changed.h"
#include "servers_checkers.h"
#include "servers_launch.h"
#include "servers_messages.h"
#include "servers_paths.h"
#include "servers_plugin_list.h"

unsigned int servers_tools_for(const ServersCapacityCfg *args)
{
    ServerSpec spec_read;
    unsigned int found = 0u;
    for (unsigned int at = 0u; (at < args->count) && (found < args->capacity); at += 1u)
    {
        if (EMBED_CALL(servers_language_internal.spec_for, ServersLanguageCtx, .language = args->languages[at],
                       .spec = &spec_read))
        {
            VerbaLinea tool = {args->tools[found], NAME_MAX_LEN, 0ULL};
            mmgr_line_put(&tool, spec_read.tool);
            (void)mmgr_line_finish(&tool);
            found += 1u;
        }
    }
    return found;
}

Lsp *servers_owner_answering(const ServersPathLspCtx *args)
{
    if (servers_path_lsp_internal.slice(args))
    {
        return EMBED_NULL;
    }
    Lsp *const server = servers_path_lsp_internal.owner_get(args);
    if ((server != EMBED_NULL) && EMBED_CALL(servers_internal.slicing, ServersCtx, .server_read = server))
    {
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
        return EMBED_NULL;
    }
    return server;
}

int servers_own_reads(const ServersPathSizeRootSinkCtx *args)
{
    const char *path = args->path;
    return (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = path) != 0u) ||
           EMBED_CALL(cli_schema.reads, CliSchemaCfg, .path = path);
}

// the diagnostics orior's own reading of the file at `path` finds, written as an array
void servers_own_check(const ServersOwnCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    VerbaLinea *out = args->out;
    if (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = path) != 0u)
    {
        EMBED_CALL(cli_builds_path.build_check, CliBuildsPathCfg, .root = root, .path = path, .text = text,
                   .size = size, .out = out);
        return;
    }
    EMBED_CALL(cli_schema.check, CliSchemaCfg, .root = root, .path = path, .text = text, .size = size, .out = out);
}

// a name a build tool gives a file put on its own line
void servers_own_name_append(const EachNameSizeCfg *args)
{
    VerbaLinea *const names = args->context;
    mmgr_line_put_n(names, args->name, args->size);
    mmgr_line_ch(names, '\n');
}
