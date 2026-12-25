// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands_keys.h: the calls of commands.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in commands.c.
#ifndef INCLUDES_COMMAND_LINE_COMMANDS_KEYS_H
#define INCLUDES_COMMAND_LINE_COMMANDS_KEYS_H
#include "../deploy/devcontainer.h"
#include "../formats/cfg_json/cfg_json.h"
#include "../job_ring/job_ring.h"
#include "../json_tree/json_tree.h"
#include "../messages/messages.h"
#include "../pool/pool.h"
#include "../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "command_line_base_calls.h"
#include "commands.h"
#include "embed_types.h"
#include "reader_menus.h"

// the place that commands_cell_claim returns where the cells refuse the growth
#define TEXT_NONE 0xffffffffffffffffULL

typedef struct CommandsCell CommandsCell;

// A movable cell of records that grows as the code adds records: the cell, how many bytes are in use, and its capacity
struct CommandsCell
{
    const CarcerMovableEntry *cell;
    unsigned long long used;
    unsigned long long capacity;
};

typedef struct
{
    unsigned int object;
    const char *name;
    char *out;
    embed_word capacity;
    unsigned int at;
    CommandLineItem *item;
    unsigned int list;
    const char *word_text;
    CommandLineItem *items;
    unsigned int count;
    unsigned int capacity_u32;
    const char *keys_tail;
    CommandsCell *held;
    unsigned long long bytes;
    const char *text;
    unsigned long long length;
    const char *command;
    unsigned int level;
    int from;
    int by;
    const CommandLineItem *own;
    unsigned int rows;
    unsigned long long cap;
    CommandLineItem *chosen;
    char character;
    const char *required;
    int *alt;
    int *modded;
    int *chose;
    unsigned int *mods;
    unsigned long long *rest;
    int by_command;
    int by_first;
} CommandsCtx;

// A list of the reader's: its first item in the table, and how many it holds
typedef struct
{
    unsigned int first;
    unsigned int count;
} ReaderList;

// The reader's menus as menus.json last set them out:
//
// - the size and the hash of the text that the code read last, and whether it read one.
// - the items, each with the name of its icon, and how many there are. Then the lists, and how many.
// - each menu's title and list, and how many menus there are.
// - the titles that `hide` names, and how many. Then the toolbar's list, 1 past its number where the file has one.
// - the bar's titles in order, each a menu of the catalog or one with MENUS_READER, and how many.
// - the texts of the labels, titles and icons, the bytes that they use, and whether the file passed a bound.
static struct
{
    unsigned long long size;
    unsigned long long hash;
    int read;
    CommandLineItem item[READER_ITEMS];
    const char *icon[READER_ITEMS];
    unsigned int items;
    ReaderList list[READER_LISTS];
    unsigned int lists;
    const char *title[READER_MENUS];
    unsigned int menu_list[READER_MENUS];
    unsigned int menus;
    const char *hide[READER_HIDE];
    unsigned int hides;
    unsigned int toolbar;
    unsigned int order[MENUS_MAX + READER_MENUS];
    unsigned int ordered;
    char text[READER_TEXT];
    unsigned int text_used;
    int cut;
} s_reader;

unsigned long long commands_cell_claim(const CommandsCtx *args);

unsigned long long commands_text_put(const CommandsCtx *args);

// a character in lower case
char commands_lower(const CommandsCtx *args);

// whether the key `name` is `required`
int commands_is(const CommandsCtx *args);

// a key's name read: whether Alt is down, whether any other modifier is, and the key's own name after them
const char *commands_key_read(const CommandsCtx *args);

// Whether the `bytes` of the stroke `text` name the `length` bytes of the stroke `name`. A stroke is one press, its
// modifiers and its key
int commands_stroke_is(const CommandsCtx *args);

// the bytes of the first stroke of `left` bytes at `text`, up to its space, all of them where no space comes
unsigned long long commands_stroke_bytes(const char *text, unsigned long long left);

// Whether the keys `keys` are a chord whose first stroke names the one stroke `name`
int commands_chord_first(const char *keys, const char *name);

#endif
