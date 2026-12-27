// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_processes.c: the processes of the machine on Linux, from the system's own list in /proc. The name of each
// process comes from its comm, and its command line from its cmdline, with nuls between the words. A process that ends
// during the read stays out. Also the memory of a process and the name of its program, from /proc
#if defined(__linux__)
// O_CLOEXEC is POSIX, outside strict C11
#endif
#include "../../../base/callback_cfg/callback_cfg.h"
#include "../../../base/pool/pool.h"
#include "../../../base/system_calls/query_calls.h"
#include "../../../base/system_calls/system_calls.h"
#include "../../../text/json_tree/json_tree_calls.h"
#include "../../../text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(__linux__)
#include "../posix_kernel.h"

typedef struct
{
    const char *path;
    char *out;
    unsigned long long capacity;
    const char *text;
    const char *field;
    unsigned int pid;
    const char *file;
} PosixProcessesCtx;

// the max bytes of a process's name and line read
#define PROCESS_TEXT (1u << 16u)

static char s_name[PROCESS_TEXT];
static char s_command[PROCESS_TEXT];

static char s_line[PROCESS_TEXT];

// the file at `path` read into `out`, which has room for `capacity`: the bytes read, -1 where the call cannot open it
EMBED_INLINE long long processes_read(const PosixProcessesCtx *args)
{
    const int file = kernel_open(args->path, KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
    if (file < 0)
    {
        return -1LL;
    }
    unsigned long long used = 0ULL;
    for (;;)
    {
        const kernel_ssize count = kernel_read(file, args->out + used, args->capacity - used);
        if (count <= 0)
        {
            break;
        }
        used += (unsigned long long)count;
    }
    kernel_close(file);
    return (long long)used;
}

// The list that the call reads: where each process goes
typedef struct
{
    void (*each)(const EachPidNameCommandCfg *args);
    void *context;
} ProcessesRead;

// one entry of /proc read where its name is a process's number
static void processes_entry(const EachNameIsFolderCfg *args)
{
    const ProcessesRead *const read_list = (const ProcessesRead *)args->context;
    unsigned long long pid = 0ULL;
    int number = args->is_folder && (args->name[0] != '\0') &&
                 (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) <= 10u);
    const unsigned long long digits = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    number = number && (EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = args->name, .at = 0ULL,
                                   .size = digits, .classes = TEXT_DIGITS, .set = "") == digits);
    pid = number ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->name, .at = 0ULL, .size = digits,
                              .end = EMBED_NULL)
                 : 0ULL;
    if (!number || (pid > 0xffffffffULL))
    {
        return;
    }
    char path[64];
    VerbaLinea named = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&named, "/proc/");
    mmgr_line_put(&named, args->name);
    mmgr_line_put(&named, "/comm");
    mmgr_line_finish(&named);
    const long long name_size = EMBED_CALL(processes_read, PosixProcessesCtx, .path = path, .out = s_name,
                                           .capacity = EMBED_SIZEOF(s_name) - 1u);
    // a size that is not negative fits an unsigned long long
    if ((name_size < 0LL) || ((unsigned long long)name_size >= EMBED_SIZEOF(s_name)))
    {
        return;
    }
    unsigned long long end = (unsigned long long)name_size;
    while ((end > 0ULL) && (cellul.chr(&(CatenaFinitaCfg){
                                .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = s_name[end - 1ULL]}) != EMBED_NULL))
    {
        end -= 1ULL;
    }
    s_name[end] = '\0';
    named.at = 0ULL;
    mmgr_line_put(&named, "/proc/");
    mmgr_line_put(&named, args->name);
    mmgr_line_put(&named, "/cmdline");
    mmgr_line_finish(&named);
    const long long line_size =
        EMBED_CALL(processes_read, PosixProcessesCtx, .path = path, .out = s_line, .capacity = EMBED_SIZEOF(s_line));
    VerbaLinea command = {s_command, EMBED_SIZEOF(s_command), 0ULL};
    unsigned long long word_text = 0ULL;
    for (unsigned long long at = 0ULL; at <= (unsigned long long)((line_size > 0LL) ? line_size : 0LL); at += 1ULL)
    {
        const int ends = (at == (unsigned long long)((line_size > 0LL) ? line_size : 0LL)) || (s_line[at] == '\0');
        if (ends && (at > word_text))
        {
            mmgr_line_put(&command, (command.at > 0ULL) ? " " : "");
            EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = &command,
                       .text_bytes = (const unsigned char *)s_line + word_text, .length = at - word_text);
        }
        word_text = ends ? at + 1ULL : word_text;
    }
    mmgr_line_finish(&command);
    EMBED_CALL(read_list->each, EachPidNameCommandCfg, .context = read_list->context, .pid = (unsigned int)pid,
               .name = s_name, .command = s_command);
}

void command_line_processes_each(const ContextCtx *args)
{
    ProcessesRead read_list = {args->each_callback, args->context};
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = "/proc",
                     .each = processes_entry, .context_bytess = &read_list);
}
// the kilobytes the line of `text` that starts with `field` gives, in bytes, 0 where no line gives them
EMBED_INLINE unsigned long long processes_kilobytes(const PosixProcessesCtx *args)
{
    const char *text = args->text;
    const char *at = cellul.find(
        &(CatenaFinitaCfg){.src = text, .cap = PROCESS_TEXT, .other = args->field, .other_cap = POOL_BYTES});
    if (at == EMBED_NULL)
    {
        return 0ULL;
    }
    at += cellul.len(&(CatenaFinitaCfg){.src = args->field, .cap = POOL_BYTES});
    at += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = at, .at = 0ULL,
                     .size = cellul.len(&(CatenaFinitaCfg){.src = at, .cap = POOL_BYTES}), .set = " \t");
    unsigned long long kilobytes = 0ULL;
    kilobytes = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = at, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = at, .cap = POOL_BYTES}), .end = EMBED_NULL);
    return kilobytes * 1024ULL;
}

// the file `file` of the folder of the process `pid` in /proc, read into `out`, which has room for PROCESS_TEXT.
// A 0 goes after the bytes read. The return is 1, or 0 where the call cannot read it
EMBED_INLINE int processes_proc_read(const PosixProcessesCtx *args)
{
    char path[64];
    VerbaLinea named = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&named, "/proc/");
    mmgr_line_decimal(&named, args->pid, 1u);
    mmgr_line_put(&named, args->file);
    (void)mmgr_line_finish(&named);
    const long long size =
        EMBED_CALL(processes_read, PosixProcessesCtx, .path = path, .out = args->out, .capacity = PROCESS_TEXT - 1u);
    // a size read is below the capacity, which an unsigned long long counts
    args->out[(size > 0LL) ? (unsigned long long)size : 0ULL] = '\0';
    return size >= 0LL;
}

// the processor time in the text of a process's stat file, in microseconds: its user and kernel ticks, the 14th and
// 15th fields. The count of fields starts after the last `)`, because the program's name can hold spaces
EMBED_INLINE unsigned long long processes_processor_us(const char *stat)
{
    const char *at =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = stat,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = stat, .cap = PROCESS_TEXT}), .byte = ')');
    if (at == EMBED_NULL)
    {
        return 0ULL;
    }
    // the field after the `)` is the 3rd, the state
    unsigned int field = 2u;
    unsigned long long ticks = 0ULL;
    while ((at[0] != '\0') && (field < 15u))
    {
        at += 1;
        if (at[0] == ' ')
        {
            field += 1u;
            if ((field == 14u) || (field == 15u))
            {
                ticks += EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = at + 1, .at = 0ULL,
                                    .size = cellul.len(&(CatenaFinitaCfg){.src = at + 1, .cap = POOL_BYTES}),
                                    .end = EMBED_NULL);
            }
        }
    }
    // the ticks of /proc, which Linux counts at USER_HZ, 100 a second on every architecture
    const long per_second = 100L;
    return (per_second > 0L) ? ((ticks * 1000000ULL) / (unsigned long long)per_second) : 0ULL;
}

int command_line_process_memory(const PidCtx *args)
{
    const int read =
        EMBED_CALL(processes_proc_read, PosixProcessesCtx, .pid = args->pid, .file = "/smaps_rollup", .out = s_line) &&
        EMBED_CALL(processes_proc_read, PosixProcessesCtx, .pid = args->pid, .file = "/status", .out = s_command);
    if (read)
    {
        args->memory->working =
            EMBED_CALL(processes_kilobytes, PosixProcessesCtx, .text = s_line, .field = "Private_Clean:") +
            EMBED_CALL(processes_kilobytes, PosixProcessesCtx, .text = s_line, .field = "Private_Dirty:");
        args->memory->commit =
            EMBED_CALL(processes_kilobytes, PosixProcessesCtx, .text = s_command, .field = "RssAnon:") +
            EMBED_CALL(processes_kilobytes, PosixProcessesCtx, .text = s_command, .field = "VmSwap:");
        args->memory->started = 0ULL;
        args->memory->processor_us =
            EMBED_CALL(processes_proc_read, PosixProcessesCtx, .pid = args->pid, .file = "/stat", .out = s_line)
                ? processes_processor_us(s_line)
                : 0ULL;
    }
    return read;
}

int command_line_process_by_name(const CapacityPidCtx *args)
{
    const int read =
        EMBED_CALL(processes_proc_read, PosixProcessesCtx, .pid = args->pid, .file = "/comm", .out = s_name);
    unsigned long long end = cellul.len(&(CatenaFinitaCfg){.src = s_name, .cap = PROCESS_TEXT});
    while ((end > 0ULL) && (cellul.chr(&(CatenaFinitaCfg){
                                .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = s_name[end - 1ULL]}) != EMBED_NULL))
    {
        end -= 1ULL;
    }
    VerbaLinea written = {args->name_out, args->capacity_bytes, 0ULL};
    mmgr_line_put_n(&written, s_name, end);
    (void)mmgr_line_finish(&written);
    return read;
}
#endif
