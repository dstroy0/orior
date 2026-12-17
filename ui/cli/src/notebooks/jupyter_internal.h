// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter_internal.h: what the kernel sources share. That is the kernels that run, each with its sockets, its readers
// and the requests that wait on replies. Also the wire: keys, ids, frames signed and messages read back
#ifndef JUPYTER_INTERNAL_H
#define JUPYTER_INTERNAL_H
#include "../text/json_tree.h"
#include "../toolchains/toolchains.h"
#include "embed_dispatch_layout.h"
#include "jupyter.h"
#include "zmtp.h"
#include "../command_line/cli_internal.h"

typedef struct CliJupyterKernelCtx CliJupyterKernelCtx;
typedef struct CliJupyterOutCtx CliJupyterOutCtx;
typedef struct CliJupyterPythonsPythonCountCtx CliJupyterPythonsPythonCountCtx;
typedef struct CliJupyterSessionCtx CliJupyterSessionCtx;
typedef struct CliJupyterPythonsCtx CliJupyterPythonsCtx;
typedef struct CliJupyterAtCtx CliJupyterAtCtx;
typedef struct CliJupyterKernelParentCtx CliJupyterKernelParentCtx;
typedef struct CliJupyterSpecCtx CliJupyterSpecCtx;
typedef struct CliJupyterCtx CliJupyterCtx;
typedef struct CliJupyterKeyCtx CliJupyterKeyCtx;
typedef struct CliJupyterSystemCtx CliJupyterSystemCtx;

// the max requests that wait on replies at once, and the bytes that a reader of published messages and a reader of
// replies each hold. That is half for the frames read and half for the message written. Also the longest line that a
// kernel writes of itself, and the max frames of a message. Also the max nodes and bytes of a header read
#define CLI_KERNEL_WAITERS 16u
#define CLI_KERNEL_IOPUB_CAPACITY (1u << 22u)
#define CLI_KERNEL_REPLY_CAPACITY (1u << 19u)
#define CLI_KERNEL_LINE (1u << 16u)
// the bytes a kernel's shell queue holds, the requests queued behind the one in flight
#define CLI_KERNEL_QUEUE_CAPACITY (16ULL << 20u)
#define CLI_KERNEL_FRAMES 64u
#define CLI_KERNEL_HEADER_NODES 512u
#define CLI_KERNEL_HEADER_TEXT (1u << 14u)

// the max bytes of content that a request of impero carries. Also how long the code waits for a kernel's readers when
// it lets the kernel go, in milliseconds
#define CLI_KERNEL_CONTENT (1u << 20u)
#define CLI_KERNEL_READERS_WAIT 5000ULL

// the readers that a kernel has: what it publishes, and its replies on the shell and the control sockets. Also the
// lines that its process writes to its output and its errors
#define CLI_KERNEL_READERS 5u

// A request that waits on its reply: its id, where the reply goes, and whether it came
typedef struct
{
    int waiting;
    char id[CLI_KERNEL_ID];
    VerbaLinea *reply;
    embed_atomic_u32 answered;
} CliKernelWaiter;

// A reader of a kernel's: the kernel, the channel it reads, and its socket or its pipe. Also its capacity and the
// capacity's size, whether what it reads are replies, and its thread
typedef struct
{
    CliKernel *kernel;
    const char *channel;
    const CliSocket *socket;
    unsigned long long pipe;
    unsigned char *capacity;
    unsigned long long capacity_bytes;
    int replies;
    CliThread thread;
    CliJsonNode nodes[CLI_KERNEL_HEADER_NODES];
    CfgJsonToken tokens[CLI_KERNEL_HEADER_NODES];
    char text[CLI_KERNEL_HEADER_TEXT];
} CliKernelReader;

// A kernel: whether its place is in use, how many refer to it, and its spec. Also the words, settings, PATH and
// interrupt event's number that its process starts with. Also its process, whether it ended, and its code. Also its
// sockets, each written in a job of the wire, and the id of the request in flight on the shell, `""` for none. Also
// the requests queued behind it, each its id, its size and its message whole, a line read from `shell_queue_from`, in
// jobs of the wire.
//
// Also its key, session and connection file, and the requests that wait on replies, in jobs of the kernels. Also its
// readers still at work, an atomic word, woken by its wake. Also the port that debugpy listens at, in a job of the
// debug ring. Also its interrupt event on Windows, who gets it, and its readers and their capacities
struct CliKernel
{
    int reserved;
    unsigned int refs;
    CliKernelSpec spec;
    CliWords words;
    PlatformSetting settings[CLI_KERNEL_SETTINGS + 2u];
    char path[CLI_PATH_TEXT];
    char event_number[24];
    PlatformProgram spawned;
    int ended;
    long long code;
    CliSocket shell;
    CliSocket control;
    CliSocket iopub;
    char shell_flight[CLI_KERNEL_ID];
    VerbaLinea shell_queue;
    unsigned long long shell_queue_from;
    char key[72];
    char session[24];
    char connection[CLI_PATH_MAX_LEN];
    CliKernelWaiter waiters[CLI_KERNEL_WAITERS];
    embed_atomic_u32 read_state;
    CliWake wake;
    unsigned int debug_port;
    int listening;
    unsigned long long interrupt_event;
    CliKernelRecvFn recv;
    void *context;
    char *content;
    char *debug_reply;
    CliKernelReader readers[CLI_KERNEL_READERS];
    unsigned char *iopub_capacity;
    unsigned char *shell_capacity;
    unsigned char *control_capacity;
    unsigned char *out_capacity;
    unsigned char *err_capacity;
};

// `run` with `context` run as one job of the kernels, which count references and take places in jobs. Each kernel is
// one of CLI_KERNELS_MAX fixed places with its wire buffers and its shell queue. A kernel takes its place as it
// starts, and the place goes free as its last reference goes (jupyter.c)
void cli_kernel_run(void (*run)(void *context), void *context);

// a text of a spec by its place, "" for none (jupyter_specs.c)
const char *cli_kernel_text(const CliJupyterSpecCtx *args);

// the max folders that the code reads Jupyter's data from, and the max Pythons that it finds
#define CLI_KERNEL_FOLDERS 64u
#define CLI_KERNEL_PYTHONS 8u

// the Pythons that a notebook can run on, the tree's environment's, then the one that the toolchains find, each into
// `pythons`, sized for CLI_KERNEL_PYTHONS. Returns their count, and whether the tree has an environment
// (jupyter_folders.c)
unsigned int cli_kernel_pythons(const CliJupyterPythonsCtx *args);
// the folders that Jupyter stores its data in, in the order that it reads them. The Pythons' own come after the
// reader's. Each goes into `folders`, sized for CLI_KERNEL_FOLDERS. Returns their count (jupyter_folders.c)
unsigned int cli_kernel_data_folders(const CliJupyterPythonsPythonCountCtx *args);
// whether a Python holds ipykernel, by the package's folder in its site-packages (jupyter_folders.c)
int cli_kernel_has_ipykernel(const CliJupyterCtx *args);
// `name` joined under `folder` into the next of `folders` from `count`, where the list has room: the count after
unsigned int cli_kernel_folder_append(const CliJupyterSystemCtx *args);

// What each system answers of a kernel (windows_jupyter.c, posix_jupyter.c). First the folders Jupyter keeps the
// reader's own data in, then the ones it keeps every reader's data in. Each goes after `folders` from `count`, and
// the result is the count after. Then how a process that ended reports its `code`, as Rust writes an exit status,
// after `err_msg`. Then the path of an environment's python from the environment's folder
unsigned int cli_jupyter_reader_folders(const CliJupyterSystemCtx *args);
unsigned int cli_jupyter_shared_folders(const CliJupyterSystemCtx *args);
void cli_jupyter_status(const CliJupyterSystemCtx *args);
const char *cli_jupyter_env_python(void);

// The event that interrupts the `kernel`, made where the system interrupts a kernel by one. Its setting goes after the
// kernel's settings from `count`, and the result is the count after. Then the kernel's own children ended before it,
// where they outlive it. Then the kernel interrupted: 1, or 0 with why (windows_jupyter.c, posix_jupyter.c)
unsigned int cli_jupyter_interrupt_setting(const CliJupyterSystemCtx *args);
void cli_jupyter_children_end(const CliJupyterSystemCtx *args);
int cli_jupyter_kernel_interrupt(const CliJupyterSystemCtx *args);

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

struct CliJupyterPythonsPythonCountCtx
{
    const char (*pythons_callback)[CLI_PATH_MAX_LEN];
    unsigned int python_count;
    char (*folders)[CLI_PATH_MAX_LEN];
};

struct CliJupyterSessionCtx
{
    const char *session;
    char *id;
};

struct CliJupyterPythonsCtx
{
    char (*pythons)[CLI_PATH_MAX_LEN];
    int *has_environment;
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

struct CliJupyterCtx
{
    const char *python;
};

struct CliJupyterKeyCtx
{
    char *key;
};

struct CliJupyterSystemCtx
{
    char (*folders)[CLI_PATH_MAX_LEN];
    unsigned int count;
    const char *folder;
    const char *name;
    VerbaLinea *err_msg;
    long long code;
    CliKernel *kernel;
};

typedef struct
{
    unsigned int (*reader_folders)(const CliJupyterSystemCtx *args);
    unsigned int (*shared_folders)(const CliJupyterSystemCtx *args);
    void (*status)(const CliJupyterSystemCtx *args);
    const char *(*env_python)(void);
    unsigned int (*interrupt_setting)(const CliJupyterSystemCtx *args);
    void (*children_end)(const CliJupyterSystemCtx *args);
    int (*interrupt)(const CliJupyterSystemCtx *args);
    unsigned int (*folder_append)(const CliJupyterSystemCtx *args);
} CliJupyterSystemNs;
EMBED_TABLE_LAYOUT(CliJupyterSystemNs, reader_folders, shared_folders, status, env_python, interrupt_setting,
                   children_end, interrupt, folder_append);
EMBED_TABLE_STORAGE CliJupyterSystemNs cli_jupyter_system EMBED_UNUSED = {
    .reader_folders = cli_jupyter_reader_folders,
    .shared_folders = cli_jupyter_shared_folders,
    .status = cli_jupyter_status,
    .env_python = cli_jupyter_env_python,
    .interrupt_setting = cli_jupyter_interrupt_setting,
    .children_end = cli_jupyter_children_end,
    .interrupt = cli_jupyter_kernel_interrupt,
    .folder_append = cli_kernel_folder_append,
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
