// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_changed.c: the calls of servers_changed.h, with the steps that only they take
#include "servers_changed.h"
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

EMBED_INLINE int changed_word(const ServersChangedCtx *args);

// the toolchain whose server serves the language `file` opens as: its place among the round's, or
// CLI_SERVERS_CHANGED_NONE where none does
unsigned int servers_changed_tool_get(const ServersChangedCtx *args)
{
    char id[NAME_MAX_LEN];
    if (!EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = args->file, .id_out = id))
    {
        return CLI_SERVERS_CHANGED_NONE;
    }
    for (unsigned int at = 0u; at < args->batch->tools; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->batch->tool_language[at], .other = id, .cap = POOL_BYTES}))
        {
            return (args->batch->tool[at][0] != '\0') ? at : CLI_SERVERS_CHANGED_NONE;
        }
    }
    if (args->batch->tools == args->batch->tools_max)
    {
        return CLI_SERVERS_CHANGED_NONE;
    }
    const unsigned int at = args->batch->tools;
    memor.cpy(&(MemoriaCfg){.dst = args->batch->tool_language[at],
                            .src = id,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = POOL_BYTES}) + 1u});
    args->batch->tool[at][0] = '\0';
    if (EMBED_CALL(servers_language_internal.spec_for, ServersLanguageCtx, .language = id, .spec = &args->batch->spec))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->batch->tool[at],
            .src = args->batch->spec.tool,
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->batch->spec.tool, .cap = POOL_BYTES}) + 1u});
    }
    args->batch->tools += 1u;
    return (args->batch->tool[at][0] != '\0') ? at : CLI_SERVERS_CHANGED_NONE;
}

// the stem of the file `file`: its name without its last extension, into `from` and `size`: 1, or 0 where it has none
int servers_changed_stem(const ServersChangedCtx *args)
{
    const char **from = args->from;
    unsigned long long *size = args->size_pointer;
    const char *name = args->file;
    const unsigned long long name_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->file,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->file + name_end) : name;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
    if ((length == 0ULL) || (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "..", .cap = POOL_BYTES})))
    {
        return 0;
    }
    unsigned long long dot = length;
    for (unsigned long long at = 1ULL; at < length; at += 1ULL)
    {
        dot = (name[at] == '.') ? at : dot;
    }
    *from = name;
    *size = dot;
    return 1;
}

// whether `size` bytes of `stem` are in the line as a word, with no character, digit or `_` either side
EMBED_INLINE int changed_word(const ServersChangedCtx *args)
{
    unsigned long long length = args->length;
    unsigned long long size = args->size;
    unsigned long long from = 0ULL;
    unsigned long long at = 0ULL;
    while ((size > 0ULL) &&
           EMBED_CALL(text_size_at.find, TextSizeAtCfg, .text = args->line + from, .length_value = length - from,
                      .required = args->stem, .size = size, .at_pointer = &at))
    {
        const unsigned long long start = from + at;
        const unsigned long long end = start + size;
        unsigned long long reserved = 0ULL;
        const unsigned int before = (start > 0ULL)
                                        ? EMBED_CALL(text_text_length.character_before, TextLengthCfg,
                                                     .text = args->line, .end_value = start, .length = &reserved)
                                        : 0u;
        const unsigned int after = (end < length)
                                       ? EMBED_CALL(platform_text_at.character, TextAtCfg, .text = args->line,
                                                    .size = length, .at = end, .length = &reserved)
                                       : 0u;
        const int bounded_before =
            (start == 0ULL) || (!EMBED_CALL(text_table.alphanumeric, TextCfg, .character = before) && (before != '_'));
        const int bounded_after =
            (end == length) || (!EMBED_CALL(text_table.alphanumeric, TextCfg, .character = after) && (after != '_'));
        if (bounded_before && bounded_after)
        {
            return 1;
        }
        from = start + 1ULL;
    }
    return 0;
}

int servers_line_names(const ServersSizeLengthCtx *args)
{
    static const char *const s_starts[5] = {"#include", "import ", "from ", "use ", "mod "};
    int starts = 0;
    unsigned int one = 0u;
    while (!starts && (one < 5u))
    {
        starts = EMBED_CALL(text_size_prefix.starts, TextSizePrefixCfg, .text = args->line_text, .size = args->length,
                            .prefix = s_starts[one]);
        one += 1u;
    }
    return starts && EMBED_CALL(changed_word, ServersChangedCtx, .line = args->line_text, .length = args->length,
                                .stem = args->stem, .size = args->size);
}

// the file of the URI `uri`, gone, reported to have no diagnostics
void servers_changed_removed_emit(const ServersChangedCtx *args)
{
    const char *uri = args->uri;
    char path[PATH_MAX_LEN];
    // changed_removed_find puts a URI among the gone only once the same read of its path took it. Thus the read here
    // never refuses
    if ((args->sink->diagnostics == EMBED_NULL) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        !EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = uri,
                    .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .path_out = path))
    {
        return;
    }
    char displayed[PATH_MAX_LEN];
    VerbaLinea where = {displayed, EMBED_SIZEOF(displayed), 0ULL};
    EMBED_CALL(servers_path_err_msg_internal.tree_path, ServersPathErrMsgCtx, .tree = args->sink->tree, .path = path,
               .out = &where);
    if (mmgr_line_finish(&where) != 0ULL)
    {
        EMBED_CALL(args->sink->diagnostics, ServerDiagnosticsCfg, .context = args->sink->context, .path = displayed,
                   .item = EMBED_NULL, .count = 0u);
    }
}

// the round's cells given back, and the round cleared
void servers_changed_released(CliServersChanged *batch)
{
    g_platform_guard->buf_release(batch->tree_paths, g_servers_owner);
    g_platform_guard->buf_release(batch->tree, g_servers_owner);
    g_platform_guard->buf_release(batch->again, g_servers_owner);
    g_platform_guard->buf_release(batch->file_tool, g_servers_owner);
    g_platform_guard->buf_release(batch->tool, g_servers_owner);
    g_platform_guard->buf_release(batch->tool_language, g_servers_owner);
    memor.set(&(MemoriaCfg){.dst = batch, .val = 0, .bytes = EMBED_SIZEOF(*batch)});
}

// the tree's files under `root` listed and the round's parts taken for `count` files changed: 1, or 0 where the cells
// cannot meet them
int servers_changed_alloc(const ServersChangedCtx *args)
{
    const char *root = args->root;
    unsigned long long size = 0ULL;
    args->batch->tree_paths = EMBED_CALL(servers_root_size_internal.check_tree_files, ServersRootSizeCtx, .root = root,
                                         .size_pointer = &size);
    for (unsigned long long at = 0ULL; (args->batch->tree_paths != EMBED_NULL) && (at < size); at += 1ULL)
    {
        args->batch->trees += (args->batch->tree_paths[at] == '\0') ? 1u : 0u;
    }
    const unsigned long long positions = (unsigned long long)args->batch->trees + 1ULL;
    args->batch->tree = (args->batch->tree_paths != EMBED_NULL)
                            ? g_platform_guard->temporary_buf_alloc(positions * EMBED_SIZEOF(char *), g_servers_owner)
                            : EMBED_NULL;
    args->batch->again =
        (args->batch->tree != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc((positions + args->count) * EMBED_SIZEOF(char *), g_servers_owner)
            : EMBED_NULL;
    args->batch->file_tool =
        (args->batch->again != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc(
                  ((unsigned long long)args->count + 1ULL) * EMBED_SIZEOF(unsigned int), g_servers_owner)
            : EMBED_NULL;
    if (args->batch->file_tool == EMBED_NULL)
    {
        return 0;
    }
    // each changed file goes to one toolchain at most
    args->batch->tools_max = args->count;
    const unsigned long long names = ((unsigned long long)args->batch->tools_max + 1ULL) * NAME_MAX_LEN;
    args->batch->tool = g_platform_guard->temporary_buf_alloc(names, g_servers_owner);
    args->batch->tool_language =
        (args->batch->tool != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(names, g_servers_owner) : EMBED_NULL;
    unsigned long long at = 0ULL;
    for (unsigned int file = 0u; file < args->batch->trees; file += 1u)
    {
        args->batch->tree[file] = args->batch->tree_paths + at;
        at += cellul.len(&(CatenaFinitaCfg){.src = args->batch->tree_paths + at, .cap = POOL_BYTES}) + 1ULL;
    }
    return args->batch->tool_language != EMBED_NULL;
}
