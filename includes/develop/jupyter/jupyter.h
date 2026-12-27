// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter.h: Jupyter's kernels, in each language that the machine has one for. The file finds them where Jupyter
// keeps their specs, and in the Pythons that the program finds. It starts each with a connection file of orior's. It
// speaks with each through Jupyter's message protocol over ZMTP, and the key of the kernel signs each message.
//
// The file reads the specs of kernels in Jupyter's order, and the first of a name wins. The order is the folders that
// JUPYTER_PATH names, the user's own Jupyter folder, the folder of each Python, and the system's. A Python that the
// program finds with ipykernel and no spec of its own is a kernel too. The list shows a Python with no ipykernel, with
// the line that installs it.
//
// An interrupt reaches a kernel as its spec asks: by a message on its control socket, or else by SIGINT. On Windows
// it reaches the kernel by the event that ipykernel waits on. The program makes that event, and names it in
// JPY_INTERRUPT_EVENT as it starts the kernel. The file ends a kernel that does not stop when asked (jupyter.c,
// jupyter_folders.c, jupyter_specs.c, jupyter_readers.c, jupyter_requests.c, jupyter_wire.c, jupyter_debug.c)
#ifndef JUPYTER_H
#define JUPYTER_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"
#include "jupyter_calls.h"

typedef struct JupyterErrMsgCfg JupyterErrMsgCfg;
typedef struct JupyterErrMsgKernelCfg JupyterErrMsgKernelCfg;
typedef struct JupyterErrMsgKernelLengthCfg JupyterErrMsgKernelLengthCfg;
typedef struct JupyterSpecCfg JupyterSpecCfg;
typedef struct JupyterErrMsgKernelFileCfg JupyterErrMsgKernelFileCfg;
typedef struct JupyterNameCfg JupyterNameCfg;
typedef struct JupyterCfg JupyterCfg;
typedef struct JupyterOutCfg JupyterOutCfg;

// every kernel of the machine, each name once, in Jupyter's order, as a JSON array of specs. Also the first of them
// with the name `name`, into `spec`: 1, or 0 where there is none (jupyter_specs.c)
void jupyter_specs_write(const JupyterOutCfg *args);
int jupyter_spec_by_name(const JupyterNameCfg *args);

// the kernel `spec`, started in `folder`. Each message that it publishes, and each reply to no request, goes to `recv`.
// The call gives the kernel, with one reference for its starter, once it answers that it is ready, or EMBED_NULL with
// why. Also one more reference to the kernel, for as long as a caller uses it. Also a reference given back: the last
// one lets the kernel go, after its threads end. The name that it shows (jupyter.c)
JupyterKernel *jupyter_start(const JupyterSpecCfg *args);
void jupyter_ref(const JupyterErrMsgKernelFileCfg *args);
void jupyter_free(const JupyterErrMsgKernelFileCfg *args);
const char *jupyter_display_name(const JupyterCfg *args);

// a request of `msg_type` with `length` bytes of JSON `content`, on the "shell" or the "control" socket. Its id goes
// into `id`, with room for KERNEL_ID. The same, with a wait of up to `wait` milliseconds for its reply, which goes
// into `reply` as the page reads a message. Code that the kernel runs, its id into `id`, which its output and its reply
// carry as their parent. Each gives 1, or 0 with why (jupyter_requests.c)
int jupyter_send(const JupyterErrMsgKernelCfg *args);
int jupyter_request(const JupyterErrMsgCfg *args);
int jupyter_execute(const JupyterErrMsgKernelLengthCfg *args);

// an interrupt of what the kernel runs, as its spec asks: 1, or 0 with why. Whether its process still runs. A request
// that the kernel stop, and the end of its process where it does not stop within `wait` milliseconds. The return
// tells whether the call had to end it (jupyter_requests.c)
int jupyter_interrupt(const JupyterErrMsgKernelFileCfg *args);
int jupyter_alive(const JupyterErrMsgCfg *args);
int jupyter_stop(const JupyterErrMsgCfg *args);

// the next run of the code of the file at `file`, ready for the debugger under the name of that file. The debugger
// waits in the process of the kernel from the first request on. Its port goes into `port`. 1, or 0 with why
// (jupyter_debug.c)
int jupyter_debug_next(const JupyterErrMsgKernelFileCfg *args);

struct JupyterErrMsgCfg
{
    VerbaLinea *err_msg;
    JupyterKernel *kernel;
    const char *channel;
    const char *msg_type;
    const char *content;
    unsigned long long length;
    unsigned long long wait;
    VerbaLinea *reply;
};

struct JupyterErrMsgKernelCfg
{
    VerbaLinea *err_msg;
    JupyterKernel *kernel;
    const char *channel;
    const char *msg_type;
    const char *content;
    unsigned long long length;
    char *id;
};

struct JupyterErrMsgKernelLengthCfg
{
    VerbaLinea *err_msg;
    JupyterKernel *kernel;
    unsigned long long length;
    char *id;
    const char *code;
};

struct JupyterSpecCfg
{
    const KernelSpec *spec_read;
    const char *folder;
    KernelRecvFn recv;
    void *context;
    VerbaLinea *err_msg;
};

struct JupyterErrMsgKernelFileCfg
{
    VerbaLinea *err_msg;
    JupyterKernel *kernel;
    const char *file;
    unsigned int *port;
};

struct JupyterNameCfg
{
    const char *name;
    KernelSpec *spec;
};

struct JupyterCfg
{
    const JupyterKernel *kernel_read;
};

struct JupyterOutCfg
{
    VerbaLinea *out;
};

typedef struct
{
    void (*specs_write)(const JupyterOutCfg *args);
} JupyterOutNs;
EMBED_TABLE_LAYOUT(JupyterOutNs, specs_write);
EMBED_TABLE_STORAGE JupyterOutNs jupyter_out EMBED_UNUSED = {
    .specs_write = jupyter_specs_write,
};

typedef struct
{
    int (*spec_by_name)(const JupyterNameCfg *args);
} JupyterNameNs;
EMBED_TABLE_LAYOUT(JupyterNameNs, spec_by_name);
EMBED_TABLE_STORAGE JupyterNameNs jupyter_name EMBED_UNUSED = {
    .spec_by_name = jupyter_spec_by_name,
};

typedef struct
{
    JupyterKernel *(*start)(const JupyterSpecCfg *args);
} JupyterSpecNsTable;
EMBED_TABLE_LAYOUT(JupyterSpecNsTable, start);
EMBED_TABLE_STORAGE JupyterSpecNsTable jupyter_spec EMBED_UNUSED = {
    .start = jupyter_start,
};

typedef struct
{
    void (*ref)(const JupyterErrMsgKernelFileCfg *args);
    void (*free)(const JupyterErrMsgKernelFileCfg *args);
    int (*interrupt)(const JupyterErrMsgKernelFileCfg *args);
    int (*debug_next)(const JupyterErrMsgKernelFileCfg *args);
} JupyterErrMsgKernelFileNs;
EMBED_TABLE_LAYOUT(JupyterErrMsgKernelFileNs, ref, free, interrupt, debug_next);
EMBED_TABLE_STORAGE JupyterErrMsgKernelFileNs jupyter_err_msg_kernel_file EMBED_UNUSED = {
    .ref = jupyter_ref,
    .free = jupyter_free,
    .interrupt = jupyter_interrupt,
    .debug_next = jupyter_debug_next,
};

typedef struct
{
    const char *(*display_name)(const JupyterCfg *args);
} JupyterNs;
EMBED_TABLE_LAYOUT(JupyterNs, display_name);
EMBED_TABLE_STORAGE JupyterNs jupyter EMBED_UNUSED = {
    .display_name = jupyter_display_name,
};

typedef struct
{
    int (*send)(const JupyterErrMsgKernelCfg *args);
} JupyterErrMsgKernelNs;
EMBED_TABLE_LAYOUT(JupyterErrMsgKernelNs, send);
EMBED_TABLE_STORAGE JupyterErrMsgKernelNs jupyter_err_msg_kernel EMBED_UNUSED = {
    .send = jupyter_send,
};

typedef struct
{
    int (*request)(const JupyterErrMsgCfg *args);
    int (*alive)(const JupyterErrMsgCfg *args);
    int (*stop)(const JupyterErrMsgCfg *args);
} JupyterErrMsgNs;
EMBED_TABLE_LAYOUT(JupyterErrMsgNs, request, alive, stop);
EMBED_TABLE_STORAGE JupyterErrMsgNs jupyter_err_msg EMBED_UNUSED = {
    .request = jupyter_request,
    .alive = jupyter_alive,
    .stop = jupyter_stop,
};

typedef struct
{
    int (*execute)(const JupyterErrMsgKernelLengthCfg *args);
} JupyterErrMsgKernelLengthNs;
EMBED_TABLE_LAYOUT(JupyterErrMsgKernelLengthNs, execute);
EMBED_TABLE_STORAGE JupyterErrMsgKernelLengthNs jupyter_err_msg_kernel_length EMBED_UNUSED = {
    .execute = jupyter_execute,
};

#endif
