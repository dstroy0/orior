// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands.h: the commands as commands.json lists them, in the program, which the code reads once (cli_commands.c).
// That is the menus, each with its title, its word, its groups and split, and its items flattened, with groups among
// them, in order
#ifndef COMMANDS_H
#define COMMANDS_H
#include "cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliCommandsMenuCfg CliCommandsMenuCfg;
typedef struct CliCommandsMenuGroupsCfg CliCommandsMenuGroupsCfg;
typedef struct CliCommandsMenuCapacityCfg CliCommandsMenuCapacityCfg;
typedef struct CliCommandsWordCfg CliCommandsWordCfg;
typedef struct CliCommandsMenuSplitCfg CliCommandsMenuSplitCfg;
typedef struct CliCommandsMenuTitleCfg CliCommandsMenuTitleCfg;
typedef struct CliCommandsMenuWordCfg CliCommandsMenuWordCfg;
typedef struct CliCommandsCfg CliCommandsCfg;
typedef struct CliCommandsSizeCfg CliCommandsSizeCfg;
typedef struct CliCommandsItemCfg CliCommandsItemCfg;

// the max menus, the max items of one menu, and the longest label, command, keys or words of one
#define CLI_MENUS_MAX 32u

#define CLI_ITEMS_MAX 512u

#define CLI_LABEL_MAX_LEN 256u

// One row of a menu: its label, the command it runs, and the keys that run it in the window. Also the words that it
// takes after its name, or for a part's own row the single word that it runs with. Also what it needs before the reader
// can choose it. Also the name of the state that it shows on or off, empty where it is neither. The int fields are
// these:
//
// - `console`, 1 where the command line runs it in the terminal
// - `setting`, 1 where it is a setting whose key is its chain of commands after its menu's word, joined by dots
// - `each`, 1 where every key that its chain starts, with a dot after it, is its own
// - `machine`, 1 where its key stays on this machine, and the code never carries it
// - `reader`, 1 where only the reader's own settings.json sets it, and a tree's never does
// - `terminal`, 1 where the command line runs it in a terminal where no window is open
// - `line`, `hidden` and `fill`: whether it is a line, whether the menu hides it, and whether the window fills it in
//   when its menu opens
//
// Also the list of the rows under it, 0 where it has none
typedef struct
{
    const char *label;
    const char *command;
    const char *keys;
    const char *args;
    const char *needs;
    const char *checks;
    int console;
    int setting;
    int each;
    int machine;
    int reader;
    int terminal;
    int line;
    int hidden;
    int fill;
    unsigned int list;
    // The label of the words that the command asks for, and an example of them. Each is empty where it asks for none,
    // and NULL in a row that a part builds. Then the kind of code action that the command asks the language server
    // for, as the protocol names it, empty where it asks for none. Then the second keys that run it in the window. They
    // are empty where it has none or the reader sets keys of their own, and NULL in a row that a part builds. Last,
    // what the second keys need on top of `needs`, as `needs` names it, empty where they need no more
    const char *input;
    const char *hint;
    const char *action;
    const char *also;
    const char *also_needs;
} CliItem;

// the menus open at once at max, and a pointer's rest on a row before its items open or a sibling's close. Also the
// place of a menu asked for that did not open under a title: at its point, or at the terminal's key field
#define CLI_MENU_LEVELS 4u
#define CLI_MENU_REST_MS 180ULL
#define CLI_MENU_PLACE_POINT 0u
#define CLI_MENU_PLACE_TERMINAL_KEYS 1u

// the rows of a part's own menu, built when the reader asks for the menu: how many at max
#define CLI_MENU_OWN_ROWS 24u

// One menu open: the list that its rows come from, 0 where they are the titles folded from the bar or a part's own
// rows. Also those own rows where a part hands them in, NULL for none. Also whether its rows are the part's own rows
// built in their cell. Also how many rows it has, and the row marked and the row whose items are open under it, each -1
// for none. Also the number that it took when it opened, a new one each time. Last, how many of its rows the window
// filled in after its list's rows, as the part's own rows built in their cell
typedef struct
{
    unsigned int list;
    const CliItem *own;
    int own_rows;
    unsigned int rows;
    int pointed;
    int opened;
    unsigned int serial;
    unsigned int filled;
} CliMenuOpen;

// The menus open: the title on the bar whose menu is open, -1 for none. Also how many titles the bar shows, and whether
// the rest fold into a last. Also the menus open, one under another, and where the first is where the reader asked for
// it and not under a title. That is at the place that `place` names, with its top left at x, y in the window's pixels
// where that is its point. Also the numbers that the menus took, and the rest that the pointer is in. That is when it
// ends, 0 for none, the level of the row that it rests on, and the row whose items open when it ends
//
// That row is -1 where the rest closes the items open beside a sibling. Also the window's answer to whether the reader
// cannot choose an item, NULL where the reader can choose every item with a command. Also its answer to the state that
// an item shows by the name in its `checks`, 1 on and 0 off, NULL where every state is off. Last, the window builds the
// rows of a list's `fill` row by its name, as the part's own rows. NULL fills no list
typedef struct
{
    int open;
    unsigned int displayed;
    int folded;
    CliMenuOpen level[CLI_MENU_LEVELS];
    unsigned int levels;
    unsigned int place;
    int x;
    int y;
    unsigned int serials;
    unsigned long long rest_due_ms;
    unsigned int rest_level;
    int rest_index;
    int (*disabled)(const CliItem *item);
    int (*checked)(const CliItem *item);
    void (*fill)(const char *name);
} CliMenusOpen;

// What the window gives the open menus: its answers to whether the reader cannot choose an item, and to the state that
// an item shows. Also how it fills a list's rows by name
typedef struct
{
    int (*disabled)(const CliItem *item);
    int (*checked)(const CliItem *item);
    void (*fill)(const char *name);
} CliMenusOpenCfg;

// the window's answers `disabled`, `checked` and `fill` given to the open menus (cli_commands.c)
void cli_menus_answers(const CliMenusOpenCfg *args);

// The menus open as the jobs of the menus put them last. Each value comes from one pass of their turnstiles. They are
// how many levels are open, and the title whose menu is open, -1 for none. Then the place, x and y of a menu asked
// for, and when the rest of the pointer ends in milliseconds, 0 for none (cli_commands.c)
unsigned int cli_menus_levels(void);
int cli_menus_open_title(void);
unsigned int cli_menus_place(void);
int cli_menus_x(void);
int cli_menus_y(void);
unsigned long long cli_menus_rest_due(void);

// how many menus take a title on the bar (cli_commands.c)
unsigned int cli_menu_titles(void);
// what the calls of the menus take. That is the title `at` and the menu `menu`, and the row `at` of the open menu
// `level` into `item`, selectable, pressed into `chosen`, or moved to. Also the menu `level` closed, the bar with
// `displayed` titles, `folded`, and a title or a row opened, `marked`. Also the part's own `rows`, `count` of them,
// opened at `place`, `x`, `y`.
//
// Also an own row `item` added, named `command` with `item_args`, the popup of the menu word `word`, the row `at`
// relabeled `label`, read into `item`, and the word of `item_args`. Also the key `name`, `chose` where it chose, and
// `keys` named `name`. Also the menu `menu`'s items, its `list`'s rows into `items` of `capacity`, `count` items taken
// and released, its list, and whether the bar shows it. Also the command `command`'s own `keys`
typedef struct
{
    unsigned int at;
    unsigned int menu;
    unsigned int level;
    CliItem *item;
    CliItem *chosen;
    unsigned int displayed;
    int folded;
    int marked;
    const CliItem *rows;
    unsigned int count;
    unsigned int place;
    int x;
    int y;
    const char *command;
    const char *item_args;
    const char *word;
    const char *label;
    const char *name;
    int *chose;
    const char *keys;
    unsigned int list;
    CliItem *items;
    unsigned int capacity;
} CliMenusCfg;
// the menu of the title `at` (cli_commands.c)
unsigned int cli_menu_title_menu(const CliMenusCfg *args);
// the title of the menu `menu`, which lasts as long as the program runs (cli_commands.c)
const char *cli_menu_title_text(const CliMenusCfg *args);
// 1 where the window's answer says that the reader cannot choose the item at `rows`, and 0 where it has no answer
// (cli_commands.c)
int cli_menus_disabled(const CliMenusCfg *args);
// 1 where the window's answer says that the item at `rows` shows its state on, and 0 where it has no answer
// (cli_commands.c)
int cli_menus_checked(const CliMenusCfg *args);
// The menu open at `level` as the jobs of the menus put it last. Each value comes from one pass of their turnstiles.
// They are its rows, the row marked and the row whose items are open, each -1 for none. Last, the number that it took
// (cli_commands.c)
unsigned int cli_menus_level_rows(const CliMenusCfg *args);
int cli_menus_level_pointed(const CliMenusCfg *args);
int cli_menus_level_opened(const CliMenusCfg *args);
unsigned int cli_menus_level_serial(const CliMenusCfg *args);
// the row `at` of the menu open at `level`, read into `item`: 1, or 0 past its rows (cli_commands.c)
int cli_menus_row(const CliMenusCfg *args);
// whether the reader can mark the row: a row of items, or an item that the reader can choose (cli_commands.c)
int cli_menus_selectable(const CliMenusCfg *args);
// the menus from `level` on, closed (cli_commands.c)
void cli_menus_close(const CliMenusCfg *args);
// the titles that the bar shows, `displayed`, with the rest folded into a last where `folded` is 1 (cli_commands.c)
void cli_menus_bar(const CliMenusCfg *args);
// the menu of the title `at` opened, with the last that the titles fold into in place of those folded. Every other menu
// closes. Where `marked` is 1, the code marks its first row that the reader can choose (cli_commands.c)
void cli_menus_title_open(const CliMenusCfg *args);
// the items of the row `at` of the menu at `level`, opened beside it the same way (cli_commands.c)
void cli_menus_row_open(const CliMenusCfg *args);
// the `count` rows of a part's own, which stay while they are open, opened as its menu at the place that `place` names.
// Where `rows` is NULL, those are the part's own rows built in their cell. It opens at x, y where that is its point
// (cli_commands.c)
void cli_menus_own_open(const CliMenusCfg *args);
// a part's own rows, built when the reader asks for its menu, which stay while it is open (cli_commands.c)
//
// the rows begun empty
void cli_menus_own_begin(void);
// the `item` added after them, with its texts the part's own, which stay while the menu is open
void cli_menus_own_row(const CliMenusCfg *args);
// a line added
void cli_menus_own_line(void);
// the catalog's item whose command is `command`, added with `args`: 1, or 0 where the catalog has none
int cli_menus_own_named(const CliMenusCfg *args);
// the rows of the popup menu titled `title` added, with each item's args `args` and its lines kept: 1, or 0 where the
// list has no such popup
int cli_menus_popup(const CliMenusCfg *args);
// the label of the row `at`, written again
void cli_menus_own_relabel(const CliMenusCfg *args);
// how many rows there are
unsigned int cli_menus_own_count(void);
// the row `at` read into `item`, with its label and args in the texts of the one row last read. Those stand until the
// next read of a row. Returns 1, or 0 past the rows
int cli_menus_own_read(const CliMenusCfg *args);
// the word that a chosen row's `args` runs with, NULL where the args are a catalog item's pattern or empty
const char *cli_menus_own_word(const CliMenusCfg *args);
// the presses of the menus (cli_commands.c). A press on neither a title nor a row closes every menu
//
// a press on the title `at`: its menu closes where it is open, else it opens
void cli_menus_title_press(const CliMenusCfg *args);
// a press on the row `at` of the menu at `level`: its items open, or the reader chooses it and every menu closes.
// Returns 1 with the row chosen into `chosen`, else 0
int cli_menus_row_press(const CliMenusCfg *args);
// the pointer moved onto the title `at`: its menu opens where another title's is open (cli_commands.c)
void cli_menus_title_move(const CliMenusCfg *args);
// the pointer moved onto the row `at` of the menu at `level`. The code marks it and begins a rest that opens its items
// or closes a sibling's (cli_commands.c)
void cli_menus_row_move(const CliMenusCfg *args);
// the key `name`, taken by the menus. Alt with a title's character opens its menu. While one is open, Up, Down, Home
// and End step the mark, and Left and Right step between the menus. Enter and Space choose, Escape closes the last, Tab
// closes them all, and a character marks the next row that it begins. Returns 1 where the key was theirs, with a row
// chosen into `chosen` and `*chose` 1 (cli_commands.c)
int cli_menus_key(const CliMenusCfg *args);
// the rest's end, taken where it came: 1 where a menu opened or closed (cli_commands.c)
int cli_menus_rest(void);
// whether `keys` names the key `name`, with `Ctrl+` read as `Mod+` and the modifiers in any order. Each stroke of a
// chord, after a space, names its own stroke (cli_commands.c)
int cli_menus_keys_name(const CliMenusCfg *args);
// the item of any menu whose keys are `name` and that the reader can choose, into `item`: 1, or 0 where none is
// (cli_commands.c)
int cli_menus_keyed(const CliMenusCfg *args);
// whether the stroke `name` starts a chord of an item of any menu that the reader can choose, as Ctrl+K starts Ctrl+K V
// (cli_commands.c)
int cli_menus_chord_first(const CliMenusCfg *args);
// the item of any menu whose command is `name`, into `item`: 1, or 0 where none is (cli_commands.c)
int cli_menus_named(const CliMenusCfg *args);

// the bytes of commands.json in the program (plugins_bundled.c, which the build writes)
extern const unsigned char g_cli_commands_json[];
extern const unsigned long long g_cli_commands_json_size;
// the bytes of release_notes.md in the program, the notes of this release (plugins_bundled.c, which the build writes)
extern const unsigned char g_cli_release_notes[];
extern const unsigned long long g_cli_release_notes_size;

// the list read: 1, or 0 with why given (cli_commands.c)
int cli_commands_read(const CliCommandsCfg *args);
// how many menus there are (cli_commands.c)
unsigned int cli_menus(void);
// the menu's title, sized for CLI_LABEL_MAX_LEN (cli_commands.c)
void cli_menu_title(const CliCommandsMenuTitleCfg *args);
// the word that the command line takes for the menu, its title in lower case (cli_commands.c)
void cli_menu_word(const CliCommandsMenuWordCfg *args);
// the menu's split (cli_commands.c)
void cli_menu_split(const CliCommandsMenuSplitCfg *args);
// the menu's groups. Returns their count (cli_commands.c)
unsigned int cli_menu_groups(const CliCommandsMenuGroupsCfg *args);
// every item of the menu, those of its groups among them, in order. Returns their count (cli_commands.c)
unsigned int cli_menu_items(const CliCommandsMenuCapacityCfg *args);
// the count of those items alone, for the cell that a caller sizes for them (cli_commands.c)
unsigned int cli_menu_items_count(const CliMenusCfg *args);
// the rows of the list `list`, a row's own or a menu's, in order and as they stand. Returns their count
// (cli_commands.c)
unsigned int cli_menu_rows(const CliMenusCfg *args);
// the count of those rows alone, for the cell that a caller sizes for them (cli_commands.c)
unsigned int cli_rows_count(const CliMenusCfg *args);
// a cell of `count` items for one read of a menu's items or a list's rows, taken from the temporary tier. The code
// copies the reader's own keys' text after the items, and the items' keys point into it. Returns NULL where the count
// is 0 or the tier refuses it. Only cli_menu_items and cli_menu_rows read into such a cell (cli_commands.c)
CliItem *cli_items_alloc(const CliMenusCfg *args);
// that cell, given back after the read (cli_commands.c)
void cli_items_release(const CliMenusCfg *args);
// the list of the command line's own words, as `line` in the list names them, which cli_menu_rows reads. Returns 0
// where it has none (cli_commands.c)
unsigned int cli_line_list(void);
// the list of a menu's own rows (cli_commands.c)
unsigned int cli_menu_list(const CliMenusCfg *args);
// whether a menu takes a title on the window's bar: it has rows, and it is neither the strip's nor a popup
// (cli_commands.c)
int cli_menu_displayed(const CliMenusCfg *args);
// the item of the menu whose command is `word`: 1, or 0 where it has none (cli_commands.c)
int cli_menu_command(const CliCommandsMenuCfg *args);
// the item among the rows under an item, its `list`, whose command is `word`, the next node of a chain: 1, or 0 where
// none is
int cli_item_command(const CliCommandsMenuCfg *args);
// the node of the settings, the rows of the menu CLI_SETTINGS_MENU, whose chain is the key `word`, with its parts
// joined by dots, read into `item`. A node marked `each` is the node of every key that its chain starts. Returns 1, or
// 0 where none is (cli_commands.c)
#define CLI_SETTINGS_MENU "preferences"
int cli_setting_node(const CliCommandsMenuCfg *args);
// the node of any menu whose chain after the menu's word is `word`, read into `item`: 1, or 0 where none is
int cli_chain_item(const CliCommandsMenuCfg *args);
// the reader's own keys of `command`, the setting `keys.<command>`, laid over the keys that the list gives it. That
// holds from here on, in every item read of it (cli_commands.c)
void cli_commands_keys_own(const CliMenusCfg *args);
// the words that an item needs, each `<word>` of its args outside a bracket (cli_commands.c)
unsigned int cli_item_words_need(const CliCommandsItemCfg *args);
// the menu whose word is `word`: 1, or 0 where none is
int cli_menu_by_name(const CliCommandsWordCfg *args);
// the list's text as read, for the window, its size into `size`
const char *cli_commands_text(const CliCommandsSizeCfg *args);

struct CliCommandsMenuCfg
{
    unsigned int menu;
    unsigned int list;
    const char *word_text;
    CliItem *item;
};

struct CliCommandsMenuGroupsCfg
{
    unsigned int menu;
    char (*groups)[CLI_LABEL_MAX_LEN];
    unsigned int capacity;
};

struct CliCommandsMenuCapacityCfg
{
    unsigned int menu;
    unsigned int capacity;
    CliItem *items;
};

struct CliCommandsWordCfg
{
    const char *word_text;
    unsigned int *menu_pointer;
};

struct CliCommandsMenuSplitCfg
{
    unsigned int menu;
    char *split;
};

struct CliCommandsMenuTitleCfg
{
    unsigned int menu;
    char *title;
};

struct CliCommandsMenuWordCfg
{
    unsigned int menu;
    char *word_out;
};

struct CliCommandsCfg
{
    VerbaLinea *err_msg;
};

struct CliCommandsSizeCfg
{
    unsigned long long *size;
};

struct CliCommandsItemCfg
{
    const CliItem *item_read;
};

typedef struct
{
    int (*read)(const CliCommandsCfg *args);
} CliCommandsNs;
EMBED_TABLE_LAYOUT(CliCommandsNs, read);
EMBED_TABLE_STORAGE CliCommandsNs cli_commands EMBED_UNUSED = {
    .read = cli_commands_read,
};

typedef struct
{
    void (*menu_title)(const CliCommandsMenuTitleCfg *args);
} CliCommandsMenuTitleNs;
EMBED_TABLE_LAYOUT(CliCommandsMenuTitleNs, menu_title);
EMBED_TABLE_STORAGE CliCommandsMenuTitleNs cli_commands_menu_title EMBED_UNUSED = {
    .menu_title = cli_menu_title,
};

typedef struct
{
    void (*menu_word)(const CliCommandsMenuWordCfg *args);
} CliCommandsMenuWordNs;
EMBED_TABLE_LAYOUT(CliCommandsMenuWordNs, menu_word);
EMBED_TABLE_STORAGE CliCommandsMenuWordNs cli_commands_menu_word EMBED_UNUSED = {
    .menu_word = cli_menu_word,
};

typedef struct
{
    void (*menu_split)(const CliCommandsMenuSplitCfg *args);
} CliCommandsMenuSplitNs;
EMBED_TABLE_LAYOUT(CliCommandsMenuSplitNs, menu_split);
EMBED_TABLE_STORAGE CliCommandsMenuSplitNs cli_commands_menu_split EMBED_UNUSED = {
    .menu_split = cli_menu_split,
};

typedef struct
{
    unsigned int (*menu_groups)(const CliCommandsMenuGroupsCfg *args);
} CliCommandsMenuGroupsNs;
EMBED_TABLE_LAYOUT(CliCommandsMenuGroupsNs, menu_groups);
EMBED_TABLE_STORAGE CliCommandsMenuGroupsNs cli_commands_menu_groups EMBED_UNUSED = {
    .menu_groups = cli_menu_groups,
};

typedef struct
{
    unsigned int (*menu_items)(const CliCommandsMenuCapacityCfg *args);
} CliCommandsMenuCapacityNs;
EMBED_TABLE_LAYOUT(CliCommandsMenuCapacityNs, menu_items);
EMBED_TABLE_STORAGE CliCommandsMenuCapacityNs cli_commands_menu_capacity EMBED_UNUSED = {
    .menu_items = cli_menu_items,
};

typedef struct
{
    int (*menu_command)(const CliCommandsMenuCfg *args);
    int (*item_command)(const CliCommandsMenuCfg *args);
} CliCommandsMenuNs;
EMBED_TABLE_LAYOUT(CliCommandsMenuNs, menu_command, item_command);
EMBED_TABLE_STORAGE CliCommandsMenuNs cli_commands_menu EMBED_UNUSED = {
    .menu_command = cli_menu_command,
    .item_command = cli_item_command,
};

typedef struct
{
    unsigned int (*item_words_need)(const CliCommandsItemCfg *args);
} CliCommandsItemNs;
EMBED_TABLE_LAYOUT(CliCommandsItemNs, item_words_need);
EMBED_TABLE_STORAGE CliCommandsItemNs cli_commands_item EMBED_UNUSED = {
    .item_words_need = cli_item_words_need,
};

typedef struct
{
    int (*menu_by_name)(const CliCommandsWordCfg *args);
} CliCommandsWordNs;
EMBED_TABLE_LAYOUT(CliCommandsWordNs, menu_by_name);
EMBED_TABLE_STORAGE CliCommandsWordNs cli_commands_word EMBED_UNUSED = {
    .menu_by_name = cli_menu_by_name,
};

typedef struct
{
    const char *(*text)(const CliCommandsSizeCfg *args);
} CliCommandsSizeNs;
EMBED_TABLE_LAYOUT(CliCommandsSizeNs, text);
EMBED_TABLE_STORAGE CliCommandsSizeNs cli_commands_size EMBED_UNUSED = {
    .text = cli_commands_text,
};

#endif
