// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands_reader.h: the calls of commands.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in commands.c.
#ifndef INCLUDES_COMMAND_LINE_COMMANDS_READER_H
#define INCLUDES_COMMAND_LINE_COMMANDS_READER_H
#include "../../base/job_ring/job_ring.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/command_line_base_calls.h"
#include "../../develop/deploy/devcontainer.h"
#include "../../formats/cfg_json/cfg_json.h"
#include "../../text/json_tree/json_tree.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "commands.h"
#include "commands_keys.h"
#include "embed_types.h"
#include "reader_menus.h"

// One items_release as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} ItemsReleaseJob;

// One command_line_item_words_need as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsItemCfg *args;
    unsigned int out;
} ItemWordsNeedJob;

// One menus_keys_name as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusKeysNameJob;

typedef struct
{
    const char *json;
    const CfgJsonToken *tokens;
    unsigned int token;
    const char *src;
    unsigned long long length;
    const char *label;
    unsigned int at;
    const char *bytes;
    unsigned long long size;
    unsigned long long *hash_out;
    VerbaLinea *err_msg;
    int *changed_out;
} ReaderCtx;

// One read of the toolbar as a job: what the caller asks, and what the job gives back
typedef struct
{
    const ReaderMenusCfg *args;
    int out;
} ReaderToolbarJob;

void commands_items_release_job(void *context);

void commands_item_words_need_job(void *context);

void commands_menus_keys_name_job(void *context);

// whether `title`, a title or a word of a menu of orior's, is among `names`, `count` of them
int commands_reader_among(const char *title, const char *word, const char *const *names, unsigned int count);

// FNV-1a over `size` bytes of `bytes`, into `hash_out`: the read compares it with the last
void commands_reader_hash(const ReaderCtx *args);

#endif
