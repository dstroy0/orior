// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter_internal.h: what the kernel sources share. That is the kernels that run, each with its sockets, its readers
// and the requests that wait on replies. Also the wire: keys, ids, frames signed and messages read back
#ifndef JUPYTER_INTERNAL_H
#define JUPYTER_INTERNAL_H
#include "../../program/command_line/command_line_base.h"
#include "../../text/json_tree/json_tree.h"
#include "../toolchains/toolchains.h"
#include "embed_dispatch_layout.h"
#include "jupyter.h"
#include "jupyter_calls.h"
#include "zmtp.h"

// the max bytes of content that a request of the program carries. Also how long the code waits for a kernel's readers
// when it lets the kernel go, in milliseconds
#define KERNEL_CONTENT (1u << 20u)
#define KERNEL_READERS_WAIT 5000ULL

// `run` with `context` run as one job of the kernels, which count references and take places in jobs. Each kernel is
// one of KERNELS_MAX fixed places with its wire buffers and its shell queue. A kernel takes its place as it
// starts, and the place goes free as its last reference goes (jupyter.c)
void kernel_run(void (*run)(void *context), void *context);

// a text of a spec by its place, "" for none (jupyter_specs.c)
const char *jupyter_kernel_text(const JupyterSpecCtx *args);

// the max folders that the code reads Jupyter's data from, and the max Pythons that it finds
#define KERNEL_FOLDERS 64u
#define KERNEL_PYTHONS 8u

// the reader `at` of the kernel's started on a thread of its own, counted while it reads (jupyter_readers.c)
void jupyter_kernel_reader_start(const JupyterAtCtx *args);

// the kernel's process ended where it runs, and waited on. On Windows the code ends the whole tree, since a kernel's
// own children would outlive it, and elsewhere it ends the process (jupyter_requests.c)
void jupyter_kernel_end(const JupyterAtCtx *args);
// the kernel's connection file and interrupt event, let go (jupyter_requests.c)
void jupyter_kernel_forgotten(const JupyterAtCtx *args);

// a key that no other process can guess, 64 hex digits, into `key`, sized for 65 (jupyter_wire.c)
void jupyter_kernel_key_init(const JupyterKeyCtx *args);
// the next of the numbers that the code makes ids and connection files with, from 1 (jupyter_wire.c)
unsigned long long kernel_next(void);
// an id made of the session and the next number, into `id`, sized for KERNEL_ID (jupyter_wire.c)
void jupyter_kernel_id_init(const JupyterSessionCtx *args);
// the time now, written as Jupyter's headers write it, in UTC to the microsecond (jupyter_wire.c)
void jupyter_kernel_now_write(const JupyterOutCtx *args);

// a message of `msg_type` with `length` bytes of JSON content, signed and sent whole on `socket` in a job of the wire.
// Its header carries `id`. On the shell, the code queues it where a request is in flight there. Returns 1, or 0 where
// the connection failed or the cells cannot meet it (jupyter_wire.c)
int jupyter_kernel_frames_send(const JupyterKernelCtx *args);
// the reply to `parent`, received on the shell. Where the request in flight there is `parent`'s, that request ends, and
// the code sends the next queued one (jupyter_wire.c)
void jupyter_kernel_shell_answer(const JupyterKernelParentCtx *args);
// a message's frames read back, past the routing frames before the mark, with its signature checked. The code writes it
// as the page reads a message with `channel`. Its parent's id goes into `parent`, sized for KERNEL_ID, `""` where
// it is longer. Returns 1, or 0 where the frames are not a whole message signed with the kernel's key, or what they
// hold is no JSON (jupyter_wire.c)
int jupyter_kernel_message_write(const JupyterOutCtx *args);

struct JupyterKernelCtx
{
    JupyterKernel *kernel;
    const Socket *socket;
    const char *id_read;
    const char *msg_type;
    const char *content;
    unsigned long long length;
};

struct JupyterOutCtx
{
    VerbaLinea *out;
    KernelReader *reader;
    const ZmtpFrame *frames;
    unsigned int count;
    char *parent_out;
};

struct JupyterSessionCtx
{
    const char *session;
    char *id;
};

struct JupyterAtCtx
{
    unsigned int at;
    JupyterKernel *kernel;
};

struct JupyterKernelParentCtx
{
    JupyterKernel *kernel;
    const char *parent;
};

struct JupyterSpecCtx
{
    const KernelSpec *spec;
    unsigned int at;
};

struct JupyterKeyCtx
{
    char *key;
};

typedef struct
{
    const char *(*kernel_text)(const JupyterSpecCtx *args);
} JupyterSpecNs;
EMBED_TABLE_LAYOUT(JupyterSpecNs, kernel_text);
EMBED_TABLE_STORAGE JupyterSpecNs jupyter_spec_internal EMBED_UNUSED = {
    .kernel_text = jupyter_kernel_text,
};

typedef struct
{
    unsigned int (*kernel_pythons)(const JupyterPythonsCtx *args);
} JupyterPythonsNs;
EMBED_TABLE_LAYOUT(JupyterPythonsNs, kernel_pythons);
EMBED_TABLE_STORAGE JupyterPythonsNs jupyter_pythons_internal EMBED_UNUSED = {
    .kernel_pythons = jupyter_kernel_pythons,
};

typedef struct
{
    unsigned int (*kernel_data_folders)(const JupyterPythonsPythonCountCtx *args);
} JupyterPythonsPythonCountNs;
EMBED_TABLE_LAYOUT(JupyterPythonsPythonCountNs, kernel_data_folders);
EMBED_TABLE_STORAGE JupyterPythonsPythonCountNs jupyter_pythons_python_count_internal EMBED_UNUSED = {
    .kernel_data_folders = jupyter_kernel_data_folders,
};

typedef struct
{
    int (*kernel_has_ipykernel)(const JupyterJupyterCtx *args);
} JupyterNsTable;
EMBED_TABLE_LAYOUT(JupyterNsTable, kernel_has_ipykernel);
EMBED_TABLE_STORAGE JupyterNsTable jupyter_internal EMBED_UNUSED = {
    .kernel_has_ipykernel = jupyter_kernel_has_ipykernel,
};

typedef struct
{
    void (*kernel_reader_start)(const JupyterAtCtx *args);
    void (*kernel_end)(const JupyterAtCtx *args);
    void (*kernel_forgotten)(const JupyterAtCtx *args);
} JupyterAtNs;
EMBED_TABLE_LAYOUT(JupyterAtNs, kernel_reader_start, kernel_end, kernel_forgotten);
EMBED_TABLE_STORAGE JupyterAtNs jupyter_at_internal EMBED_UNUSED = {
    .kernel_reader_start = jupyter_kernel_reader_start,
    .kernel_end = jupyter_kernel_end,
    .kernel_forgotten = jupyter_kernel_forgotten,
};

typedef struct
{
    void (*kernel_key_init)(const JupyterKeyCtx *args);
} JupyterKeyNs;
EMBED_TABLE_LAYOUT(JupyterKeyNs, kernel_key_init);
EMBED_TABLE_STORAGE JupyterKeyNs jupyter_key_internal EMBED_UNUSED = {
    .kernel_key_init = jupyter_kernel_key_init,
};

typedef struct
{
    void (*kernel_id_init)(const JupyterSessionCtx *args);
} JupyterSessionNs;
EMBED_TABLE_LAYOUT(JupyterSessionNs, kernel_id_init);
EMBED_TABLE_STORAGE JupyterSessionNs jupyter_session_internal EMBED_UNUSED = {
    .kernel_id_init = jupyter_kernel_id_init,
};

typedef struct
{
    void (*kernel_now_write)(const JupyterOutCtx *args);
    int (*kernel_message_write)(const JupyterOutCtx *args);
} JupyterOutNsTable;
EMBED_TABLE_LAYOUT(JupyterOutNsTable, kernel_now_write, kernel_message_write);
EMBED_TABLE_STORAGE JupyterOutNsTable jupyter_out_internal EMBED_UNUSED = {
    .kernel_now_write = jupyter_kernel_now_write,
    .kernel_message_write = jupyter_kernel_message_write,
};

typedef struct
{
    int (*kernel_frames_send)(const JupyterKernelCtx *args);
} JupyterKernelNs;
EMBED_TABLE_LAYOUT(JupyterKernelNs, kernel_frames_send);
EMBED_TABLE_STORAGE JupyterKernelNs jupyter_kernel_internal EMBED_UNUSED = {
    .kernel_frames_send = jupyter_kernel_frames_send,
};

typedef struct
{
    void (*kernel_shell_answer)(const JupyterKernelParentCtx *args);
} JupyterKernelParentNs;
EMBED_TABLE_LAYOUT(JupyterKernelParentNs, kernel_shell_answer);
EMBED_TABLE_STORAGE JupyterKernelParentNs jupyter_kernel_parent_internal EMBED_UNUSED = {
    .kernel_shell_answer = jupyter_kernel_shell_answer,
};

#endif
