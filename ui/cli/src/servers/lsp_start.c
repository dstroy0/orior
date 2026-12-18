// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lsp_start.c: a language server started at a tree, its readers started, and requested to initialize with what
// impero can do
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "lsp_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

// how long the server has to answer that it started, in milliseconds
#define CLI_LSP_STARTING 30000ULL

// One read of whether the server ended, as a job of its store: the server, and the flag as the job ends
typedef struct
{
    CliLsp *lsp;
    int flag;
} LspStartFlag;

// the job that reads whether the server ended, run by the thread that holds the claim of its store
static void lsp_start_ended_job(void *context)
{
    // Explicit cast reads the context as the read that the job does
    LspStartFlag *const read = (LspStartFlag *)context;
    read->flag = read->lsp->ended;
}

// the job that marks the stop of a server that failed to start, run by the thread that holds the claim of its store
static void lsp_start_stopping_job(void *context)
{
    // Explicit cast reads the context as the server
    CliLsp *const lsp = (CliLsp *)context;
    lsp->stopping = 1;
}

// what impero can do, as it informs a server it starts
static const char s_capabilities[] =
    "{\"general\":{\"positionEncodings\":[\"utf-16\"]},"
    "\"textDocument\":{"
    "\"synchronization\":{\"didSave\":false},"
    "\"hover\":{\"contentFormat\":[\"markdown\",\"plaintext\"]},"
    "\"completion\":{\"completionItem\":{\"snippetSupport\":false,\"documentationFormat\":[\"plaintext\"]}},"
    "\"definition\":{\"linkSupport\":false},"
    "\"references\":{},"
    "\"rename\":{\"prepareSupport\":true},"
    "\"callHierarchy\":{},"
    "\"inlayHint\":{},"
    "\"foldingRange\":{\"lineFoldingOnly\":true},"
    "\"semanticTokens\":{\"requests\":{\"full\":true,\"range\":false},"
    "\"tokenTypes\":[\"namespace\",\"type\",\"class\",\"enum\",\"interface\",\"struct\",\"typeParameter\","
    "\"parameter\","
    "\"variable\",\"property\",\"enumMember\",\"event\",\"function\",\"method\",\"macro\",\"keyword\",\"modifier\","
    "\"comment\",\"string\",\"number\",\"regexp\",\"operator\",\"decorator\"],"
    "\"tokenModifiers\":[],\"formats\":[\"relative\"],\"overlappingTokenSupport\":false,"
    "\"multilineTokenSupport\":false},"
    "\"signatureHelp\":{\"signatureInformation\":{\"documentationFormat\":[\"markdown\",\"plaintext\"],"
    "\"parameterInformation\":{\"labelOffsetSupport\":true},\"activeParameterSupport\":true}},"
    "\"codeAction\":{\"codeActionLiteralSupport\":{\"codeActionKind\":{\"valueSet\":[\"\",\"quickfix\",\"refactor\","
    "\"refactor.extract\",\"refactor.inline\",\"refactor.rewrite\",\"source\",\"source.organizeImports\"]}},"
    "\"isPreferredSupport\":true,\"disabledSupport\":true,\"dataSupport\":true,"
    "\"resolveSupport\":{\"properties\":[\"edit\"]}},"
    "\"publishDiagnostics\":{\"relatedInformation\":false,\"codeDescriptionSupport\":true,"
    "\"markupMessageSupport\":true}"
    "},"
    "\"workspace\":{\"applyEdit\":true,\"workspaceEdit\":{\"documentChanges\":true},\"configuration\":true,"
    "\"inlayHint\":{\"refreshSupport\":true},\"semanticTokens\":{\"refreshSupport\":true}},"
    "\"window\":{\"workDoneProgress\":false}}";

// `size` bytes written whole to the server's input
static int lsp_input_write(const CliSinkBytesSizeCfg *args)
{
    const void *bytes = args->bytes;
    unsigned long long size = args->size;
    return EMBED_CALL(cli_pipe_handle_internal.spawn_write, CliPipeHandleCtx,
                      .pipe_handle = ((CliLsp *)args->sink)->spawned.in, .bytes = bytes, .size = size);
}

// a server's place taken, referenced once, numbered apart from every other started, and made empty. The server, or NULL
// where no place is free. A server's record holds the wake that its readers wait on. Thus the records stay fixed
// outside the pool, one for each server that runs at once. There they punch no hole in the persistent tier
static CliLsp s_places[CLI_LSP_PLACES];

// The hook that the close of the pool runs before it drains the passes. Each server that still runs ends, its whole
// group with it. The reader of a server holds a pass of the pool across its reads (lsp.c), and the end of the server's
// output ends them. Thus the drain waits for the kill and not for a message that never comes
static void lsp_places_closed(void)
{
    for (unsigned int at = 0u; at < CLI_LSP_PLACES; at += 1u)
    {
        if (s_places[at].reserved)
        {
            cli_lsp_kill(&(CliLspContextCfg){.lsp = &s_places[at]});
        }
    }
}

static CliLsp *lsp_position_alloc(void)
{
    static embed_atomic_u32 s_started;
    // the hook that ends each server as the pool closes, added once
    static int s_close_hooked;
    if (!s_close_hooked)
    {
        s_close_hooked = platform_at_close(lsp_places_closed);
    }
    CliLsp *lsp = NULL;
    for (unsigned int at = 0u; (lsp == NULL) && (at < CLI_LSP_PLACES); at += 1u)
    {
        lsp = (s_places[at].reserved == 0) ? &s_places[at] : NULL;
    }
    if (lsp != NULL)
    {
        lsp->reserved = 1;
        EMBED_ATOMIC_STORE(&lsp->refs, 1u);
        lsp->number = EMBED_ATOMIC_ADD_32(&s_started, 1u);
    }
    if (lsp != NULL)
    {
        lsp->ended = 0;
        memor.set(&(MemoriaCfg){.dst = &lsp->spawned, .val = 0, .bytes = sizeof(lsp->spawned)});
        lsp->wake = (CliWake)CLI_WAKE_INIT;
        lsp->next = 1ULL;
        memor.set(&(MemoriaCfg){.dst = lsp->waiters, .val = 0, .bytes = sizeof(lsp->waiters)});
        lsp->complaint_size = 0ULL;
        EMBED_ATOMIC_STORE(&lsp->read_state, 0u);
        lsp->capabilities = NULL;
        lsp->capabilities_size = 0ULL;
        // the ring that each message to the server goes out whole on, begun empty. Then the ring of the store that the
        // reader and the callers share, begun empty
        lsp->writes = (CliJobRing)CLI_JOB_RING_INIT(lsp->writes);
        lsp->store = (CliJobRing)CLI_JOB_RING_INIT(lsp->store);
        lsp->input = (CliLspWriter){lsp_input_write, lsp, &lsp->writes};
    }
    return lsp;
}

typedef struct
{
    const char *root;
    const char *options;
    unsigned long long length;
    VerbaLinea *out;
} LspStartCtx;
// the params of `initialize` written into `out`: this process, and the tree by its URI and its folder's name. Also what
// orior can do, the server's own options, and orior's name
EMBED_INLINE void lsp_initialize_params(const LspStartCtx *args)
{
    unsigned long long length = args->length;
    VerbaLinea *out = args->out;
    char uri[CLI_PATH_MAX_LEN * 3u];
    EMBED_CALL(cli_lsp_capacity_path.uri_get, CliLspCapacityPathCfg, .path = args->root, .uri_out = uri,
               .capacity = sizeof(uri));
    embed_word end = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = CLI_POOL_BYTES});
    end = (embed_word)EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = args->root,
                                 .at = end, .set = "/\\");
    embed_word start = end;
    start = (embed_word)EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->root,
                                   .at = start, .set = "/\\");
    mmgr_line_put(out, "{\"processId\":");
    mmgr_line_decimal(out, cli_process_own(), 1u);
    mmgr_line_put(out, ",\"rootUri\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = out, .text = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(out, ",\"workspaceFolders\":[{\"uri\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = out, .text = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(out, ",\"name\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = out,
               .text_bytes = (const unsigned char *)args->root + start, .length = end - start);
    mmgr_line_put(out, "}],\"capabilities\":");
    mmgr_line_put(out, s_capabilities);
    mmgr_line_put(out, ",\"initializationOptions\":");
    mmgr_line_put_n(out, (length > 0ULL) ? args->options : "null", (length > 0ULL) ? length : 4ULL);
    mmgr_line_put(out, ",\"clientInfo\":{\"name\":\"orior\"}}");
}

// the order of two names of the method table, by memor.cmp over the whole width: below 0, 0 or above 0
static int lsp_method_order(const void *left, const void *right)
{
    // Explicit cast narrows the difference of one byte pair, which is in the range of int
    return (int)memor.cmp(&(MemoriaCfg){.src = left, .other = right, .bytes = CLI_LSP_METHOD_LEN});
}

// One table of a server's record. It holds its rows of `width` bytes, `max` rows at most, and the names to copy into
// it with their count. Then it holds the order of its rows, what its rows are for the reason, and where its count goes
typedef struct
{
    char *table;
    unsigned int width;
    unsigned int max;
    const char *const *names;
    unsigned int count;
    int (*order)(const void *left, const void *right);
    const char *rows;
    unsigned int *retained;
    VerbaLinea *err_msg;
} LspTableCtx;

// The names of `args` copied into the table, each zero-filled to its width, and the table sorted once. 1, or 0 with
// why given where the names are past `max`, a name is past its width, or the sort has no room
EMBED_INLINE int lsp_table_read(const LspTableCtx *args)
{
    *args->retained = 0u;
    if (args->count > args->max)
    {
        cli_message_put(&(CliMessageCfg){.id = "lsp-start.server-s-more-than",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"rows"},
                                         .values = (const char *const[]){args->rows},
                                         .count = 1u,
                                         .number_names = (const char *const[]){"max"},
                                         .numbers = (const unsigned long long[]){(unsigned long long)(args->max)},
                                         .number_count = 1u});
        return 0;
    }
    const unsigned long long bytes = (unsigned long long)args->width * args->max;
    memor.set(&(MemoriaCfg){.dst = args->table, .bytes = bytes, .val = 0u});
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const char *const name = args->names[at];
        if (cellul.len(&(CatenaFinitaCfg){.src = name, .cap = args->width}) >= args->width)
        {
            cli_message_put(
                &(CliMessageCfg){.id = "lsp-start.one-server-s-more",
                                 .out = args->err_msg,
                                 .names = (const char *const[]){"rows"},
                                 .values = (const char *const[]){args->rows},
                                 .count = 1u,
                                 .number_names = (const char *const[]){"u"},
                                 .numbers = (const unsigned long long[]){(unsigned long long)(args->width - 1u)},
                                 .number_count = 1u});
            return 0;
        }
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = args->table + ((size_t)at * args->width), .src = name, .cap = args->width});
    }
    if (args->count < 2u)
    {
        *args->retained = args->count;
        return 1;
    }
    char *const room = g_platform_guard->temporary_buf_alloc(bytes, g_cli_servers_owner);
    if (room == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "lsp-start.no-room-sort-server",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"rows"},
                                         .values = (const char *const[]){args->rows},
                                         .count = 1u});
        return 0;
    }
    (void)memor.sort(&(MemoriaCfg){
        .dst = args->table, .scratch = room, .count = args->count, .bytes = args->width, .order = args->order});
    g_platform_guard->buf_release(room, g_cli_servers_owner);
    *args->retained = args->count;
    return 1;
}

CliLsp *cli_lsp_start(const CliLspErrMsgCfg *args)
{
    unsigned int count = args->count;
    CliLspRecvFn recv = args->recv;
    void *context = args->context;
    CliLsp *const lsp = lsp_position_alloc();
    if (lsp == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("lsp-start.no-more-language-servers"));
        return NULL;
    }
    if (!EMBED_CALL(lsp_table_read, LspTableCtx, .table = &lsp->method[0][0], .width = CLI_LSP_METHOD_LEN,
                    .max = CLI_LSP_METHODS, .names = args->methods, .count = args->method_count,
                    .order = lsp_method_order, .rows = "methods", .retained = &lsp->methods, .err_msg = args->err_msg))
    {
        lsp->reserved = 0;
        return NULL;
    }
    lsp->recv = recv;
    lsp->context = context;
    lsp->stopping = 0;
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = lsp->overseen, .src = (args->overseen != NULL) ? args->overseen : "", .cap = sizeof(lsp->overseen)});
    lsp->overseen_role = args->overseen_role;
    EMBED_CALL(cli_lsp_internal.overseen, CliLspCtx, .lsp = lsp, .event = CLI_OVERSEER_CONNECTING);
    lsp->words.count = 0u;
    lsp->words.used = 0u;
    lsp->words.full = 0;
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &lsp->words,
               .word_text = args->program);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &lsp->words,
                   .word_text = args->request[at]);
    }
    // the box's three settings of the folder for temporary files come after the start's own
    const unsigned int settings_given = (args->setting_count < 61u) ? args->setting_count : 61u;
    memor.cpy(&(MemoriaCfg){
        .dst = lsp->settings, .src = args->settings, .bytes = settings_given * sizeof(args->settings[0])});
    // the box is temporary: the child reads it as it starts, and the start gives it back
    CliBox *const box = g_platform_guard->temporary_buf_alloc(sizeof(CliBox), g_cli_servers_owner);
    char name[CLI_NAME_MAX_LEN];
    VerbaLinea named = {name, sizeof(name), 0ULL};
    mmgr_line_put(&named, "server_");
    mmgr_line_decimal(&named, lsp->number, 1u);
    (void)mmgr_line_finish(&named);
    const int boxed =
        (box != NULL) && cli_box_made(args->root, args->program, (lsp->overseen[0] != '\0') ? lsp->overseen : name,
                                      args->more, box, args->err_msg);
    const unsigned int settings_used = settings_given + (boxed ? 3u : 0u);
    if (boxed)
    {
        lsp->settings[settings_given] = (PlatformSetting){"TMPDIR", box->cache};
        lsp->settings[settings_given + 1u] = (PlatformSetting){"TMP", box->cache};
        lsp->settings[settings_given + 2u] = (PlatformSetting){"TEMP", box->cache};
    }
    const int spawned = boxed && EMBED_CALL(cli_words_err_msg_internal.spawn_feed, CliWordsErrMsgCtx,
                                            .spawned = &lsp->spawned, .words = lsp->words.word_text,
                                            .folder = args->root, .settings = lsp->settings, .count = settings_used,
                                            .detached = 1, .confined = 1, .box = &box->box, .err_msg = args->err_msg);
    g_platform_guard->buf_release(box, g_cli_servers_owner);
    if (!spawned)
    {
        EMBED_CALL(cli_lsp_internal.overseen, CliLspCtx, .lsp = lsp, .event = CLI_OVERSEER_FAILED);
        lsp->reserved = 0;
        return NULL;
    }
    EMBED_CALL(cli_lsp_internal.overseen, CliLspCtx, .lsp = lsp, .event = CLI_OVERSEER_SPAWNED);
    EMBED_CALL(cli_lsp_internal.readers_start, CliLspCtx, .lsp = lsp);
    // the params in a cell of the max that they hold: the tree's URI twice, and its folder's name escaped. Also what
    // orior can do, the server's options, and the members around them
    const unsigned long long params_capacity =
        (CLI_PATH_MAX_LEN * 12ULL) + sizeof(s_capabilities) + args->length + 256ULL;
    char *const params_text = g_platform_guard->temporary_buf_alloc(params_capacity, g_cli_servers_owner);
    VerbaLinea params = mmgr_line_over(params_text, params_capacity);
    EMBED_CALL(lsp_initialize_params, LspStartCtx, .root = args->root, .options = args->options, .length = args->length,
               .out = &params);
    CliLspAnswer answer = {NULL, NULL, 0ULL};
    const unsigned long long err_from = args->err_msg->at;
    if (!mmgr_line_ok(&params))
    {
        mmgr_line_put(args->err_msg, cli_message("lsp-start.initialize-parameters-server-too"));
    }
    const int initialized =
        mmgr_line_ok(&params) && EMBED_CALL(cli_lsp_err_msg_length.request, CliLspErrMsgLengthCfg, .lsp = lsp,
                                            .method = "initialize", .params = params.out, .length = params.at,
                                            .wait = CLI_LSP_STARTING, .answer = &answer, .err_msg = args->err_msg);
    g_platform_guard->buf_release(params_text, g_cli_servers_owner);
    if (!initialized)
    {
        // the server gets 200 ms to write why it failed, and the system's wait ends at its end
        LspStartFlag ended = {lsp, 0};
        cli_job_ring_run(&lsp->store, lsp_start_ended_job, &ended);
        if (!ended.flag && (lsp->spawned.process != 0ULL))
        {
            (void)platform_program_ended_within(&lsp->spawned, 200000ULL);
        }
        char complaint[CLI_LSP_COMPLAINT];
        VerbaLinea complaint_line = {complaint, sizeof(complaint), 0ULL};
        EMBED_CALL(cli_lsp_path_out.complaint, CliLspPathOutCfg, .lsp = lsp, .out = &complaint_line);
        if ((complaint_line.at > 0ULL) && (args->err_msg->at > err_from))
        {
            mmgr_line_put(args->err_msg, ": ");
            mmgr_line_put_n(args->err_msg, complaint, complaint_line.at);
        }
        // the failure stands on the dot: the let-go that follows reports no stop
        EMBED_CALL(cli_lsp_internal.overseen, CliLspCtx, .lsp = lsp, .event = CLI_OVERSEER_FAILED);
        cli_job_ring_run(&lsp->store, lsp_start_stopping_job, lsp);
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = lsp);
        return NULL;
    }
    // what the server reported it can do, in a cell of its size
    unsigned long long at = 0ULL;
    unsigned long long size = 0ULL;
    const int has = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = answer.text, .size_value = answer.size,
                               .name = "capabilities", .start = &at, .length_pointer = &size);
    lsp->capabilities_size = has ? size : 4ULL;
    lsp->capabilities = g_platform_guard->movable_buf_alloc(lsp->capabilities_size + 1ULL, g_cli_servers_owner);
    if (lsp->capabilities != NULL)
    {
        const char end = '\0';
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = lsp->capabilities,
                                                                      .offset = 0ULL,
                                                                      .src = has ? answer.text + at : "null",
                                                                      .bytes = lsp->capabilities_size});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = lsp->capabilities, .offset = lsp->capabilities_size, .src = &end, .bytes = 1ULL});
    }
    g_platform_guard->buf_release(answer.message, g_cli_servers_owner);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea unsent = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_lsp_err_msg_length.notify, CliLspErrMsgLengthCfg, .lsp = lsp, .method = "initialized",
                     .params = "{}", .length = 2ULL, .err_msg = &unsent);
    EMBED_CALL(cli_lsp_internal.overseen, CliLspCtx, .lsp = lsp, .event = CLI_OVERSEER_READY);
    return lsp;
}
