// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_changed.c: a batch of changes made on the disk while the tree's check is on. Each server gets a note of them.
// A server that checks a file at a time gets again each file that the editor has open. It then reads that file against
// a header or a module that changed under it.
//
// A gone file loses its diagnostics, and the checkers read each changed file again. The check then checks the changed
// files again. With them go the files of the tree whose includes or imports name one of them as a word. Each such file
// is of the same toolchain.
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/servers/servers_internal.h"

// the toolchain of a file no server of the round serves
#define CLI_SERVERS_CHANGED_NONE 0xffffffffu

// The round, a record of the call that makes it, with each part in a cell of its size given back as the round ends. The
// parts are the tree's files one after another, each with a 0 at its end, and a place for each. Also the files to check
// again, and each changed file's toolchain. Last, the toolchains of the round, the language each serves, and how many
// there are and may be. Last, the spec that a look for a toolchain reads into
typedef struct
{
    char *tree_paths;
    const char **tree;
    unsigned int trees;
    const char **again;
    unsigned int agains;
    unsigned int *file_tool;
    char (*tool)[CLI_NAME_MAX_LEN];
    char (*tool_language)[CLI_NAME_MAX_LEN];
    unsigned int tools;
    unsigned int tools_max;
    CliServerSpec spec;
} CliServersChanged;

// What the servers receive of a round: the line that holds it, and whether a change is on it yet. Also the line that
// holds the URIs of the gone files, each with a 0 at its end
typedef struct
{
    VerbaLinea *events;
    int written;
    VerbaLinea *deleted;
} CliServersEvents;

typedef struct
{
    const char *file;
    const char **from;
    unsigned long long *size_pointer;
    const char *line;
    unsigned long long length;
    const char *stem;
    unsigned long long size;
    const char *text;
    unsigned int tool;
    const char *const *files;
    unsigned int count;
    const char *path;
    const char *events;
    const char *uri;
    const CliServersSink *sink;
    const char *root;
    CliServersChanged *batch;
} ServersChangedCtx;
// the toolchain whose server serves the language `file` opens as: its place among the round's, or
// CLI_SERVERS_CHANGED_NONE where none does
EMBED_INLINE unsigned int changed_tool_get(const ServersChangedCtx *args)
{
    char id[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = args->file,
                    .id_out = id))
    {
        return CLI_SERVERS_CHANGED_NONE;
    }
    for (unsigned int at = 0u; at < args->batch->tools; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->batch->tool_language[at], .other = id, .cap = CLI_POOL_BYTES}))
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
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = CLI_POOL_BYTES}) + 1u});
    args->batch->tool[at][0] = '\0';
    if (EMBED_CALL(cli_servers_language_internal.spec_for, CliServersLanguageCtx, .language = id,
                   .spec = &args->batch->spec))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->batch->tool[at],
            .src = args->batch->spec.tool,
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->batch->spec.tool, .cap = CLI_POOL_BYTES}) + 1u});
    }
    args->batch->tools += 1u;
    return (args->batch->tool[at][0] != '\0') ? at : CLI_SERVERS_CHANGED_NONE;
}

// the stem of the file `file`: its name without its last extension, into `from` and `size`: 1, or 0 where it has none
EMBED_INLINE int changed_stem(const ServersChangedCtx *args)
{
    const char **from = args->from;
    unsigned long long *size = args->size_pointer;
    const char *name = args->file;
    const unsigned long long name_end =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->file,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = CLI_POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->file + name_end) : name;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES});
    if ((length == 0ULL) || (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "..", .cap = CLI_POOL_BYTES})))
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
           EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = args->line + from, .length_value = length - from,
                      .required = args->stem, .size = size, .at_pointer = &at))
    {
        const unsigned long long start = from + at;
        const unsigned long long end = start + size;
        unsigned long long reserved = 0ULL;
        const unsigned int before = (start > 0ULL)
                                        ? EMBED_CALL(cli_text_length.character_before, CliTextLengthCfg,
                                                     .text = args->line, .end_value = start, .length = &reserved)
                                        : 0u;
        const unsigned int after = (end < length) ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = args->line,
                                                               .size = length, .at = end, .length = &reserved)
                                                  : 0u;
        const int bounded_before =
            (start == 0ULL) ||
            (!EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = before) && (before != '_'));
        const int bounded_after =
            (end == length) ||
            (!EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = after) && (after != '_'));
        if (bounded_before && bounded_after)
        {
            return 1;
        }
        from = start + 1ULL;
    }
    return 0;
}

int cli_servers_line_names(const CliServersSizeLengthCtx *args)
{
    static const char *const s_starts[5] = {"#include", "import ", "from ", "use ", "mod "};
    int starts = 0;
    unsigned int one = 0u;
    while (!starts && (one < 5u))
    {
        starts = EMBED_CALL(cli_text_size_prefix.starts, CliTextSizePrefixCfg, .text = args->line_text,
                            .size = args->length, .prefix = s_starts[one]);
        one += 1u;
    }
    return starts && EMBED_CALL(changed_word, ServersChangedCtx, .line = args->line_text, .length = args->length,
                                .stem = args->stem, .size = args->size);
}

// whether a line of the `size` bytes of `text` names, as a word, one of the stems of the changed files of the toolchain
// `tool`. The line must include, import or use another
EMBED_INLINE int changed_text_names(const ServersChangedCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        unsigned long long end = at;
        end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text, .at = end,
                         .size = size, .set = "\n");
        const unsigned long long cut = ((end > at) && (text[end - 1ULL] == '\r')) ? end - 1ULL : end;
        const char *const line =
            text + at +
            EMBED_CALL(cli_text_size_from_u_64s.lead, CliTextSizeFromU64sCfg, .text = text + at, .size = cut - at);
        const unsigned long long length = (unsigned long long)((text + cut) - line);
        for (unsigned int file = 0u; file < args->count; file += 1u)
        {
            const char *stem = NULL;
            unsigned long long stem_size = 0ULL;
            if ((args->batch->file_tool[file] == args->tool) &&
                EMBED_CALL(changed_stem, ServersChangedCtx, .batch = args->batch, .file = args->files[file],
                           .from = &stem, .size_pointer = &stem_size) &&
                EMBED_CALL(cli_servers_size_length_internal.line_names, CliServersSizeLengthCtx, .line_text = line,
                           .length = length, .stem = stem, .size = stem_size))
            {
                return 1;
            }
        }
        at = end + 1ULL;
    }
    return 0;
}

// the same of the file at `path`, read where it lies
EMBED_INLINE int changed_names(const ServersChangedCtx *args)
{
    const char *path = args->path;
    unsigned long long size = 0ULL;
    const unsigned char *const mapped = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                   .size_pointer = &size, .owner = g_cli_servers_owner);
    if (mapped == NULL)
    {
        return 0;
    }
    const int names =
        EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = (const char *)mapped, .size = size) &&
        EMBED_CALL(changed_text_names, ServersChangedCtx, .batch = args->batch, .text = (const char *)mapped,
                   .size = size, .tool = args->tool, .files = args->files, .count = args->count);
    g_platform_guard->buf_release((void *)(embed_word)mapped, g_cli_servers_owner);
    return names;
}

// a key whose file no longer exists, taken out of the stored diagnostics and reported to the servers. The call records
// its URI among the gone
static void changed_removed_find(const CliEachKeyedEntryCfg *args)
{
    CliServersEvents *const events = args->context;
    // the key and the URI beside it, each a path's length at max, read out of the entry's cell
    char key[CLI_PATH_MAX_LEN];
    char uri[CLI_PATH_MAX_LEN];
    const unsigned long long key_bytes =
        (args->entry.key_size < sizeof(key)) ? args->entry.key_size : (sizeof(key) - 1u);
    const unsigned long long uri_bytes =
        (args->entry.adjacent_size < sizeof(uri)) ? args->entry.adjacent_size : (sizeof(uri) - 1u);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->entry.cell, .offset = 0u, .dst = key, .bytes = (embed_word)key_bytes});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                 .offset = (embed_word)args->entry.key_size + 1u,
                                                                 .dst = uri,
                                                                 .bytes = (embed_word)uri_bytes});
    key[key_bytes] = '\0';
    uri[uri_bytes] = '\0';
    char path[CLI_PATH_MAX_LEN];
    if (EMBED_CALL(cli_lsp_length_uri.path_get, CliLspLengthUriCfg, .uri = uri, .length = uri_bytes,
                   .path_out = path) &&
        !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path) &&
        !EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path))
    {
        mmgr_line_put_n(events->deleted, uri, uri_bytes + 1ULL);
        mmgr_line_put(events->events, events->written ? ",{\"uri\":" : "{\"uri\":");
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = events->events, .text = uri,
                   .length = uri_bytes);
        mmgr_line_put(events->events, ",\"type\":3}");
        events->written = 1;
        EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &g_cli_servers_published,
                   .key = key);
    }
}

// The servers a round goes to: each server referenced, whether it checks a file at a time, and their count
typedef struct
{
    CliLsp *server[CLI_SERVERS_MAX];
    int coordinates[CLI_SERVERS_MAX];
    unsigned int count;
} ChangedServers;

// each running server referenced, as a job of the servers' table
static void changed_servers_job(void *context)
{
    // Explicit cast reads the context as the servers gathered
    ChangedServers *const servers = (ChangedServers *)context;
    for (unsigned int at = 0u; at < CLI_SERVERS_MAX; at += 1u)
    {
        if (g_cli_servers.running[at].used)
        {
            servers->server[servers->count] = g_cli_servers.running[at].lsp;
            servers->coordinates[servers->count] = (g_cli_servers.running[at].spec.checks[0] != '\0');
            EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = servers->server[servers->count]);
            servers->count += 1u;
        }
    }
}

// each server notified of the round, and a server that checks a file at a time given again each file the editor has
// open
EMBED_INLINE void changed_servers_send(const ServersChangedCtx *args)
{
    // the running servers gathered and referenced in a job, and each sent the round after it
    ChangedServers servers = {{NULL}, {0}, 0u};
    cli_servers_table_run(changed_servers_job, &servers);
    const unsigned int count = servers.count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char quiet[256];
        VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
        (void)EMBED_CALL(cli_lsp_err_msg_length.notify, CliLspErrMsgLengthCfg, .lsp = servers.server[at],
                         .method = "workspace/didChangeWatchedFiles", .params = args->events, .length = args->size,
                         .err_msg = &ignored);
        if (!servers.coordinates[at])
        {
            EMBED_CALL(cli_servers_server_command_internal.reread_open, CliServersServerCommandCtx,
                       .server = servers.server[at]);
        }
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = servers.server[at]);
    }
}

// the file of the URI `uri`, gone, reported to have no diagnostics
EMBED_INLINE void changed_removed_emit(const ServersChangedCtx *args)
{
    const char *uri = args->uri;
    char path[CLI_PATH_MAX_LEN];
    // changed_removed_find puts a URI among the gone only once the same read of its path took it. Thus the read here
    // never refuses
    if ((args->sink->diagnostics == NULL) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        !EMBED_CALL(cli_lsp_length_uri.path_get, CliLspLengthUriCfg, .uri = uri,
                    .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}), .path_out = path))
    {
        return;
    }
    char displayed[CLI_PATH_MAX_LEN];
    VerbaLinea where = {displayed, sizeof(displayed), 0ULL};
    EMBED_CALL(cli_servers_path_err_msg_internal.tree_path, CliServersPathErrMsgCtx, .tree = args->sink->tree,
               .path = path, .out = &where);
    if (mmgr_line_finish(&where) != 0ULL)
    {
        EMBED_CALL(args->sink->diagnostics, CliServerDiagnosticsCfg, .context = args->sink->context, .path = displayed,
                   .item = NULL, .count = 0u);
    }
}

// A round's events gathered: the round, the URIs of the files gone and the events' text. Each is in a cell of the
// temporary tier with its line. Last, the events written
typedef struct
{
    const ServersChangedCtx *args;
    char *uris;
    char *changes_json;
    VerbaLinea deleted;
    VerbaLinea line;
    CliServersEvents events;
} ChangedEvents;

// the round's events written, each file changed and each file gone that the published diagnostics name, as a job of
// the stores ring
static void changed_events_job(void *context)
{
    // Explicit cast reads the context as the events gathered
    ChangedEvents *const changed = (ChangedEvents *)context;
    // a change's URI is at max a path's, written with every byte escaped; a URI gone is one stored beside its key
    const unsigned long long stored =
        EMBED_CALL(cli_keyed_table.listed_size, CliKeyedCfg, .keyed = &g_cli_servers_published);
    const unsigned long long removed_capacity = stored + 1ULL;
    const unsigned long long capacity =
        (((unsigned long long)changed->args->count + g_cli_servers_published.entries) * 32ULL) +
        ((unsigned long long)changed->args->count * CLI_PATH_MAX_LEN * 6ULL) + (stored * 6ULL) + 32ULL;
    changed->uris = g_platform_guard->temporary_buf_alloc(removed_capacity, g_cli_servers_owner);
    changed->changes_json = g_platform_guard->temporary_buf_alloc(capacity, g_cli_servers_owner);
    changed->deleted = mmgr_line_over(changed->uris, removed_capacity);
    changed->line = mmgr_line_over(changed->changes_json, capacity);
    changed->events = (CliServersEvents){&changed->line, 0, &changed->deleted};
    mmgr_line_put(&changed->line, "{\"changes\":[");
    for (unsigned int at = 0u; at < changed->args->count; at += 1u)
    {
        char path[CLI_PATH_MAX_LEN];
        char uri[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = changed->args->root,
                   .relative = changed->args->files[at], .joined = path);
        EMBED_CALL(cli_servers_path_uri_internal.uri_get, CliServersPathUriCtx, .path = path, .uri_out = uri);
        mmgr_line_put(&changed->line, changed->events.written ? ",{\"uri\":" : "{\"uri\":");
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &changed->line, .text = uri,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}));
        mmgr_line_put(&changed->line, ",\"type\":2}");
        changed->events.written = 1;
    }
    EMBED_CALL(cli_keyed_each_table.each, CliKeyedEachCfg, .keyed = &g_cli_servers_published,
               .each = changed_removed_find, .context = &changed->events);
    mmgr_line_put(&changed->line, "]}");
}

// the servers notified of the files changed under `root` and of each file gone, and each gone reported to have no
// diagnostics
EMBED_INLINE void changed_emit(const ServersChangedCtx *args)
{
    // the events gathered in a job, and sent to the servers after it
    ChangedEvents changed = {args, NULL, NULL, {NULL, 0ULL, 0ULL}, {NULL, 0ULL, 0ULL}, {NULL, 0, NULL}};
    cli_servers_stores_run(changed_events_job, &changed);
    char *const uris = changed.uris;
    char *const changes_json = changed.changes_json;
    const VerbaLinea line = changed.line;
    const VerbaLinea deleted = changed.deleted;
    const CliServersEvents events = changed.events;
    if (mmgr_line_ok(&line) && events.written)
    {
        EMBED_CALL(changed_servers_send, ServersChangedCtx, .batch = args->batch, .events = line.out, .size = line.at);
    }
    g_platform_guard->buf_release(changes_json, g_cli_servers_owner);
    const unsigned long long removed_size = mmgr_line_ok(&deleted) ? deleted.at : 0ULL;
    for (unsigned long long at = 0ULL; at < removed_size;
         at += cellul.len(&(CatenaFinitaCfg){.src = uris + at, .cap = CLI_POOL_BYTES}) + 1ULL)
    {
        EMBED_CALL(changed_removed_emit, ServersChangedCtx, .batch = args->batch, .uri = uris + at, .sink = args->sink);
    }
    g_platform_guard->buf_release(uris, g_cli_servers_owner);
}

// the round's cells given back, and the round cleared
EMBED_INLINE void changed_released(CliServersChanged *batch)
{
    g_platform_guard->buf_release(batch->tree_paths, g_cli_servers_owner);
    g_platform_guard->buf_release(batch->tree, g_cli_servers_owner);
    g_platform_guard->buf_release(batch->again, g_cli_servers_owner);
    g_platform_guard->buf_release(batch->file_tool, g_cli_servers_owner);
    g_platform_guard->buf_release(batch->tool, g_cli_servers_owner);
    g_platform_guard->buf_release(batch->tool_language, g_cli_servers_owner);
    memor.set(&(MemoriaCfg){.dst = batch, .val = 0, .bytes = sizeof(*batch)});
}

// the tree's files under `root` listed and the round's parts taken for `count` files changed: 1, or 0 where the cells
// cannot meet them
EMBED_INLINE int changed_alloc(const ServersChangedCtx *args)
{
    const char *root = args->root;
    unsigned long long size = 0ULL;
    args->batch->tree_paths = EMBED_CALL(cli_servers_root_size_internal.check_tree_files, CliServersRootSizeCtx,
                                         .root = root, .size_pointer = &size);
    for (unsigned long long at = 0ULL; (args->batch->tree_paths != NULL) && (at < size); at += 1ULL)
    {
        args->batch->trees += (args->batch->tree_paths[at] == '\0') ? 1u : 0u;
    }
    const unsigned long long positions = (unsigned long long)args->batch->trees + 1ULL;
    args->batch->tree = (args->batch->tree_paths != NULL)
                            ? g_platform_guard->temporary_buf_alloc(positions * sizeof(char *), g_cli_servers_owner)
                            : NULL;
    args->batch->again =
        (args->batch->tree != NULL)
            ? g_platform_guard->temporary_buf_alloc((positions + args->count) * sizeof(char *), g_cli_servers_owner)
            : NULL;
    args->batch->file_tool =
        (args->batch->again != NULL)
            ? g_platform_guard->temporary_buf_alloc(((unsigned long long)args->count + 1ULL) * sizeof(unsigned int),
                                                    g_cli_servers_owner)
            : NULL;
    if (args->batch->file_tool == NULL)
    {
        return 0;
    }
    // each changed file goes to one toolchain at most
    args->batch->tools_max = args->count;
    const unsigned long long names = ((unsigned long long)args->batch->tools_max + 1ULL) * CLI_NAME_MAX_LEN;
    args->batch->tool = g_platform_guard->temporary_buf_alloc(names, g_cli_servers_owner);
    args->batch->tool_language =
        (args->batch->tool != NULL) ? g_platform_guard->temporary_buf_alloc(names, g_cli_servers_owner) : NULL;
    unsigned long long at = 0ULL;
    for (unsigned int file = 0u; file < args->batch->trees; file += 1u)
    {
        args->batch->tree[file] = args->batch->tree_paths + at;
        at += cellul.len(&(CatenaFinitaCfg){.src = args->batch->tree_paths + at, .cap = CLI_POOL_BYTES}) + 1ULL;
    }
    return args->batch->tool_language != NULL;
}

void cli_servers_on_change(const CliServersRootSinkCountCfg *args)
{
    // the state of this call
    CliServersChanged batch_record;
    memor.set(&(MemoriaCfg){.dst = &batch_record, .val = 0, .bytes = sizeof(batch_record)});
    CliServersChanged *const batch = &batch_record;
    CliServersSink emit;
    if (!EMBED_CALL(cli_servers_files_count_internal.check_files_change, CliServersFilesCountCtx, .root = args->root,
                    .files = args->files, .count = args->count, .sink_out = &emit))
    {
        return;
    }
    EMBED_CALL(changed_emit, ServersChangedCtx, .batch = batch, .root = args->root, .files = args->files,
               .count = args->count, .sink = &emit);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        char path[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = args->files[at], .joined = path);
        unsigned long long size = 0ULL;
        const unsigned char *const mapped = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                       .size_pointer = &size, .owner = g_cli_servers_owner);
        const int integer = (mapped != NULL) && EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg,
                                                           .bytes = (const char *)mapped, .size = size);
        g_platform_guard->buf_release((void *)(embed_word)mapped, g_cli_servers_owner);
        if (integer)
        {
            EMBED_CALL(cli_servers_path_size_root_sink_internal.run_checkers, CliServersPathSizeRootSinkCtx,
                       .root = args->root, .path = path, .text = NULL, .size = 0ULL, .disk = 1, .sink = &emit);
        }
    }
    if (!EMBED_CALL(changed_alloc, ServersChangedCtx, .batch = batch, .root = args->root, .count = args->count))
    {
        changed_released(batch);
        return;
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        char path[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = args->files[at], .joined = path);
        if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path))
        {
            batch->again[batch->agains] = args->files[at];
            batch->agains += 1u;
        }
    }
    int stems = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const char *stem = NULL;
        unsigned long long size = 0ULL;
        batch->file_tool[at] = EMBED_CALL(changed_tool_get, ServersChangedCtx, .batch = batch, .file = args->files[at]);
        stems |= (batch->file_tool[at] != CLI_SERVERS_CHANGED_NONE) &&
                 EMBED_CALL(changed_stem, ServersChangedCtx, .batch = batch, .file = args->files[at], .from = &stem,
                            .size_pointer = &size);
    }
    for (unsigned int other = 0u; stems && (other < batch->trees); other += 1u)
    {
        int again = 0;
        for (unsigned int at = 0u; !again && (at < batch->agains); at += 1u)
        {
            again = (cellul.eq(
                &(CatenaFinitaCfg){.src = batch->again[at], .other = batch->tree[other], .cap = CLI_POOL_BYTES}));
        }
        const unsigned int tool =
            again ? CLI_SERVERS_CHANGED_NONE
                  : EMBED_CALL(changed_tool_get, ServersChangedCtx, .batch = batch, .file = batch->tree[other]);
        char path[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = batch->tree[other],
                   .joined = path);
        if ((tool != CLI_SERVERS_CHANGED_NONE) &&
            EMBED_CALL(changed_names, ServersChangedCtx, .batch = batch, .path = path, .tool = tool,
                       .files = args->files, .count = args->count))
        {
            batch->again[batch->agains] = batch->tree[other];
            batch->agains += 1u;
        }
    }
    (void)EMBED_CALL(cli_servers_files_internal.check_files, CliServersFilesCtx, .root = args->root,
                     .files = batch->again, .count = batch->agains, .sink = &emit);
    changed_released(batch);
}
