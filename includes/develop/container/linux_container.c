// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_container.c: the command line's calls on Linux. The calls list the system's processes from /proc. They read
// this program's path and the words that started it from /proc/self. pkexec runs a program with the reader's rights
// raised
#if defined(__linux__)
// O_CLOEXEC and readlink are POSIX, outside strict C11
#endif
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/container/container.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "../../platform/posix/posix_systems.h"
#include "../../text/messages/messages.h"
#include "../../text/parsers/line_read.h"
#include "../../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if defined(__linux__)
#include "../../platform/posix/posix_kernel.h"

// what the walk over /proc records: the processes found, their count and capacity
typedef struct
{
    Process *processes;
    unsigned int count;
    unsigned int capacity;
} ProcWalk;

// one entry of /proc read: where it is a process's folder, its id and its parent recorded
static void proc_walk(const EachNameIsFolderCfg *args)
{
    ProcWalk *const walk = (ProcWalk *)args->context;
    // Explicit cast reads the byte as its code point
    if (!args->is_folder || !(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->name[0]})) ||
        (walk->count >= walk->capacity))
    {
        return;
    }
    char path[64];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, "/proc/");
    mmgr_line_put(&line, args->name);
    mmgr_line_put(&line, "/stat");
    char stat[1024];
    // the call reads the file's bytes as bytes into text that it reads as characters
    const unsigned long long size = (mmgr_line_finish(&line) != 0ULL)
                                        ? qry_member_file_read(path, (unsigned char *)stat, EMBED_SIZEOF(stat) - 1u)
                                        : QRY_MEMBER_UNREAD;
    // QRY_MEMBER_UNREAD is above every size
    if ((size == 0ULL) || (size >= EMBED_SIZEOF(stat)))
    {
        return;
    }
    stat[size] = '\0';
    const char *const close =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = stat,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = stat, .cap = POOL_BYTES}), .byte = ')');
    if (close == EMBED_NULL)
    {
        return;
    }
    // past the parenthesis: the state, then the parent
    const char *at = close + 1;
    at += EMBED_CALL(text_set_table.over, TextSetCfg, .text = at, .set = " ");
    at += EMBED_CALL(text_set_table.upto, TextSetCfg, .text = at, .set = " ");
    at += EMBED_CALL(text_set_table.over, TextSetCfg, .text = at, .set = " ");
    unsigned long long parent = 0ULL;
    unsigned long long id = 0ULL;
    const char *id_at = args->name;
    if (!line_number(&at, 0, &parent) || !line_number(&id_at, 0, &id))
    {
        return;
    }
    // a process id fits an unsigned int
    walk->processes[walk->count].id = (unsigned int)id;
    walk->processes[walk->count].parent = (unsigned int)parent;
    walk->count += 1u;
}

unsigned int platform_processes_list(const CapacityProcessesCtx *args)
{
    // each numbered folder of /proc, its stat's fourth field the parent, after the program's name in parentheses
    // which may contain spaces of its own
    ProcWalk walk = {args->processes, 0u, args->capacity_u32};
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = "/proc", .each = proc_walk,
               .context_bytess = &walk);
    return walk.count;
}

int platform_program_own(const PathCapacityCtx *args)
{
    // readlink ends nothing with a 0, and the capacity's last byte stays the 0 written here
    memor.set(&(MemoriaCfg){.dst = args->path_out, .val = 0, .bytes = args->capacity_bytes});
    return kernel_readlink("/proc/self/exe", args->path_out, args->capacity_bytes - 1u) > 0;
}

// the max bytes of the words that this program started with, read where its main gives none
#define ARGUMENTS_TEXT (1u << 16u)

unsigned int arguments_own_read(const char **words, unsigned int capacity)
{
    unsigned int reserved = 0u;
    static char s_text[ARGUMENTS_TEXT];
    const int file = kernel_open("/proc/self/cmdline", KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
    unsigned long long used = 0ULL;
    while ((file >= 0) && (used + 1ULL < EMBED_SIZEOF(s_text)))
    {
        const unsigned long long room = EMBED_SIZEOF(s_text) - 1u - used;
        const kernel_ssize count = kernel_read(file, s_text + used, (embed_word)room);
        // a count that is positive fits an unsigned long long
        if ((count <= 0) || ((unsigned long long)count > room))
        {
            break;
        }
        used += (unsigned long long)count;
    }
    if (file >= 0)
    {
        kernel_close(file);
    }
    s_text[used] = '\0';
    // the program's own name first, passed over
    unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = s_text, .cap = EMBED_SIZEOF(s_text)}) + 1ULL;
    while ((at < used) && (reserved < capacity))
    {
        words[reserved] = s_text + at;
        reserved += 1u;
        at += cellul.len(&(CatenaFinitaCfg){.src = s_text + at, .cap = EMBED_SIZEOF(s_text)}) + 1ULL;
    }
    return reserved;
}

int raised_run(const RaisedRunCtx *args)
{
    // pkexec first, then the words
    const char *words[RAISED_WORDS + 2u];
    words[0] = "pkexec";
    unsigned int count = 0u;
    while ((count < RAISED_WORDS) && (args->words[count] != EMBED_NULL))
    {
        words[count + 1u] = args->words[count];
        count += 1u;
    }
    words[count + 1u] = EMBED_NULL;
    PlatformProgram child;
    if ((args->words[count] != EMBED_NULL) ||
        !EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &child, .words = words,
                    .folder = EMBED_NULL, .output = QUERY_OUTPUT_OWN))
    {
        mmgr_line_put(args->err_msg, command_line_message("elevate.pkexec-not-started"));
        return 0;
    }
    const long long code = EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &child);
    // pkexec ends 126 where the reader declines, and 127 where it gives no rights
    if ((code == 126LL) || (code == 127LL))
    {
        mmgr_line_put(args->err_msg, command_line_message("elevate.cancelled"));
        return 0;
    }
    *args->code = code;
    return 1;
}

int raised_held(void)
{
    return kernel_getuid() == 0u;
}

int command_line_raised_platform(const ErrMsgFromCtx *args)
{
    const char *const words[5] = {"/bin/cp", "--", args->from_text, args->to, EMBED_NULL};
    long long code = 1LL;
    if (!raised_run(&(RaisedRunCtx){.words = words, .code = &code, .err_msg = args->err_msg}))
    {
        return 0;
    }
    if (code != 0LL)
    {
        const char *const named_path = args->to;
        command_line_message_put(&(MessageCfg){.id = "elevate.pkexec-not-written",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = &named_path,
                                               .count = 1u});
        return 0;
    }
    return 1;
}
#endif
