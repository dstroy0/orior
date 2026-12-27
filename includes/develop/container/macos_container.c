// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_container.c: the command line's calls on macOS. The calls list the system's processes through
// proc_listpids. They read this program's path and the words that started it, as the system saved them. osascript runs
// a program with the reader's rights raised
#if defined(__APPLE__)
// libproc and the saved words of the program are the system's, outside strict C11
#define _DARWIN_C_SOURCE
#endif
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/container/container.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "../../platform/posix/posix_systems.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(__APPLE__)
#include "../../platform/posix/posix_kernel.h"
#include <crt_externs.h>
#include <libproc.h>
#include <mach-o/dyld.h>

unsigned int platform_processes_list(const CapacityProcessesCtx *args)
{
    unsigned int count = 0u;
    static int s_ids[8192];
    const int list_entries = proc_listpids(PROC_ALL_PIDS, 0u, s_ids, (int)EMBED_SIZEOF(s_ids));
    for (int at = 0;
         (list_entries > 0) && (at < (list_entries / (int)EMBED_SIZEOF(int))) && (count < args->capacity_u32); at += 1)
    {
        struct proc_bsdinfo info;
        if (proc_pidinfo(s_ids[at], PROC_PIDTBSDINFO, 0u, &info, (int)EMBED_SIZEOF(info)) == (int)EMBED_SIZEOF(info))
        {
            // an id the system lists is positive
            args->processes[count].id = (unsigned int)s_ids[at];
            args->processes[count].parent = info.pbi_ppid;
            count += 1u;
        }
    }
    return count;
}

int platform_program_own(const PathCapacityCtx *args)
{
    // a capacity is far below what an embed_u32 counts
    embed_u32 size = (embed_u32)args->capacity_bytes;
    return _NSGetExecutablePath(args->path_out, &size) == 0;
}

unsigned int arguments_own_read(const char **words, unsigned int capacity)
{
    unsigned int reserved = 0u;
    const int count = *_NSGetArgc();
    char **const supplied = *_NSGetArgv();
    for (int at = 1; (at < count) && (reserved < capacity); at += 1)
    {
        words[reserved] = supplied[at];
        reserved += 1u;
    }
    return reserved;
}

// `word` put on the script quoted for the shell, its quotes escaped for the script's string
static void macos_raised_word(VerbaLinea *script, const char *word)
{
    mmgr_line_ch(script, '\'');
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = POOL_BYTES});
    for (unsigned long long at = 0ULL; at < whole;)
    {
        const unsigned long long stop = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = word,
                                                   .at = at, .size = whole, .set = "'\"\\");
        mmgr_line_put_n(script, word + at, (embed_word)(stop - at));
        if (stop < whole)
        {
            mmgr_line_put(script, (word[stop] == '\'') ? "'\\\\''" : ((word[stop] == '"') ? "\\\"" : "\\\\"));
        }
        at = stop + 1ULL;
    }
    mmgr_line_ch(script, '\'');
}

int raised_run(const RaisedRunCtx *args)
{
    // The script `do shell script "'<word>' ...; echo $?" with administrator privileges`. The shell's last line is the
    // exit code of the words, which osascript prints. A script that the reader declines ends osascript with an error,
    // and prints no line
    static char s_script[(RAISED_WORDS * 2u * PATH_MAX_LEN) + 128u];
    VerbaLinea script = {s_script, EMBED_SIZEOF(s_script), 0ULL};
    mmgr_line_put(&script, "do shell script \"");
    unsigned int count = 0u;
    while ((count < RAISED_WORDS) && (args->words[count] != EMBED_NULL))
    {
        if (count != 0u)
        {
            mmgr_line_ch(&script, ' ');
        }
        macos_raised_word(&script, args->words[count]);
        count += 1u;
    }
    mmgr_line_put(&script, "; echo $?\" with administrator privileges");
    if ((args->words[count] != EMBED_NULL) || (mmgr_line_finish(&script) == 0ULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("elevate.command-too-long"));
        return 0;
    }
    const char *const words[4] = {"/usr/bin/osascript", "-e", s_script, EMBED_NULL};
    PlatformProgram child;
    if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &child, .words = words,
                    .folder = EMBED_NULL, .output = QUERY_OUTPUT_PIPED_ALONE))
    {
        mmgr_line_put(args->err_msg, command_line_message("elevate.osascript-not-started"));
        return 0;
    }
    // what the words printed, then their exit code on the last line
    static char s_printed[1u << 14u];
    unsigned long long used = 0ULL;
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(query_process_piece_internal.process_read, QueryProcessPieceCtx, .process = &child,
                       .piece = s_printed + used, .capacity_u64 = (EMBED_SIZEOF(s_printed) - 1u) - used);
        if (got == 0ULL)
        {
            break;
        }
        // a print past the buffer keeps its end, where the code is
        used = ((used + got) >= (EMBED_SIZEOF(s_printed) - 1u)) ? 0ULL : (used + got);
    }
    s_printed[used] = '\0';
    const long long ended = EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &child);
    while ((used != 0ULL) && ((s_printed[used - 1u] == '\n') || (s_printed[used - 1u] == '\r')))
    {
        used -= 1ULL;
    }
    unsigned long long digits = used;
    while ((digits != 0ULL) && (s_printed[digits - 1u] >= '0') && (s_printed[digits - 1u] <= '9'))
    {
        digits -= 1ULL;
    }
    if ((ended != 0LL) || (digits == used))
    {
        mmgr_line_put(args->err_msg, command_line_message("elevate.cancelled"));
        return 0;
    }
    long long code = 0LL;
    for (unsigned long long at = digits; at < used; at += 1ULL)
    {
        code = (code * 10LL) + (long long)(s_printed[at] - '0');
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
    const char *const words[4] = {"/bin/cp", args->from_text, args->to, EMBED_NULL};
    long long code = 1LL;
    if (!raised_run(&(RaisedRunCtx){.words = words, .code = &code, .err_msg = args->err_msg}))
    {
        return 0;
    }
    if (code != 0LL)
    {
        const char *const named_path = args->to;
        command_line_message_put(&(MessageCfg){.id = "elevate.authorization-not-written",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = &named_path,
                                               .count = 1u});
        return 0;
    }
    return 1;
}
#endif
