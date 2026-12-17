// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter_calls.h: the part of jupyter.h and jupyter_internal.h that the platform and the shared headers under
// includes/ use. The module of the command line includes it too
#ifndef JUPYTER_CALLS_H
#define JUPYTER_CALLS_H
#include "../callback_cfg/callback_cfg.h"
#include "../json_tree/json_tree_calls.h"
#include "../system_calls/system_calls.h"
#include "../toolchains/toolchains_calls.h"
#include "embed_dispatch_layout.h"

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

struct CliJupyterPythonsPythonCountCtx
{
    const char (*pythons_callback)[CLI_PATH_MAX_LEN];
    unsigned int python_count;
    char (*folders)[CLI_PATH_MAX_LEN];
};

struct CliJupyterPythonsCtx
{
    char (*pythons)[CLI_PATH_MAX_LEN];
    int *has_environment;
};

struct CliJupyterCtx
{
    const char *python;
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

#endif
