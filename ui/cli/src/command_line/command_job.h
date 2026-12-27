// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_job.h: a command of the window's menus that impero runs at a terminal or in its console. The window runs it
// in its own process, on a bounded job, as impero runs it. What the command writes prints on a printed tab of the
// terminal as it comes, and its end prints there with its code. One such command runs at a time (command_job.c)
#ifndef CLI_COMMAND_JOB_H
#define CLI_COMMAND_JOB_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/commands.h"
#include "embed_dispatch_layout.h"

typedef struct CliCommandJobCfg CliCommandJobCfg;

// the max words of a command that the job runs, the command not among them. Also the max bytes of those words with
// their ends, and the bytes that the job's output holds before it prints them
#define CLI_COMMAND_JOB_WORDS 32u
#define CLI_COMMAND_JOB_BYTES 4096u
#define CLI_COMMAND_JOB_STAGE 1024u

// 1 where `name` is a command that impero runs at a terminal or in its console, else 0. The `item` says it where the
// call has it, as a menu's row gives it. Without the item the call reads the first item of the name
int cli_command_job_is(const CliCommandJobCfg *args);
// The command `name` with its `count` `words` begun on a bounded job, with a printed tab of its own. It runs on the
// tree at `root`, or on none where `root` is EMBED_NULL. 1, or 0 with why given. A refusal comes where the command
// serves another process on its standard streams, or a command runs already. It also comes where the words pass their
// room, or no tab or thread is free
int cli_command_job_start(const CliCommandJobCfg *args);
// the wait for the job of the last command, before the window ends
void cli_command_job_waited(void);
// 1 while the job of a command runs, else 0
int cli_command_job_runs(const CliCommandJobCfg *args);

struct CliCommandJobCfg
{
    const char *name;
    // The catalog's item that the person chose, or EMBED_NULL where the command comes by its name alone. Two items can
    // give one name, as Preferences' keys and Help's keys do, and a name alone reads as the first of them. A row that a
    // part builds reads as its name alone
    const CommandLineItem *item;
    const char *const *words;
    unsigned int count;
    const char *root;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*is)(const CliCommandJobCfg *args);
    int (*start)(const CliCommandJobCfg *args);
    int (*runs)(const CliCommandJobCfg *args);
} CliCommandJobNs;
EMBED_TABLE_LAYOUT(CliCommandJobNs, is, start, runs);
EMBED_TABLE_STORAGE CliCommandJobNs cli_command_job EMBED_UNUSED = {
    .is = cli_command_job_is,
    .start = cli_command_job_start,
    .runs = cli_command_job_runs,
};

#endif
