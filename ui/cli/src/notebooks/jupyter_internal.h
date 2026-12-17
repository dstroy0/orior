// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter_internal.h: what the kernel sources share. That is the kernels that run, each with its sockets, its readers
// and the requests that wait on replies. Also the wire: keys, ids, frames signed and messages read back
#ifndef JUPYTER_INTERNAL_H
#define JUPYTER_INTERNAL_H
#include "../../../../includes/jupyter/jupyter_calls.h"
#include "../text/json_tree.h"
#include "../toolchains/toolchains.h"
#include "embed_dispatch_layout.h"
#include "jupyter.h"
#include "zmtp.h"
#include "../command_line/cli_internal.h"

// the max bytes of content that a request of impero carries. Also how long the code waits for a kernel's readers when
// it lets the kernel go, in milliseconds
#define CLI_KERNEL_CONTENT (1u << 20u)
#define CLI_KERNEL_READERS_WAIT 5000ULL

// `run` with `context` run as one job of the kernels, which count references and take places in jobs. Each kernel is
// one of CLI_KERNELS_MAX fixed places with its wire buffers and its shell queue. A kernel takes its place as it
// starts, and the place goes free as its last reference goes (jupyter.c)
void cli_kernel_run(void (*run)(void *context), void *context);

// a text of a spec by its place, "" for none (jupyter_specs.c)
const char *cli_kernel_text(const CliJupyterSpecCtx *args);

// the max folders that the code reads Jupyter's data from, and the max Pythons that it finds
#define CLI_KERNEL_FOLDERS 64u
#define CLI_KERNEL_PYTHONS 8u

// the reader `at` of the kernel's started on a thread of its own, counted while it reads (jupyter_readers.c)
void cli_kernel_reader_start(const CliJupyterAtCtx *args);

// the kernel's process ended where it runs, and waited on. On Windows the code ends the whole tree, since a kernel's
// own children would outlive it, and elsewhere it ends the process (jupyter_requests.c)
void cli_kernel_end(const CliJupyterAtCtx *args);
// the kernel's connection file and interrupt event, let go (jupyter_requests.c)
void cli_kernel_forgotten(const CliJupyterAtCtx *args);

// a key that no other process can guess, 64 hex digits, into `key`, sized for 65 (jupyter_wire.c)
void cli_kernel_key_init(const CliJupyterKeyCtx *args);
// the next of the numbers that the code makes ids and connection files with, from 1 (jupyter_wire.c)
unsigned long long cli_kernel_next(void);
// an id made of the session and the next number, into `id`, sized for CLI_KERNEL_ID (jupyter_wire.c)
void cli_kernel_id_init(const CliJupyterSessionCtx *args);
// the time now, written as Jupyter's headers write it, in UTC to the microsecond (jupyter_wire.c)
void cli_kernel_now_write(const CliJupyterOutCtx *args);

// a message of `msg_type` with `length` bytes of JSON content, signed and sent whole on `socket` in a job of the wire.
// Its header carries `id`. On the shell, the code queues it where a request is in flight there. Returns 1, or 0 where
// the connection failed or the cells cannot meet it (jupyter_wire.c)
int cli_kernel_frames_send(const CliJupyterKernelCtx *args);
// the reply to `parent`, received on the shell. Where the request in flight there is `parent`'s, that request ends, and
// the code sends the next queued one (jupyter_wire.c)
void cli_kernel_shell_answer(const CliJupyterKernelParentCtx *args);
// a message's frames read back, past the routing frames before the mark, with its signature checked. The code writes it
// as the page reads a message with `channel`. Its parent's id goes into `parent`, sized for CLI_KERNEL_ID, `""` where
// it is longer. Returns 1, or 0 where the frames are not a whole message signed with the kernel's key, or what they
// hold is no JSON (jupyter_wire.c)
int cli_kernel_message_write(const CliJupyterOutCtx *args);

struct CliJupyterKernelCtx
{
    CliKernel *kernel;
    const CliSocket *socket;
    const char *id_read;
    const char *msg_type;
    const char *content;
    unsigned long long length;
};

struct CliJupyterOutCtx
{
    VerbaLinea *out;
    CliKernelReader *reader;
    const CliZmtpFrame *frames;
    unsigned int count;
    char *parent_out;
};

struct CliJupyterSessionCtx
{
    const char *session;
    char *id;
};

struct CliJupyterAtCtx
{
    unsigned int at;
    CliKernel *kernel;
};

struct CliJupyterKernelParentCtx
{
    CliKernel *kernel;
    const char *parent;
};

struct CliJupyterSpecCtx
{
    const CliKernelSpec *spec;
    unsigned int at;
};

struct CliJupyterKeyCtx
{
    char *key;
};

typedef struct
{
    const char *(*kernel_text)(const CliJupyterSpecCtx *args);
} CliJupyterSpecNs;
EMBED_TABLE_LAYOUT(CliJupyterSpecNs, kernel_text);
EMBED_TABLE_STORAGE CliJupyterSpecNs cli_jupyter_spec_internal EMBED_UNUSED = {
    .kernel_text = cli_kernel_text,
};

typedef struct
{
    unsigned int (*kernel_pythons)(const CliJupyterPythonsCtx *args);
} CliJupyterPythonsNs;
EMBED_TABLE_LAYOUT(CliJupyterPythonsNs, kernel_pythons);
EMBED_TABLE_STORAGE CliJupyterPythonsNs cli_jupyter_pythons_internal EMBED_UNUSED = {
    .kernel_pythons = cli_kernel_pythons,
};

typedef struct
{
    unsigned int (*kernel_data_folders)(const CliJupyterPythonsPythonCountCtx *args);
} CliJupyterPythonsPythonCountNs;
EMBED_TABLE_LAYOUT(CliJupyterPythonsPythonCountNs, kernel_data_folders);
EMBED_TABLE_STORAGE CliJupyterPythonsPythonCountNs cli_jupyter_pythons_python_count_internal EMBED_UNUSED = {
    .kernel_data_folders = cli_kernel_data_folders,
};

typedef struct
{
    int (*kernel_has_ipykernel)(const CliJupyterCtx *args);
} CliJupyterNsTable;
EMBED_TABLE_LAYOUT(CliJupyterNsTable, kernel_has_ipykernel);
EMBED_TABLE_STORAGE CliJupyterNsTable cli_jupyter_internal EMBED_UNUSED = {
    .kernel_has_ipykernel = cli_kernel_has_ipykernel,
};

typedef struct
{
    void (*kernel_reader_start)(const CliJupyterAtCtx *args);
    void (*kernel_end)(const CliJupyterAtCtx *args);
    void (*kernel_forgotten)(const CliJupyterAtCtx *args);
} CliJupyterAtNs;
EMBED_TABLE_LAYOUT(CliJupyterAtNs, kernel_reader_start, kernel_end, kernel_forgotten);
EMBED_TABLE_STORAGE CliJupyterAtNs cli_jupyter_at_internal EMBED_UNUSED = {
    .kernel_reader_start = cli_kernel_reader_start,
    .kernel_end = cli_kernel_end,
    .kernel_forgotten = cli_kernel_forgotten,
};

typedef struct
{
    void (*kernel_key_init)(const CliJupyterKeyCtx *args);
} CliJupyterKeyNs;
EMBED_TABLE_LAYOUT(CliJupyterKeyNs, kernel_key_init);
EMBED_TABLE_STORAGE CliJupyterKeyNs cli_jupyter_key_internal EMBED_UNUSED = {
    .kernel_key_init = cli_kernel_key_init,
};

typedef struct
{
    void (*kernel_id_init)(const CliJupyterSessionCtx *args);
} CliJupyterSessionNs;
EMBED_TABLE_LAYOUT(CliJupyterSessionNs, kernel_id_init);
EMBED_TABLE_STORAGE CliJupyterSessionNs cli_jupyter_session_internal EMBED_UNUSED = {
    .kernel_id_init = cli_kernel_id_init,
};

typedef struct
{
    void (*kernel_now_write)(const CliJupyterOutCtx *args);
    int (*kernel_message_write)(const CliJupyterOutCtx *args);
} CliJupyterOutNsTable;
EMBED_TABLE_LAYOUT(CliJupyterOutNsTable, kernel_now_write, kernel_message_write);
EMBED_TABLE_STORAGE CliJupyterOutNsTable cli_jupyter_out_internal EMBED_UNUSED = {
    .kernel_now_write = cli_kernel_now_write,
    .kernel_message_write = cli_kernel_message_write,
};

typedef struct
{
    int (*kernel_frames_send)(const CliJupyterKernelCtx *args);
} CliJupyterKernelNs;
EMBED_TABLE_LAYOUT(CliJupyterKernelNs, kernel_frames_send);
EMBED_TABLE_STORAGE CliJupyterKernelNs cli_jupyter_kernel_internal EMBED_UNUSED = {
    .kernel_frames_send = cli_kernel_frames_send,
};

typedef struct
{
    void (*kernel_shell_answer)(const CliJupyterKernelParentCtx *args);
} CliJupyterKernelParentNs;
EMBED_TABLE_LAYOUT(CliJupyterKernelParentNs, kernel_shell_answer);
EMBED_TABLE_STORAGE CliJupyterKernelParentNs cli_jupyter_kernel_parent_internal EMBED_UNUSED = {
    .kernel_shell_answer = cli_kernel_shell_answer,
};

#endif
