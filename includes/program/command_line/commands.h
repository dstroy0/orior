// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands.h: the commands as commands.json lists them, in the program, which the code reads once (commands.c).
// That is the menus, each with its title, its word, its groups and split, and its items flattened, with groups among
// them, in order
#ifndef COMMANDS_H
#define COMMANDS_H
#include "../../base/system_calls/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CommandsMenuCfg CommandsMenuCfg;
typedef struct CommandsMenuGroupsCfg CommandsMenuGroupsCfg;
typedef struct CommandsMenuCapacityCfg CommandsMenuCapacityCfg;
typedef struct CommandsWordCfg CommandsWordCfg;
typedef struct CommandsMenuSplitCfg CommandsMenuSplitCfg;
typedef struct CommandsMenuTitleCfg CommandsMenuTitleCfg;
typedef struct CommandsMenuWordCfg CommandsMenuWordCfg;
typedef struct CommandsCfg CommandsCfg;
typedef struct CommandsSizeCfg CommandsSizeCfg;
typedef struct CommandsItemCfg CommandsItemCfg;

// the max menus, the max items of one menu, and the longest label, command, keys or words of one
#define MENUS_MAX 32u

#define ITEMS_MAX 512u

#define LABEL_MAX_LEN 256u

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
    // and EMBED_NULL in a row that a part builds. Then the kind of code action that the command asks the language
    // server for, as the protocol names it, empty where it asks for none. Then the second keys that run it in the
    // window. They are empty where it has none or the reader sets keys of their own, and EMBED_NULL in a row that a
    // part builds. Last, what the second keys need on top of `needs`, as `needs` names it, empty where they need no
    // more
    const char *input;
    const char *hint;
    const char *action;
    const char *also;
    const char *also_needs;
} CommandLineItem;

// the menus open at once at max, and a pointer's rest on a row before its items open or a sibling's close. Also the
// place of a menu asked for that did not open under a title: at its point, or at the terminal's key field
#define MENU_LEVELS 4u
#define MENU_REST_MS 180ULL
#define MENU_PLACE_POINT 0u
#define MENU_PLACE_TERMINAL_KEYS 1u

// the rows of a part's own menu, built when the reader asks for the menu: how many at max
#define MENU_OWN_ROWS 24u

// One menu open: the list that its rows come from, 0 where they are the titles folded from the bar or a part's own
// rows. Also those own rows where a part hands them in, EMBED_NULL for none. Also whether its rows are the part's own
// rows built in their cell. Also how many rows it has, and the row marked and the row whose items are open under it,
// each -1 for none. Also the number that it took when it opened, a new one each time. Last, how many of its rows the
// window filled in after its list's rows, as the part's own rows built in their cell
typedef struct
{
    unsigned int list;
    const CommandLineItem *own;
    int own_rows;
    unsigned int rows;
    int pointed;
    int opened;
    unsigned int serial;
    unsigned int filled;
} MenuOpen;

// The menus open: the title on the bar whose menu is open, -1 for none. Also how many titles the bar shows, and whether
// the rest fold into a last. Also the menus open, one under another, and where the first is where the reader asked for
// it and not under a title. That is at the place that `place` names, with its top left at x, y in the window's pixels
// where that is its point. Also the numbers that the menus took, and the rest that the pointer is in. That is when it
// ends, 0 for none, the level of the row that it rests on, and the row whose items open when it ends
//
// That row is -1 where the rest closes the items open beside a sibling. Also the window's answer to whether the reader
// cannot choose an item, EMBED_NULL where the reader can choose every item with a command. Also its answer to the state
// that an item shows by the name in its `checks`, 1 on and 0 off, EMBED_NULL where every state is off. Last, the window
// builds the rows of a list's `fill` row by its name, as the part's own rows. EMBED_NULL fills no list
typedef struct
{
    int open;
    unsigned int displayed;
    int folded;
    MenuOpen level[MENU_LEVELS];
    unsigned int levels;
    unsigned int place;
    int x;
    int y;
    unsigned int serials;
    unsigned long long rest_due_ms;
    unsigned int rest_level;
    int rest_index;
    int (*disabled)(const CommandLineItem *item);
    int (*checked)(const CommandLineItem *item);
    void (*fill)(const char *name);
} MenusOpen;

// What the window gives the open menus: its answers to whether the reader cannot choose an item, and to the state that
// an item shows. Also how it fills a list's rows by name
typedef struct
{
    int (*disabled)(const CommandLineItem *item);
    int (*checked)(const CommandLineItem *item);
    void (*fill)(const char *name);
} MenusOpenCfg;

// the window's answers `disabled`, `checked` and `fill` given to the open menus (commands.c)
void menus_answers(const MenusOpenCfg *args);

// The menus open as the jobs of the menus put them last. Each value comes from one pass of their turnstiles. They are
// how many levels are open, and the title whose menu is open, -1 for none. Then the place, x and y of a menu asked
// for, and when the rest of the pointer ends in milliseconds, 0 for none (commands.c)
unsigned int menus_levels(void);
int menus_open_title(void);
unsigned int menus_place(void);
int menus_x(void);
int menus_y(void);
unsigned long long menus_rest_due(void);

// how many menus take a title on the bar (commands.c)
unsigned int menu_titles(void);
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
    CommandLineItem *item;
    CommandLineItem *chosen;
    unsigned int displayed;
    int folded;
    int marked;
    const CommandLineItem *rows;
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
    CommandLineItem *items;
    unsigned int capacity;
} MenusCfg;
// the menu of the title `at` (commands.c)
unsigned int menu_title_menu(const MenusCfg *args);
// the title of the menu `menu`, which lasts as long as the program runs (commands.c)
const char *menu_title_text(const MenusCfg *args);
// 1 where the window's answer says that the reader cannot choose the item at `rows`, and 0 where it has no answer
// (commands.c)
int menus_disabled(const MenusCfg *args);
// 1 where the window's answer says that the item at `rows` shows its state on, and 0 where it has no answer
// (commands.c)
int menus_checked(const MenusCfg *args);
// The menu open at `level` as the jobs of the menus put it last. Each value comes from one pass of their turnstiles.
// They are its rows, the row marked and the row whose items are open, each -1 for none. Last, the number that it took
// (commands.c)
unsigned int menus_level_rows(const MenusCfg *args);
int menus_level_pointed(const MenusCfg *args);
int menus_level_opened(const MenusCfg *args);
unsigned int menus_level_serial(const MenusCfg *args);
// the row `at` of the menu open at `level`, read into `item`: 1, or 0 past its rows (commands.c)
int menus_row(const MenusCfg *args);
// whether the reader can mark the row: a row of items, or an item that the reader can choose (commands.c)
int menus_selectable(const MenusCfg *args);
// the menus from `level` on, closed (commands.c)
void menus_close(const MenusCfg *args);
// the titles that the bar shows, `displayed`, with the rest folded into a last where `folded` is 1 (commands.c)
void menus_bar(const MenusCfg *args);
// the menu of the title `at` opened, with the last that the titles fold into in place of those folded. Every other menu
// closes. Where `marked` is 1, the code marks its first row that the reader can choose (commands.c)
void menus_title_open(const MenusCfg *args);
// the items of the row `at` of the menu at `level`, opened beside it the same way (commands.c)
void menus_row_open(const MenusCfg *args);
// the `count` rows of a part's own, which stay while they are open, opened as its menu at the place that `place` names.
// Where `rows` is EMBED_NULL, those are the part's own rows built in their cell. It opens at x, y where that is its
// point (commands.c)
void menus_own_open(const MenusCfg *args);
// a part's own rows, built when the reader asks for its menu, which stay while it is open (commands.c)
//
// the rows begun empty
void menus_own_begin(void);
// the `item` added after them, with its texts the part's own, which stay while the menu is open
void menus_own_row(const MenusCfg *args);
// a line added
void menus_own_line(void);
// the catalog's item whose command is `command`, added with `args`: 1, or 0 where the catalog has none
int menus_own_named(const MenusCfg *args);
// the rows of the popup menu titled `title` added, with each item's args `args` and its lines kept: 1, or 0 where the
// list has no such popup
int menus_popup(const MenusCfg *args);
// the label of the row `at`, written again
void menus_own_relabel(const MenusCfg *args);
// how many rows there are
unsigned int menus_own_count(void);
// the row `at` read into `item`, with its label and args in the texts of the one row last read. Those stand until the
// next read of a row. Returns 1, or 0 past the rows
int menus_own_read(const MenusCfg *args);
// the word that a chosen row's `args` runs with, EMBED_NULL where the args are a catalog item's pattern or empty
const char *menus_own_word(const MenusCfg *args);
// the presses of the menus (commands.c). A press on neither a title nor a row closes every menu
//
// a press on the title `at`: its menu closes where it is open, else it opens
void menus_title_press(const MenusCfg *args);
// a press on the row `at` of the menu at `level`: its items open, or the reader chooses it and every menu closes.
// Returns 1 with the row chosen into `chosen`, else 0
int menus_row_press(const MenusCfg *args);
// the pointer moved onto the title `at`: its menu opens where another title's is open (commands.c)
void menus_title_move(const MenusCfg *args);
// the pointer moved onto the row `at` of the menu at `level`. The code marks it and begins a rest that opens its items
// or closes a sibling's (commands.c)
void menus_row_move(const MenusCfg *args);
// the key `name`, taken by the menus. Alt with a title's character opens its menu. While one is open, Up, Down, Home
// and End step the mark, and Left and Right step between the menus. Enter and Space choose, Escape closes the last, Tab
// closes them all, and a character marks the next row that it begins. Returns 1 where the key was theirs, with a row
// chosen into `chosen` and `*chose` 1 (commands.c)
int command_line_menus_key(const MenusCfg *args);
// the rest's end, taken where it came: 1 where a menu opened or closed (commands.c)
int menus_rest(void);
// whether `keys` names the key `name`, with `Ctrl+` read as `Mod+` and the modifiers in any order. Each stroke of a
// chord, after a space, names its own stroke (commands.c)
int menus_keys_name(const MenusCfg *args);
// the item of any menu whose keys are `name` and that the reader can choose, into `item`: 1, or 0 where none is
// (commands.c)
int menus_keyed(const MenusCfg *args);
// whether the stroke `name` starts a chord of an item of any menu that the reader can choose, as Ctrl+K starts Ctrl+K V
// (commands.c)
int menus_chord_first(const MenusCfg *args);
// the item of any menu whose command is `name`, into `item`: 1, or 0 where none is (commands.c)
int menus_named(const MenusCfg *args);

// the bytes of commands.json in the program (library_bundle.c writes them)
const unsigned char *bundled_commands_json(void);
unsigned long long bundled_commands_json_size(void);
// the bytes of release_notes.md in the program, the notes of this release (library_bundle.c writes them)
const unsigned char *bundled_release_notes(void);
unsigned long long bundled_release_notes_size(void);

// the list read: 1, or 0 with why given (commands.c)
int command_line_commands_read(const CommandsCfg *args);
// how many menus there are (commands.c)
unsigned int command_line_menus(void);
// the menu's title, sized for LABEL_MAX_LEN (commands.c)
void command_line_menu_title(const CommandsMenuTitleCfg *args);
// the word that the command line takes for the menu, its title in lower case (commands.c)
void command_line_menu_word(const CommandsMenuWordCfg *args);
// the menu's split (commands.c)
void command_line_menu_split(const CommandsMenuSplitCfg *args);
// the menu's groups. Returns their count (commands.c)
unsigned int command_line_menu_groups(const CommandsMenuGroupsCfg *args);
// every item of the menu, those of its groups among them, in order. Returns their count (commands.c)
unsigned int command_line_menu_items(const CommandsMenuCapacityCfg *args);
// the count of those items alone, for the cell that a caller sizes for them (commands.c)
unsigned int menu_items_count(const MenusCfg *args);
// the rows of the list `list`, a row's own or a menu's, in order and as they stand. Returns their count
// (commands.c)
unsigned int command_line_menu_rows(const MenusCfg *args);
// the count of those rows alone, for the cell that a caller sizes for them (commands.c)
unsigned int command_line_rows_count(const MenusCfg *args);
// a cell of `count` items for one read of a menu's items or a list's rows, taken from the temporary tier. The code
// copies the reader's own keys' text after the items, and the items' keys point into it. Returns EMBED_NULL where the
// count is 0 or the tier refuses it. Only command_line_menu_items and command_line_menu_rows read into such a cell
// (commands.c)
CommandLineItem *command_line_items_alloc(const MenusCfg *args);
// that cell, given back after the read (commands.c)
void items_release(const MenusCfg *args);
// the list of the command line's own words, as `line` in the list names them, which command_line_menu_rows reads.
// Returns 0 where it has none (commands.c)
unsigned int line_list(void);
// the list of a menu's own rows (commands.c)
unsigned int command_line_menu_list(const MenusCfg *args);
// whether a menu takes a title on the window's bar: it has rows, and it is neither the strip's nor a popup
// (commands.c)
int menu_displayed(const MenusCfg *args);
// the item of the menu whose command is `word`: 1, or 0 where it has none (commands.c)
int command_line_menu_command(const CommandsMenuCfg *args);
// the item among the rows under an item, its `list`, whose command is `word`, the next node of a chain: 1, or 0 where
// none is
int command_line_item_command(const CommandsMenuCfg *args);
// the node of the settings, the rows of the menu SETTINGS_MENU, whose chain is the key `word`, with its parts
// joined by dots, read into `item`. A node marked `each` is the node of every key that its chain starts. Returns 1, or
// 0 where none is (commands.c)
#define SETTINGS_MENU "preferences"
int setting_node(const CommandsMenuCfg *args);
// the node of any menu whose chain after the menu's word is `word`, read into `item`: 1, or 0 where none is
int chain_item(const CommandsMenuCfg *args);
// the reader's own keys of `command`, the setting `keys.<command>`, laid over the keys that the list gives it. That
// holds from here on, in every item read of it (commands.c)
void commands_keys_own(const MenusCfg *args);
// The words that an item needs, each `<word>` of its args outside a bracket. Parts with no space between them, as
// `<line>:<col>`, are one word (commands.c)
unsigned int command_line_item_words_need(const CommandsItemCfg *args);
// the menu whose word is `word`: 1, or 0 where none is
int command_line_menu_by_name(const CommandsWordCfg *args);
// the list's text as read, for the window, its size into `size`
const char *command_line_commands_text(const CommandsSizeCfg *args);

struct CommandsMenuCfg
{
    unsigned int menu;
    unsigned int list;
    const char *word_text;
    CommandLineItem *item;
};

struct CommandsMenuGroupsCfg
{
    unsigned int menu;
    char (*groups)[LABEL_MAX_LEN];
    unsigned int capacity;
};

struct CommandsMenuCapacityCfg
{
    unsigned int menu;
    unsigned int capacity;
    CommandLineItem *items;
};

struct CommandsWordCfg
{
    const char *word_text;
    unsigned int *menu_pointer;
};

struct CommandsMenuSplitCfg
{
    unsigned int menu;
    char *split;
};

struct CommandsMenuTitleCfg
{
    unsigned int menu;
    char *title;
};

struct CommandsMenuWordCfg
{
    unsigned int menu;
    char *word_out;
};

struct CommandsCfg
{
    VerbaLinea *err_msg;
};

struct CommandsSizeCfg
{
    unsigned long long *size;
};

struct CommandsItemCfg
{
    const CommandLineItem *item_read;
};

typedef struct
{
    int (*read)(const CommandsCfg *args);
} CommandsNs;
EMBED_TABLE_LAYOUT(CommandsNs, read);
EMBED_TABLE_STORAGE CommandsNs command_line_commands EMBED_UNUSED = {
    .read = command_line_commands_read,
};

typedef struct
{
    void (*menu_title)(const CommandsMenuTitleCfg *args);
} CommandsMenuTitleNs;
EMBED_TABLE_LAYOUT(CommandsMenuTitleNs, menu_title);
EMBED_TABLE_STORAGE CommandsMenuTitleNs commands_menu_title EMBED_UNUSED = {
    .menu_title = command_line_menu_title,
};

typedef struct
{
    void (*menu_word)(const CommandsMenuWordCfg *args);
} CommandsMenuWordNs;
EMBED_TABLE_LAYOUT(CommandsMenuWordNs, menu_word);
EMBED_TABLE_STORAGE CommandsMenuWordNs commands_menu_word EMBED_UNUSED = {
    .menu_word = command_line_menu_word,
};

typedef struct
{
    void (*menu_split)(const CommandsMenuSplitCfg *args);
} CommandsMenuSplitNs;
EMBED_TABLE_LAYOUT(CommandsMenuSplitNs, menu_split);
EMBED_TABLE_STORAGE CommandsMenuSplitNs commands_menu_split EMBED_UNUSED = {
    .menu_split = command_line_menu_split,
};

typedef struct
{
    unsigned int (*menu_groups)(const CommandsMenuGroupsCfg *args);
} CommandsMenuGroupsNs;
EMBED_TABLE_LAYOUT(CommandsMenuGroupsNs, menu_groups);
EMBED_TABLE_STORAGE CommandsMenuGroupsNs commands_menu_groups EMBED_UNUSED = {
    .menu_groups = command_line_menu_groups,
};

typedef struct
{
    unsigned int (*menu_items)(const CommandsMenuCapacityCfg *args);
} CommandsMenuCapacityNs;
EMBED_TABLE_LAYOUT(CommandsMenuCapacityNs, menu_items);
EMBED_TABLE_STORAGE CommandsMenuCapacityNs commands_menu_capacity EMBED_UNUSED = {
    .menu_items = command_line_menu_items,
};

typedef struct
{
    int (*menu_command)(const CommandsMenuCfg *args);
    int (*item_command)(const CommandsMenuCfg *args);
} CommandsMenuNs;
EMBED_TABLE_LAYOUT(CommandsMenuNs, menu_command, item_command);
EMBED_TABLE_STORAGE CommandsMenuNs commands_menu EMBED_UNUSED = {
    .menu_command = command_line_menu_command,
    .item_command = command_line_item_command,
};

typedef struct
{
    unsigned int (*item_words_need)(const CommandsItemCfg *args);
} CommandsItemNs;
EMBED_TABLE_LAYOUT(CommandsItemNs, item_words_need);
EMBED_TABLE_STORAGE CommandsItemNs commands_item EMBED_UNUSED = {
    .item_words_need = command_line_item_words_need,
};

typedef struct
{
    int (*menu_by_name)(const CommandsWordCfg *args);
} CommandsWordNs;
EMBED_TABLE_LAYOUT(CommandsWordNs, menu_by_name);
EMBED_TABLE_STORAGE CommandsWordNs commands_word EMBED_UNUSED = {
    .menu_by_name = command_line_menu_by_name,
};

typedef struct
{
    const char *(*text)(const CommandsSizeCfg *args);
} CommandsSizeNs;
EMBED_TABLE_LAYOUT(CommandsSizeNs, text);
EMBED_TABLE_STORAGE CommandsSizeNs commands_size EMBED_UNUSED = {
    .text = command_line_commands_text,
};

#endif
