// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter.h: Jupyter's kernels, in each language that the machine has one for. The file finds them where Jupyter
// keeps their specs, and in the Pythons that impero finds. It starts each with a connection file of orior's. It speaks
// with each through Jupyter's message protocol over ZMTP, and the key of the kernel signs each message.
//
// The file reads the specs of kernels in Jupyter's order, and the first of a name wins. The order is the folders that
// JUPYTER_PATH names, the user's own Jupyter folder, the folder of each Python, and the system's. A Python that impero
// finds with ipykernel and no spec of its own is a kernel too. The list shows a Python with no ipykernel, with the
// line that installs it.
//
// An interrupt reaches a kernel as its spec asks: by a message on its control socket, or else by SIGINT. On Windows
// it reaches the kernel by the event that ipykernel waits on. The program impero makes that event, and names it in
// JPY_INTERRUPT_EVENT as it starts the kernel. The file ends a kernel that does not stop when asked (jupyter.c,
// jupyter_folders.c, jupyter_specs.c, jupyter_readers.c, jupyter_requests.c, jupyter_wire.c, jupyter_debug.c)
#ifndef JUPYTER_H
#define JUPYTER_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliJupyterErrMsgCfg CliJupyterErrMsgCfg;
typedef struct CliJupyterErrMsgKernelCfg CliJupyterErrMsgKernelCfg;
typedef struct CliJupyterErrMsgKernelLengthCfg CliJupyterErrMsgKernelLengthCfg;
typedef struct CliJupyterSpecCfg CliJupyterSpecCfg;
typedef struct CliJupyterErrMsgKernelFileCfg CliJupyterErrMsgKernelFileCfg;
typedef struct CliJupyterNameCfg CliJupyterNameCfg;
typedef struct CliJupyterCfg CliJupyterCfg;
typedef struct CliJupyterOutCfg CliJupyterOutCfg;

// the max kernels that run at once, and the max words and settings of a spec. Also the bytes of its texts, the place
// of a text that a spec does not give, and the longest id of a message
#define CLI_KERNELS_MAX 4u
#define CLI_KERNEL_WORDS 64u
#define CLI_KERNEL_SETTINGS 64u
#define CLI_KERNEL_TEXT (1u << 16u)
#define CLI_KERNEL_NONE 0xffffffffu
#define CLI_KERNEL_ID 96u

// A kernel that a notebook can run on: the places in `text` of its name, the name that the page shows, its language and
// its words. Also the way to interrupt it, the names and values of its environment, and the folder of its spec, which
// `{resource_dir}` in its words names. Also the line that installs what it lacks, CLI_KERNEL_NONE where it lacks
// nothing
typedef struct
{
    unsigned int name;
    unsigned int display_name;
    unsigned int language;
    unsigned int argv[CLI_KERNEL_WORDS];
    unsigned int argv_count;
    unsigned int interrupt_mode;
    unsigned int env_name[CLI_KERNEL_SETTINGS];
    unsigned int env_value[CLI_KERNEL_SETTINGS];
    unsigned int env_count;
    unsigned int folder;
    unsigned int install;
    char text[CLI_KERNEL_TEXT];
    unsigned int used;
    int full;
} CliKernelSpec;

// A running kernel and the sockets impero communicates with it on
typedef struct CliKernel CliKernel;

// what a kernel sent, as the page reads a message, `{"channel", "msg_type", "msg_id", "parent", "content"}`, passed to
// whoever started it, on a thread of the kernel's own
typedef void (*CliKernelRecvFn)(const CliKernelRecvCfg *args);

// every kernel of the machine, each name once, in Jupyter's order, as a JSON array of specs. Also the first of them
// with the name `name`, into `spec`: 1, or 0 where there is none (jupyter_specs.c)
void cli_jupyter_specs_write(const CliJupyterOutCfg *args);
int cli_jupyter_spec_by_name(const CliJupyterNameCfg *args);

// the kernel `spec`, started in `folder`. Each message that it publishes, and each reply to no request, goes to `recv`.
// The call gives the kernel, with one reference for its starter, once it answers that it is ready, or NULL with why.
// Also one more reference to the kernel, for as long as a caller uses it. Also a reference given back: the last one
// lets the kernel go, after its threads end. The name that it shows (jupyter.c)
CliKernel *cli_jupyter_start(const CliJupyterSpecCfg *args);
void cli_jupyter_ref(const CliJupyterErrMsgKernelFileCfg *args);
void cli_jupyter_free(const CliJupyterErrMsgKernelFileCfg *args);
const char *cli_jupyter_display_name(const CliJupyterCfg *args);

// a request of `msg_type` with `length` bytes of JSON `content`, on the "shell" or the "control" socket. Its id goes
// into `id`, with room for CLI_KERNEL_ID. The same, with a wait of up to `wait` milliseconds for its reply, which goes
// into `reply` as the page reads a message. Code that the kernel runs, its id into `id`, which its output and its reply
// carry as their parent. Each gives 1, or 0 with why (jupyter_requests.c)
int cli_jupyter_send(const CliJupyterErrMsgKernelCfg *args);
int cli_jupyter_request(const CliJupyterErrMsgCfg *args);
int cli_jupyter_execute(const CliJupyterErrMsgKernelLengthCfg *args);

// an interrupt of what the kernel runs, as its spec asks: 1, or 0 with why. Whether its process still runs. A request
// that the kernel stop, and the end of its process where it does not stop within `wait` milliseconds. The return
// tells whether the call had to end it (jupyter_requests.c)
int cli_jupyter_interrupt(const CliJupyterErrMsgKernelFileCfg *args);
int cli_jupyter_alive(const CliJupyterErrMsgCfg *args);
int cli_jupyter_stop(const CliJupyterErrMsgCfg *args);

// the next run of the code of the file at `file`, ready for the debugger under the name of that file. The debugger
// waits in the process of the kernel from the first request on. Its port goes into `port`. 1, or 0 with why
// (jupyter_debug.c)
int cli_jupyter_debug_next(const CliJupyterErrMsgKernelFileCfg *args);

struct CliJupyterErrMsgCfg
{
    VerbaLinea *err_msg;
    CliKernel *kernel;
    const char *channel;
    const char *msg_type;
    const char *content;
    unsigned long long length;
    unsigned long long wait;
    VerbaLinea *reply;
};

struct CliJupyterErrMsgKernelCfg
{
    VerbaLinea *err_msg;
    CliKernel *kernel;
    const char *channel;
    const char *msg_type;
    const char *content;
    unsigned long long length;
    char *id;
};

struct CliJupyterErrMsgKernelLengthCfg
{
    VerbaLinea *err_msg;
    CliKernel *kernel;
    unsigned long long length;
    char *id;
    const char *code;
};

struct CliJupyterSpecCfg
{
    const CliKernelSpec *spec_read;
    const char *folder;
    CliKernelRecvFn recv;
    void *context;
    VerbaLinea *err_msg;
};

struct CliJupyterErrMsgKernelFileCfg
{
    VerbaLinea *err_msg;
    CliKernel *kernel;
    const char *file;
    unsigned int *port;
};

struct CliJupyterNameCfg
{
    const char *name;
    CliKernelSpec *spec;
};

struct CliJupyterCfg
{
    const CliKernel *kernel_read;
};

struct CliJupyterOutCfg
{
    VerbaLinea *out;
};

typedef struct
{
    void (*specs_write)(const CliJupyterOutCfg *args);
} CliJupyterOutNs;
EMBED_TABLE_LAYOUT(CliJupyterOutNs, specs_write);
EMBED_TABLE_STORAGE CliJupyterOutNs cli_jupyter_out EMBED_UNUSED = {
    .specs_write = cli_jupyter_specs_write,
};

typedef struct
{
    int (*spec_by_name)(const CliJupyterNameCfg *args);
} CliJupyterNameNs;
EMBED_TABLE_LAYOUT(CliJupyterNameNs, spec_by_name);
EMBED_TABLE_STORAGE CliJupyterNameNs cli_jupyter_name EMBED_UNUSED = {
    .spec_by_name = cli_jupyter_spec_by_name,
};

typedef struct
{
    CliKernel *(*start)(const CliJupyterSpecCfg *args);
} CliJupyterSpecNsTable;
EMBED_TABLE_LAYOUT(CliJupyterSpecNsTable, start);
EMBED_TABLE_STORAGE CliJupyterSpecNsTable cli_jupyter_spec EMBED_UNUSED = {
    .start = cli_jupyter_start,
};

typedef struct
{
    void (*ref)(const CliJupyterErrMsgKernelFileCfg *args);
    void (*free)(const CliJupyterErrMsgKernelFileCfg *args);
    int (*interrupt)(const CliJupyterErrMsgKernelFileCfg *args);
    int (*debug_next)(const CliJupyterErrMsgKernelFileCfg *args);
} CliJupyterErrMsgKernelFileNs;
EMBED_TABLE_LAYOUT(CliJupyterErrMsgKernelFileNs, ref, free, interrupt, debug_next);
EMBED_TABLE_STORAGE CliJupyterErrMsgKernelFileNs cli_jupyter_err_msg_kernel_file EMBED_UNUSED = {
    .ref = cli_jupyter_ref,
    .free = cli_jupyter_free,
    .interrupt = cli_jupyter_interrupt,
    .debug_next = cli_jupyter_debug_next,
};

typedef struct
{
    const char *(*display_name)(const CliJupyterCfg *args);
} CliJupyterNs;
EMBED_TABLE_LAYOUT(CliJupyterNs, display_name);
EMBED_TABLE_STORAGE CliJupyterNs cli_jupyter EMBED_UNUSED = {
    .display_name = cli_jupyter_display_name,
};

typedef struct
{
    int (*send)(const CliJupyterErrMsgKernelCfg *args);
} CliJupyterErrMsgKernelNs;
EMBED_TABLE_LAYOUT(CliJupyterErrMsgKernelNs, send);
EMBED_TABLE_STORAGE CliJupyterErrMsgKernelNs cli_jupyter_err_msg_kernel EMBED_UNUSED = {
    .send = cli_jupyter_send,
};

typedef struct
{
    int (*request)(const CliJupyterErrMsgCfg *args);
    int (*alive)(const CliJupyterErrMsgCfg *args);
    int (*stop)(const CliJupyterErrMsgCfg *args);
} CliJupyterErrMsgNs;
EMBED_TABLE_LAYOUT(CliJupyterErrMsgNs, request, alive, stop);
EMBED_TABLE_STORAGE CliJupyterErrMsgNs cli_jupyter_err_msg EMBED_UNUSED = {
    .request = cli_jupyter_request,
    .alive = cli_jupyter_alive,
    .stop = cli_jupyter_stop,
};

typedef struct
{
    int (*execute)(const CliJupyterErrMsgKernelLengthCfg *args);
} CliJupyterErrMsgKernelLengthNs;
EMBED_TABLE_LAYOUT(CliJupyterErrMsgKernelLengthNs, execute);
EMBED_TABLE_STORAGE CliJupyterErrMsgKernelLengthNs cli_jupyter_err_msg_kernel_length EMBED_UNUSED = {
    .execute = cli_jupyter_execute,
};

#endif
