// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pages_shadow.c: the paths beside a paged text's file
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/text/text.h"
#include "pages_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

void cli_page_adjacent(const CliPagesPathCtx *args)
{
    char parent[CLI_PATH_MAX_LEN];
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    VerbaLinea line = {args->adjacent, CLI_PATH_MAX_LEN, 0ULL};
    if (EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = args->path, .out = parent))
    {
        mmgr_line_put(&line, parent);
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_ch(&line, '.');
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, args->ending);
    mmgr_line_finish(&line);
}
