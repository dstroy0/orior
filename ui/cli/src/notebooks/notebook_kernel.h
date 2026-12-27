// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook_kernel.h: an open notebook's kernel. The code reads the kernels that the machine has once, into one cell. It
// picks one of them and starts it with the notebook receiver, the model its context. It runs a code cell on it, clears
// its outputs, and binds its run to the id that the kernel's messages answer. Also the kernel interrupted, restarted
// and stopped. Last, what the notebook's bar shows of it: its display text and the tools that can act now
// (notebook_kernel.c)
#ifndef NOTEBOOK_KERNEL_H
#define NOTEBOOK_KERNEL_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliNotebookKernelStateCfg CliNotebookKernelStateCfg;
typedef struct CliNotebookKernelPickCfg CliNotebookKernelPickCfg;
typedef struct CliNotebookKernelRunCfg CliNotebookKernelRunCfg;
typedef struct CliNotebookKernelStopCfg CliNotebookKernelStopCfg;

// the bar's tools, a bit each in the mask the tools entry answers: Run All, Restart and Run All, Interrupt, Restart and
// Stop
#define CLI_NOTEBOOK_TOOL_RUN_ALL 1u
#define CLI_NOTEBOOK_TOOL_RESTART_RUN_ALL 2u
#define CLI_NOTEBOOK_TOOL_INTERRUPT 4u
#define CLI_NOTEBOOK_TOOL_RESTART 8u
#define CLI_NOTEBOOK_TOOL_STOP 16u

// A kernel that the machine has, a row of the kernels' movable cell read out by copy. That is its name, its display
// text, its language, and whether it does not have what it runs on. Also the line that installs that where it does not
// have it, empty where not
typedef struct
{
    char name[NAME_MAX_LEN];
    char display[NAME_MAX_LEN];
    char language[NAME_MAX_LEN];
    int lacks;
    char install[PATH_MAX_LEN];
} CliNotebookKernelRow;

// the text that the kernel box of the notebook under `key` shows, its bytes into `length_out`. That is the display text
// of the kernel that runs or starts, or `no kernel`
const char *cli_notebook_kernel_label(const CliNotebookKernelStateCfg *args);
// the mask of the bar's tools that can act now. Run All and Restart and Run All can act with a code cell, and
// Interrupt, Restart and Stop while a kernel runs. Stop can also act while a kernel starts
unsigned int cli_notebook_kernel_tools(const CliNotebookKernelStateCfg *args);
// the language of the notebook under `key`, which colors its code cells, empty where the key has no notebook
const char *cli_notebook_kernel_language(const CliNotebookKernelStateCfg *args);
// the count of the machine's kernels, read once
unsigned int cli_notebook_kernels(const CliNotebookKernelPickCfg *args);
// the kernel `at` into `row`. 1, or 0 past the last
int cli_notebook_kernel_at(const CliNotebookKernelPickCfg *args);
// the kernels as the menus' own rows, with a row that posts its install line for a kernel that does not have what it
// needs. 1 where the code built them
int cli_notebook_kernels_menu(const CliNotebookKernelPickCfg *args);
// The kernel `name`, else the kernel `at`, started for the notebook under `key` in place of its kernel. A thread starts
// it, and the step then records it in the metadata, or posts why not. 1, or 0 with why written and posted. A kernel
// that does not have what it needs posts its install line
int cli_notebook_kernel_choose(const CliNotebookKernelPickCfg *args);
// the cell `cell` of the notebook under `key` run. The code leaves a markdown cell. It clears a code cell's outputs and
// sends its text to the notebook's kernel. Where none runs, a thread starts the kernel that the notebook records, else
// the first of its language. The cell then waits for it. 1, or 0 with why written and posted
int cli_notebook_kernel_execute(const CliNotebookKernelRunCfg *args);
// every code cell run in order
int cli_notebook_kernel_execute_all(const CliNotebookKernelRunCfg *args);
// the kernel restarted, then every code cell run
int cli_notebook_kernel_restart_execute_all(const CliNotebookKernelRunCfg *args);
// the notebook's kernel interrupted. 1, or 0 with why written
int cli_notebook_kernel_interrupt(const CliNotebookKernelStopCfg *args);
// the kernel stopped and started again on a thread, with every cell's runs, edits and the cells deleted after they ran
// forgotten. 1, or 0 with why written
int cli_notebook_kernel_restart(const CliNotebookKernelStopCfg *args);
// The kernel stopped on a thread, with the sentence posted where the code had to end its process. A kernel that starts
// stops as it comes. 1, or 0 where none ran or started. Each of
// these three calls leaves no cell that runs
int cli_notebook_kernel_end(const CliNotebookKernelStopCfg *args);

struct CliNotebookKernelStateCfg
{
    const char *key;
    unsigned long long *length_out;
};

struct CliNotebookKernelPickCfg
{
    const char *key;
    unsigned int at;
    const char *name;
    CliNotebookKernelRow *row;
    VerbaLinea *err_msg;
};

struct CliNotebookKernelRunCfg
{
    const char *key;
    unsigned int cell;
    VerbaLinea *err_msg;
};

struct CliNotebookKernelStopCfg
{
    const char *key;
    VerbaLinea *err_msg;
};

typedef struct
{
    const char *(*label)(const CliNotebookKernelStateCfg *args);
    unsigned int (*tools)(const CliNotebookKernelStateCfg *args);
    const char *(*language)(const CliNotebookKernelStateCfg *args);
} CliNotebookKernelStateNs;
EMBED_TABLE_LAYOUT(CliNotebookKernelStateNs, label, tools, language);
EMBED_TABLE_STORAGE CliNotebookKernelStateNs cli_notebook_kernel_state EMBED_UNUSED = {
    .label = cli_notebook_kernel_label,
    .tools = cli_notebook_kernel_tools,
    .language = cli_notebook_kernel_language,
};

typedef struct
{
    unsigned int (*kernels)(const CliNotebookKernelPickCfg *args);
    int (*kernel)(const CliNotebookKernelPickCfg *args);
    int (*menu)(const CliNotebookKernelPickCfg *args);
    int (*pick)(const CliNotebookKernelPickCfg *args);
} CliNotebookKernelPickNs;
EMBED_TABLE_LAYOUT(CliNotebookKernelPickNs, kernels, kernel, menu, pick);
EMBED_TABLE_STORAGE CliNotebookKernelPickNs cli_notebook_kernel_pick EMBED_UNUSED = {
    .kernels = cli_notebook_kernels,
    .kernel = cli_notebook_kernel_at,
    .menu = cli_notebook_kernels_menu,
    .pick = cli_notebook_kernel_choose,
};

typedef struct
{
    int (*run)(const CliNotebookKernelRunCfg *args);
    int (*run_all)(const CliNotebookKernelRunCfg *args);
    int (*restart_run_all)(const CliNotebookKernelRunCfg *args);
} CliNotebookKernelRunNs;
EMBED_TABLE_LAYOUT(CliNotebookKernelRunNs, run, run_all, restart_run_all);
EMBED_TABLE_STORAGE CliNotebookKernelRunNs cli_notebook_kernel_run EMBED_UNUSED = {
    .run = cli_notebook_kernel_execute,
    .run_all = cli_notebook_kernel_execute_all,
    .restart_run_all = cli_notebook_kernel_restart_execute_all,
};

typedef struct
{
    int (*interrupt)(const CliNotebookKernelStopCfg *args);
    int (*restart)(const CliNotebookKernelStopCfg *args);
    int (*stop)(const CliNotebookKernelStopCfg *args);
} CliNotebookKernelStopNs;
EMBED_TABLE_LAYOUT(CliNotebookKernelStopNs, interrupt, restart, stop);
EMBED_TABLE_STORAGE CliNotebookKernelStopNs cli_notebook_kernel_stop EMBED_UNUSED = {
    .interrupt = cli_notebook_kernel_interrupt,
    .restart = cli_notebook_kernel_restart,
    .stop = cli_notebook_kernel_end,
};

#endif
