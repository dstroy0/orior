// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// shells.h: a terminal's shell, a passthrough. It starts in a pseudo-terminal the size of its xterm, and the typed text
// goes to it. On its owner's thread, the call reads onto the xterm what it wrote and what waits in its pipe. It never
// reads more than what waits, so that no read waits. The xterm's answers go back to it as they come.
//
// Text typed while it starts waits until the shell wrote and then was quiet for CLI_TERMINAL_SETTLE_MS. The system's
// terminal reads its first input as the answer to where the cursor is. Also, the shell takes keys only once its prompt
// is up.
//
// The call reads a shell whose process ended until its pipe is quiet for CLI_TERMINAL_EXIT_QUIET_MS, since a
// pseudo-console sends its last output after the process. Then it prints `[exited CODE]` on its xterm. It kills a shell
// that got the hang up and still runs CLI_TERMINAL_HANG_UP_MS later (shells.c).
#ifndef CLI_TERMINAL_SHELLS_H
#define CLI_TERMINAL_SHELLS_H
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"
#include "verba_scribo/verba_linea.h"
#include "xterm.h"

typedef struct CliTerminalShellCfg CliTerminalShellCfg;
typedef struct CliTerminalShellSystemCtx CliTerminalShellSystemCtx;

// how long a shell that starts stays quiet before the text typed while it started goes to it. How long a shell that got
// the hang up goes on before the call kills it. How often the call looks at a running shell's pipe. How long an ended
// shell's pipe is quiet before the call prints its end, and the max wait for its last output
#define CLI_TERMINAL_SETTLE_MS 300ULL
#define CLI_TERMINAL_HANG_UP_MS 1000ULL
#define CLI_TERMINAL_LOOK_MS 16ULL
#define CLI_TERMINAL_EXIT_QUIET_MS 100ULL
#define CLI_TERMINAL_EXIT_MAX_MS 2000ULL
// the bytes typed while a shell starts that wait for it
#define CLI_TERMINAL_WAITING_MAX 4096u

// the state of a shell: idle before its start, running, or ended with its end printed
#define CLI_TERMINAL_SHELL_IDLE 0u
#define CLI_TERMINAL_SHELL_RUNNING 1u
#define CLI_TERMINAL_SHELL_EXITED 2u

// One shell: the process, and where it is. Also whether it got the hang up and when, and whether the call killed it.
// Also whether its process ended, with its code, when it ended, and when its pipe last gave bytes after it. Last,
// whether typed text goes straight to it, whether it wrote and when it last did, and the text typed while it started
typedef struct
{
    PlatformProgram spawned;
    unsigned int state;
    int hung_up;
    unsigned long long hung_up_ms;
    int killed;
    int ended;
    long long code;
    unsigned long long ended_ms;
    unsigned long long quiet_ms;
    int ready;
    int written;
    unsigned long long written_ms;
    unsigned int waiting_size;
    unsigned char waiting[CLI_TERMINAL_WAITING_MAX];
} CliTerminalShell;

// the shell started in `folder`, or in the folder of this process where it is NULL, with its pseudo-terminal the size
// of `xterm`. It runs `words`, the program first and NULL after the last. Where `words` is NULL, it runs the reader's
// shell: ORIOR_SHELL, else on Windows Git's bash as a login shell, and cmd where there is none. Else it runs SHELL as a
// login shell, and bash where SHELL names none.
//
// Its environment is this process's, with TERM xterm-256color and COLORTERM truecolor. Also the PATH that a run takes,
// with orior's folder after it, and PROMPT_COMMAND, which reports bash's folder. 1, or 0 with why put after `err_msg`
// and the shell as it was
int cli_terminal_shell_start(const CliTerminalShellCfg *args);
// `size` bytes of `bytes` typed into the shell. They wait while it starts
void cli_terminal_shell_write(const CliTerminalShellCfg *args);
// a running shell told its xterm's size
void cli_terminal_shell_resize(const CliTerminalShellCfg *args);
// the shell hung up on at `now_ms`. After that it ends, and its owner drains it until it exited
void cli_terminal_shell_end(const CliTerminalShellCfg *args);
// at `now_ms`, the call reads onto `xterm` what waits in the shell's pipe, and reads past it where `xterm` is NULL. It
// sends back the xterm's answers, and sends the text that waited once the shell settles. It kills a shell hung up on
// that goes on too long. It prints an ended shell's end, and lets its process go. 1 where the xterm changed or the
// shell ended, else 0
int cli_terminal_shell_drain(const CliTerminalShellCfg *args);
// the clock's reading for the next drain of the shell: `now_ms` and CLI_TERMINAL_LOOK_MS on, while it runs. 0 for none
unsigned long long cli_terminal_shell_next_ms(const CliTerminalShellCfg *args);
// The shell that this system offers, where ORIOR_SHELL names none (platform/windows/windows_shells.c,
// platform/posix/posix_shells.c). Its program goes into `program`, sized for CLI_PATH_MAX_LEN, and `words[0]` already
// names that buffer. The words after the program go into `words` from 1. Any setting that it starts with goes after the
// `*setting_count` settings
void cli_terminal_shell_system(const CliTerminalShellSystemCtx *args);
struct CliTerminalShellSystemCtx
{
    const char **words;
    char *program;
    PlatformSetting *settings;
    unsigned int *setting_count;
};

struct CliTerminalShellCfg
{
    CliTerminalShell *shell;
    CliTerminalXterm *xterm;
    const char *const *words;
    const char *folder;
    const unsigned char *bytes;
    unsigned long long size;
    unsigned long long now_ms;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*start)(const CliTerminalShellCfg *args);
    void (*write)(const CliTerminalShellCfg *args);
    void (*resize)(const CliTerminalShellCfg *args);
    void (*end)(const CliTerminalShellCfg *args);
    int (*drain)(const CliTerminalShellCfg *args);
    unsigned long long (*next_ms)(const CliTerminalShellCfg *args);
} CliTerminalShellNs;
EMBED_TABLE_LAYOUT(CliTerminalShellNs, start, write, resize, end, drain, next_ms);
EMBED_TABLE_STORAGE CliTerminalShellNs cli_terminal_shell EMBED_UNUSED = {
    .start = cli_terminal_shell_start,
    .write = cli_terminal_shell_write,
    .resize = cli_terminal_shell_resize,
    .end = cli_terminal_shell_end,
    .drain = cli_terminal_shell_drain,
    .next_ms = cli_terminal_shell_next_ms,
};

typedef struct
{
    void (*system)(const CliTerminalShellSystemCtx *args);
} CliTerminalShellSystemNs;
EMBED_TABLE_LAYOUT(CliTerminalShellSystemNs, system);
EMBED_TABLE_STORAGE CliTerminalShellSystemNs cli_terminal_shell_system_table EMBED_UNUSED = {
    .system = cli_terminal_shell_system,
};

#endif
