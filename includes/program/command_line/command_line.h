// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line.h: the command line: the window's menus as words. `<menu> <command>` is the command of that
// menu, `<menu> <job>` the job of a menu of jobs, and the help is the menus listed.
//
// A command that the terminal can do runs here. That is the start of a job, the list and show commands, the bridge, the
// keys and the version. Every other command acts in the window, and the words come to the window to open with the
// command to run in it. Every job that the window lists is a job here, read from the tree the same way. A run goes
// through the same runner with the same checks. The steps share the terminal, its output streams as it comes, and the
// program exits with the job's code (command_line*.c)
#ifndef COMMAND_LINE_H
#define COMMAND_LINE_H
#include "../../base/system_calls/command_line_base.h"
#include "../machine/state.h"
#include "command_line_calls.h"
#include "embed_dispatch_layout.h"

// the window's command line and its tree (command_line_window.c)
typedef struct
{
    int *window;
} CommandLineWindowCfg;
// the command line run on the words that the program started with, as the system gives them: the code to exit with. The
// field `window` is 1 where the words open the window in its place
int command_line_window(const CommandLineWindowCfg *args);
// the tree that the window opens on, found and readied. Where the window is in a Flatpak's sandbox, the program runs on
// the machine, and every process that it starts stays under it. The code opens the interface for the command line, and
// calls `woken` from the interface's thread as a command comes. It watches the tree, and notes each batch of files
// changed outside the window among its runs. It walks each batch into the tree's branches and passes it to the servers,
// on the watch's own thread
void command_line_tree_begin(void (*woken)(void));
// the catalog's cell taken as the process starts, after the code makes the pool. Thus the cell is at the pool's lowest
// address
void command_line_catalog_alloc(void);
// every server, session and process of the window's ended as the window ends
void command_line_tree_end(void);
// the open tree, EMBED_NULL for none
const char *command_line_root(void);
// 1 where the window's tree is a far host's, in the remote mode that ORIOR_REMOTE begins, else 0
int command_line_remote(void);
// the tree's name, the last part of its folder, empty for none
const char *command_line_tree_name(void);
// the words that the program started with
const Outcome *command_line_launched(void);

// the parts of the status bar a press can land on: the notice, its Silence and Do Not Disturb
#define NOTICES_PRESS_NOTICE 1u
#define NOTICES_PRESS_SILENCE 2u
#define NOTICES_PRESS_FOCUS 3u

// the notices (notices.c), as the page's status bar shows them. A notice that answers a press, or a key that gives a
// command, shows at once while the command runs and NOTICES_ANSWERS_MS after its end. So does the notice of a command
// of the command line. Any other waits for a break in the work, NOTICES_REST_MS of no input or a save. Do Not Disturb
// stops every one until it ends, and a notice whose type the reader put away never shows.
//
// A notice shows NOTICES_DISPLAYED_MS on the status bar, and a failure's NOTICES_FAILED_MS. A press on it takes
// it away. A press on Silence beside it puts its type away for good, saved in orior's folder
#define NOTICES_ANSWERS_MS 1500ULL
#define NOTICES_REST_MS 2000ULL
#define NOTICES_DISPLAYED_MS 5000ULL
#define NOTICES_FAILED_MS 15000ULL
// the notices' arguments: `text` posted, with `failed` where it tells of a failure. Also the key `name` pressed, with
// `editing` where the editor has the keys. Also the part `part` pressed, the focus `on`, and the notices of `type`
// shown again. Also the notices restored from `entries`, and the away notices ended with `away`. Last, the text of the
// notice on show goes into `text_out`, sized for PATH_MAX_LEN, where it is not EMBED_NULL
typedef struct
{
    const char *text;
    int failed;
    const char *name;
    int editing;
    unsigned int part;
    int on;
    const char *type;
    const StateEntries *entries;
    char *away;
    char *text_out;
} NoticesCfg;
// the notice `text` posted, a failure's where `failed` is 1 (notices.c)
void notice_post(const NoticesCfg *args);
// any input noted, for the notices to know when the work rests (notices.c)
void notices_input(void);
// a press of the pointer noted, for the notices to know when the reader commanded (notices.c)
void notices_pointer(void);
// the key `name` noted, while the editor takes the keys where `editing` is 1, for the notices to know when the reader
// commanded (notices.c)
void notices_key(const NoticesCfg *args);
// a command of the command line noted as it starts (notices.c)
void notices_command(void);
// the end of the press, the key or the command noted before. Where that gave a command, the time of its answer
// starts here (notices.c)
void notices_commanded(void);
// a break taken (notices.c)
void command_line_notices_break(void);
// a press on the status bar's part `part` (notices.c)
void notices_press(const NoticesCfg *args);
// Do Not Disturb on or off (notices.c)
void notices_focus(const NoticesCfg *args);
// the type `type` displayed again (notices.c)
void notices_show_again(const NoticesCfg *args);
// the timers whose time came, taken: 1 where anything changed (notices.c)
int notices_step(void);
// the clock's reading of the next timer, 0 for none (notices.c)
unsigned long long notices_due_ms(void);
// the types put away, read in place in `entries` as the window begins. They stay until the window ends (notices.c)
void notices_restore(const NoticesCfg *args);
// every notice let go as the window ends, before its entries go (notices.c)
void notices_end(void);
// 1 where the status bar shows a notice, with its first line in `text_out`, and 0 for none (notices.c)
int notice_displayed(const NoticesCfg *args);
// whether the notice that the status bar shows is a failure's
int command_line_notice_failed(void);
// whether Do Not Disturb is on
int notices_focused(void);
// how many notices wait on Do Not Disturb
unsigned int notices_waiting(void);
// the types of notice put away, one a line, copied into a temporary cell, EMBED_NULL where none is; and the copy given
// back
char *notices_away_alloc(void);
void notices_away_end(const NoticesCfg *args);

typedef struct
{
    void (*run)(const CommandLineInputCfg *args);
} CommandLineInputNs;
EMBED_TABLE_LAYOUT(CommandLineInputNs, run);
EMBED_TABLE_STORAGE CommandLineInputNs command_line_input EMBED_UNUSED = {
    .run = command_line_run,
};

typedef struct
{
    void (*launch_words)(const CommandLineLaunchOutCfg *args);
} CommandLineLaunchOutNs;
EMBED_TABLE_LAYOUT(CommandLineLaunchOutNs, launch_words);
EMBED_TABLE_STORAGE CommandLineLaunchOutNs command_line_launch_out EMBED_UNUSED = {
    .launch_words = command_line_launch_words,
};

typedef struct
{
    const char *(*launch_arg)(const CommandLineCfg *args);
} CommandLineNs;
EMBED_TABLE_LAYOUT(CommandLineNs, launch_arg);
EMBED_TABLE_STORAGE CommandLineNs command_line_table EMBED_UNUSED = {
    .launch_arg = command_line_launch_arg,
};

typedef struct
{
    int (*tree)(const CommandLineNamedCfg *args);
} CommandLineNamedNs;
EMBED_TABLE_LAYOUT(CommandLineNamedNs, tree);
EMBED_TABLE_STORAGE CommandLineNamedNs command_line_named EMBED_UNUSED = {
    .tree = command_line_tree,
};

#endif
