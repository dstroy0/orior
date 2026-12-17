// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands_internal.h: what the files of the commands share. It holds their defines and types, their state
// that two files read, and the calls that one file makes into another (cli_commands.c)
#ifndef CLI_COMMANDS_INTERNAL_H
#define CLI_COMMANDS_INTERNAL_H
#include "../../../../includes/formats/cfg_json/cfg_json.h"
#include "../text/json_tree.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "commands.h"
#include "embed_types.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"

// the place that commands_cell_claim returns where the cells refuse the growth
#define CLI_TEXT_NONE 0xffffffffffffffffULL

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
    CliItem *item;
    unsigned int list;
    const char *word_text;
    CliItem *items;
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
    const CliItem *own;
    unsigned int rows;
    unsigned long long cap;
    CliItem *chosen;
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

// The state that more than one of the commands files reads. The file that defines each one describes it
extern const char *g_commands_text;
extern unsigned long long g_commands_size;
extern CfgJsonToken *g_commands_tokens;
extern unsigned int g_commands_count;
extern const char **g_commands_string;
extern const CarcerMovableEntry *g_commands_menu;
extern unsigned int g_commands_menus;
extern CliJobRing g_commands_menus_jobs;
extern char g_commands_row_label[CLI_LABEL_MAX_LEN];
extern char g_commands_row_args[CLI_PATH_MAX_LEN];

// The calls that one of the commands files makes into another. The file that defines each one describes it
const char *cli_member_string(const CommandsCtx *args);
unsigned long long commands_cell_claim(const CommandsCtx *args);
unsigned long long commands_text_put(const CommandsCtx *args);
void cli_item_read(const CommandsCtx *args);

#endif
