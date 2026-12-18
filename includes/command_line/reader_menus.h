// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reader_menus.h: the reader's own menus and toolbar, as menus.json in orior's own folder sets them out. A menu of the
// reader's with the title of one of orior's takes its place on the bar. The others go before Help. `hide` takes
// orior's menus away by their titles or words.
//
// An item names a command of orior's catalog, under the reader's label where it gives one. It can also be a line, or a
// list of items under a label of its own. An item that names no command shows, and the reader cannot choose it. Each
// command keeps its keys. The toolbar's items are the same, each with the icon that it names. The tables are the
// process's own, at fixed bounds (reader_menus.c)
#ifndef CLI_READER_MENUS_H
#define CLI_READER_MENUS_H
#include "cli_internal.h"
#include "commands.h"
#include "embed_dispatch_layout.h"

typedef struct CliReaderMenusCfg CliReaderMenusCfg;

// The bit that marks a menu or a list of the reader's. A menu of the bar, or the list of an item, with this bit names
// the reader's menu or list of the number under it. The catalog's own tokens never reach this bit
#define CLI_MENUS_READER 0x80000000u
// The bounds of the reader's menus: the menus, the lists that they and their items hold, and the items in all. Then
// the titles that `hide` names, the bytes of every label and title, and the bytes of menus.json that the code reads
#define CLI_READER_MENUS 16u
#define CLI_READER_LISTS 64u
#define CLI_READER_ITEMS 512u
#define CLI_READER_HIDE 16u
#define CLI_READER_TEXT (32u << 10u)
#define CLI_READER_FILE (256u << 10u)

// menus.json read again. Where its text changed, the code sets out the reader's menus and toolbar again and writes 1
// into `changed_out`. The menus that are open close first.
//
// A file that is not there gives orior's menus alone. A file that is no JSON gives orior's menus too, and 0 with why.
// A file past the bounds keeps what fits, and 0 with why. Else 1
int cli_reader_menus_read(const CliReaderMenusCfg *args);
// menus.json made where it is not there, with a note on its parts, its path into `path_out`: 1, or 0 with why
int cli_reader_menus_file(const CliReaderMenusCfg *args);
// how many items the reader's toolbar holds, and the item `at` into `item` with its icon's name into `icon_out`. The
// name is empty where the item names none. 1, or 0 past the items
unsigned int cli_reader_toolbar_count(const CliReaderMenusCfg *args);
int cli_reader_toolbar_item(const CliReaderMenusCfg *args);

// Inside a job of the catalog alone (commands_menus.c, cli_commands.c):
//
// - whether the reader's order of the bar holds: 1 with how many titles the bar shows into `count_out`. It is 0 where
//   the file has no menus and no `hide`, and the catalog's own titles hold. Then the menu of the title `at`, the
//   catalog's own number or one with CLI_MENUS_READER.
// - the title and the list of the reader's menu `menu`.
// - how many rows the reader's list `list` holds, and the row `at` into `item`: 1, or 0 past its rows.
int cli_reader_titles(const CliReaderMenusCfg *args);
unsigned int cli_reader_title_menu(const CliReaderMenusCfg *args);
const char *cli_reader_title_text(const CliReaderMenusCfg *args);
unsigned int cli_reader_list(const CliReaderMenusCfg *args);
unsigned int cli_reader_list_rows(const CliReaderMenusCfg *args);
int cli_reader_list_row(const CliReaderMenusCfg *args);

struct CliReaderMenusCfg
{
    VerbaLinea *err_msg;
    char *path_out;
    int *changed_out;
    unsigned int *count_out;
    unsigned int at;
    unsigned int menu;
    unsigned int list;
    CliItem *item;
    const char **icon_out;
};

typedef struct
{
    int (*read)(const CliReaderMenusCfg *args);
    int (*file)(const CliReaderMenusCfg *args);
    unsigned int (*toolbar_count)(const CliReaderMenusCfg *args);
    int (*toolbar_item)(const CliReaderMenusCfg *args);
} CliReaderMenusNs;
EMBED_TABLE_LAYOUT(CliReaderMenusNs, read, file, toolbar_count, toolbar_item);
EMBED_TABLE_STORAGE CliReaderMenusNs cli_reader_menus EMBED_UNUSED = {
    .read = cli_reader_menus_read,
    .file = cli_reader_menus_file,
    .toolbar_count = cli_reader_toolbar_count,
    .toolbar_item = cli_reader_toolbar_item,
};

#endif
