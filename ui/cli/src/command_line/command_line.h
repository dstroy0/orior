// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line.h: the command line: the window's menus as words. `imp <menu> <command>` is the command of that
// menu, `imp <menu> <job>` the job of a menu of jobs, and the help is the menus listed.
//
// A command that the terminal can do runs here. That is the start of a job, the list and show commands, the bridge, the
// keys and the version. Every other command acts in the window, and the words come to the window to open with the
// command to run in it. Every job that the window lists is a job here, read from the tree the same way. A run goes
// through the same runner with the same checks. The steps share the terminal, its output streams as it comes, and the
// program exits with the job's code (command_line*.c)
#ifndef COMMAND_LINE_H
#define COMMAND_LINE_H
#include "../machine/state.h"
#include "cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliCommandLineInputCfg CliCommandLineInputCfg;
typedef struct CliCommandLineNamedCfg CliCommandLineNamedCfg;
typedef struct CliCommandLineCfg CliCommandLineCfg;
typedef struct CliCommandLineLaunchOutCfg CliCommandLineLaunchOutCfg;

// the max words that a command the window runs gets, and the bytes they take
#define CLI_LAUNCH_ARGS 256u
#define CLI_LAUNCH_TEXT (1u << 16u)

// What the command line's words come to: the code to exit with, or, where `window`, the window to open. That is the
// tree to open it on, where the words named one, or the tree on another machine, as the link reads its address. Also
// the command of its menus to run once it is up, with its words. With no command, the window opens and runs none
typedef struct
{
    int window;
    int code;
    char root[CLI_PATH_MAX_LEN];
    int has_root;
    char menu[CLI_NAME_MAX_LEN];
    char command[CLI_NAME_MAX_LEN];
    unsigned int args;
    unsigned int arg_at[CLI_LAUNCH_ARGS];
    char text[CLI_LAUNCH_TEXT];
    unsigned int used;
} CliOutcome;

// the words given on the command line, `count` of them, run, into `outcome`. A command runs here, with the code to exit
// with, or the window opens for one that acts there
void cli_command_line_run(const CliCommandLineInputCfg *args);
// the words that name a launch's command, as the command line takes them, written into `out`
void cli_launch_words(const CliCommandLineLaunchOutCfg *args);
// the word `at` of a launch's command
const char *cli_launch_arg(const CliCommandLineCfg *args);
// the tree that a command works on, into `root`, sized for CLI_PATH_MAX_LEN: 1, or 0 with why given. That is the folder
// that `named` names, else the one above which the code finds the tree's marker. It becomes the tree whose tools come
// first
int cli_command_line_tree(const CliCommandLineNamedCfg *args);
// the console let go where this process is the only one on it (windows_container.c, posix_container.c). That is the
// console that Windows opens for a console program started from outside a terminal. A process started from a terminal
// keeps the terminal's console, and elsewhere the call does nothing
void cli_console_let_go(void);

// the window's command line and its tree (command_line_window.c)
typedef struct
{
    int *window;
} CliCommandLineWindowCfg;
// the command line run on the words that the program started with, as the system gives them: the code to exit with. The
// field `window` is 1 where the words open the window in its place
int cli_command_line_window(const CliCommandLineWindowCfg *args);
// the tree that the window opens on, found and readied. Where the window is in a Flatpak's sandbox, imp runs on the
// machine, and every process that it starts stays under it. The code opens the interface for the command line, and
// calls `woken` from the interface's thread as a command comes. It watches the tree, and notes each batch of files
// changed outside the window among its runs. It walks each batch into the tree's branches and passes it to the servers,
// on the watch's own thread
void cli_command_line_tree_begin(void (*woken)(void));
// the catalog's cell taken as the process starts, after the code makes the pool. Thus the cell is at the pool's lowest
// address
void cli_command_line_catalog_alloc(void);
// every server, session and process of the window's ended as the window ends
void cli_command_line_tree_end(void);
// the open tree, NULL for none
const char *cli_command_line_root(void);
// 1 where the window's tree is a far host's, in the remote mode that ORIOR_REMOTE begins, else 0
int cli_command_line_remote(void);
// the tree's name, the last part of its folder, empty for none
const char *cli_command_line_tree_name(void);
// the words that the program started with
const CliOutcome *cli_command_line_launched(void);

// the parts of the status bar a press can land on: the notice, its Silence and Do Not Disturb
#define CLI_NOTICES_PRESS_NOTICE 1u
#define CLI_NOTICES_PRESS_SILENCE 2u
#define CLI_NOTICES_PRESS_FOCUS 3u

// the notices (notices.c), as the page's status bar shows them. A notice that answers a press, or a key that gives a
// command, within CLI_NOTICES_ANSWERS_MS shows at once. Any other waits for a break in the work, CLI_NOTICES_REST_MS of
// no input or a save. Do Not Disturb stops every one until it ends, and a notice whose type the reader put away never
// shows.
//
// A notice shows CLI_NOTICES_DISPLAYED_MS on the status bar, and a failure's CLI_NOTICES_FAILED_MS. A press on it takes
// it away. A press on Silence beside it puts its type away for good, saved in orior's folder
#define CLI_NOTICES_ANSWERS_MS 1500ULL
#define CLI_NOTICES_REST_MS 2000ULL
#define CLI_NOTICES_DISPLAYED_MS 5000ULL
#define CLI_NOTICES_FAILED_MS 15000ULL
// the notices' arguments: `text` posted, with `failed` where it tells of a failure. Also the key `name` pressed, with
// `editing` where the editor has the keys. Also the part `part` pressed, the focus `on`, and the notices of `type`
// shown again. Also the notices restored from `entries`, and the away notices ended with `away`. Last, the text of the
// notice on show goes into `text_out`, sized for CLI_PATH_MAX_LEN, where it is not NULL
typedef struct
{
    const char *text;
    int failed;
    const char *name;
    int editing;
    unsigned int part;
    int on;
    const char *type;
    const CliStateEntries *entries;
    char *away;
    char *text_out;
} CliNoticesCfg;
// the notice `text` posted, a failure's where `failed` is 1 (notices.c)
void cli_notice_post(const CliNoticesCfg *args);
// any input noted, for the notices to know when the work rests (notices.c)
void cli_notices_input(void);
// a press of the pointer noted, for the notices to know when the reader commanded (notices.c)
void cli_notices_pointer(void);
// the key `name` noted, while the editor takes the keys where `editing` is 1, for the notices to know when the reader
// commanded (notices.c)
void cli_notices_key(const CliNoticesCfg *args);
// a break taken (notices.c)
void cli_notices_break(void);
// a press on the status bar's part `part` (notices.c)
void cli_notices_press(const CliNoticesCfg *args);
// Do Not Disturb on or off (notices.c)
void cli_notices_focus(const CliNoticesCfg *args);
// the type `type` displayed again (notices.c)
void cli_notices_show_again(const CliNoticesCfg *args);
// the timers whose time came, taken: 1 where anything changed (notices.c)
int cli_notices_step(void);
// the clock's reading of the next timer, 0 for none (notices.c)
unsigned long long cli_notices_due_ms(void);
// the types put away, read in place in `entries` as the window begins. They stay until the window ends (notices.c)
void cli_notices_restore(const CliNoticesCfg *args);
// every notice let go as the window ends, before its entries go (notices.c)
void cli_notices_end(void);
// 1 where the status bar shows a notice, with its first line in `text_out`, and 0 for none (notices.c)
int cli_notice_displayed(const CliNoticesCfg *args);
// whether the notice that the status bar shows is a failure's
int cli_notice_failed(void);
// whether Do Not Disturb is on
int cli_notices_focused(void);
// how many notices wait on Do Not Disturb
unsigned int cli_notices_waiting(void);
// the types of notice put away, one a line, copied into a temporary cell, NULL where none is; and the copy given back
char *cli_notices_away_alloc(void);
void cli_notices_away_end(const CliNoticesCfg *args);

struct CliCommandLineInputCfg
{
    const char *const *supplied;
    unsigned int count;
    CliOutcome *outcome;
};

struct CliCommandLineNamedCfg
{
    const char *named;
    char *root;
    VerbaLinea *err_msg;
};

struct CliCommandLineCfg
{
    const CliOutcome *launch;
    unsigned int at;
};

struct CliCommandLineLaunchOutCfg
{
    const CliOutcome *launch;
    VerbaLinea *out;
};

typedef struct
{
    void (*run)(const CliCommandLineInputCfg *args);
} CliCommandLineInputNs;
EMBED_TABLE_LAYOUT(CliCommandLineInputNs, run);
EMBED_TABLE_STORAGE CliCommandLineInputNs cli_command_line_input EMBED_UNUSED = {
    .run = cli_command_line_run,
};

typedef struct
{
    void (*launch_words)(const CliCommandLineLaunchOutCfg *args);
} CliCommandLineLaunchOutNs;
EMBED_TABLE_LAYOUT(CliCommandLineLaunchOutNs, launch_words);
EMBED_TABLE_STORAGE CliCommandLineLaunchOutNs cli_command_line_launch_out EMBED_UNUSED = {
    .launch_words = cli_launch_words,
};

typedef struct
{
    const char *(*launch_arg)(const CliCommandLineCfg *args);
} CliCommandLineNs;
EMBED_TABLE_LAYOUT(CliCommandLineNs, launch_arg);
EMBED_TABLE_STORAGE CliCommandLineNs cli_command_line_table EMBED_UNUSED = {
    .launch_arg = cli_launch_arg,
};

typedef struct
{
    int (*tree)(const CliCommandLineNamedCfg *args);
} CliCommandLineNamedNs;
EMBED_TABLE_LAYOUT(CliCommandLineNamedNs, tree);
EMBED_TABLE_STORAGE CliCommandLineNamedNs cli_command_line_named EMBED_UNUSED = {
    .tree = cli_command_line_tree,
};

#endif
