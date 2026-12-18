// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dap_start.c: a debug adapter begun. It is a program started for the session, or one that listens at an address,
// connected to. The file dap_within.c begins one that runs in impero
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/machine/net.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/debug/dap_internal.h"
#include "../../../../includes/command_line/command_line_base_calls.h"

// how long an adapter that listens at an address has to take the connection, in milliseconds
#define CLI_DAP_CONNECTING 5000u

// `size` bytes written whole to the adapter program's input, or to the adapter's connection
static int start_pipe(const SinkBytesSizeCfg *args)
{
    const void *bytes = args->bytes;
    unsigned long long size = args->size;
    return EMBED_CALL(pipe_handle_internal.spawn_write, PipeHandleCtx,
                      .pipe_handle = ((Dap *)args->sink)->spawned.in, .bytes = bytes, .size = size);
}

static int start_send(const SinkBytesSizeCfg *args)
{
    const void *bytes = args->bytes;
    unsigned long long size = args->size;
    return EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = &((Dap *)args->sink)->socket,
                      .bytes = bytes, .size = size);
}

// a piece of what the adapter program writes, or of what comes over the adapter's connection, read
static unsigned long long start_piped_read(const SourcePieceCapacityCfg *args)
{
    char *piece = args->piece;
    unsigned long long capacity = args->capacity;
    return EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                      .pipe_handle = ((Dap *)args->source)->spawned.out, .piece = piece, .capacity = capacity);
}

static unsigned long long start_receive(const SourcePieceCapacityCfg *args)
{
    unsigned long long capacity = args->capacity;
    const long long count =
        EMBED_CALL(capacity_internal.socket_some, CapacityCtx, .sock = &((Dap *)args->source)->socket,
                   .bytes_out = args->piece, .capacity = capacity);
    return (count > 0LL) ? (unsigned long long)count : 0ULL;
}

typedef struct
{
    Dap *dap;
    unsigned long long (*read)(const SourcePieceCapacityCfg *args);
} DapStartCtx;
// an adapter's reader made to read from `read`
EMBED_INLINE void start_reader(const DapStartCtx *args)
{
    unsigned long long (*read)(const SourcePieceCapacityCfg *) = args->read;
    args->dap->reader.read = read;
    args->dap->reader.source = args->dap;
    args->dap->reader.start = 0ULL;
    args->dap->reader.end = 0ULL;
}

Dap *dap_start(const DapProgramCfg *args)
{
    unsigned int count = args->count;
    int ends_program = args->ends_program;
    DapEventFn emit = args->emit;
    void *context = args->context;
    Dap *const dap = dap_position_alloc();
    if (dap == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("dap-start.no-more-debug-adapters"));
        return NULL;
    }
    dap->type = DAP_PROGRAM;
    dap->ends_program = ends_program;
    dap->emit = emit;
    dap->context = context;
    dap->words.count = 0u;
    dap->words.used = 0u;
    dap->words.full = 0;
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &dap->words,
               .word_text = args->program);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &dap->words,
                   .word_text = args->request[at]);
    }
    memor.cpy(&(MemoriaCfg){.dst = dap->path,
                            .src = args->path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
    const PlatformSetting settings[1] = {{"PATH", dap->path}};
    if (!EMBED_CALL(words_err_msg_internal.spawn_feed, WordsErrMsgCtx, .spawned = &dap->spawned,
                    .words = dap->words.word_text, .folder = args->folder, .settings = settings, .count = 1u,
                    .detached = 1, .err_msg = args->err_msg))
    {
        dap->reserved = 0;
        return NULL;
    }
    // the ring that each message to the adapter goes out whole on, begun empty
    dap->writes = (JobRing)JOB_RING_INIT(dap->writes);
    dap->input = (LspWriter){start_pipe, dap, &dap->writes};
    EMBED_CALL(start_reader, DapStartCtx, .dap = dap, .read = start_piped_read);
    EMBED_CALL(dap_internal.readers_start, DebugDapCtx, .dap = dap, .complaints = 1);
    return dap;
}

Dap *dap_connect(const DapEndsProgramCfg *args)
{
    int ends_program = args->ends_program;
    DapEventFn emit = args->emit;
    void *context = args->context;
    char address[PATH_MAX_LEN];
    VerbaLinea address_line = {address, sizeof(address), 0ULL};
    mmgr_line_put(&address_line, args->host);
    mmgr_line_ch(&address_line, ':');
    mmgr_line_decimal(&address_line, args->port, 1u);
    mmgr_line_finish(&address_line);
    if (!EMBED_CALL(net_address.reach, NetAddressCfg, .address = address,
                    .purpose = command_line_message("dap-start.debug-adapter"), .err_msg = args->err_msg))
    {
        return NULL;
    }
    Dap *const dap = dap_position_alloc();
    if (dap == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("dap-start.no-more-debug-adapters"));
        return NULL;
    }
    if (!EMBED_CALL(err_msg_internal.socket_connected_within, ErrMsgCtx, .sock_out = &dap->socket,
                    .host = args->host, .port = args->port, .milliseconds = CLI_DAP_CONNECTING,
                    .err_msg = args->err_msg))
    {
        dap->reserved = 0;
        return NULL;
    }
    dap->type = DAP_SOCKET;
    dap->ends_program = ends_program;
    dap->emit = emit;
    dap->context = context;
    // the ring that each message to the adapter goes out whole on, begun empty
    dap->writes = (JobRing)JOB_RING_INIT(dap->writes);
    dap->input = (LspWriter){start_send, dap, &dap->writes};
    EMBED_CALL(start_reader, DapStartCtx, .dap = dap, .read = start_receive);
    EMBED_CALL(dap_internal.readers_start, DebugDapCtx, .dap = dap, .complaints = 0);
    return dap;
}
