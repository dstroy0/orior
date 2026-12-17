// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// terminal_tabs.h: the terminal's tabs, on the window's thread (terminal_tabs.c). Each tab is a shell, its xterm and a
// stored text with a view on it. Also the panel that shows one or two of them, and the place each window starts from
#ifndef CLI_TERMINAL_TABS_H
#define CLI_TERMINAL_TABS_H
#include "../command_line/commands.h"
#include "../machine/state.h"
#include "../../../../includes/terminal/shells.h"
#include "../../../../includes/terminal/xterm.h"

typedef struct CliTerminalTabsPressCfg CliTerminalTabsPressCfg;

// what a press on the panel is on. That is a pane, with `index` 0 for the one displayed and 1 for the one beside it. Or
// a tab or its ×, with `index` its place. Or New Terminal, Split, or the panel on none of these
#define CLI_TERMINAL_HIT_PANE 1u
#define CLI_TERMINAL_HIT_TAB 2u
#define CLI_TERMINAL_HIT_TAB_CLOSE 3u
#define CLI_TERMINAL_HIT_NEW 4u
#define CLI_TERMINAL_HIT_SPLIT 5u
#define CLI_TERMINAL_HIT_PANEL 6u

// the command IDs that the New Terminal and Split buttons run
#define CLI_TERMINAL_NEW_COMMAND "new"
#define CLI_TERMINAL_SPLIT_COMMAND "split"

// the rows of the panel's menu
#define CLI_TERMINAL_MENU_ROWS 7u

// the places of the ring that carries printed text from any thread to the window's thread, as a shift, and its bytes
#define CLI_TERMINAL_PRINTED_SHIFT 8u
#define CLI_TERMINAL_PRINTED_RING_BYTES ((1ULL << CLI_TERMINAL_PRINTED_SHIFT) * sizeof(EmbedTicketRingSlot))

// The panel: whether it is open and whether it takes the keys, and its height in pixels at a scale of one. Also how
// many tabs it has, the tab displayed and the one beside it, -1 for none, and how many panes it shows
typedef struct
{
    int open;
    int keys;
    unsigned int height;
    unsigned int tabs;
    int displayed;
    int beside;
    unsigned int views;
} CliTerminalPanel;

// One pane: the key of its tab's text, NULL until the code stores it, and the text's line that the drawn screen starts
// on. Also the xterm's columns and rows, 0 until the code sizes it. Also the cursor's column and row, and whether the
// cursor shows. Also whether the keys go to its shell
typedef struct
{
    const char *key;
    unsigned long long xterm_line;
    unsigned int columns;
    unsigned int rows;
    unsigned int cursor_x;
    unsigned int cursor_y;
    int cursor_displayed;
    int focused;
} CliTerminalView;

// the tabs' arguments: `entries` and the tree `root` to restore from. Also the command `name` with its `words`, `count`
// of them, and the key `name`. Also `length` bytes of text, the wheel of the view `view` by `notches`, its size
// `columns` by `rows`, and the panel's `height`. Also the view `view` into `out`, and the label of the tab `at` onto
// `label_out`. Then the wake of the window's thread, and the number of a printed tab. Then whether its command ended,
// and with what code, and where the number of a new printed tab goes. Last, where the ID of the command that a key
// runs goes
typedef struct
{
    const CliStateEntries *entries;
    const char *root;
    const char *name;
    const char *const *words;
    unsigned int count;
    const char *bytes;
    unsigned long long length;
    unsigned int view;
    int notches;
    unsigned int columns;
    unsigned int rows;
    unsigned int height;
    CliTerminalView *out;
    unsigned int at;
    VerbaLinea *label_out;
    void (*woken)(void);
    unsigned int number;
    int ended;
    long long code;
    unsigned int *number_out;
    const char **command_out;
} CliTerminalTabsCfg;
// The place read back from `entries`, NULL for none. A shell with no folder of its own starts in the tree's top folder
// `root`. A print wakes the window's thread through `woken`
void cli_terminal_tabs_restore(const CliTerminalTabsCfg *args);
// every shell hung up on and its tabs let go. The code stores the place and the rows of each tab for the next start
void cli_terminal_tabs_end(void);
// the terminal's command `name` run with its `count` `words`: 1, or 0 where it is none of the terminal's
int cli_terminal_tabs_command(const CliTerminalTabsCfg *args);
// a tab added and shown that runs the program at `name` with its `count` `words` in place of the reader's shell. It
// starts in the tree's top folder as its pane gets a size. 1, or 0 where the tabs are full or the words pass its room
int cli_terminal_tabs_run(const CliTerminalTabsCfg *args);
// A tab added and shown that prints what the command `name` writes, and starts no shell. Its number goes into
// `number_out`. 1, or 0 where the tabs are full
int cli_terminal_tabs_printed(const CliTerminalTabsCfg *args);
// From any thread, `length` bytes of `bytes` printed on the printed tab `number`. Where `ended` is 1, the end of its
// command with `code` goes there instead. The window's thread prints them in their order as it steps. A tab that
// closed drops them, and so does a terminal that ended
void cli_terminal_tabs_print(const CliTerminalTabsCfg *args);
// whether the state `name` is on. The state terminal-split is on while a shell is beside the one displayed. The state
// terminal-chosen is on while the pane that the keys go to holds a choice of text. The state terminal-keys is on while
// the panel takes the keys
int cli_terminal_tabs_checked(const CliTerminalTabsCfg *args);
// the panel's menu, its CLI_TERMINAL_MENU_ROWS rows, kept as long as the program runs
const CliItem *cli_terminal_tabs_menu(void);
// The key `name` taken where the panel takes the keys: 1, or 0 where it goes on to the rest of the window. Where the
// catalog gives the key to a command of the panel's menu, the ID of that command goes into `command_out` and the call
// gives 0. Ctrl+C does the same with Copy while the pane holds chosen text
int cli_terminal_tabs_key(const CliTerminalTabsCfg *args);
// the text of `length` bytes, typed where the panel takes the keys: 1, or 0 where it does not
int cli_terminal_tabs_text(const CliTerminalTabsCfg *args);
// a press on what `hit` names, a CLI_TERMINAL_HIT_*. A press elsewhere takes the keys from the panel
void cli_terminal_tabs_press(const CliTerminalTabsPressCfg *args);
// The keys moved with the pointer, as the focus follows it. A `hit` of CLI_TERMINAL_HIT_PANE gives the keys to the
// screen at `index`, 0 or 1. Any other hit takes them from the panel. Returns 1 where the keys changed hands
int cli_terminal_tabs_keys_follow(const CliTerminalTabsPressCfg *args);
// the pointer moved or let go after a press on a pane, passed to the pane's view. The call gives 1, or 0 where no press
// on a pane came before it
int cli_terminal_tabs_pointer(const CliTerminalTabsPressCfg *args);
// the wheel's `rows` over the pane `view`
void cli_terminal_tabs_wheel(const CliTerminalTabsCfg *args);
// the pane `view` sized to `columns` and `rows`
void cli_terminal_tabs_size(const CliTerminalTabsCfg *args);
// the panel's height
void cli_terminal_tabs_height(const CliTerminalTabsCfg *args);
// every shell drained and the place stored once its time comes: 1 where an xterm changed; and the clock's reading of
// its next timer, 0 for none
int cli_terminal_tabs_step(void);
unsigned long long cli_terminal_tabs_next_ms(void);
// the panel as it is
CliTerminalPanel cli_terminal_tabs_panel(void);
// the pane `view` into `out`: 1, or 0 where it shows no tab
int cli_terminal_tabs_view(const CliTerminalTabsCfg *args);
// the label of the tab `at` put after `out`: 1 where its shell ended, else 0
int cli_terminal_tabs_label(const CliTerminalTabsCfg *args);

struct CliTerminalTabsPressCfg
{
    unsigned int hit;
    unsigned int index;
    unsigned long long row;
    unsigned long long column;
    unsigned int clicks;
    int shift;
    int up;
};

#endif
