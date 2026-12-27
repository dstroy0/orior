// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_job.c: a command of the window's menus that impero runs at a terminal or in its console, run on a bounded job
// of the window. A command of the terminal writes into a line, and a command of the console writes to the terminal.
// The job sets this line as the sink of its own thread's writes to the terminal, and so both go into it. Each flush
// of the line prints what it holds on the command's printed tab
#include "command_job.h"
#include "../../../../includes/develop/terminal/terminal_tabs.h"
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/messages/messages.h"
#include "at_terminal.h"
#include "embed_atomic.h"

// The one command that runs: its thread, the tree's top folder, and the command. Then the texts of its words and the
// words that point into them, with how many there are. Then the number of its printed tab, and whether it is a command
// of the terminal or of the console. Last, 1 while the job runs, and whether a job started that no wait took yet
static struct
{
    Thread thread;
    char root[PATH_MAX_LEN];
    char command[LABEL_MAX_LEN];
    char text[CLI_COMMAND_JOB_BYTES];
    const char *words[CLI_COMMAND_JOB_WORDS + 1u];
    unsigned int count;
    unsigned int number;
    int terminal;
    embed_atomic_u32 running;
    int started;
} s_command_job;

// The commands that serve another process and that no menu runs, in the order of their bytes. `relay` and
// `remote-serve` read their requests from the standard input, which a window does not hold. The host runs while it
// holds a session, and it sets the tree of the toolchains, the plugins and the scripts of its whole process
static const char *const s_command_job_served[3] = {"relay", "remote-host", "remote-serve"};

// 1 where `name` is a command of s_command_job_served
static int command_job_served(const char *name)
{
    int served = 0;
    for (unsigned int at = 0u; (at < 3u) && !served; at += 1u)
    {
        served = cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_command_job_served[at], .cap = LABEL_MAX_LEN});
    }
    return served;
}

// the flush of the job's line: the `size` bytes of `bytes` printed on the job's tab
static int command_job_flushed(void *context, const char *bytes, embed_word size)
{
    (void)context;
    terminal_tabs_print(&(TerminalTabsCfg){.number = s_command_job.number, .bytes = bytes, .length = size});
    return 1;
}

// The job: the command run to its end, as impero runs it. What it writes prints on its tab, and then its end prints
// with its code
static void command_job_run(void *context)
{
    (void)context;
    char stage[CLI_COMMAND_JOB_STAGE];
    VerbaLinea line = {.out = stage, .capacity = EMBED_SIZEOF(stage), .at = 0u, .flush = command_job_flushed};
    EMBED_CALL(query_errors_internal.terminal_sink, QueryErrorsCtx, .sink = &line);
    long long code = 0;
    // a window with no tree names none
    const char *const root = (s_command_job.root[0] != '\0') ? s_command_job.root : EMBED_NULL;
    if (s_command_job.terminal)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        const int ran = EMBED_CALL(cli_at_terminal_command.run, CliAtTerminalCommandCfg,
                                   .command = s_command_job.command, .root = root, .request = s_command_job.words,
                                   .count = s_command_job.count, .out = &line, .err_msg = &err_msg);
        if (!ran)
        {
            (void)mmgr_line_put_n(&line, why, mmgr_line_finish(&err_msg));
            mmgr_line_ch(&line, '\n');
        }
        code = ran ? 0 : WRONG;
    }
    else
    {
        code = EMBED_CALL(command_line_words_count_internal.console, CommandLineWordsCountCtx,
                          .words = s_command_job.words, .count = s_command_job.count, .named = root,
                          .command = s_command_job.command);
    }
    (void)mmgr_line_flush(&line);
    EMBED_CALL(query_errors_internal.terminal_sink, QueryErrorsCtx, .sink = EMBED_NULL);
    terminal_tabs_print(&(TerminalTabsCfg){.number = s_command_job.number, .ended = 1, .code = code});
    EMBED_ATOMIC_STORE(&s_command_job.running, 0u);
}

// The item of the command of `args` into `item`: the catalog's row that `args` carries, else the first item of its
// name. A row that a part builds has an input of EMBED_NULL and no flags of its own. Its name then reads the catalog.
// 1, or 0 where the menus have no such command
static int command_job_item(const CliCommandJobCfg *args, CommandLineItem *item)
{
    if ((args->item != EMBED_NULL) && (args->item->input != EMBED_NULL))
    {
        *item = *args->item;
        return 1;
    }
    return menus_named(&(MenusCfg){.name = args->name, .item = item}) ||
           chain_item(&(CommandsMenuCfg){.word_text = args->name, .item = item});
}

int cli_command_job_is(const CliCommandJobCfg *args)
{
    CommandLineItem item;
    return command_job_item(args, &item) && (item.terminal || item.console);
}

int cli_command_job_start(const CliCommandJobCfg *args)
{
    if (EMBED_ATOMIC_LOAD(&s_command_job.running) != 0u)
    {
        command_line_message_put(&(MessageCfg){.id = "command-job.command-runs-already",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"command"},
                                               .values = (const char *const[]){s_command_job.command},
                                               .count = 1u});
        return 0;
    }
    if (command_job_served(args->name))
    {
        command_line_message_put(&(MessageCfg){.id = "command-job.command-serves-another-process",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        return 0;
    }
    cli_command_job_waited();
    CommandLineItem item;
    const unsigned long long name_length =
        cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = EMBED_SIZEOF(s_command_job.command)});
    const unsigned long long root_length =
        (args->root != EMBED_NULL)
            ? cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = EMBED_SIZEOF(s_command_job.root)})
            : 0ULL;
    // the words fit their room, each with its end, before the call takes any of them
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        bytes += cellul.len(&(CatenaFinitaCfg){.src = args->words[at], .cap = CLI_COMMAND_JOB_BYTES}) + 1ULL;
    }
    if (!command_job_item(args, &item) || (name_length >= EMBED_SIZEOF(s_command_job.command)) ||
        (root_length >= EMBED_SIZEOF(s_command_job.root)) || (args->count > CLI_COMMAND_JOB_WORDS) ||
        (bytes > CLI_COMMAND_JOB_BYTES))
    {
        command_line_message_put(&(MessageCfg){.id = "command-job.command-no-room-words",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_command_job.command, .src = args->name, .bytes = name_length + 1ULL});
    memor.cpy(&(MemoriaCfg){
        .dst = s_command_job.root, .src = (args->root != EMBED_NULL) ? args->root : "", .bytes = root_length + 1ULL});
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned long long length =
            cellul.len(&(CatenaFinitaCfg){.src = args->words[at], .cap = CLI_COMMAND_JOB_BYTES});
        memor.cpy(&(MemoriaCfg){.dst = s_command_job.text + used, .src = args->words[at], .bytes = length + 1ULL});
        s_command_job.words[at] = s_command_job.text + used;
        used += length + 1ULL;
    }
    s_command_job.words[args->count] = EMBED_NULL;
    s_command_job.count = args->count;
    s_command_job.terminal = item.terminal;
    if (!terminal_tabs_printed(&(TerminalTabsCfg){.name = args->name, .number_out = &s_command_job.number}))
    {
        mmgr_line_put(args->err_msg, command_line_message("command-job.terminal-no-room-command"));
        return 0;
    }
    EMBED_ATOMIC_STORE(&s_command_job.running, 1u);
    s_command_job.thread = (Thread){command_job_run, EMBED_NULL, PLATFORM_PRIORITY_WORK, {0}, 0u};
    s_command_job.started = 1;
    // the job never runs on the window's thread, which alone takes its prints. A full ring of prints would wait there
    // for that thread for good
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &s_command_job.thread))
    {
        s_command_job.started = 0;
        EMBED_ATOMIC_STORE(&s_command_job.running, 0u);
        terminal_tabs_print(&(TerminalTabsCfg){.number = s_command_job.number, .ended = 1, .code = NO_CODE});
        mmgr_line_put(args->err_msg, command_line_message("command-job.no-thread-free-command"));
        return 0;
    }
    return 1;
}

int cli_command_job_runs(const CliCommandJobCfg *args)
{
    (void)args;
    return EMBED_ATOMIC_LOAD(&s_command_job.running) != 0u;
}

void cli_command_job_waited(void)
{
    if (s_command_job.started)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_command_job.thread);
        s_command_job.started = 0;
    }
}
