// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dap.h: a client of a debug adapter, such as lldb-dap, gdb's or debugpy's, over its input and output. Each message is
// a Content-Length header and a JSON body, as the Debug Adapter Protocol frames them. A language server uses the same
// frames.
//
// A response that names the sequence number of a request answers it. An event goes to the function that the adapter
// started with. The adapter is a program started for the session, or one that listens at an address that the client
// connects to. It can also run in impero itself, with the same frames. The client refuses a request from the adapter,
// such as one to run the program in a terminal. The adapter then runs it itself (dap.c, dap_start.c, dap_waiters.c).
#ifndef DAP_H
#define DAP_H
#include "../command_line/command_line_base.h"
#include "../servers/lsp.h"
#include "embed_dispatch_layout.h"

typedef struct DapProgramCfg DapProgramCfg;
typedef struct DapErrMsgCfg DapErrMsgCfg;
typedef struct DapEndsProgramCfg DapEndsProgramCfg;
typedef struct DapErrMsgCommandCfg DapErrMsgCommandCfg;
typedef struct DapErrMsgCommandSeqCfg DapErrMsgCommandSeqCfg;
typedef struct DapEmitCfg DapEmitCfg;
typedef struct DapMessageCfg DapMessageCfg;
typedef struct DapCfg DapCfg;

// the max adapters open at once, and the requests that wait on answers at once
#define DAPS_MAX 4u
#define DAP_WAITERS 16u

// A debug adapter a session connects to
typedef struct Dap Dap;

// an event from the adapter: its name and `size` bytes of its body as JSON
typedef void (*DapEventFn)(void *context, const char *event, const char *body, unsigned long long size);

typedef struct
{
    void *context;
    Dap *dap;
    const char *request;
    unsigned long long size;
} DapServeCfg;

// an adapter that runs in orior. Given `size` bytes of a request, it sends the client a message with dap_send. It
// passes itself a message of its own with dap_itself. It reports whether it goes on
typedef int (*DapServe)(const DapServeCfg *args);

// `program` started as the adapter with `args`, `count` of them, in `folder`, with its PATH `path`. `emit` takes its
// events. Where `ends_program`, the end of the session ends the program. The call references it once for its starter.
// Or NULL, with why (dap_start.c)
Dap *dap_start(const DapProgramCfg *args);
// a connection to the adapter that listens at `host`:`port`, within 5 s. The call references it once for its starter.
// Or NULL, with why (dap_start.c)
Dap *dap_connect(const DapEndsProgramCfg *args);
// an adapter that runs in impero, started on a thread of its own, with each request passed to `serve`. The call
// references it once for its starter. Or NULL, with why (dap_within.c)
Dap *dap_within(const DapEmitCfg *args);
// the adapter referenced once more (dap.c)
void dap_ref(const DapCfg *args);
// a reference given back. The last one ends the adapter
void dap_unref(const DapCfg *args);

// what an adapter in impero sends to the client, `size` bytes of a message's JSON. 1, or 0 where it could not, as where
// the client let it go (dap_within.c)
int dap_send(const DapMessageCfg *args);
// what an adapter in impero passes itself, the same way
int dap_itself(const DapMessageCfg *args);

// a request of `command` sent, with `length` bytes of JSON arguments, an empty object for none. Its sequence number
// goes into `seq`. 1, or 0 with why (dap.c)
int dap_on_send(const DapErrMsgCommandCfg *args);
// the answer to the request waited for up to `wait` milliseconds, and passed over in `answer`. The caller gives its
// message back to g_debug_owner. NULL where the request failed. It answers as dap_on_send does
int dap_wait(const DapErrMsgCommandSeqCfg *args);
// the two calls above in turn. It answers as dap_on_send does
int dap_request(const DapErrMsgCfg *args);
// whether the request of sequence number `seq` has its answer. The call does not wait, and the answer stays awaited
// after it. 1 where the request succeeded, 0 with why where it failed, and -1 where it has none yet (dap_waiters.c)
int debug_dap_answer(const DapErrMsgCommandSeqCfg *args);
// the request let go of. The call passes over its answer when it comes
void dap_forgotten(const DapErrMsgCommandSeqCfg *args);
// the last line that the adapter wrote to its errors, which reports why where it stops (dap.c)
void dap_complaint(const DapCfg *args);
// a request to the adapter to end the program, or to let go of one that it attached to, and to end itself. The call
// ends it where it does not
void dap_stop(const DapCfg *args);

struct DapProgramCfg
{
    const char *program;
    const char *const *request;
    unsigned int count;
    const char *folder;
    const char *path;
    int ends_program;
    DapEventFn emit;
    void *context;
    VerbaLinea *err_msg;
};

struct DapErrMsgCfg
{
    VerbaLinea *err_msg;
    Dap *dap;
    const char *command;
    const char *arguments;
    unsigned long long length;
    unsigned long long wait;
    LspAnswer *answer;
};

struct DapEndsProgramCfg
{
    int ends_program;
    DapEventFn emit;
    void *context;
    VerbaLinea *err_msg;
    const char *host;
    unsigned int port;
};

struct DapErrMsgCommandCfg
{
    VerbaLinea *err_msg;
    Dap *dap;
    const char *command;
    const char *arguments;
    unsigned long long length;
    unsigned long long *seq_pointer;
};

struct DapErrMsgCommandSeqCfg
{
    VerbaLinea *err_msg;
    Dap *dap;
    const char *command;
    unsigned long long seq;
    unsigned long long wait;
    LspAnswer *answer;
};

struct DapEmitCfg
{
    DapEventFn emit;
    void *context;
    VerbaLinea *err_msg;
    DapServe serve;
    void *serve_context;
};

struct DapMessageCfg
{
    Dap *dap;
    const char *message;
    unsigned long long size;
};

struct DapCfg
{
    Dap *dap;
    VerbaLinea *out;
};

typedef struct
{
    Dap *(*start)(const DapProgramCfg *args);
} DapProgramNs;
EMBED_TABLE_LAYOUT(DapProgramNs, start);
EMBED_TABLE_STORAGE DapProgramNs dap_program EMBED_UNUSED = {
    .start = dap_start,
};

typedef struct
{
    Dap *(*connect)(const DapEndsProgramCfg *args);
} DapEndsProgramNs;
EMBED_TABLE_LAYOUT(DapEndsProgramNs, connect);
EMBED_TABLE_STORAGE DapEndsProgramNs dap_ends_program EMBED_UNUSED = {
    .connect = dap_connect,
};

typedef struct
{
    Dap *(*within)(const DapEmitCfg *args);
} DapEmitNs;
EMBED_TABLE_LAYOUT(DapEmitNs, within);
EMBED_TABLE_STORAGE DapEmitNs dap_emit EMBED_UNUSED = {
    .within = dap_within,
};

typedef struct
{
    void (*ref)(const DapCfg *args);
    void (*unref)(const DapCfg *args);
    void (*complaint)(const DapCfg *args);
    void (*stop)(const DapCfg *args);
} DapNsTable;
EMBED_TABLE_LAYOUT(DapNsTable, ref, unref, complaint, stop);
EMBED_TABLE_STORAGE DapNsTable debug_dap EMBED_UNUSED = {
    .ref = dap_ref,
    .unref = dap_unref,
    .complaint = dap_complaint,
    .stop = dap_stop,
};

typedef struct
{
    int (*send)(const DapMessageCfg *args);
    int (*itself)(const DapMessageCfg *args);
} DapMessageNs;
EMBED_TABLE_LAYOUT(DapMessageNs, send, itself);
EMBED_TABLE_STORAGE DapMessageNs dap_message EMBED_UNUSED = {
    .send = dap_send,
    .itself = dap_itself,
};

typedef struct
{
    int (*send)(const DapErrMsgCommandCfg *args);
} DapErrMsgCommandNs;
EMBED_TABLE_LAYOUT(DapErrMsgCommandNs, send);
EMBED_TABLE_STORAGE DapErrMsgCommandNs dap_err_msg_command EMBED_UNUSED = {
    .send = dap_on_send,
};

typedef struct
{
    int (*wait)(const DapErrMsgCommandSeqCfg *args);
    int (*answer)(const DapErrMsgCommandSeqCfg *args);
    void (*forgotten)(const DapErrMsgCommandSeqCfg *args);
} DapErrMsgCommandSeqNs;
EMBED_TABLE_LAYOUT(DapErrMsgCommandSeqNs, wait, answer, forgotten);
EMBED_TABLE_STORAGE DapErrMsgCommandSeqNs dap_err_msg_command_seq EMBED_UNUSED = {
    .wait = dap_wait,
    .answer = debug_dap_answer,
    .forgotten = dap_forgotten,
};

typedef struct
{
    int (*request)(const DapErrMsgCfg *args);
} DapErrMsgNs;
EMBED_TABLE_LAYOUT(DapErrMsgNs, request);
EMBED_TABLE_STORAGE DapErrMsgNs dap_err_msg EMBED_UNUSED = {
    .request = dap_request,
};

#endif
