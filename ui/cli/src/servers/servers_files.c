// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_files.c: the files that the editor has open. As a file opens, the code passes it to its language's server
// and to the plugins' servers of its language. It passes its text to the checkers, then each new text. As the editor
// closes the file, the code lets it go, and orior's own read reads it again as the disk stores it. Where the tree's
// check is on, the code checks a closed file as the disk stores it before its server lets it go.
//
// A file that the check has open is the editor's once it opens. A file that its server has open already gets the
// diagnostics that it last gave. A server whose spec slices gets the tree's slice for the view in place of each text
// (servers_slice.c)
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/servers/servers_internal.h"

// the max files the editor has open
#define CLI_SERVERS_TEXTS 4096u
// the bytes of a stored text that the code reads at a time as it puts it on a line
#define SERVERS_FILES_WINDOW 1024u

CliKeyed g_cli_servers_texts = {"editor texts", {NULL}, 0u, CLI_SERVERS_TEXTS};
CliKeyed g_cli_servers_parses = {"parses", {NULL}, 0u, CLI_SERVERS_TEXTS};

// the files closed, one at a time, each read where it lies on the disk as the editor closes it

typedef struct
{
    const char *path;
    const char *text;
    unsigned long long size;
    char *root;
    CliServersSink *sink;
} ServersFilesCtx;
// the text of `path` stored as the editor has it, by its key with its path
EMBED_INLINE void files_text_store(const ServersFilesCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = path, .key_out = key);
    (void)EMBED_CALL(cli_servers_store_put, CliKeyedKeyAdjacentCfg, .keyed_out = &g_cli_servers_texts, .key = key,
                     .adjacent_value = path, .text = text, .size_value = size);
}

// the tree that the checkers check and where their reports go, where a file opened. 1, or 0 where none did
EMBED_INLINE int files_checked_sink(const ServersFilesCtx *args)
{
    CliServersSink *sink = args->sink;
    CliServersTree tree;
    cli_servers_tree_read(&tree);
    const int has = tree.has_sink && (tree.checked_root[0] != '\0');
    if (has)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->root, .src = tree.checked_root, .bytes = CLI_PATH_MAX_LEN});
        *sink = tree.sink;
    }
    return has;
}

// What one call of cli_servers_open works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliServerSpec spec;
} CliServersOpenCell;

// cli_servers_open, working in `cell`
static int cli_servers_open_with(const CliServersRootCfg *args, CliServersOpenCell *cell)
{
    const char *path = args->path;
    const char *text = args->text;
    const CliServersSink *sink = args->sink;
    VerbaLinea *err_msg = args->err_msg;
    EMBED_CALL(files_text_store, ServersFilesCtx, .path = path, .text = text, .size = args->size);
    cli_servers_tree_checked(args->root, sink);
    EMBED_CALL(cli_servers_path_size_root_sink_internal.run_checkers, CliServersPathSizeRootSinkCtx, .root = args->root,
               .path = path, .text = text, .size = args->size, .disk = 1, .sink = sink);
    EMBED_CALL(cli_servers_path_size_root_sink_internal.check_own, CliServersPathSizeRootSinkCtx, .root = args->root,
               .path = path, .text = text, .size = args->size, .sink = sink);
    const int plugged = EMBED_CALL(cli_servers_path_size_language_internal.plugins_open, CliServersPathSizeLanguageCtx,
                                   .path = path, .language = args->language, .text = text, .size = args->size);
    const unsigned long long before = err_msg->at;
    CliLsp *const server =
        EMBED_CALL(cli_servers_language_internal.server, CliServersLanguageCtx, .root = args->root,
                   .language = args->language, .sink = sink, .spec = &cell->spec, .err_msg = err_msg);
    if (server == NULL)
    {
        // a file a plugin's server took is the editor's to report of its changes and its closing, its language's own
        // server or none
        if ((err_msg->at > before) && !plugged)
        {
            return 0;
        }
        *args->served = plugged;
        return 1;
    }
    char id[CLI_NAME_MAX_LEN];
    EMBED_CALL(cli_servers_path_language_internal.id_get, CliServersPathLanguageCtx, .spec_read = &cell->spec,
               .path = path, .language = args->language, .id_out = id);
    // a file that the check has open is the editor's from here, and the code gets its clear as it closes. One that the
    // check gives in slices is the editor's to slice for its view. The code passes its diagnostics on as they come
    char uri[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_uri_internal.uri_get, CliServersPathUriCtx, .path = path, .uri_out = uri);
    EMBED_CALL(cli_lsp_length.key_get, CliLspLengthCfg, .uri = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}), .key = key);
    const int check_had = EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri);
    EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 0);
    EMBED_CALL(cli_servers_key_checker_internal.let_go_clear, CliServersKeyCheckerCtx, .key = key);
    EMBED_CALL(cli_servers_key_checker_internal.gathering_end, CliServersKeyCheckerCtx, .key = key);
    if (check_had)
    {
        EMBED_CALL(cli_servers_path_lsp_internal.slice_close, CliServersPathLspCtx, .path = path);
    }
    int done = 0;
    if (EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = server, .path = path))
    {
        done = cell->spec.slices ? EMBED_CALL(cli_servers_path_size_root_internal.slice_send, CliServersPathSizeRootCtx,
                                              .server = server, .root = args->root, .path = path, .id = NULL,
                                              .text = text, .size = args->size, .err_msg = err_msg)
                                 : EMBED_CALL(cli_lsp_err_msg_text.change, CliLspErrMsgTextCfg, .lsp = server,
                                              .path = path, .text = text, .length = args->size, .err_msg = err_msg);
        // a tab opened again on a file the server has open receives the diagnostics it last gave
        if (done)
        {
            EMBED_CALL(cli_servers_sink_key_internal.emit_file, CliServersSinkKeyCtx, .key = key, .uri = uri,
                       .sink = sink);
        }
    }
    else
    {
        done = cell->spec.slices
                   ? EMBED_CALL(cli_servers_path_size_root_internal.slice_send, CliServersPathSizeRootCtx,
                                .server = server, .root = args->root, .path = path, .id = id, .text = text,
                                .size = args->size, .err_msg = err_msg)
                   : EMBED_CALL(cli_lsp_err_msg_text.open, CliLspErrMsgTextCfg, .lsp = server, .path = path,
                                .language_id = id, .text = text, .length = args->size, .err_msg = err_msg);
    }
    // the code opens a file that it gave its server as a slice again, as its language, in the server started after one
    // let go
    if (done && cell->spec.slices)
    {
        EMBED_CALL(cli_servers_path_language_internal.language_note, CliServersPathLanguageCtx, .path = path,
                   .language = args->language);
    }
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
    *args->served = done;
    return done;
}

int cli_servers_open(const CliServersRootCfg *args)
{
    CliServersOpenCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_servers_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_servers_open_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_servers_owner);
    return done;
}

// What one call of cli_servers_change works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliServersSink sink;
} CliServersChangeCell;

// cli_servers_change, working in `cell`
static int cli_servers_change_with(const CliServersRootCfg *args, CliServersChangeCell *cell)
{
    const char *path = args->path;
    const char *text = args->text;
    VerbaLinea *err_msg = args->err_msg;
    EMBED_CALL(files_text_store, ServersFilesCtx, .path = path, .text = text, .size = args->size);
    char root[CLI_PATH_MAX_LEN];
    if (EMBED_CALL(files_checked_sink, ServersFilesCtx, .root = root, .sink = &cell->sink))
    {
        EMBED_CALL(cli_servers_path_size_root_sink_internal.run_checkers, CliServersPathSizeRootSinkCtx, .root = root,
                   .path = path, .text = text, .size = args->size, .disk = 0, .sink = &cell->sink);
        EMBED_CALL(cli_servers_path_size_root_sink_internal.check_own, CliServersPathSizeRootSinkCtx, .root = root,
                   .path = path, .text = text, .size = args->size, .sink = &cell->sink);
    }
    EMBED_CALL(cli_servers_path_size_language_internal.plugins_change, CliServersPathSizeLanguageCtx, .path = path,
               .text = text, .size = args->size);
    CliLsp *const server = EMBED_CALL(cli_servers_path_lsp_internal.owner_start, CliServersPathLspCtx, .path = path);
    const int done =
        (server == NULL) ||
        (EMBED_CALL(cli_servers_path_lsp_internal.slice, CliServersPathLspCtx, .path = path)
             ? EMBED_CALL(cli_servers_path_size_root_internal.slice_send, CliServersPathSizeRootCtx, .server = server,
                          .root = NULL, .path = path, .id = NULL, .text = text, .size = args->size, .err_msg = err_msg)
             : EMBED_CALL(cli_lsp_err_msg_text.change, CliLspErrMsgTextCfg, .lsp = server, .path = path, .text = text,
                          .length = args->size, .err_msg = err_msg));
    if (server != NULL)
    {
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
    }
    return done;
}

int cli_servers_change(const CliServersRootCfg *args)
{
    CliServersChangeCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_servers_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_servers_change_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_servers_owner);
    return done;
}

// What one call of cli_servers_close works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliServersSink sink;
} CliServersCloseCell;

// cli_servers_close, working in `cell`
static int cli_servers_close_with(const CliServersPathOutErrMsgFromToCfg *args, CliServersCloseCell *cell)
{
    const char *path = args->path;
    VerbaLinea *err_msg = args->err_msg;
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = path, .key_out = key);
    EMBED_CALL(cli_servers_store_removed, CliKeyedKeyAdjacentCfg, .keyed_out = &g_cli_servers_texts, .key = key);
    EMBED_CALL(cli_servers_store_removed, CliKeyedKeyAdjacentCfg, .keyed_out = &g_cli_servers_parses, .key = key);
    unsigned long long read = 0ULL;
    const unsigned char *const mapped = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                   .size_pointer = &read, .owner = g_cli_servers_owner);
    const char *const disk = (const char *)mapped;
    const int integer =
        (mapped != NULL) && EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = disk, .size = read);
    char root[CLI_PATH_MAX_LEN];
    if (integer && EMBED_CALL(files_checked_sink, ServersFilesCtx, .root = root, .sink = &cell->sink))
    {
        EMBED_CALL(cli_servers_path_size_root_sink_internal.check_own, CliServersPathSizeRootSinkCtx, .root = root,
                   .path = path, .text = disk, .size = read, .sink = &cell->sink);
    }
    g_platform_guard->buf_release((void *)(embed_word)mapped, g_cli_servers_owner);
    EMBED_CALL(cli_servers_path_lsp_internal.plugins_close, CliServersPathLspCtx, .path = path);
    // a file that the editor closes is the check's to give its server, in slices of the disk's text where it slices.
    // The code does not start a server that let go again to close it
    EMBED_CALL(cli_servers_path_lsp_internal.slice_close, CliServersPathLspCtx, .path = path);
    EMBED_CALL(cli_servers_path_lsp_internal.language_forgotten, CliServersPathLspCtx, .path = path);
    CliLsp *const server = EMBED_CALL(cli_servers_path_lsp_internal.owner_get, CliServersPathLspCtx, .path = path);
    if (server == NULL)
    {
        return 1;
    }
    const int done =
        EMBED_CALL(cli_servers_path_lsp_internal.check_allocs, CliServersPathLspCtx, .path = path, .lsp = server) ||
        EMBED_CALL(cli_lsp_err_msg_text.close, CliLspErrMsgTextCfg, .lsp = server, .path = path, .err_msg = err_msg);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
    return done;
}

int cli_servers_close(const CliServersPathOutErrMsgFromToCfg *args)
{
    CliServersCloseCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_servers_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_servers_close_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_servers_owner);
    return done;
}

static int cli_servers_text_get_run(const CliServersPathOutErrMsgFromToCfg *args)
{
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    const unsigned int place =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &g_cli_servers_texts, .key = key);
    if (place == CLI_KEYED_NONE)
    {
        return 0;
    }
    // the text put on the line out of its cell, a window at a time
    CliKeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_servers_texts.page[place / CLI_KEYED_PAGE],
                            .offset = (embed_word)(place % CLI_KEYED_PAGE) * sizeof(one),
                            .dst = &one,
                            .bytes = sizeof(one)});
    for (unsigned long long at = 0ULL; at < one.text_size;)
    {
        char window[SERVERS_FILES_WINDOW];
        const unsigned long long left = one.text_size - at;
        const unsigned long long bytes = (left < sizeof(window)) ? left : sizeof(window);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = one.cell, .offset = (embed_word)(one.text_at + at), .dst = window, .bytes = (embed_word)bytes});
        mmgr_line_put_n(args->out, window, bytes);
        at += bytes;
    }
    return 1;
}

// One call of cli_servers_text_get as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathOutErrMsgFromToCfg *args;
    int result;
} CliStoresJobServersTextGet;

// the job of cli_servers_text_get, run by the thread that holds the claim of the stores
static void cli_servers_text_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobServersTextGet *const call = (CliStoresJobServersTextGet *)context;
    call->result = cli_servers_text_get_run(call->args);
}

int cli_servers_text_get(const CliServersPathOutErrMsgFromToCfg *args)
{
    CliStoresJobServersTextGet call = {args, 0};
    cli_servers_stores_run(cli_servers_text_get_job, &call);
    return call.result;
}

static char *cli_servers_text_alloc_run(const CliServersPathSizeTypeCtx *args)
{
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    const unsigned int place =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &g_cli_servers_texts, .key = key);
    if (place == CLI_KEYED_NONE)
    {
        *args->size_pointer = 0ULL;
        return NULL;
    }
    CliKeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_servers_texts.page[place / CLI_KEYED_PAGE],
                            .offset = (embed_word)(place % CLI_KEYED_PAGE) * sizeof(one),
                            .dst = &one,
                            .bytes = sizeof(one)});
    *args->size_pointer = one.text_size;
    char *const reserved = g_platform_guard->temporary_buf_alloc(one.text_size + 1ULL, g_cli_servers_owner);
    if (reserved != NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = one.cell, .offset = (embed_word)one.text_at, .dst = reserved, .bytes = (embed_word)one.text_size});
        reserved[one.text_size] = '\0';
    }
    return reserved;
}

// One call of cli_servers_text_alloc as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathSizeTypeCtx *args;
    char *result;
} CliStoresJobServersTextAlloc;

// the job of cli_servers_text_alloc, run by the thread that holds the claim of the stores
static void cli_servers_text_alloc_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobServersTextAlloc *const call = (CliStoresJobServersTextAlloc *)context;
    call->result = cli_servers_text_alloc_run(call->args);
}

char *cli_servers_text_alloc(const CliServersPathSizeTypeCtx *args)
{
    CliStoresJobServersTextAlloc call = {args, NULL};
    cli_servers_stores_run(cli_servers_text_alloc_job, &call);
    return call.result;
}

static int cli_servers_text_measure_run(const CliServersPathSizeTypeCfg *args)
{
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    const unsigned int place =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &g_cli_servers_texts, .key = key);
    *args->size_pointer = 0ULL;
    if (place == CLI_KEYED_NONE)
    {
        return 0;
    }
    CliKeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_servers_texts.page[place / CLI_KEYED_PAGE],
                            .offset = (embed_word)(place % CLI_KEYED_PAGE) * sizeof(one),
                            .dst = &one,
                            .bytes = sizeof(one)});
    *args->size_pointer = one.text_size;
    return 1;
}

// One call of cli_servers_text_measure as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathSizeTypeCfg *args;
    int result;
} CliStoresJobServersTextMeasure;

// the job of cli_servers_text_measure, run by the thread that holds the claim of the stores
static void cli_servers_text_measure_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobServersTextMeasure *const call = (CliStoresJobServersTextMeasure *)context;
    call->result = cli_servers_text_measure_run(call->args);
}

int cli_servers_text_measure(const CliServersPathSizeTypeCfg *args)
{
    CliStoresJobServersTextMeasure call = {args, 0};
    cli_servers_stores_run(cli_servers_text_measure_job, &call);
    return call.result;
}
