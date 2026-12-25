// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands_reader.c: the calls of commands_reader.h, with the steps that only they take
#include "commands_reader.h"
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

static unsigned int item_words_need_run(const CommandsItemCfg *args)
{
    unsigned int needed = 0u;
    unsigned int depth = 0u;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->item_read->args, .cap = POOL_BYTES});
    for (unsigned long long at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                            .text = args->item_read->args, .at = 0ULL, .size = size, .set = "[]<");
         at < size; at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->item_read->args,
                                    .at = at + 1ULL, .size = size, .set = "[]<"))
    {
        const char mark = args->item_read->args[at];
        depth += (mark == '[') ? 1u : 0u;
        depth -= ((mark == ']') && (depth > 0u)) ? 1u : 0u;
        needed += ((mark == '<') && (depth == 0u)) ? 1u : 0u;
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

// The text `src` of `length` bytes copied into the texts with its end: the copy, or "" where the texts are full. A
// full text marks the file as past a bound
const char *commands_reader_text(const ReaderCtx *args)
{
    if ((args->length + 1ULL) > (unsigned long long)(READER_TEXT - s_reader.text_used))
    {
        s_reader.cut = 1;
        return "";
    }
    char *const copy = s_reader.text + s_reader.text_used;
    memor.cpy(&(MemoriaCfg){.dst = copy, .src = args->src, .bytes = args->length});
    copy[args->length] = '\0';
    // the length fits the texts, whose bytes an unsigned int counts
    s_reader.text_used += (unsigned int)args->length + 1u;
    return copy;
}

// the string of the token `token` copied into the texts: the copy, or "" where the token is no string or the texts are
// full
const char *commands_reader_string(const ReaderCtx *args)
{
    const CfgJsonToken *const token = &args->tokens[args->token];
    if ((args->token == 0u) || (token->type != CFG_JSON_STRING))
    {
        return "";
    }
    char value[LABEL_MAX_LEN];
    if (!cfg_json_string(args->json, token, value, sizeof(value)))
    {
        return "";
    }
    return EMBED_CALL(commands_reader_text, ReaderCtx, .src = value,
                      .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = sizeof(value)}));
}

// The member `label` of the object `token` copied into the texts: the copy, or NULL where it has no such string
const char *commands_reader_member(const ReaderCtx *args)
{
    const unsigned int value = cfg_json_member(args->json, args->tokens, args->token, args->label);
    if ((value == 0u) || (args->tokens[value].type != CFG_JSON_STRING))
    {
        return NULL;
    }
    return EMBED_CALL(commands_reader_string, ReaderCtx, .json = args->json, .tokens = args->tokens, .token = value);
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

// The reader's menu that takes the place of orior's menu of `title` and `word`, READER_MENUS where none does
unsigned int commands_reader_menu_of(const char *title, const char *word)
{
    for (unsigned int at = 0u; at < s_reader.menus; at += 1u)
    {
        if (commands_reader_among(title, word, &s_reader.title[at], 1u))
        {
            return at;
        }
    }
    return READER_MENUS;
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

void commands_reader_toolbar_count_job(void *context)
{
    ReaderToolbarJob *const job = context;
    // the toolbar's count is the list's, which an int holds
    job->out = (s_reader.toolbar != 0u) ? (int)s_reader.list[s_reader.toolbar - 1u].count : 0;
}

void commands_reader_toolbar_item_job(void *context)
{
    ReaderToolbarJob *const job = context;
    const ReaderList *const list = (s_reader.toolbar != 0u) ? &s_reader.list[s_reader.toolbar - 1u] : NULL;
    job->out = (list != NULL) && (job->args->at < list->count);
    if (job->out)
    {
        *job->args->item = s_reader.item[list->first + job->args->at];
        *job->args->icon_out = s_reader.icon[list->first + job->args->at];
    }
}

int reader_titles(const ReaderMenusCfg *args)
{
    // the reader's menus or `hide` change the bar; with neither, the catalog's own titles hold
    *args->count_out = s_reader.ordered;
    return (s_reader.menus != 0u) || (s_reader.hides != 0u);
}

unsigned int reader_title_menu(const ReaderMenusCfg *args)
{
    return (args->at < s_reader.ordered) ? s_reader.order[args->at] : 0u;
}

const char *reader_title_text(const ReaderMenusCfg *args)
{
    const unsigned int own = args->menu & ~MENUS_READER;
    return (own < s_reader.menus) ? s_reader.title[own] : "";
}

unsigned int command_line_reader_list(const ReaderMenusCfg *args)
{
    const unsigned int own = args->menu & ~MENUS_READER;
    return (own < s_reader.menus) ? (MENUS_READER | s_reader.menu_list[own]) : 0u;
}

unsigned int reader_list_rows(const ReaderMenusCfg *args)
{
    const unsigned int own = args->list & ~MENUS_READER;
    return (own < s_reader.lists) ? s_reader.list[own].count : 0u;
}

int reader_list_row(const ReaderMenusCfg *args)
{
    const unsigned int own = args->list & ~MENUS_READER;
    if ((own >= s_reader.lists) || (args->at >= s_reader.list[own].count))
    {
        return 0;
    }
    if (args->item != NULL)
    {
        *args->item = s_reader.item[s_reader.list[own].first + args->at];
    }
    return 1;
}
