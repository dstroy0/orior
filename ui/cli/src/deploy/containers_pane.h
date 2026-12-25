// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// containers_pane.h: the Containers pane. It lists the machine's Docker containers, or the pods of the cluster that
// kubectl reaches, as the kind says.
//
// A read is a bounded job of the jobs' ring of threads.c. It runs docker or kubectl, and keeps each container or pod as
// a record of fixed bytes. A text past its bytes keeps its record out of the list, and the status line counts it. The
// job pushes its list on a ticket ring and wakes the view's thread, and the step takes the list. ORIOR_DOCKER and
// ORIOR_KUBECTL name other programs, with words of their own before the tool's.
//
// A start, a stop or a restart runs in the same job, and the list comes again after it. A row's menu acts on its
// container or pod: its logs, a command in it, and a terminal in it. It also gives the acts of a container
// (containers_pane.c)
#ifndef CONTAINERS_PANE_H
#define CONTAINERS_PANE_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

// the kinds of the list: Docker's containers and the cluster's pods
#define CLI_CONTAINERS_DOCKER 0u
#define CLI_CONTAINERS_PODS 1u

// the bytes of a row's texts with their ends, and the max words of a tool's command line with the program
#define CLI_CONTAINERS_TEXT 128u
#define CLI_CONTAINERS_WORDS 24u

// a row's types: a notice, and a container or a pod
#define CLI_CONTAINERS_ROW_NOTICE 0u
#define CLI_CONTAINERS_ROW_ITEM 1u

// One row: its type, and whether its container or pod runs. Its name, a container's name or a pod's `namespace/name`.
// Then a container's image or a pod's containers, and its status, each with its bytes. Last, a pod's first container
typedef struct
{
    unsigned int type;
    int running;
    char text[CLI_CONTAINERS_TEXT];
    unsigned long long text_length;
    char second[CLI_CONTAINERS_TEXT];
    unsigned long long second_length;
    char third[CLI_CONTAINERS_TEXT];
    unsigned long long third_length;
    char container[CLI_CONTAINERS_TEXT];
} CliContainersPaneRow;

// The status line in the pane's own bytes, its length, and whether it reports a failure. Also the kind of the list, and
// whether a read or an act runs
typedef struct
{
    const char *text;
    unsigned long long length;
    int failed;
    unsigned int kind;
    int running;
} CliContainersPaneStatus;

// A tool's command line: the program and its words, `count` of them with the program, in the line's own bytes
typedef struct
{
    const char *word[CLI_CONTAINERS_WORDS + 1u];
    unsigned int count;
    char text[PATH_MAX_LEN * 2u];
} CliContainersLine;

typedef struct CliContainersPaneCfg CliContainersPaneCfg;

// the pane made empty, its kind Docker, with `woken` run as a read ends. The first rows that the window asks for start
// the first read
void cli_containers_pane_begin(const CliContainersPaneCfg *args);
// the job that is out waited for, at once where none is out. The step then takes its list
void cli_containers_pane_waited(const CliContainersPaneCfg *args);
// the list that a read or an act ended taken, and the status line set. 1 where the rows or the status line changed
int cli_containers_pane_step(const CliContainersPaneCfg *args);
// the kind set to `kind`, and the list read again
void cli_containers_pane_kind_set(const CliContainersPaneCfg *args);
// the list read again from docker or kubectl. 1, or 0 where a read or an act runs now
int cli_containers_pane_read(const CliContainersPaneCfg *args);
// The container `name` started, stopped or restarted as `act` says, and the list read again after it. 1, or 0 where a
// read or an act runs now
int cli_containers_pane_act(const CliContainersPaneCfg *args);
// the rows, and the row `at` into `row`: 1, or 0 where there is no such row
unsigned int cli_containers_pane_rows(const CliContainersPaneCfg *args);
int cli_containers_pane_row(const CliContainersPaneCfg *args);
// the status line into `status_out`
void cli_containers_pane_status(const CliContainersPaneCfg *args);
// The command line of the tool of `kind`, its program from its variable or its name, then `words`, `count` of them,
// into `line_out`. 1, or 0 where the words pass its room
int cli_containers_pane_line(const CliContainersPaneCfg *args);
// The command line of `act` on the container or pod that `words` names first, into `line_out`. The act is `logs`, which
// follows the last lines, `terminal`, which runs a shell in it, or `run`, which runs the words after the name in a
// container. A name with a slash names a pod as `namespace/name`, and a second word names its container. 1, or 0 where
// no name comes, the act is none of these, a pod gets `run`, `run` gets no command, or the words pass the line's room
int cli_containers_pane_command(const CliContainersPaneCfg *args);
// the row `at`'s menu opened, or the pane's own past its rows. 1 where it opened
int cli_containers_pane_menu(const CliContainersPaneCfg *args);
struct CliContainersPaneCfg
{
    void (*woken)(void);
    unsigned int kind;
    unsigned int at;
    CliContainersPaneRow *row;
    CliContainersPaneStatus *status_out;
    const char *name;
    const char *act;
    const char *const *words;
    unsigned int count;
    CliContainersLine *line_out;
};

typedef struct
{
    void (*begin)(const CliContainersPaneCfg *args);
    void (*waited)(const CliContainersPaneCfg *args);
    int (*step)(const CliContainersPaneCfg *args);
    void (*kind_set)(const CliContainersPaneCfg *args);
    int (*read)(const CliContainersPaneCfg *args);
    int (*act)(const CliContainersPaneCfg *args);
    unsigned int (*rows)(const CliContainersPaneCfg *args);
    int (*row)(const CliContainersPaneCfg *args);
    void (*status)(const CliContainersPaneCfg *args);
    int (*line)(const CliContainersPaneCfg *args);
    int (*command)(const CliContainersPaneCfg *args);
    int (*menu)(const CliContainersPaneCfg *args);
} CliContainersPaneNs;
EMBED_TABLE_LAYOUT(CliContainersPaneNs, begin, waited, step, kind_set, read, act, rows, row, status, line, command,
                   menu);
EMBED_TABLE_STORAGE CliContainersPaneNs cli_containers_pane EMBED_UNUSED = {
    .begin = cli_containers_pane_begin,
    .waited = cli_containers_pane_waited,
    .step = cli_containers_pane_step,
    .kind_set = cli_containers_pane_kind_set,
    .read = cli_containers_pane_read,
    .act = cli_containers_pane_act,
    .rows = cli_containers_pane_rows,
    .row = cli_containers_pane_row,
    .status = cli_containers_pane_status,
    .line = cli_containers_pane_line,
    .command = cli_containers_pane_command,
    .menu = cli_containers_pane_menu,
};

#endif
