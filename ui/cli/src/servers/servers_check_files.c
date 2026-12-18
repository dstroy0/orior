// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_check_files.c: a batch of the tree's files passed to the tree's check. Each file of a language with a server
// goes in the queue for it, at max SERVERS_LARGEST bytes of a file. The call starts its server where it is not
// running. It tells a server that checks its projects as a whole to check them once, unless the tree's own code stays
// off. A check of the projects as a whole builds them and runs the tree's own code
#include "../../../../includes/pool/pool.h"
#include "../machine/trust.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/servers/servers_internal.h"

// the max files of one batch queued, and the max languages it is of
#define CLI_SERVERS_BATCH (1u << 16u)
#define CLI_SERVERS_BATCH_LANGUAGES 64u

// A language of the batch: its id, whether a server serves it, and the server, referenced, and its spec. Also whether
// the call told the server to check its projects
typedef struct
{
    char id[NAME_MAX_LEN];
    int served;
    Lsp *server;
    ServerSpec spec;
    int reported;
} CliServersBatchLanguage;

// The batch, a cell of the temporary tier of one check: its languages and how many there are. Its files' paths, packed
// one after another, the place of each, and what each goes to, are cells of their own. They have the size of the
// batch's files
typedef struct
{
    CliServersBatchLanguage language[CLI_SERVERS_BATCH_LANGUAGES];
    unsigned int languages;
} CliServersBatch;

typedef struct
{
    const char *root;
    const char *id;
    const ServersSink *sink;
    CliServersBatch *batch;
} ServersCheckFilesCtx;
// the language `id` of the batch, its server started at `root` where it is first met: its place, or
// CLI_SERVERS_BATCH_LANGUAGES where the batch is of too many
EMBED_INLINE unsigned int check_files_language(const ServersCheckFilesCtx *args)
{
    const char *root = args->root;
    const ServersSink *sink = args->sink;
    for (unsigned int at = 0u; at < args->batch->languages; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = args->batch->language[at].id, .other = args->id, .cap = POOL_BYTES}))
        {
            return at;
        }
    }
    if (args->batch->languages == CLI_SERVERS_BATCH_LANGUAGES)
    {
        return CLI_SERVERS_BATCH_LANGUAGES;
    }
    CliServersBatchLanguage *const one = &args->batch->language[args->batch->languages];
    memor.cpy(&(MemoriaCfg){.dst = one->id,
                            .src = args->id,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES}) + 1u});
    one->reported = 0;
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    one->server = EMBED_CALL(servers_language_internal.spec_for, ServersLanguageCtx, .language = args->id,
                             .spec = &one->spec)
                      ? EMBED_CALL(servers_language_internal.server, ServersLanguageCtx, .root = root,
                                   .language = args->id, .sink = sink, .spec = &one->spec, .err_msg = &err_msg)
                      : NULL;
    one->served = (one->server != NULL);
    args->batch->languages += 1u;
    return args->batch->languages - 1u;
}

unsigned int servers_check_files(const ServersServersFilesCtx *args)
{
    // a file's full path is the tree's, a slash, and its own: the paths' text is no longer than those
    const unsigned int max = (args->count < CLI_SERVERS_BATCH) ? args->count : CLI_SERVERS_BATCH;
    const unsigned long long root_length = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES});
    unsigned long long text_bytes = 1ULL;
    for (unsigned int file = 0u; file < args->count; file += 1u)
    {
        text_bytes +=
            root_length + cellul.len(&(CatenaFinitaCfg){.src = args->files[file], .cap = POOL_BYTES}) + 2ULL;
    }
    CliServersBatch *const batch = g_platform_guard->temporary_buf_alloc(sizeof(*batch), g_servers_check_owner);
    char *const text = g_platform_guard->temporary_buf_alloc(text_bytes, g_servers_check_owner);
    const char **const paths = g_platform_guard->temporary_buf_alloc(((unsigned long long)max + 1ULL) * sizeof(*paths),
                                                                     g_servers_check_owner);
    ServersWaiting *const waiting_on = g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)max + 1ULL) * sizeof(*waiting_on), g_servers_check_owner);
    if ((batch == NULL) || (text == NULL) || (paths == NULL) || (waiting_on == NULL))
    {
        g_platform_guard->buf_release(waiting_on, g_servers_check_owner);
        g_platform_guard->buf_release(paths, g_servers_check_owner);
        g_platform_guard->buf_release(text, g_servers_check_owner);
        g_platform_guard->buf_release(batch, g_servers_check_owner);
        return 0u;
    }
    batch->languages = 0u;
    const int blocked = EMBED_CALL(cli_trust_tree_words.block, CliTrustTreeWordsCfg, .tree = args->root);
    unsigned int waiting = 0u;
    unsigned long long used = 0ULL;
    for (unsigned int file = 0u; (file < args->count) && (waiting < max); file += 1u)
    {
        char id[NAME_MAX_LEN];
        if (!EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = args->files[file],
                        .id_out = id))
        {
            continue;
        }
        const unsigned int at = EMBED_CALL(check_files_language, ServersCheckFilesCtx, .batch = batch,
                                           .root = args->root, .id = id, .sink = args->sink);
        if ((at == CLI_SERVERS_BATCH_LANGUAGES) || !batch->language[at].served)
        {
            continue;
        }
        CliServersBatchLanguage *const language = &batch->language[at];
        if (language->spec.checks[0] != '\0')
        {
            // a check of the projects as a whole builds them, and runs the tree's own code
            if (!blocked && !language->reported)
            {
                static const char s_params[] = "{\"textDocument\":null}";
                char quiet[256];
                VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
                (void)EMBED_CALL(lsp_err_msg_length.notify, LspErrMsgLengthCfg, .lsp = language->server,
                                 .method = language->spec.checks, .params = s_params, .length = sizeof(s_params) - 1u,
                                 .err_msg = &ignored);
                language->reported = 1;
            }
            continue;
        }
        char full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->files[file],
                   .joined = full);
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = POOL_BYTES}) + 1ULL;
        unsigned long long size = 0ULL;
        if (!EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = full, .size_pointer = &size) ||
            (size > SERVERS_LARGEST) || ((used + length) > text_bytes))
        {
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = text + used, .src = full, .bytes = (embed_word)length});
        paths[waiting] = text + used;
        used += length;
        EMBED_CALL(servers_path_language_internal.id_get, ServersPathLanguageCtx, .spec_read = &language->spec,
                   .path = paths[waiting], .language = id, .id_out = waiting_on[waiting].id);
        waiting_on[waiting].server = language->server;
        EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = language->server);
        waiting += 1u;
    }
    for (unsigned int at = 0u; at < batch->languages; at += 1u)
    {
        if (batch->language[at].served)
        {
            EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = batch->language[at].server);
        }
    }
    const unsigned int queued = EMBED_CALL(servers_count_internal.check_queue, ServersCountCtx, .paths = paths,
                                           .waiting = waiting_on, .count = waiting, .sink = args->sink);
    g_platform_guard->buf_release(waiting_on, g_servers_check_owner);
    g_platform_guard->buf_release(paths, g_servers_check_owner);
    g_platform_guard->buf_release(text, g_servers_check_owner);
    g_platform_guard->buf_release(batch, g_servers_check_owner);
    return queued;
}
