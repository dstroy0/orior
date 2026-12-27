// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands_reader.c: the calls of commands_reader.h, with the steps that only they take
#include "commands_reader.h"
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

static void items_release_run(const MenusCfg *args);
static unsigned int item_words_need_run(const CommandsItemCfg *args);
static int menus_keys_name_run(const MenusCfg *args);

static void items_release_run(const MenusCfg *args)
{
    g_platform_guard->buf_release(args->items, g_command_line_owner);
}

void commands_items_release_job(void *context)
{
    const ItemsReleaseJob *const job = context;
    items_release_run(job->args);
}

// A space ends a word where no bracket and no `<` is open. A word counts one time, and thus `<line>:<col>` is one word
static unsigned int item_words_need_run(const CommandsItemCfg *args)
{
    unsigned int needed = 0u;
    unsigned int depth = 0u;
    unsigned int open = 0u;
    unsigned int counted = 0u;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->item_read->args, .cap = POOL_BYTES});
    for (unsigned long long at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                            .text = args->item_read->args, .at = 0ULL, .size = size, .set = "[]<> ");
         at < size; at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->item_read->args,
                                    .at = at + 1ULL, .size = size, .set = "[]<> "))
    {
        const char mark = args->item_read->args[at];
        depth += (mark == '[') ? 1u : 0u;
        depth -= ((mark == ']') && (depth > 0u)) ? 1u : 0u;
        const unsigned int needs = ((mark == '<') && (depth == 0u) && (counted == 0u)) ? 1u : 0u;
        needed += needs;
        counted |= needs;
        open += (mark == '<') ? 1u : 0u;
        open -= ((mark == '>') && (open > 0u)) ? 1u : 0u;
        counted = ((mark == ' ') && (depth == 0u) && (open == 0u)) ? 0u : counted;
    }
    return needed;
}

void commands_item_words_need_job(void *context)
{
    ItemWordsNeedJob *const job = context;
    job->out = item_words_need_run(job->args);
}

// The keys of a chord are strokes after spaces, as Ctrl+K V. `keys` names `name` where each stroke names its stroke
// and the two have as many
static int menus_keys_name_run(const MenusCfg *args)
{
    const char *keys = args->keys;
    const char *name = args->name;
    unsigned long long keys_left = cellul.len(&(CatenaFinitaCfg){.src = keys, .cap = LABEL_MAX_LEN});
    unsigned long long name_left = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 64ULL});
    while (1)
    {
        const unsigned long long keys_stroke = commands_stroke_bytes(keys, keys_left);
        const unsigned long long name_stroke = commands_stroke_bytes(name, name_left);
        if (!EMBED_CALL(commands_stroke_is, CommandsCtx, .text = keys, .bytes = keys_stroke, .name = name,
                        .length = name_stroke))
        {
            return 0;
        }
        const int keys_more = keys_stroke < keys_left;
        const int name_more = name_stroke < name_left;
        if (!keys_more || !name_more)
        {
            return keys_more == name_more;
        }
        keys += keys_stroke + 1ULL;
        keys_left -= keys_stroke + 1ULL;
        name += name_stroke + 1ULL;
        name_left -= name_stroke + 1ULL;
    }
}

void commands_menus_keys_name_job(void *context)
{
    MenusKeysNameJob *const job = context;
    job->out = menus_keys_name_run(job->args);
}

// whether `title`, a title or a word of a menu of orior's, is among `names`, `count` of them
int commands_reader_among(const char *title, const char *word, const char *const *names, unsigned int count)
{
    int among = 0;
    for (unsigned int at = 0u; !among && (at < count); at += 1u)
    {
        among = cellul.eq(&(CatenaFinitaCfg){.src = names[at], .other = title, .cap = LABEL_MAX_LEN}) ||
                cellul.eq(&(CatenaFinitaCfg){.src = names[at], .other = word, .cap = LABEL_MAX_LEN});
    }
    return among;
}

// FNV-1a over `size` bytes of `bytes`, into `hash_out`: the read compares it with the last
void commands_reader_hash(const ReaderCtx *args)
{
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        hash ^= (unsigned char)args->bytes[at];
        hash *= 0x100000001b3ULL;
    }
    *args->hash_out = hash;
}

int reader_menus_file(const ReaderMenusCfg *args)
{
    return path_err_msg_type_internal.home_ensure_menus(
        &(PathErrMsgTypeCtx){.path_out = args->path_out, .err_msg = args->err_msg});
}
