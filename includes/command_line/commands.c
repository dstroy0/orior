// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands.c: the commands, as commands.json lists them: the window's menus, and the command line's words. A menu
// is a title and its items. A menu of jobs names the catalog's groups that it lists, split by what each job works on
// where `split` asks for that. An item is a label, the command it runs, the keys that run it in the window, and the
// words it takes after its name. Also whether the command line runs it itself, in the terminal, or opens the window to
// run it there.
//
// The window reads the same file for the rest of an item. It reads what it needs before it can act, and a label that
// changes with the scheme. The list is in the program, as the window has the same one, and the code reads it once
//
// This file reads the list and its menus and items. It also has the menus that are open in the window
#include "commands.h"
#include "../deploy/devcontainer.h"
#include "../formats/cfg_json/cfg_json.h"
#include "../job_ring/job_ring.h"
#include "../json_tree/json_tree.h"
#include "../messages/messages.h"
#include "../pool/pool.h"
#include "../text/text.h"
#include "command_line_base_calls.h"
#include "reader_menus.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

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

// The state that more than one of the commands files reads. The file that defines each one describes it
static const char *s_commands_text;
static const char **s_commands_string;
// the token of each menu, in the order the list contains them, in a movable cell of their count
static const CarcerMovableEntry *s_commands_menu;

// The calls that one of the commands files makes into another. The file that defines each one describes it
static const char *member_string(const CommandsCtx *args);
static unsigned long long commands_cell_claim(const CommandsCtx *args);
static unsigned long long commands_text_put(const CommandsCtx *args);
static void command_line_item_read(const CommandsCtx *args);

static unsigned long long s_commands_size;

static CfgJsonToken *s_commands_tokens;

static unsigned int s_commands_count;

static unsigned int s_commands_menus;

// The jobs of the commands and the menus, on a claim and job ring of their own. Only a job reads and writes them
static JobRing s_commands_menus_jobs = JOB_RING_INIT(s_commands_menus_jobs);

// The texts of the one row last read through menus_row or menus_own_read: its label, its args and its keys. The
// code copies them out of the cells that they stand in, which a move may move. The row's texts stand until the next
// read of a row
static char s_commands_row_label[LABEL_MAX_LEN];

static char s_commands_row_args[PATH_MAX_LEN];

// the array of the command line's own words, 0 where the list has none
static unsigned int s_line;

static int commands_read_run(const CommandsCfg *args)
{
    if (s_commands_count != 0u)
    {
        return 1;
    }
    // the list's bytes read as the text they are
    s_commands_text = (const char *)bundled_commands_json();
    s_commands_size = bundled_commands_json_size();
    const unsigned int tokens = EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = s_commands_text,
                                           .size = s_commands_size) +
                                1u;
    // The process reads the list once and keeps its tokens and its strings to the end: the persistent tier
    s_commands_tokens = (s_commands_tokens != NULL)
                            ? s_commands_tokens
                            : g_platform_guard->persistent_buf_alloc(
                                  (unsigned long long)tokens * sizeof(*s_commands_tokens), g_command_line_owner);
    if (s_commands_tokens == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("commands.commands-json-not-enough"));
        return 0;
    }
    CfgJsonParse parse;
    // a list far below what a embed_word counts
    if (!cfg_json_parse_metadata(s_commands_text, (embed_word)s_commands_size, s_commands_tokens, tokens, &parse))
    {
        command_line_message_put(
            &(MessageCfg){.id = "commands.commands-json-line",
                          .out = args->err_msg,
                          .names = (const char *const[]){"reason"},
                          .values = (const char *const[]){parse.reason},
                          .count = 1u,
                          .number_names = (const char *const[]){"line"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(parse.line)},
                          .number_count = 1u});
        return 0;
    }
    s_commands_count = parse.tokens;
    s_commands_string = g_platform_guard->persistent_buf_alloc(
        ((unsigned long long)s_commands_count * sizeof(*s_commands_string)) + s_commands_size + s_commands_count,
        g_command_line_owner);
    if (s_commands_string == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("commands.commands-json-not-enough-2"));
        s_commands_count = 0u;
        return 0;
    }
    char *string_text = (char *)(void *)(s_commands_string + s_commands_count);
    unsigned long long string_left = s_commands_size + s_commands_count;
    for (unsigned int at = 0u; at < s_commands_count; at += 1u)
    {
        s_commands_string[at] = "";
        if (s_commands_tokens[at].type == CFG_JSON_STRING)
        {
            (void)cfg_json_string(s_commands_text, &s_commands_tokens[at], string_text, (embed_word)string_left);
            const unsigned long long used =
                cellul.len(&(CatenaFinitaCfg){.src = string_text, .cap = string_left}) + 1ULL;
            s_commands_string[at] = string_text;
            string_text += used;
            string_left -= used;
        }
    }
    // A label, a title, an input, a hint and a label of a scheme are catalog IDs in the list. Each string of them
    // takes the text of its ID in the message catalog, once
    static const char *const s_texts[6] = {"label", "title", "input", "hint", "dark", "light"};
    for (unsigned int at = 0u; at < s_commands_count; at += 1u)
    {
        for (unsigned int name = 0u; (s_commands_tokens[at].type == CFG_JSON_OBJECT) && (name < 6u); name += 1u)
        {
            const unsigned int value = cfg_json_member(s_commands_text, s_commands_tokens, at, s_texts[name]);
            if ((value != 0u) && (s_commands_tokens[value].type == CFG_JSON_STRING))
            {
                s_commands_string[value] = command_line_message(s_commands_string[value]);
            }
        }
    }
    const unsigned int menus = cfg_json_member(s_commands_text, s_commands_tokens, 0u, "menus");
    if ((menus == 0u) || (s_commands_tokens[menus].type != CFG_JSON_ARRAY))
    {
        mmgr_line_put(args->err_msg, command_line_message("commands.commands-json-contains-no"));
        s_commands_count = 0u;
        return 0;
    }
    const unsigned int line = cfg_json_member(s_commands_text, s_commands_tokens, 0u, "line");
    s_line = ((line != 0u) && (s_commands_tokens[line].type == CFG_JSON_ARRAY)) ? line : 0u;
    s_commands_menu =
        ((s_commands_menu == NULL) && (s_commands_tokens[menus].count != 0u))
            ? g_platform_guard->movable_buf_alloc(
                  (unsigned long long)s_commands_tokens[menus].count * sizeof(unsigned int), g_command_line_owner)
            : s_commands_menu;
    if ((s_commands_menu == NULL) && (s_commands_tokens[menus].count != 0u))
    {
        mmgr_line_put(args->err_msg, command_line_message("commands.commands-json-not-enough-3"));
        s_commands_count = 0u;
        return 0;
    }
    unsigned int at = menus + 1u;
    for (unsigned int each = 0u; each < s_commands_tokens[menus].count; each += 1u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_commands_menu,
                                .offset = (embed_word)s_commands_menus * sizeof(unsigned int),
                                .src = &at,
                                .bytes = sizeof(unsigned int)});
        s_commands_menus += 1u;
        at = s_commands_tokens[at].next;
    }
    return 1;
}

// One command_line_commands_read as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsCfg *args;
    int out;
} CommandsReadJob;

static void commands_read_job(void *context)
{
    CommandsReadJob *const job = context;
    job->out = commands_read_run(job->args);
}

int command_line_commands_read(const CommandsCfg *args)
{
    CommandsReadJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, commands_read_job, &job);
    return job.out;
}

static unsigned int menus_run(void)
{
    return s_commands_menus;
}

// One command_line_menus as a job: what the job gives back
typedef struct
{
    unsigned int out;
} MenusJob;

static void menus_job(void *context)
{
    MenusJob *const job = context;
    job->out = menus_run();
}

unsigned int command_line_menus(void)
{
    MenusJob job = {0};
    job_ring_run(&s_commands_menus_jobs, menus_job, &job);
    return job.out;
}

static unsigned int line_list_run(void)
{
    return s_line;
}

// One line_list as a job: what the job gives back
typedef struct
{
    unsigned int out;
} LineListJob;

static void line_list_job(void *context)
{
    LineListJob *const job = context;
    job->out = line_list_run();
}

unsigned int line_list(void)
{
    LineListJob job = {0};
    job_ring_run(&s_commands_menus_jobs, line_list_job, &job);
    return job.out;
}

// the string member `name` of the object at token `object` into `out`, sized for `capacity`; empty where it has none
EMBED_INLINE void command_line_member_text(const CommandsCtx *args)
{
    const unsigned int value = cfg_json_member(s_commands_text, s_commands_tokens, args->object, args->name);
    args->out[0] = '\0';
    if ((value != 0u) && (s_commands_tokens[value].type == CFG_JSON_STRING))
    {
        // the string as the read holds it, the text of its catalog ID where it is one
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->out, .src = s_commands_string[value], .cap = args->capacity});
    }
}

static void menu_title_run(const CommandsMenuTitleCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    EMBED_CALL(command_line_member_text, CommandsCtx, .object = menu_token, .name = "title", .out = args->title,
               .capacity = LABEL_MAX_LEN);
}

// One command_line_menu_title as a job: what the caller asks
typedef struct
{
    const CommandsMenuTitleCfg *args;
} MenuTitleJob;

static void menu_title_job(void *context)
{
    const MenuTitleJob *const job = context;
    menu_title_run(job->args);
}

void command_line_menu_title(const CommandsMenuTitleCfg *args)
{
    MenuTitleJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menu_title_job, &job);
}

// The word of a menu is the catalog ID of its title past its "menu." part. The word is thus the same in each language
// of the catalog
static void menu_word_run(const CommandsMenuWordCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    static const char s_part[] = "menu.";
    char ident[LABEL_MAX_LEN] = "";
    const unsigned int value = cfg_json_member(s_commands_text, s_commands_tokens, menu_token, "title");
    if ((value != 0u) && (s_commands_tokens[value].type == CFG_JSON_STRING))
    {
        cfg_json_string(s_commands_text, &s_commands_tokens[value], ident, sizeof(ident));
    }
    const int part = cellul.starts(&(CatenaFinitaCfg){.src = ident, .other = s_part, .cap = sizeof(ident)});
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = args->word_out, .src = ident + (part ? (sizeof(s_part) - 1u) : 0u), .cap = LABEL_MAX_LEN});
}

// One command_line_menu_word as a job: what the caller asks
typedef struct
{
    const CommandsMenuWordCfg *args;
} MenuWordJob;

static void menu_word_job(void *context)
{
    const MenuWordJob *const job = context;
    menu_word_run(job->args);
}

void command_line_menu_word(const CommandsMenuWordCfg *args)
{
    MenuWordJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menu_word_job, &job);
}

static void menu_split_run(const CommandsMenuSplitCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    EMBED_CALL(command_line_member_text, CommandsCtx, .object = menu_token, .name = "split", .out = args->split,
               .capacity = LABEL_MAX_LEN);
}

// One command_line_menu_split as a job: what the caller asks
typedef struct
{
    const CommandsMenuSplitCfg *args;
} MenuSplitJob;

static void menu_split_job(void *context)
{
    const MenuSplitJob *const job = context;
    menu_split_run(job->args);
}

void command_line_menu_split(const CommandsMenuSplitCfg *args)
{
    MenuSplitJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menu_split_job, &job);
}

static unsigned int menu_groups_run(const CommandsMenuGroupsCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(s_commands_text, s_commands_tokens, menu_token, "groups");
    if ((list == 0u) || (s_commands_tokens[list].type != CFG_JSON_ARRAY))
    {
        return 0u;
    }
    unsigned int count = 0u;
    unsigned int at = list + 1u;
    for (unsigned int each = 0u; (each < s_commands_tokens[list].count) && (count < args->capacity); each += 1u)
    {
        if (s_commands_tokens[at].type == CFG_JSON_STRING)
        {
            cfg_json_string(s_commands_text, &s_commands_tokens[at], args->groups[count], LABEL_MAX_LEN);
            count += 1u;
        }
        at = s_commands_tokens[at].next;
    }
    return count;
}

// One command_line_menu_groups as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsMenuGroupsCfg *args;
    unsigned int out;
} MenuGroupsJob;

static void menu_groups_job(void *context)
{
    MenuGroupsJob *const job = context;
    job->out = menu_groups_run(job->args);
}

unsigned int command_line_menu_groups(const CommandsMenuGroupsCfg *args)
{
    MenuGroupsJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menu_groups_job, &job);
    return job.out;
}

// the string member `name` of the object at token `object`, located as long as the program runs; empty where it has
// none
static const char *member_string(const CommandsCtx *args)
{
    const unsigned int value = cfg_json_member(s_commands_text, s_commands_tokens, args->object, args->name);
    return ((value != 0u) && (s_commands_tokens[value].type == CFG_JSON_STRING)) ? s_commands_string[value] : "";
}

// the `bytes` more of `held` claimed. Returns where they start, or TEXT_NONE where the cells refuse the growth.
// Where they outgrow a cell, the code puts one of twice the capacity in its place until they fit. It copies the bytes
// through and gives the old back
static unsigned long long commands_cell_claim(const CommandsCtx *args)
{
    if (args->held->used + args->bytes > args->held->capacity)
    {
        unsigned long long capacity = (args->held->capacity != 0ULL) ? args->held->capacity : 1024ULL;
        while (capacity < args->held->used + args->bytes)
        {
            capacity *= 2ULL;
        }
        const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(capacity, g_command_line_owner);
        if (grown == NULL)
        {
            return TEXT_NONE;
        }
        for (unsigned long long at = 0ULL; at < args->held->used; at += LABEL_MAX_LEN)
        {
            char piece[LABEL_MAX_LEN];
            const unsigned long long left = args->held->used - at;
            const unsigned long long size = (left < sizeof(piece)) ? left : sizeof(piece);
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = args->held->cell, .offset = (embed_word)at, .dst = piece, .bytes = (embed_word)size});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = grown, .offset = (embed_word)at, .src = piece, .bytes = (embed_word)size});
        }
        if (args->held->cell != NULL)
        {
            (void)g_platform_guard->movable_buf_release(args->held->cell, g_command_line_owner);
        }
        args->held->cell = grown;
        args->held->capacity = capacity;
    }
    const unsigned long long at = args->held->used;
    args->held->used += args->bytes;
    return at;
}

// `length` bytes of `text` and a zero after them written at the end of `held`: where they start, or TEXT_NONE
// where the cells refuse the growth
static unsigned long long commands_text_put(const CommandsCtx *args)
{
    const unsigned long long at =
        EMBED_CALL(commands_cell_claim, CommandsCtx, .held = args->held, .bytes = args->length + 1ULL);
    if (at == TEXT_NONE)
    {
        return at;
    }
    const char zero = '\0';
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->held->cell, .offset = (embed_word)at, .src = args->text, .bytes = (embed_word)args->length});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->held->cell, .offset = (embed_word)(at + args->length), .src = &zero, .bytes = 1u});
    return at;
}

// The reader's own keys, each a command and the keys that `keys.<command>` in settings.json gives it, laid over the
// keys that the list gives the command. That is the pairs of where each command and its keys start in the keys' text,
// in a movable cell. Also how many pairs there are, and the keys' text in a movable cell of its own
typedef struct
{
    unsigned long long command_at;
    unsigned long long keys_at;
} CommandsOwnKey;

typedef struct
{
    CommandsCell pair;
    unsigned int count;
    CommandsCell text;
} CommandsOwnKeys;
static CommandsOwnKeys s_keys_own;

// where the keys the reader gives the command `command` start in the own keys' text, or TEXT_NONE where the
// reader gives it none
static unsigned long long commands_own_keys_at(const CommandsCtx *args)
{
    for (unsigned int at = 0u; at < s_keys_own.count; at += 1u)
    {
        CommandsOwnKey pair = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_keys_own.pair.cell,
                                                                     .offset = (embed_word)at * sizeof(pair),
                                                                     .dst = &pair,
                                                                     .bytes = sizeof(pair)});
        char named[LABEL_MAX_LEN];
        const unsigned long long named_measured = g_platform_guard->movable_buf_measure(
            &(CarcerMovableCfg){.cell = s_keys_own.text.cell,
                                .offset = (embed_word)pair.command_at,
                                .bytes = (embed_word)(s_keys_own.text.used - pair.command_at)});
        const unsigned long long named_length =
            (named_measured < sizeof(named)) ? named_measured : (sizeof(named) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_keys_own.text.cell,
                                                                     .offset = (embed_word)pair.command_at,
                                                                     .dst = named,
                                                                     .bytes = (embed_word)named_length});
        named[named_length] = '\0';
        if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->command, .cap = LABEL_MAX_LEN}))
        {
            return pair.keys_at;
        }
    }
    return TEXT_NONE;
}

static void commands_keys_own_run(const MenusCfg *args)
{
    const unsigned long long command_length =
        cellul.len(&(CatenaFinitaCfg){.src = args->command, .cap = LABEL_MAX_LEN});
    const unsigned long long keys_length = cellul.len(&(CatenaFinitaCfg){.src = args->keys, .cap = LABEL_MAX_LEN});
    if ((command_length == 0ULL) || (keys_length == 0ULL))
    {
        return;
    }
    // the pair naming the args->command, where one does, else the count: the pair at `at`, read each in turn
    unsigned int at = 0u;
    CommandsOwnKey pair = {0ULL, 0ULL};
    int named_already = 0;
    while (!named_already && (at < s_keys_own.count))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_keys_own.pair.cell,
                                                                     .offset = (embed_word)at * sizeof(pair),
                                                                     .dst = &pair,
                                                                     .bytes = sizeof(pair)});
        char named[LABEL_MAX_LEN];
        const unsigned long long named_measured = g_platform_guard->movable_buf_measure(
            &(CarcerMovableCfg){.cell = s_keys_own.text.cell,
                                .offset = (embed_word)pair.command_at,
                                .bytes = (embed_word)(s_keys_own.text.used - pair.command_at)});
        const unsigned long long named_length =
            (named_measured < sizeof(named)) ? named_measured : (sizeof(named) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_keys_own.text.cell,
                                                                     .offset = (embed_word)pair.command_at,
                                                                     .dst = named,
                                                                     .bytes = (embed_word)named_length});
        named[named_length] = '\0';
        named_already = cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->command, .cap = LABEL_MAX_LEN});
        at += named_already ? 0u : 1u;
    }
    const unsigned long long pair_at =
        (at == s_keys_own.count)
            ? EMBED_CALL(commands_cell_claim, CommandsCtx, .held = &s_keys_own.pair, .bytes = sizeof(CommandsOwnKey))
            : (unsigned long long)at * sizeof(CommandsOwnKey);
    const unsigned long long command_at = (at == s_keys_own.count)
                                              ? EMBED_CALL(commands_text_put, CommandsCtx, .held = &s_keys_own.text,
                                                           .text = args->command, .length = command_length)
                                              : pair.command_at;
    const unsigned long long keys_at =
        EMBED_CALL(commands_text_put, CommandsCtx, .held = &s_keys_own.text, .text = args->keys, .length = keys_length);
    if ((pair_at == TEXT_NONE) || (command_at == TEXT_NONE) || (keys_at == TEXT_NONE))
    {
        return;
    }
    pair = (CommandsOwnKey){command_at, keys_at};
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_keys_own.pair.cell, .offset = (embed_word)pair_at, .src = &pair, .bytes = sizeof(pair)});
    s_keys_own.count += (at == s_keys_own.count) ? 1u : 0u;
}

// One commands_keys_own as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} CommandsKeysOwnJob;

static void commands_keys_own_job(void *context)
{
    const CommandsKeysOwnJob *const job = context;
    commands_keys_own_run(job->args);
}

void commands_keys_own(const MenusCfg *args)
{
    CommandsKeysOwnJob job = {args};
    job_ring_run(&s_commands_menus_jobs, commands_keys_own_job, &job);
}

static char s_row_keys[LABEL_MAX_LEN];

// the item of the object at token `at` read into `item`
static void command_line_item_read(const CommandsCtx *args)
{
    args->item->label = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "label");
    args->item->command = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "command");
    args->item->keys = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "keys");
    // The reader's own keys over the list's, its second keys among them. Where the item is one of a cell of items, they
    // are a copy of the own keys' text in the items' cell's tail. Else they are in the one row's keys
    const unsigned long long keys_at =
        (s_keys_own.count != 0u) ? EMBED_CALL(commands_own_keys_at, CommandsCtx, .command = args->item->command)
                                 : TEXT_NONE;
    args->item->also =
        (keys_at != TEXT_NONE) ? "" : EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "also");
    args->item->also_needs =
        (keys_at != TEXT_NONE) ? "" : EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "also_needs");
    if ((keys_at != TEXT_NONE) && (args->keys_tail != NULL))
    {
        args->item->keys = args->keys_tail + keys_at;
    }
    else if (keys_at != TEXT_NONE)
    {
        const unsigned long long keys_measured = g_platform_guard->movable_buf_measure(
            &(CarcerMovableCfg){.cell = s_keys_own.text.cell,
                                .offset = (embed_word)keys_at,
                                .bytes = (embed_word)(s_keys_own.text.used - keys_at)});
        const unsigned long long keys_length =
            (keys_measured < sizeof(s_row_keys)) ? keys_measured : (sizeof(s_row_keys) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_keys_own.text.cell,
                                                                     .offset = (embed_word)keys_at,
                                                                     .dst = s_row_keys,
                                                                     .bytes = (embed_word)keys_length});
        s_row_keys[keys_length] = '\0';
        args->item->keys = s_row_keys;
    }
    args->item->args = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "args");
    args->item->input = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "input");
    args->item->hint = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "hint");
    args->item->action = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "action");
    args->item->needs = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "needs");
    args->item->checks = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "checks");
    const unsigned int console = cfg_json_member(s_commands_text, s_commands_tokens, args->at, "console");
    args->item->console = (console != 0u) && (s_commands_tokens[console].type == CFG_JSON_TRUE);
    const unsigned int setting = cfg_json_member(s_commands_text, s_commands_tokens, args->at, "setting");
    args->item->setting = (setting != 0u) && (s_commands_tokens[setting].type == CFG_JSON_TRUE);
    const unsigned int each = cfg_json_member(s_commands_text, s_commands_tokens, args->at, "each");
    args->item->each = (each != 0u) && (s_commands_tokens[each].type == CFG_JSON_TRUE);
    const unsigned int machine = cfg_json_member(s_commands_text, s_commands_tokens, args->at, "machine");
    args->item->machine = (machine != 0u) && (s_commands_tokens[machine].type == CFG_JSON_TRUE);
    const unsigned int reader = cfg_json_member(s_commands_text, s_commands_tokens, args->at, "reader");
    args->item->reader = (reader != 0u) && (s_commands_tokens[reader].type == CFG_JSON_TRUE);
    const unsigned int terminal = cfg_json_member(s_commands_text, s_commands_tokens, args->at, "terminal");
    args->item->terminal = (terminal != 0u) && (s_commands_tokens[terminal].type == CFG_JSON_TRUE);
    const unsigned int hidden = cfg_json_member(s_commands_text, s_commands_tokens, args->at, "hidden");
    args->item->hidden = (hidden != 0u) && (s_commands_tokens[hidden].type == CFG_JSON_TRUE);
    args->item->fill = cfg_json_member(s_commands_text, s_commands_tokens, args->at, "fill") != 0u;
    const unsigned int nested = cfg_json_member(s_commands_text, s_commands_tokens, args->at, "items");
    args->item->list = ((nested != 0u) && (s_commands_tokens[nested].type == CFG_JSON_ARRAY)) ? nested : 0u;
    args->item->line = 0;
}

// the item among the entries of the array at token `list`, those of its groups among them, whose command is `word`,
// read into `item`: 1, or 0 where none is
static int flat_find(const CommandsCtx *args)
{
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < s_commands_tokens[args->list].count; each += 1u)
    {
        if (s_commands_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(s_commands_text, s_commands_tokens, at, "command");
            const unsigned int nested = cfg_json_member(s_commands_text, s_commands_tokens, at, "items");
            if ((command != 0u) && cellul.eq(&(CatenaFinitaCfg){
                                       .src = EMBED_CALL(member_string, CommandsCtx, .object = at, .name = "command"),
                                       .other = args->word_text,
                                       .cap = POOL_BYTES}))
            {
                EMBED_CALL(command_line_item_read, CommandsCtx, .at = at, .item = args->item);
                return 1;
            }
            if ((command == 0u) && (nested != 0u) && (s_commands_tokens[nested].type == CFG_JSON_ARRAY) &&
                EMBED_CALL(flat_find, CommandsCtx, .list = nested, .word_text = args->word_text, .item = args->item))
            {
                return 1;
            }
        }
        at = s_commands_tokens[at].next;
    }
    return 0;
}

// every item of the entries of the array at token `list`, those of its groups among them, in order, added to `items`
// from `count`: the count after
static unsigned int command_line_flat(const CommandsCtx *args)
{
    unsigned int count = args->count;
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < s_commands_tokens[args->list].count; each += 1u)
    {
        if (s_commands_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(s_commands_text, s_commands_tokens, at, "command");
            const unsigned int nested = cfg_json_member(s_commands_text, s_commands_tokens, at, "items");
            if ((command != 0u) && (count < args->capacity_u32))
            {
                EMBED_CALL(command_line_item_read, CommandsCtx, .at = at, .item = &args->items[count],
                           .keys_tail = args->keys_tail);
                count += 1u;
            }
            else if ((command == 0u) && (nested != 0u) && (s_commands_tokens[nested].type == CFG_JSON_ARRAY))
            {
                count = EMBED_CALL(command_line_flat, CommandsCtx, .list = nested, .items = args->items, .count = count,
                                   .capacity_u32 = args->capacity_u32, .keys_tail = args->keys_tail);
            }
        }
        at = s_commands_tokens[at].next;
    }
    return count;
}

// the count of the entries of the array at token `list`, those of its groups among them, that name a command
static unsigned int flat_count(const CommandsCtx *args)
{
    unsigned int count = 0u;
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < s_commands_tokens[args->list].count; each += 1u)
    {
        if (s_commands_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(s_commands_text, s_commands_tokens, at, "command");
            const unsigned int nested = cfg_json_member(s_commands_text, s_commands_tokens, at, "items");
            count += (command != 0u) ? 1u : 0u;
            count += ((command == 0u) && (nested != 0u) && (s_commands_tokens[nested].type == CFG_JSON_ARRAY))
                         ? EMBED_CALL(flat_count, CommandsCtx, .list = nested)
                         : 0u;
        }
        at = s_commands_tokens[at].next;
    }
    return count;
}

static unsigned int menu_items_count_run(const MenusCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(s_commands_text, s_commands_tokens, menu_token, "items");
    return ((list != 0u) && (s_commands_tokens[list].type == CFG_JSON_ARRAY))
               ? EMBED_CALL(flat_count, CommandsCtx, .list = list)
               : 0u;
}

// One menu_items_count as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    unsigned int out;
} MenuItemsCountJob;

static void menu_items_count_job(void *context)
{
    MenuItemsCountJob *const job = context;
    job->out = menu_items_count_run(job->args);
}

unsigned int menu_items_count(const MenusCfg *args)
{
    MenuItemsCountJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menu_items_count_job, &job);
    return job.out;
}

static unsigned int rows_count_run(const MenusCfg *args)
{
    if ((args->list & MENUS_READER) != 0u)
    {
        return reader_list_rows(&(ReaderMenusCfg){.list = args->list});
    }
    return (args->list != 0u) ? s_commands_tokens[args->list].count : 0u;
}

// One command_line_rows_count as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    unsigned int out;
} RowsCountJob;

static void rows_count_job(void *context)
{
    RowsCountJob *const job = context;
    job->out = rows_count_run(job->args);
}

unsigned int command_line_rows_count(const MenusCfg *args)
{
    RowsCountJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, rows_count_job, &job);
    return job.out;
}

static CommandLineItem *items_alloc_run(const MenusCfg *args)
{
    if (args->count == 0u)
    {
        return NULL;
    }
    // the items, and after them a copy of the own keys' text, which the items' keys point into
    CommandLineItem *const items = g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)args->count * sizeof(CommandLineItem)) + s_keys_own.text.used, g_command_line_owner);
    if ((items != NULL) && (s_keys_own.text.used != 0ULL))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_keys_own.text.cell,
                                                                     .dst = (void *)(items + args->count),
                                                                     .bytes = (embed_word)s_keys_own.text.used});
    }
    return items;
}

// One command_line_items_alloc as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    CommandLineItem *out;
} ItemsAllocJob;

static void items_alloc_job(void *context)
{
    ItemsAllocJob *const job = context;
    job->out = items_alloc_run(job->args);
}

CommandLineItem *command_line_items_alloc(const MenusCfg *args)
{
    ItemsAllocJob job = {args, NULL};
    job_ring_run(&s_commands_menus_jobs, items_alloc_job, &job);
    return job.out;
}

static void items_release_run(const MenusCfg *args)
{
    g_platform_guard->buf_release(args->items, g_command_line_owner);
}

// One items_release as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} ItemsReleaseJob;

static void items_release_job(void *context)
{
    const ItemsReleaseJob *const job = context;
    items_release_run(job->args);
}

void items_release(const MenusCfg *args)
{
    ItemsReleaseJob job = {args};
    job_ring_run(&s_commands_menus_jobs, items_release_job, &job);
}

static unsigned int menu_rows_run(const MenusCfg *args)
{
    unsigned int count = 0u;
    // the rows of a list of the reader's, each as the reader's table holds it
    if ((args->list & MENUS_READER) != 0u)
    {
        while ((count < args->capacity) &&
               reader_list_row(&(ReaderMenusCfg){.list = args->list, .at = count, .item = &args->items[count]}))
        {
            count += 1u;
        }
        return count;
    }
    unsigned int at = args->list + 1u;
    // the own keys' text lies after the args->items of a cell of command_line_items_alloc
    const char *const keys_tail = (const char *)(const void *)(args->items + args->capacity);
    for (unsigned int each = 0u;
         (args->list != 0u) && (each < s_commands_tokens[args->list].count) && (count < args->capacity); each += 1u)
    {
        CommandLineItem *const item = &args->items[count];
        if (s_commands_tokens[at].type == CFG_JSON_OBJECT)
        {
            EMBED_CALL(command_line_item_read, CommandsCtx, .at = at, .item = item, .keys_tail = keys_tail);
            count += 1u;
        }
        else if (s_commands_tokens[at].type == CFG_JSON_STRING)
        {
            memor.set(&(MemoriaCfg){.dst = item, .val = 0, .bytes = sizeof(*item)});
            item->label = "";
            item->command = "";
            item->keys = "";
            item->args = "";
            item->needs = "";
            item->checks = "";
            item->line = 1;
            count += 1u;
        }
        at = s_commands_tokens[at].next;
    }
    return count;
}

// One command_line_menu_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    unsigned int out;
} MenuRowsJob;

static void menu_rows_job(void *context)
{
    MenuRowsJob *const job = context;
    job->out = menu_rows_run(job->args);
}

unsigned int command_line_menu_rows(const MenusCfg *args)
{
    MenuRowsJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menu_rows_job, &job);
    return job.out;
}

static unsigned int menu_list_run(const MenusCfg *args)
{
    if ((args->menu & MENUS_READER) != 0u)
    {
        return command_line_reader_list(&(ReaderMenusCfg){.menu = args->menu});
    }
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(s_commands_text, s_commands_tokens, menu_token, "items");
    return ((list != 0u) && (s_commands_tokens[list].type == CFG_JSON_ARRAY)) ? list : 0u;
}

// One command_line_menu_list as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    unsigned int out;
} MenuListJob;

static void menu_list_job(void *context)
{
    MenuListJob *const job = context;
    job->out = menu_list_run(job->args);
}

unsigned int command_line_menu_list(const MenusCfg *args)
{
    MenuListJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menu_list_job, &job);
    return job.out;
}

static int menu_displayed_run(const MenusCfg *args)
{
    // a menu of the reader's is on the bar where its order puts it
    if ((args->menu & MENUS_READER) != 0u)
    {
        return 1;
    }
    const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = args->menu});
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int popup = cfg_json_member(s_commands_text, s_commands_tokens, menu_token, "popup");
    return (list != 0u) && (s_commands_tokens[list].count != 0u) &&
           (cfg_json_member(s_commands_text, s_commands_tokens, menu_token, "strip") == 0u) &&
           !((popup != 0u) && (s_commands_tokens[popup].type == CFG_JSON_TRUE));
}

// One menu_displayed as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenuDisplayedJob;

static void menu_displayed_job(void *context)
{
    MenuDisplayedJob *const job = context;
    job->out = menu_displayed_run(job->args);
}

int menu_displayed(const MenusCfg *args)
{
    MenuDisplayedJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menu_displayed_job, &job);
    return job.out;
}

static unsigned int menu_items_run(const CommandsMenuCapacityCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(s_commands_text, s_commands_tokens, menu_token, "items");
    // the own keys' text lies after the items of a cell of command_line_items_alloc
    return ((list != 0u) && (s_commands_tokens[list].type == CFG_JSON_ARRAY))
               ? EMBED_CALL(command_line_flat, CommandsCtx, .list = list, .items = args->items, .count = 0u,
                            .capacity_u32 = args->capacity,
                            .keys_tail = (const char *)(const void *)(args->items + args->capacity))
               : 0u;
}

// One command_line_menu_items as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsMenuCapacityCfg *args;
    unsigned int out;
} MenuItemsJob;

static void menu_items_job(void *context)
{
    MenuItemsJob *const job = context;
    job->out = menu_items_run(job->args);
}

unsigned int command_line_menu_items(const CommandsMenuCapacityCfg *args)
{
    MenuItemsJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menu_items_job, &job);
    return job.out;
}

static int menu_command_run(const CommandsMenuCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(s_commands_text, s_commands_tokens, menu_token, "items");
    return (list != 0u) && (s_commands_tokens[list].type == CFG_JSON_ARRAY) &&
           EMBED_CALL(flat_find, CommandsCtx, .list = list, .word_text = args->word_text, .item = args->item);
}

// One command_line_menu_command as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsMenuCfg *args;
    int out;
} MenuCommandJob;

static void menu_command_job(void *context)
{
    MenuCommandJob *const job = context;
    job->out = menu_command_run(job->args);
}

int command_line_menu_command(const CommandsMenuCfg *args)
{
    MenuCommandJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menu_command_job, &job);
    return job.out;
}

static int item_command_run(const CommandsMenuCfg *args)
{
    return (args->list != 0u) && (s_commands_tokens[args->list].type == CFG_JSON_ARRAY) &&
           EMBED_CALL(flat_find, CommandsCtx, .list = args->list, .word_text = args->word_text, .item = args->item);
}

// One command_line_item_command as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsMenuCfg *args;
    int out;
} ItemCommandJob;

static void item_command_job(void *context)
{
    ItemCommandJob *const job = context;
    job->out = item_command_run(job->args);
}

int command_line_item_command(const CommandsMenuCfg *args)
{
    ItemCommandJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, item_command_job, &job);
    return job.out;
}

// the node among the rows of `list` and the rows under them whose chain is `word_text`, with its parts joined by dots,
// read into `item`. A node marked `each` is the node of every key that its chain starts. Returns 1, or 0 where none is
static int command_line_chain_walk(const CommandsCtx *args)
{
    unsigned int list = args->list;
    const char *part = args->word_text;
    while (list != 0u)
    {
        // the key's next part, up to its next dot or its end
        char named[LABEL_MAX_LEN];
        const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = part, .cap = sizeof(named) - 1ULL});
        const char *const dot = memor.chr(&(MemoriaCfg){.src = part, .val = '.', .bytes = whole});
        const unsigned long long length = (dot != NULL) ? (unsigned long long)(dot - part) : whole;
        memor.cpy(&(MemoriaCfg){.dst = named, .src = part, .bytes = length});
        named[length] = '\0';
        if (!EMBED_CALL(flat_find, CommandsCtx, .list = list, .word_text = named, .item = args->item))
        {
            return 0;
        }
        if ((part[length] == '\0') || args->item->each)
        {
            return 1;
        }
        list = args->item->list;
        part += length + 1ULL;
    }
    return 0;
}

static int setting_node_run(const CommandsMenuCfg *args)
{
    char why[LABEL_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned int menu = 0u;
    return command_line_commands_read(&(CommandsCfg){.err_msg = &err_msg}) &&
           command_line_menu_by_name(&(CommandsWordCfg){.word_text = SETTINGS_MENU, .menu_pointer = &menu}) &&
           EMBED_CALL(command_line_chain_walk, CommandsCtx, .list = command_line_menu_list(&(MenusCfg){.menu = menu}),
                      .word_text = args->word_text, .item = args->item);
}

// One setting_node as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsMenuCfg *args;
    int out;
} SettingNodeJob;

static void setting_node_job(void *context)
{
    SettingNodeJob *const job = context;
    job->out = setting_node_run(job->args);
}

int setting_node(const CommandsMenuCfg *args)
{
    SettingNodeJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, setting_node_job, &job);
    return job.out;
}

static int chain_item_run(const CommandsMenuCfg *args)
{
    char why[LABEL_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!command_line_commands_read(&(CommandsCfg){.err_msg = &err_msg}))
    {
        return 0;
    }
    for (unsigned int menu = 0u; menu < s_commands_menus; menu += 1u)
    {
        if (EMBED_CALL(command_line_chain_walk, CommandsCtx, .list = command_line_menu_list(&(MenusCfg){.menu = menu}),
                       .word_text = args->word_text, .item = args->item))
        {
            return 1;
        }
    }
    return 0;
}

// One chain_item as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsMenuCfg *args;
    int out;
} ChainItemJob;

static void chain_item_job(void *context)
{
    ChainItemJob *const job = context;
    job->out = chain_item_run(job->args);
}

int chain_item(const CommandsMenuCfg *args)
{
    ChainItemJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, chain_item_job, &job);
    return job.out;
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

// One command_line_item_words_need as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsItemCfg *args;
    unsigned int out;
} ItemWordsNeedJob;

static void item_words_need_job(void *context)
{
    ItemWordsNeedJob *const job = context;
    job->out = item_words_need_run(job->args);
}

unsigned int command_line_item_words_need(const CommandsItemCfg *args)
{
    ItemWordsNeedJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, item_words_need_job, &job);
    return job.out;
}

static int menu_by_name_run(const CommandsWordCfg *args)
{
    unsigned int *menu = args->menu_pointer;
    for (unsigned int at = 0u; at < s_commands_menus; at += 1u)
    {
        char named[LABEL_MAX_LEN];
        EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = at, .word_out = named);
        if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->word_text, .cap = POOL_BYTES}))
        {
            *menu = at;
            return 1;
        }
    }
    return 0;
}

// One command_line_menu_by_name as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsWordCfg *args;
    int out;
} MenuByNameJob;

static void menu_by_name_job(void *context)
{
    MenuByNameJob *const job = context;
    job->out = menu_by_name_run(job->args);
}

int command_line_menu_by_name(const CommandsWordCfg *args)
{
    MenuByNameJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menu_by_name_job, &job);
    return job.out;
}

static const char *commands_text_run(const CommandsSizeCfg *args)
{
    unsigned long long *size = args->size;
    *size = s_commands_size;
    return s_commands_text;
}

// One command_line_commands_text as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommandsSizeCfg *args;
    const char *out;
} CommandsTextJob;

static void commands_text_job(void *context)
{
    CommandsTextJob *const job = context;
    job->out = commands_text_run(job->args);
}

const char *command_line_commands_text(const CommandsSizeCfg *args)
{
    CommandsTextJob job = {args, NULL};
    job_ring_run(&s_commands_menus_jobs, commands_text_job, &job);
    return job.out;
}

// The menus open in the window. It holds their levels and rows, and the presses and the moves of
// the pointer on them. It also holds the menus of their own rows, and the keys that open and choose their items.

// the menus open, which only the jobs of the menus read and write
static MenusOpen s_menus_open = {.open = -1};

// The token of the cell of the menus open as the jobs of the menus put them last, and 0 before the first. The atomic
// word holds the integer of the token's address. A reader reads the cell inside a pass of these turnstiles, and no call
// writes a cell after its exchange
static embed_atomic_word s_menus_put;
static EmbedTurnstiles s_menus_put_turnstiles;

// The menus open put in a new cell, and the new cell exchanged for the one in place. The passes before the exchange
// drain, and then the old cell goes back. Where the cells cannot meet the new cell, the cell in place stays
static void commands_menus_put(void)
{
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(sizeof(s_menus_open), g_command_line_owner);
    if ((cell == NULL) || !g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                              .cell = cell, .offset = 0ULL, .src = &s_menus_open, .bytes = sizeof(s_menus_open)}))
    {
        (void)g_platform_guard->movable_buf_release(cell, g_command_line_owner);
        return;
    }
    // the token goes through the atomic word as the integer of its address
    const CarcerMovableEntry *const before = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
        embed_atomic_word_exchange, EmbedAtomicWordExchangeCfg, .word = &s_menus_put,
        .value = (embed_atomic_word_value)(embed_word)cell);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_menus_put_turnstiles);
    (void)g_platform_guard->movable_buf_release(before, g_command_line_owner);
}

typedef struct
{
    unsigned long long offset;
    void *dst;
    unsigned long long bytes;
} CommandsPutCtx;

// The `bytes` at `offset` of the menus open, as the cell in place holds them, read into `dst` inside one pass. Before
// the first put, `dst` keeps what the caller gave it
EMBED_INLINE void commands_menus_put_read(const CommandsPutCtx *args)
{
    // Explicit cast carries the address of a local of the caller as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_menus_put_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)args->dst);
    // the atomic word holds the integer of the token's address
    const CarcerMovableEntry *const cell = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
        embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_menus_put);
    if (cell != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = args->offset, .dst = args->dst, .bytes = args->bytes});
    }
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_menus_put_turnstiles, place);
}

unsigned int menus_levels(void)
{
    unsigned int levels = 0u;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, levels), .dst = &levels,
               .bytes = sizeof(levels));
    return levels;
}

int menus_open_title(void)
{
    int open = -1;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, open), .dst = &open,
               .bytes = sizeof(open));
    return open;
}

unsigned int menus_place(void)
{
    unsigned int place = 0u;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, place), .dst = &place,
               .bytes = sizeof(place));
    return place;
}

int menus_x(void)
{
    int x = 0;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, x), .dst = &x,
               .bytes = sizeof(x));
    return x;
}

int menus_y(void)
{
    int y = 0;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, y), .dst = &y,
               .bytes = sizeof(y));
    return y;
}

unsigned long long menus_rest_due(void)
{
    unsigned long long due_ms = 0ULL;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, rest_due_ms), .dst = &due_ms,
               .bytes = sizeof(due_ms));
    return due_ms;
}

unsigned int menus_level_rows(const MenusCfg *args)
{
    unsigned int rows = 0u;
    if (args->level < MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(MenusOpen, level) + ((unsigned long long)args->level * sizeof(MenuOpen)) +
                             offsetof(MenuOpen, rows),
                   .dst = &rows, .bytes = sizeof(rows));
    }
    return rows;
}

int menus_level_pointed(const MenusCfg *args)
{
    int pointed = -1;
    if (args->level < MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(MenusOpen, level) + ((unsigned long long)args->level * sizeof(MenuOpen)) +
                             offsetof(MenuOpen, pointed),
                   .dst = &pointed, .bytes = sizeof(pointed));
    }
    return pointed;
}

int menus_level_opened(const MenusCfg *args)
{
    int opened = -1;
    if (args->level < MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(MenusOpen, level) + ((unsigned long long)args->level * sizeof(MenuOpen)) +
                             offsetof(MenuOpen, opened),
                   .dst = &opened, .bytes = sizeof(opened));
    }
    return opened;
}

unsigned int menus_level_serial(const MenusCfg *args)
{
    unsigned int serial = 0u;
    if (args->level < MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(MenusOpen, level) + ((unsigned long long)args->level * sizeof(MenuOpen)) +
                             offsetof(MenuOpen, serial),
                   .dst = &serial, .bytes = sizeof(serial));
    }
    return serial;
}

static void menus_answers_run(const MenusOpenCfg *args)
{
    s_menus_open.disabled = args->disabled;
    s_menus_open.checked = args->checked;
    s_menus_open.fill = args->fill;
}

// One menus_answers as a job: what the caller asks
typedef struct
{
    const MenusOpenCfg *args;
} MenusAnswersJob;

static void menus_answers_job(void *context)
{
    const MenusAnswersJob *const job = context;
    menus_answers_run(job->args);
    commands_menus_put();
}

void menus_answers(const MenusOpenCfg *args)
{
    MenusAnswersJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_answers_job, &job);
}

static int menus_disabled_run(const MenusCfg *args)
{
    return (s_menus_open.disabled != NULL) && s_menus_open.disabled(args->rows);
}

// One menus_disabled as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusDisabledJob;

static void menus_disabled_job(void *context)
{
    MenusDisabledJob *const job = context;
    job->out = menus_disabled_run(job->args);
}

int menus_disabled(const MenusCfg *args)
{
    MenusDisabledJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_disabled_job, &job);
    return job.out;
}

static int menus_checked_run(const MenusCfg *args)
{
    return (s_menus_open.checked != NULL) && s_menus_open.checked(args->rows);
}

// One menus_checked as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusCheckedJob;

static void menus_checked_job(void *context)
{
    MenusCheckedJob *const job = context;
    job->out = menus_checked_run(job->args);
}

int menus_checked(const MenusCfg *args)
{
    MenusCheckedJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_checked_job, &job);
    return job.out;
}

static unsigned int menu_titles_run(void)
{
    unsigned int count = 0u;
    // the reader's menus.json sets the bar's titles out where it has menus or hides some
    if (reader_titles(&(ReaderMenusCfg){.count_out = &count}))
    {
        return count;
    }
    for (unsigned int at = 0u; at < s_commands_menus; at += 1u)
    {
        count += menu_displayed(&(MenusCfg){.menu = at}) ? 1u : 0u;
    }
    return count;
}

// One menu_titles as a job: what the job gives back
typedef struct
{
    unsigned int out;
} MenuTitlesJob;

static void menu_titles_job(void *context)
{
    MenuTitlesJob *const job = context;
    job->out = menu_titles_run();
}

unsigned int menu_titles(void)
{
    MenuTitlesJob job = {0};
    job_ring_run(&s_commands_menus_jobs, menu_titles_job, &job);
    return job.out;
}

static unsigned int menu_title_menu_run(const MenusCfg *args)
{
    unsigned int seen = 0u;
    unsigned int titles = 0u;
    if (reader_titles(&(ReaderMenusCfg){.count_out = &titles}))
    {
        return reader_title_menu(&(ReaderMenusCfg){.at = args->at});
    }
    for (unsigned int menu = 0u; menu < s_commands_menus; menu += 1u)
    {
        if (menu_displayed(&(MenusCfg){.menu = menu}))
        {
            if (seen == args->at)
            {
                return menu;
            }
            seen += 1u;
        }
    }
    return 0u;
}

// One menu_title_menu as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    unsigned int out;
} MenuTitleMenuJob;

static void menu_title_menu_job(void *context)
{
    MenuTitleMenuJob *const job = context;
    job->out = menu_title_menu_run(job->args);
}

unsigned int menu_title_menu(const MenusCfg *args)
{
    MenuTitleMenuJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menu_title_menu_job, &job);
    return job.out;
}

static const char *menu_title_text_run(const MenusCfg *args)
{
    if ((args->menu & MENUS_READER) != 0u)
    {
        return reader_title_text(&(ReaderMenusCfg){.menu = args->menu});
    }
    if (args->menu >= s_commands_menus)
    {
        return "";
    }
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    return EMBED_CALL(member_string, CommandsCtx, .object = menu_token, .name = "title");
}

// One menu_title_text as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    const char *out;
} MenuTitleTextJob;

static void menu_title_text_job(void *context)
{
    MenuTitleTextJob *const job = context;
    job->out = menu_title_text_run(job->args);
}

const char *menu_title_text(const MenusCfg *args)
{
    MenuTitleTextJob job = {args, NULL};
    job_ring_run(&s_commands_menus_jobs, menu_title_text_job, &job);
    return job.out;
}

// the row `at` of the list `list` as a menu shows it. That is a line, or an item that is neither hidden nor filled in
// when the menu opens. The code reads it into `item`, where `item` is not NULL. Returns 1, or 0 past them
static int commands_list_row(const CommandsCtx *args)
{
    // a list of the reader's shows each of its rows
    if ((args->list & MENUS_READER) != 0u)
    {
        return reader_list_row(&(ReaderMenusCfg){.list = args->list, .at = args->at, .item = args->item});
    }
    unsigned int seen = 0u;
    unsigned int token = args->list + 1u;
    for (unsigned int each = 0u; (args->list != 0u) && (each < s_commands_tokens[args->list].count); each += 1u)
    {
        CommandLineItem read;
        if (s_commands_tokens[token].type == CFG_JSON_OBJECT)
        {
            EMBED_CALL(command_line_item_read, CommandsCtx, .at = token, .item = &read);
        }
        else
        {
            read = (CommandLineItem){
                .label = "", .command = "", .keys = "", .args = "", .needs = "", .checks = "", .line = 1};
        }
        const int shows = (s_commands_tokens[token].type == CFG_JSON_STRING) ||
                          ((s_commands_tokens[token].type == CFG_JSON_OBJECT) && !read.hidden && !read.fill);
        if (shows && (seen == args->at))
        {
            if (args->item != NULL)
            {
                *args->item = read;
            }
            return 1;
        }
        seen += shows ? 1u : 0u;
        token = s_commands_tokens[token].next;
    }
    return 0;
}

// the name of the `fill` row of the list `list`, the first where it has more than one: the name, or "" where it has
// none
static const char *commands_list_fill(const CommandsCtx *args)
{
    unsigned int token = args->list + 1u;
    // a list of the reader's has no row that the window fills
    const int own = (args->list != 0u) && ((args->list & MENUS_READER) == 0u);
    for (unsigned int each = 0u; own && (each < s_commands_tokens[args->list].count); each += 1u)
    {
        const char *const name = (s_commands_tokens[token].type == CFG_JSON_OBJECT)
                                     ? EMBED_CALL(member_string, CommandsCtx, .object = token, .name = "fill")
                                     : "";
        if (name[0] != '\0')
        {
            return name;
        }
        token = s_commands_tokens[token].next;
    }
    return "";
}

// how many rows the list `list` shows as a menu
static unsigned int commands_list_rows(const CommandsCtx *args)
{
    unsigned int count = 0u;
    while (EMBED_CALL(commands_list_row, CommandsCtx, .list = args->list, .at = count, .item = NULL))
    {
        count += 1u;
    }
    return count;
}

static int menus_row_run(const MenusCfg *args)
{
    const MenuOpen *const menu = &s_menus_open.level[args->level];
    if ((args->level >= s_menus_open.levels) || (args->at >= menu->rows))
    {
        return 0;
    }
    if (menu->own_rows)
    {
        return menus_own_read(&(MenusCfg){.at = args->at, .item = args->item});
    }
    // the rows the window filled in come after the list's rows
    if ((menu->filled != 0u) && (args->at >= menu->rows - menu->filled))
    {
        return menus_own_read(&(MenusCfg){.at = args->at - (menu->rows - menu->filled), .item = args->item});
    }
    if (menu->own != NULL)
    {
        *args->item = menu->own[args->at];
        return 1;
    }
    if (menu->list != 0u)
    {
        return EMBED_CALL(commands_list_row, CommandsCtx, .list = menu->list, .at = args->at, .item = args->item);
    }
    // the titles folded from the bar, each a row of its menu's items
    const unsigned int title_menu = menu_title_menu(&(MenusCfg){.at = s_menus_open.displayed + args->at});
    *args->item = (CommandLineItem){.label = menu_title_text(&(MenusCfg){.menu = title_menu}),
                                    .command = "",
                                    .keys = "",
                                    .args = "",
                                    .needs = "",
                                    .checks = "",
                                    .list = command_line_menu_list(&(MenusCfg){.menu = title_menu})};
    return 1;
}

// One menus_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusRowJob;

static void menus_row_job(void *context)
{
    MenusRowJob *const job = context;
    job->out = menus_row_run(job->args);
}

int menus_row(const MenusCfg *args)
{
    MenusRowJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_row_job, &job);
    return job.out;
}

static int menus_selectable_run(const MenusCfg *args)
{
    CommandLineItem item;
    if (!menus_row(&(MenusCfg){.level = args->level, .at = args->at, .item = &item}) || item.line)
    {
        return 0;
    }
    const int disabled = (item.list == 0u) && ((item.command[0] == '\0') ||
                                               ((s_menus_open.disabled != NULL) && s_menus_open.disabled(&item)));
    return !disabled;
}

// One menus_selectable as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusSelectableJob;

static void menus_selectable_job(void *context)
{
    MenusSelectableJob *const job = context;
    job->out = menus_selectable_run(job->args);
}

int menus_selectable(const MenusCfg *args)
{
    MenusSelectableJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_selectable_job, &job);
    return job.out;
}

// the row that the mark steps to from `from` by `by` around the menu at `level`, past lines and rows that the reader
// cannot choose. Returns its place, or -1 where none is there
static int commands_row_step(const CommandsCtx *args)
{
    // the rows are fewer than an int counts
    const int rows = (int)s_menus_open.level[args->level].rows;
    int at = args->from;
    for (int step = 0; (rows != 0) && (step < rows); step += 1)
    {
        at = ((at + args->by) % rows + rows) % rows;
        if (menus_selectable(&(MenusCfg){.level = args->level, .at = (unsigned int)at}))
        {
            return at;
        }
    }
    return -1;
}

// the menu at `level` opened on `list` or `own` rows, the next number taken
static void commands_level_open(const CommandsCtx *args)
{
    s_menus_open.serials += 1u;
    s_menus_open.level[args->level] = (MenuOpen){args->list, args->own, 0, args->rows, -1, -1, s_menus_open.serials};
}

static void menus_close_run(const MenusCfg *args)
{
    s_menus_open.rest_due_ms = 0ULL;
    if (args->level < s_menus_open.levels)
    {
        s_menus_open.levels = args->level;
        if (args->level != 0u)
        {
            s_menus_open.level[args->level - 1u].opened = -1;
        }
    }
    if (args->level == 0u)
    {
        s_menus_open.open = -1;
    }
}

// One menus_close as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusCloseJob;

static void menus_close_job(void *context)
{
    const MenusCloseJob *const job = context;
    menus_close_run(job->args);
    commands_menus_put();
}

void menus_close(const MenusCfg *args)
{
    MenusCloseJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_close_job, &job);
}

static void menus_bar_run(const MenusCfg *args)
{
    s_menus_open.displayed = args->displayed;
    s_menus_open.folded = args->folded;
}

// One menus_bar as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusBarJob;

static void menus_bar_job(void *context)
{
    const MenusBarJob *const job = context;
    menus_bar_run(job->args);
    commands_menus_put();
}

void menus_bar(const MenusCfg *args)
{
    MenusBarJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_bar_job, &job);
}

static void menus_title_open_run(const MenusCfg *args)
{
    menus_close(&(MenusCfg){.level = 0u});
    const unsigned int titles = menu_titles();
    if (s_menus_open.folded && (args->at >= s_menus_open.displayed))
    {
        EMBED_CALL(commands_level_open, CommandsCtx, .level = 0u, .list = 0u, .own = NULL,
                   .rows = (titles > s_menus_open.displayed) ? (titles - s_menus_open.displayed) : 0u);
    }
    else
    {
        const unsigned int list =
            (args->at < titles)
                ? command_line_menu_list(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = args->at})})
                : 0u;
        EMBED_CALL(commands_level_open, CommandsCtx, .level = 0u, .list = list, .own = NULL,
                   .rows = EMBED_CALL(commands_list_rows, CommandsCtx, .list = list));
    }
    s_menus_open.levels = 1u;
    // the titles are fewer than an int counts
    s_menus_open.open = (int)args->at;
    s_menus_open.level[0].pointed =
        args->marked ? EMBED_CALL(commands_row_step, CommandsCtx, .level = 0u, .from = -1, .by = 1) : -1;
}

// One menus_title_open as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusTitleOpenJob;

static void menus_title_open_job(void *context)
{
    const MenusTitleOpenJob *const job = context;
    menus_title_open_run(job->args);
    commands_menus_put();
}

void menus_title_open(const MenusCfg *args)
{
    MenusTitleOpenJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_title_open_job, &job);
}

static void menus_row_open_run(const MenusCfg *args)
{
    CommandLineItem item;
    if (!menus_row(&(MenusCfg){.level = args->level, .at = args->at, .item = &item}) || (item.list == 0u) ||
        (args->level >= (MENU_LEVELS - 1u)))
    {
        return;
    }
    menus_close(&(MenusCfg){.level = args->level + 1u});
    EMBED_CALL(commands_level_open, CommandsCtx, .level = args->level + 1u, .list = item.list, .own = NULL,
               .rows = EMBED_CALL(commands_list_rows, CommandsCtx, .list = item.list));
    // A list with a `fill` row gets the window's rows for its name after its own rows. A point menu of the part's own
    // rows closes the menus first. The filled rows and a point menu then never share the rows' cell
    const char *const fill = EMBED_CALL(commands_list_fill, CommandsCtx, .list = item.list);
    if ((fill[0] != '\0') && (s_menus_open.fill != NULL))
    {
        menus_own_begin();
        s_menus_open.fill(fill);
        MenuOpen *const opened = &s_menus_open.level[args->level + 1u];
        opened->filled = menus_own_count();
        opened->rows += opened->filled;
    }
    s_menus_open.levels = args->level + 2u;
    // the row is among the rows, which an int counts
    s_menus_open.level[args->level].opened = (int)args->at;
    s_menus_open.level[args->level + 1u].pointed =
        args->marked ? EMBED_CALL(commands_row_step, CommandsCtx, .level = args->level + 1u, .from = -1, .by = 1) : -1;
}

// One menus_row_open as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusRowOpenJob;

static void menus_row_open_job(void *context)
{
    const MenusRowOpenJob *const job = context;
    menus_row_open_run(job->args);
    commands_menus_put();
}

void menus_row_open(const MenusCfg *args)
{
    MenusRowOpenJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_row_open_job, &job);
}

static void menus_own_open_run(const MenusCfg *args)
{
    menus_close(&(MenusCfg){.level = 0u});
    EMBED_CALL(commands_level_open, CommandsCtx, .level = 0u, .list = 0u, .own = args->rows, .rows = args->count);
    s_menus_open.level[0].own_rows = args->rows == NULL;
    s_menus_open.levels = 1u;
    s_menus_open.place = args->place;
    s_menus_open.x = args->x;
    s_menus_open.y = args->y;
    s_menus_open.level[0].pointed = EMBED_CALL(commands_row_step, CommandsCtx, .level = 0u, .from = -1, .by = 1);
}

// One menus_own_open as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusOwnOpenJob;

static void menus_own_open_job(void *context)
{
    const MenusOwnOpenJob *const job = context;
    menus_own_open_run(job->args);
    commands_menus_put();
}

void menus_own_open(const MenusCfg *args)
{
    MenusOwnOpenJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_own_open_job, &job);
}

// A row of a part's own, as built: the item, and where its label and its args stand in the own rows' text. The code
// copies each there, since the part's texts may move or go while the menu is open. That is TEXT_NONE where the item
// has none
typedef struct
{
    CommandLineItem item;
    unsigned long long label_at;
    unsigned long long args_at;
} CommandsOwnRow;

// A part's own rows as built: the rows in a movable cell, and how many there are. Also their texts in a movable cell of
// their own
typedef struct
{
    CommandsCell row;
    unsigned int count;
    CommandsCell text;
} CommandsOwnRows;
static CommandsOwnRows s_own;

// `text` copied to the end of the own rows' text: where the copy starts, or TEXT_NONE where `text` is NULL or
// the cells refuse the copy
static unsigned long long commands_own_text(const CommandsCtx *args)
{
    return (args->text != NULL)
               ? EMBED_CALL(commands_text_put, CommandsCtx, .held = &s_own.text, .text = args->text,
                            .length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = args->cap}))
               : TEXT_NONE;
}

static void menus_own_begin_run(void)
{
    s_own.count = 0u;
    s_own.row.used = 0ULL;
    s_own.text.used = 0ULL;
}

// menus_own_begin as a job, with no context
static void menus_own_begin_job(void *context)
{
    (void)context;
    menus_own_begin_run();
}

void menus_own_begin(void)
{
    job_ring_run(&s_commands_menus_jobs, menus_own_begin_job, NULL);
}

static void menus_own_row_run(const MenusCfg *args)
{
    const unsigned long long at =
        EMBED_CALL(commands_cell_claim, CommandsCtx, .held = &s_own.row, .bytes = sizeof(CommandsOwnRow));
    if (at == TEXT_NONE)
    {
        return;
    }
    const CommandsOwnRow row = {
        *args->item, EMBED_CALL(commands_own_text, CommandsCtx, .text = args->item->label, .cap = LABEL_MAX_LEN),
        EMBED_CALL(commands_own_text, CommandsCtx, .text = args->item->args, .cap = PATH_MAX_LEN)};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_own.row.cell, .offset = (embed_word)at, .src = &row, .bytes = sizeof(row)});
    s_own.count += 1u;
}

// One menus_own_row as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusOwnRowJob;

static void menus_own_row_job(void *context)
{
    const MenusOwnRowJob *const job = context;
    menus_own_row_run(job->args);
}

void menus_own_row(const MenusCfg *args)
{
    MenusOwnRowJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_own_row_job, &job);
}

static void menus_own_line_run(void)
{
    menus_own_row(
        &(MenusCfg){.item = &(CommandLineItem){
                        .label = "", .command = "", .keys = "", .args = "", .needs = "", .checks = "", .line = 1}});
}

// menus_own_line as a job, with no context
static void menus_own_line_job(void *context)
{
    (void)context;
    menus_own_line_run();
}

void menus_own_line(void)
{
    job_ring_run(&s_commands_menus_jobs, menus_own_line_job, NULL);
}

static int menus_own_named_run(const MenusCfg *args)
{
    CommandLineItem item;
    if (!menus_named(&(MenusCfg){.name = args->command, .item = &item}))
    {
        return 0;
    }
    item.args = args->item_args;
    menus_own_row(&(MenusCfg){.item = &item});
    return 1;
}

// One menus_own_named as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusOwnNamedJob;

static void menus_own_named_job(void *context)
{
    MenusOwnNamedJob *const job = context;
    job->out = menus_own_named_run(job->args);
}

int menus_own_named(const MenusCfg *args)
{
    MenusOwnNamedJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_own_named_job, &job);
    return job.out;
}

static int menus_popup_run(const MenusCfg *args)
{
    for (unsigned int menu = 0u; menu < s_commands_menus; menu += 1u)
    {
        // the word of the menu comes from the catalog ID of its title, and the word is the same in each language
        char word[LABEL_MAX_LEN];
        EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = menu, .word_out = word);
        if (menu_displayed(&(MenusCfg){.menu = menu}) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = word, .other = args->word, .cap = LABEL_MAX_LEN}))
        {
            continue;
        }
        const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = menu});
        const unsigned int rows = EMBED_CALL(commands_list_rows, CommandsCtx, .list = list);
        for (unsigned int at = 0u; at < rows; at += 1u)
        {
            CommandLineItem item;
            (void)EMBED_CALL(commands_list_row, CommandsCtx, .list = list, .at = at, .item = &item);
            // a row runs with the part's word in place of the pattern the list gives
            item.args = item.line ? "" : args->item_args;
            menus_own_row(&(MenusCfg){.item = &item});
        }
        return 1;
    }
    return 0;
}

// One menus_popup as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusPopupJob;

static void menus_popup_job(void *context)
{
    MenusPopupJob *const job = context;
    job->out = menus_popup_run(job->args);
}

int menus_popup(const MenusCfg *args)
{
    MenusPopupJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_popup_job, &job);
    return job.out;
}

static void menus_own_relabel_run(const MenusCfg *args)
{
    if (args->at >= s_own.count)
    {
        return;
    }
    CommandsOwnRow row;
    memor.set(&(MemoriaCfg){.dst = &row, .val = 0, .bytes = sizeof(row)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_own.row.cell, .offset = (embed_word)args->at * sizeof(row), .dst = &row, .bytes = sizeof(row)});
    row.label_at = EMBED_CALL(commands_own_text, CommandsCtx, .text = args->label, .cap = LABEL_MAX_LEN);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_own.row.cell, .offset = (embed_word)args->at * sizeof(row), .src = &row, .bytes = sizeof(row)});
}

// One menus_own_relabel as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusOwnRelabelJob;

static void menus_own_relabel_job(void *context)
{
    const MenusOwnRelabelJob *const job = context;
    menus_own_relabel_run(job->args);
}

void menus_own_relabel(const MenusCfg *args)
{
    MenusOwnRelabelJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_own_relabel_job, &job);
}

static unsigned int menus_own_count_run(void)
{
    return s_own.count;
}

// One menus_own_count as a job: what the job gives back
typedef struct
{
    unsigned int out;
} MenusOwnCountJob;

static void menus_own_count_job(void *context)
{
    MenusOwnCountJob *const job = context;
    job->out = menus_own_count_run();
}

unsigned int menus_own_count(void)
{
    MenusOwnCountJob job = {0};
    job_ring_run(&s_commands_menus_jobs, menus_own_count_job, &job);
    return job.out;
}

static int menus_own_read_run(const MenusCfg *args)
{
    if (args->at >= s_own.count)
    {
        return 0;
    }
    CommandsOwnRow row;
    memor.set(&(MemoriaCfg){.dst = &row, .val = 0, .bytes = sizeof(row)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_own.row.cell, .offset = (embed_word)args->at * sizeof(row), .dst = &row, .bytes = sizeof(row)});
    *args->item = row.item;
    if (row.label_at != TEXT_NONE)
    {
        const unsigned long long label_measured = g_platform_guard->movable_buf_measure(
            &(CarcerMovableCfg){.cell = s_own.text.cell,
                                .offset = (embed_word)row.label_at,
                                .bytes = (embed_word)(s_own.text.used - row.label_at)});
        const unsigned long long label_length =
            (label_measured < sizeof(s_commands_row_label)) ? label_measured : (sizeof(s_commands_row_label) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_own.text.cell,
                                                                     .offset = (embed_word)row.label_at,
                                                                     .dst = s_commands_row_label,
                                                                     .bytes = (embed_word)label_length});
        s_commands_row_label[label_length] = '\0';
        args->item->label = s_commands_row_label;
    }
    if (row.args_at != TEXT_NONE)
    {
        const unsigned long long args_measured = g_platform_guard->movable_buf_measure(
            &(CarcerMovableCfg){.cell = s_own.text.cell,
                                .offset = (embed_word)row.args_at,
                                .bytes = (embed_word)(s_own.text.used - row.args_at)});
        const unsigned long long args_length =
            (args_measured < sizeof(s_commands_row_args)) ? args_measured : (sizeof(s_commands_row_args) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_own.text.cell,
                                                                     .offset = (embed_word)row.args_at,
                                                                     .dst = s_commands_row_args,
                                                                     .bytes = (embed_word)args_length});
        s_commands_row_args[args_length] = '\0';
        args->item->args = s_commands_row_args;
    }
    return 1;
}

// One menus_own_read as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusOwnReadJob;

static void menus_own_read_job(void *context)
{
    MenusOwnReadJob *const job = context;
    job->out = menus_own_read_run(job->args);
}

int menus_own_read(const MenusCfg *args)
{
    MenusOwnReadJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_own_read_job, &job);
    return job.out;
}

static const char *menus_own_word_run(const MenusCfg *args)
{
    // the catalog's items carry the pattern of their args->item_args in the catalog's strings. A part's row carries the
    // word that it runs with, which stands in the part's own texts
    const char *const strings =
        (s_commands_string != NULL) ? (const char *)(const void *)(s_commands_string + s_commands_count) : NULL;
    const int catalog = (strings != NULL) && ((embed_word)args->item_args >= (embed_word)strings) &&
                        ((embed_word)args->item_args < (embed_word)(strings + s_commands_size + s_commands_count));
    return ((args->item_args == NULL) || (args->item_args[0] == '\0') || catalog) ? NULL : args->item_args;
}

// One menus_own_word as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    const char *out;
} MenusOwnWordJob;

static void menus_own_word_job(void *context)
{
    MenusOwnWordJob *const job = context;
    job->out = menus_own_word_run(job->args);
}

const char *menus_own_word(const MenusCfg *args)
{
    MenusOwnWordJob job = {args, NULL};
    job_ring_run(&s_commands_menus_jobs, menus_own_word_job, &job);
    return job.out;
}

static void menus_title_press_run(const MenusCfg *args)
{
    // a title's place on the bar is far inside what an int represents
    if (s_menus_open.open == (int)args->at)
    {
        menus_close(&(MenusCfg){.level = 0u});
    }
    else
    {
        menus_title_open(&(MenusCfg){.at = args->at, .marked = 1});
    }
}

// One menus_title_press as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusTitlePressJob;

static void menus_title_press_job(void *context)
{
    const MenusTitlePressJob *const job = context;
    menus_title_press_run(job->args);
}

void menus_title_press(const MenusCfg *args)
{
    MenusTitlePressJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_title_press_job, &job);
}

// the row `at` of the menu at `level` chosen into `chosen`, every menu closed: 1 where it has a command
static int commands_choose(const CommandsCtx *args)
{
    const int read = menus_row(&(MenusCfg){.level = args->level, .at = args->at, .item = args->chosen});
    menus_close(&(MenusCfg){.level = 0u});
    return read && (args->chosen->command[0] != '\0');
}

static int menus_row_press_run(const MenusCfg *args)
{
    CommandLineItem item;
    if (!menus_selectable(&(MenusCfg){.level = args->level, .at = args->at}) ||
        !menus_row(&(MenusCfg){.level = args->level, .at = args->at, .item = &item}))
    {
        return 0;
    }
    if (item.list != 0u)
    {
        // a row's place is far inside what an int represents
        s_menus_open.level[args->level].pointed = (int)args->at;
        menus_row_open(&(MenusCfg){.level = args->level, .at = args->at, .marked = 1});
        return 0;
    }
    return EMBED_CALL(commands_choose, CommandsCtx, .level = args->level, .at = args->at, .chosen = args->chosen);
}

// One menus_row_press as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusRowPressJob;

static void menus_row_press_job(void *context)
{
    MenusRowPressJob *const job = context;
    job->out = menus_row_press_run(job->args);
    commands_menus_put();
}

int menus_row_press(const MenusCfg *args)
{
    MenusRowPressJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_row_press_job, &job);
    return job.out;
}

static void menus_title_move_run(const MenusCfg *args)
{
    // a title's place on the bar is far inside what an int represents
    if ((s_menus_open.open >= 0) && ((int)args->at != s_menus_open.open))
    {
        menus_title_open(&(MenusCfg){.at = args->at, .marked = 0});
    }
}

// One menus_title_move as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusTitleMoveJob;

static void menus_title_move_job(void *context)
{
    const MenusTitleMoveJob *const job = context;
    menus_title_move_run(job->args);
}

void menus_title_move(const MenusCfg *args)
{
    MenusTitleMoveJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_title_move_job, &job);
}

static void menus_row_move_run(const MenusCfg *args)
{
    CommandLineItem item;
    if ((args->level >= s_menus_open.levels) || !menus_selectable(&(MenusCfg){.level = args->level, .at = args->at}) ||
        !menus_row(&(MenusCfg){.level = args->level, .at = args->at, .item = &item}))
    {
        return;
    }
    MenuOpen *const menu = &s_menus_open.level[args->level];
    // a row's place is far inside what an int represents
    const int index = (int)args->at;
    if (menu->pointed == index)
    {
        return;
    }
    menu->pointed = index;
    // the row's items open once the pointer rests on it, unless they are open already. The items open beside a sibling
    // close once the pointer rests on a row with none. The code lets go a rest begun before
    const int more = item.list != 0u;
    const int opens = more && (menu->opened != index);
    const int closes = !more && (s_menus_open.levels > (args->level + 1u));
    s_menus_open.rest_level = args->level;
    s_menus_open.rest_index = opens ? index : -1;
    s_menus_open.rest_due_ms = (opens || closes) ? (clock_milliseconds() + MENU_REST_MS) : 0ULL;
}

// One menus_row_move as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusRowMoveJob;

static void menus_row_move_job(void *context)
{
    const MenusRowMoveJob *const job = context;
    menus_row_move_run(job->args);
    commands_menus_put();
}

void menus_row_move(const MenusCfg *args)
{
    MenusRowMoveJob job = {args};
    job_ring_run(&s_commands_menus_jobs, menus_row_move_job, &job);
}

static int menus_rest_run(void)
{
    if ((s_menus_open.rest_due_ms == 0ULL) || (clock_milliseconds() < s_menus_open.rest_due_ms))
    {
        return 0;
    }
    s_menus_open.rest_due_ms = 0ULL;
    if (s_menus_open.rest_index >= 0)
    {
        // the index saved is a row's
        menus_row_open(
            &(MenusCfg){.level = s_menus_open.rest_level, .at = (unsigned int)s_menus_open.rest_index, .marked = 0});
    }
    else
    {
        menus_close(&(MenusCfg){.level = s_menus_open.rest_level + 1u});
    }
    return 1;
}

// One menus_rest as a job: what the job gives back
typedef struct
{
    int out;
} MenusRestJob;

static void menus_rest_job(void *context)
{
    MenusRestJob *const job = context;
    job->out = menus_rest_run();
    commands_menus_put();
}

int menus_rest(void)
{
    MenusRestJob job = {0};
    job_ring_run(&s_commands_menus_jobs, menus_rest_job, &job);
    return job.out;
}

// a character in lower case
EMBED_INLINE char commands_lower(const CommandsCtx *args)
{
    // Explicit cast reads the byte as its code point
    return (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)args->character}))
               ? (char)(args->character - 'A' + 'a')
               : args->character;
}

// whether the key `name` is `required`
EMBED_INLINE int commands_is(const CommandsCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->required, .cap = 32ULL});
}

// the title on the bar whose character is the single character `name`, -1 for none. Each title's character is the first
// of its characters from a to z that no title before it has
static int commands_title_character(const CommandsCtx *args)
{
    if ((args->name[0] == '\0') || (args->name[1] != '\0'))
    {
        return -1;
    }
    const char required = EMBED_CALL(commands_lower, CommandsCtx, .character = args->name[0]);
    int taken[26] = {0};
    const unsigned int titles = menu_titles();
    for (unsigned int at = 0u; (at < titles) && (at < s_menus_open.displayed); at += 1u)
    {
        const char *const text = menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = at})});
        char character = '\0';
        unsigned int byte = 0u;
        while ((character == '\0') && (text[byte] != '\0'))
        {
            const char lower = EMBED_CALL(commands_lower, CommandsCtx, .character = text[byte]);
            // Explicit cast reads the folded byte as its code point
            character =
                (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)lower}) && !taken[lower - 'a'])
                    ? lower
                    : '\0';
            byte += 1u;
        }
        if (character == '\0')
        {
            continue;
        }
        taken[character - 'a'] = 1;
        if (character == required)
        {
            // the titles are fewer than an int counts
            return (int)at;
        }
    }
    return -1;
}

// a key's name read: whether Alt is down, whether any other modifier is, and the key's own name after them
static const char *commands_key_read(const CommandsCtx *args)
{
    const char *name = args->name;
    *args->alt = 0;
    *args->modded = 0;
    for (;;)
    {
        if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Alt+", .cap = 64ULL}))
        {
            *args->alt = 1;
            name += 4;
        }
        else if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Mod+", .cap = 64ULL}))
        {
            *args->modded = 1;
            name += 4;
        }
        else if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Shift+", .cap = 64ULL}))
        {
            *args->modded = 1;
            name += 6;
        }
        else
        {
            return name;
        }
    }
}

// the key `name`, taken by the menu open last, `level`. Left and Right step between the menus, or out of and into the
// items under a row. Enter and Space choose or open, and a character marks the next row that it begins
static int commands_level_key(const CommandsCtx *args)
{
    MenuOpen *const menu = &s_menus_open.level[args->level];
    const unsigned int slots = s_menus_open.displayed + (s_menus_open.folded ? 1u : 0u);
    CommandLineItem row;
    const int pointed = (menu->pointed >= 0) &&
                        menus_row(&(MenusCfg){.level = args->level, .at = (unsigned int)menu->pointed, .item = &row});
    if (EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Right"))
    {
        if (pointed && (row.list != 0u))
        {
            menus_row_open(&(MenusCfg){.level = args->level, .at = (unsigned int)menu->pointed, .marked = 1});
        }
        else if ((args->level == 0u) && (slots != 0u) && (s_menus_open.open >= 0))
        {
            // the title open is among the titles
            menus_title_open(&(MenusCfg){.at = ((unsigned int)s_menus_open.open + 1u) % slots, .marked = 1});
        }
        return 1;
    }
    if (EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Left"))
    {
        if (args->level > 0u)
        {
            menus_close(&(MenusCfg){.level = args->level});
        }
        else if ((slots != 0u) && (s_menus_open.open >= 0))
        {
            // the title open is among the titles
            menus_title_open(&(MenusCfg){.at = ((unsigned int)s_menus_open.open + slots - 1u) % slots, .marked = 1});
        }
        return 1;
    }
    if (EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Enter") ||
        EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Space"))
    {
        if (pointed && (row.list != 0u))
        {
            menus_row_open(&(MenusCfg){.level = args->level, .at = (unsigned int)menu->pointed, .marked = 1});
        }
        else if (pointed && menus_selectable(&(MenusCfg){.level = args->level, .at = (unsigned int)menu->pointed}))
        {
            *args->chose = EMBED_CALL(commands_choose, CommandsCtx, .level = args->level,
                                      .at = (unsigned int)menu->pointed, .chosen = args->chosen);
        }
        return 1;
    }
    if ((args->name[0] != '\0') && (args->name[1] == '\0'))
    {
        // a character marks the next row it begins, around the end; the rows are fewer than an int counts
        const char required = EMBED_CALL(commands_lower, CommandsCtx, .character = args->name[0]);
        const int rows = (int)menu->rows;
        for (int step = 1; step <= rows; step += 1)
        {
            const int at = ((menu->pointed + step) % rows + rows) % rows;
            CommandLineItem item;
            if (menus_selectable(&(MenusCfg){.level = args->level, .at = (unsigned int)at}) &&
                menus_row(&(MenusCfg){.level = args->level, .at = (unsigned int)at, .item = &item}) &&
                (item.label[0] != '\0') &&
                (EMBED_CALL(commands_lower, CommandsCtx, .character = item.label[0]) == required))
            {
                menu->pointed = at;
                break;
            }
        }
    }
    return 1;
}

static int menus_key_run(const MenusCfg *args)
{
    *args->chose = 0;
    int alt = 0;
    int modded = 0;
    const char *const key =
        EMBED_CALL(commands_key_read, CommandsCtx, .name = args->name, .alt = &alt, .modded = &modded);
    if (alt && !modded)
    {
        const int title = EMBED_CALL(commands_title_character, CommandsCtx, .name = key);
        if (title >= 0)
        {
            // the title is among the titles
            menus_title_open(&(MenusCfg){.at = (unsigned int)title, .marked = 1});
            return 1;
        }
        return 0;
    }
    if ((s_menus_open.levels == 0u) || alt || modded)
    {
        return 0;
    }
    const unsigned int level = s_menus_open.levels - 1u;
    MenuOpen *const menu = &s_menus_open.level[level];
    if (EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Escape") ||
        EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Tab"))
    {
        menus_close(
            &(MenusCfg){.level = EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Tab") ? 0u : level});
        return 1;
    }
    if (EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Down") ||
        EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Up"))
    {
        menu->pointed =
            EMBED_CALL(commands_row_step, CommandsCtx, .level = level, .from = menu->pointed,
                       .by = EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Down") ? 1 : -1);
        return 1;
    }
    if (EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Home") ||
        EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "End"))
    {
        // the rows are fewer than an int counts
        menu->pointed =
            EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Home")
                ? EMBED_CALL(commands_row_step, CommandsCtx, .level = level, .from = -1, .by = 1)
                : EMBED_CALL(commands_row_step, CommandsCtx, .level = level, .from = (int)menu->rows, .by = -1);
        return 1;
    }
    return EMBED_CALL(commands_level_key, CommandsCtx, .name = key, .level = level, .chosen = args->chosen,
                      .chose = args->chose);
}

// One command_line_menus_key as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusKeyJob;

static void menus_key_job(void *context)
{
    MenusKeyJob *const job = context;
    job->out = menus_key_run(job->args);
    commands_menus_put();
}

int command_line_menus_key(const MenusCfg *args)
{
    MenusKeyJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_key_job, &job);
    return job.out;
}

// the modifiers of a key's name read off its front, into `mods`, with Ctrl and Mod the same bit. Also the key's own
// name after them, with its bytes into `rest`
static const char *commands_mods_read(const CommandsCtx *args)
{
    const char *name = args->name;
    unsigned long long length = args->length;
    static const struct
    {
        const char *mark;
        unsigned long long bytes;
        unsigned int bit;
    } s_marks[] = {{"Ctrl+", 5ULL, 1u}, {"Mod+", 4ULL, 1u}, {"Alt+", 4ULL, 2u}, {"Shift+", 6ULL, 4u}};
    *args->mods = 0u;
    for (unsigned int at = 0u; at < (sizeof(s_marks) / sizeof(s_marks[0]));)
    {
        if ((length >= s_marks[at].bytes) &&
            (memor.cmp(&(MemoriaCfg){.src = name, .other = s_marks[at].mark, .bytes = s_marks[at].bytes}) == 0))
        {
            *args->mods |= s_marks[at].bit;
            name += s_marks[at].bytes;
            length -= s_marks[at].bytes;
            at = 0u;
        }
        else
        {
            at += 1u;
        }
    }
    *args->rest = length;
    return name;
}

// Whether the `bytes` of the stroke `text` name the `length` bytes of the stroke `name`. A stroke is one press, its
// modifiers and its key
static int commands_stroke_is(const CommandsCtx *args)
{
    unsigned int keys_mods = 0u;
    unsigned long long keys_rest = 0ULL;
    const char *const keys_key = EMBED_CALL(commands_mods_read, CommandsCtx, .name = args->text, .length = args->bytes,
                                            .mods = &keys_mods, .rest = &keys_rest);
    unsigned int mods = 0u;
    unsigned long long rest = 0ULL;
    const char *const key = EMBED_CALL(commands_mods_read, CommandsCtx, .name = args->name, .length = args->length,
                                       .mods = &mods, .rest = &rest);
    return (keys_rest != 0ULL) && (keys_rest == rest) && (keys_mods == mods) &&
           (memor.cmp(&(MemoriaCfg){.src = keys_key, .other = key, .bytes = rest}) == 0);
}

// the bytes of the first stroke of `left` bytes at `text`, up to its space, all of them where no space comes
static unsigned long long commands_stroke_bytes(const char *text, unsigned long long left)
{
    const char *const space = cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = (size_t)left, .byte = ' '});
    // a space found lies inside the text
    return (space != NULL) ? (unsigned long long)(space - text) : left;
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

// Whether the keys `keys` are a chord whose first stroke names the one stroke `name`
static int commands_chord_first(const char *keys, const char *name)
{
    const unsigned long long keys_left = cellul.len(&(CatenaFinitaCfg){.src = keys, .cap = LABEL_MAX_LEN});
    const unsigned long long keys_stroke = commands_stroke_bytes(keys, keys_left);
    return (keys_stroke < keys_left) &&
           EMBED_CALL(commands_stroke_is, CommandsCtx, .text = keys, .bytes = keys_stroke, .name = name,
                      .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 64ULL}));
}

// One menus_keys_name as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusKeysNameJob;

static void menus_keys_name_job(void *context)
{
    MenusKeysNameJob *const job = context;
    job->out = menus_keys_name_run(job->args);
}

int menus_keys_name(const MenusCfg *args)
{
    MenusKeysNameJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_keys_name_job, &job);
    return job.out;
}

// Whether the reader can choose `item` by its second keys: it is on, and what the second keys need on top is there
EMBED_INLINE int commands_also_on(const CommandsCtx *args)
{
    if ((s_menus_open.disabled == NULL) || (args->item->also_needs == NULL) || (args->item->also_needs[0] == '\0'))
    {
        return 1;
    }
    CommandLineItem needed = *args->item;
    needed.needs = args->item->also_needs;
    return !s_menus_open.disabled(&needed);
}

// The item among the entries of the array at token `list`, those of its groups among them, read into `item`. That item
// has the keys `name`, or its second keys are `name` and what they need on top is there. The reader can choose it.
// Where `by_command` is 1, the item's command is `name`. Where `by_first` is 1, the item's keys or its second keys
// are a chord whose first stroke is `name`. Returns 1, or 0 where none is
static int commands_flat_keyed(const CommandsCtx *args)
{
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < s_commands_tokens[args->list].count; each += 1u)
    {
        if (s_commands_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(s_commands_text, s_commands_tokens, at, "command");
            const unsigned int nested = cfg_json_member(s_commands_text, s_commands_tokens, at, "items");
            if (command != 0u)
            {
                EMBED_CALL(command_line_item_read, CommandsCtx, .at = at, .item = args->item);
                const int first = args->by_first &&
                                  ((commands_chord_first(args->item->keys, args->name)) ||
                                   (commands_chord_first(args->item->also, args->name) &&
                                    EMBED_CALL(commands_also_on, CommandsCtx, .item = args->item))) &&
                                  ((s_menus_open.disabled == NULL) || !s_menus_open.disabled(args->item));
                const int matched =
                    args->by_first ? first
                    : args->by_command
                        ? cellul.eq(&(CatenaFinitaCfg){.src = args->item->command, .other = args->name, .cap = 64ULL})
                        : (((args->item->keys[0] != '\0') &&
                            menus_keys_name(&(MenusCfg){.keys = args->item->keys, .name = args->name})) ||
                           ((args->item->also[0] != '\0') &&
                            menus_keys_name(&(MenusCfg){.keys = args->item->also, .name = args->name}) &&
                            EMBED_CALL(commands_also_on, CommandsCtx, .item = args->item))) &&
                              ((s_menus_open.disabled == NULL) || !s_menus_open.disabled(args->item));
                if (matched)
                {
                    return 1;
                }
            }
            else if ((nested != 0u) && (s_commands_tokens[nested].type == CFG_JSON_ARRAY) &&
                     EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = nested, .name = args->name,
                                .by_command = args->by_command, .by_first = args->by_first, .item = args->item))
            {
                return 1;
            }
        }
        at = s_commands_tokens[at].next;
    }
    return 0;
}

static int menus_keyed_run(const MenusCfg *args)
{
    for (unsigned int menu = 0u; menu < s_commands_menus; menu += 1u)
    {
        const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = menu});
        if ((list != 0u) && EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = list, .name = args->name,
                                       .by_command = 0, .item = args->item))
        {
            return 1;
        }
    }
    return 0;
}

// One menus_keyed as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusKeyedJob;

static void menus_keyed_job(void *context)
{
    MenusKeyedJob *const job = context;
    job->out = menus_keyed_run(job->args);
}

int menus_keyed(const MenusCfg *args)
{
    MenusKeyedJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_keyed_job, &job);
    return job.out;
}

// whether a chord of an item of any menu that the reader can choose starts with the stroke `name`
static void menus_chord_first_job(void *context)
{
    MenusKeyedJob *const job = context;
    CommandLineItem item;
    job->out = 0;
    for (unsigned int menu = 0u; (menu < s_commands_menus) && !job->out; menu += 1u)
    {
        const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = menu});
        job->out = (list != 0u) && EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = list, .name = job->args->name,
                                              .by_first = 1, .item = &item);
    }
}

int menus_chord_first(const MenusCfg *args)
{
    MenusKeyedJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_chord_first_job, &job);
    return job.out;
}

static int menus_named_run(const MenusCfg *args)
{
    for (unsigned int menu = 0u; menu < s_commands_menus; menu += 1u)
    {
        const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = menu});
        if ((list != 0u) && EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = list, .name = args->name,
                                       .by_command = 1, .item = args->item))
        {
            return 1;
        }
    }
    return 0;
}

// One menus_named as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusNamedJob;

static void menus_named_job(void *context)
{
    MenusNamedJob *const job = context;
    job->out = menus_named_run(job->args);
}

int menus_named(const MenusCfg *args)
{
    MenusNamedJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, menus_named_job, &job);
    return job.out;
}

// The reader's menus and toolbar, read from menus.json and set out at fixed bounds. The items of one
// list lie next to each other in the table. The list of an item lies after the list that holds it. The order of the
// bar's titles goes into a table of its own as the code reads the file. A job of the catalog sets the tables out, and
// only such a job reads them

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

// The text `src` of `length` bytes copied into the texts with its end: the copy, or "" where the texts are full. A
// full text marks the file as past a bound
EMBED_INLINE const char *reader_text(const ReaderCtx *args)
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
EMBED_INLINE const char *reader_string(const ReaderCtx *args)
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
    return EMBED_CALL(reader_text, ReaderCtx, .src = value,
                      .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = sizeof(value)}));
}

// The member `label` of the object `token` copied into the texts: the copy, or NULL where it has no such string
EMBED_INLINE const char *reader_member(const ReaderCtx *args)
{
    const unsigned int value = cfg_json_member(args->json, args->tokens, args->token, args->label);
    if ((value == 0u) || (args->tokens[value].type != CFG_JSON_STRING))
    {
        return NULL;
    }
    return EMBED_CALL(reader_string, ReaderCtx, .json = args->json, .tokens = args->tokens, .token = value);
}

// a line of a menu
static const CommandLineItem s_separator = {.label = "",
                                            .command = "",
                                            .keys = "",
                                            .args = "",
                                            .needs = "",
                                            .checks = "",
                                            .line = 1,
                                            .input = "",
                                            .hint = "",
                                            .action = ""};

// The item of the command `src`, under `label` where it is not NULL. A command that the catalog has not is a row that
// says so, and the reader cannot choose it
static CommandLineItem reader_named(const char *command, const char *label)
{
    CommandLineItem item;
    if (menus_named(&(MenusCfg){.name = command, .item = &item}))
    {
        item.label = (label != NULL) ? label : item.label;
        return item;
    }
    char said[LABEL_MAX_LEN];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "reader-menus.no-such-command",
                                           .out = &line,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){(label != NULL) ? label : command},
                                           .count = 1u});
    const unsigned long long length = mmgr_line_finish(&line);
    CommandLineItem refused = s_separator;
    refused.line = 0;
    refused.label = EMBED_CALL(reader_text, ReaderCtx, .src = said, .length = length);
    refused.needs = "never";
    return refused;
}

static unsigned int reader_list(const char *json, const CfgJsonToken *tokens, unsigned int array);

// The item of the token `token`: a line for "-", a command by its name, or an object. An object with `items` is a list
// under its label. An object with `command` is that command, under its `label` where it gives one, with its `icon`
static CommandLineItem reader_item(const char *json, const CfgJsonToken *tokens, unsigned int token, const char **icon)
{
    const CfgJsonToken *const read = &tokens[token];
    *icon = "";
    if (read->type == CFG_JSON_STRING)
    {
        const char *const name = EMBED_CALL(reader_string, ReaderCtx, .json = json, .tokens = tokens, .token = token);
        return cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "-", .cap = 2u}) ? s_separator
                                                                                   : reader_named(name, NULL);
    }
    if (read->type != CFG_JSON_OBJECT)
    {
        return reader_named("?", NULL);
    }
    const char *const label =
        EMBED_CALL(reader_member, ReaderCtx, .json = json, .tokens = tokens, .token = token, .label = "label");
    const char *const named =
        EMBED_CALL(reader_member, ReaderCtx, .json = json, .tokens = tokens, .token = token, .label = "icon");
    *icon = (named != NULL) ? named : "";
    const unsigned int items = cfg_json_member(json, tokens, token, "items");
    if ((items != 0u) && (tokens[items].type == CFG_JSON_ARRAY))
    {
        CommandLineItem list = s_separator;
        list.line = 0;
        list.label = (label != NULL) ? label : "\xe2\x80\xa6";
        const unsigned int under = reader_list(json, tokens, items);
        list.list = (under != 0u) ? (MENUS_READER | (under - 1u)) : 0u;
        return list;
    }
    const char *const command =
        EMBED_CALL(reader_member, ReaderCtx, .json = json, .tokens = tokens, .token = token, .label = "command");
    return reader_named((command != NULL) ? command : ((label != NULL) ? label : "?"), label);
}

// The list of the array `array` set out: its items next to each other, then the lists that its items hold. Returns
// 1 past the list's number, or 0 where the lists are full
static unsigned int reader_list(const char *json, const CfgJsonToken *tokens, unsigned int array)
{
    if (s_reader.lists >= READER_LISTS)
    {
        s_reader.cut = 1;
        return 0u;
    }
    const unsigned int number = s_reader.lists;
    s_reader.lists += 1u;
    const unsigned int room = READER_ITEMS - s_reader.items;
    const unsigned int count = (tokens[array].count < room) ? tokens[array].count : room;
    s_reader.cut = s_reader.cut || (count < tokens[array].count);
    s_reader.list[number] = (ReaderList){s_reader.items, count};
    s_reader.items += count;
    unsigned int token = array + 1u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int place = s_reader.list[number].first + at;
        s_reader.item[place] = reader_item(json, tokens, token, &s_reader.icon[place]);
        token = tokens[token].next;
    }
    return number + 1u;
}

// whether `title`, a title or a word of a menu of orior's, is among `names`, `count` of them
static int reader_among(const char *title, const char *word, const char *const *names, unsigned int count)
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
static unsigned int reader_menu_of(const char *title, const char *word)
{
    for (unsigned int at = 0u; at < s_reader.menus; at += 1u)
    {
        if (reader_among(title, word, &s_reader.title[at], 1u))
        {
            return at;
        }
    }
    return READER_MENUS;
}

// The bar's titles in order. Each of orior's menus that the bar shows is there, or the reader's menu that takes its
// place, unless `hide` names it. The reader's other menus go before Help, else at the end
static void reader_ordered(void)
{
    int placed[READER_MENUS] = {0};
    unsigned int order[MENUS_MAX];
    unsigned int count = 0u;
    unsigned int help = MENUS_MAX;
    const unsigned int menus = command_line_menus();
    for (unsigned int menu = 0u; (menu < menus) && (count < MENUS_MAX); menu += 1u)
    {
        if (!menu_displayed(&(MenusCfg){.menu = menu}))
        {
            continue;
        }
        const char *const title = menu_title_text(&(MenusCfg){.menu = menu});
        char word[LABEL_MAX_LEN];
        command_line_menu_word(&(CommandsMenuWordCfg){.menu = menu, .word_out = word});
        const unsigned int own = reader_menu_of(title, word);
        if (own < READER_MENUS)
        {
            placed[own] = 1;
        }
        if (reader_among(title, word, s_reader.hide, s_reader.hides))
        {
            continue;
        }
        help = cellul.eq(&(CatenaFinitaCfg){.src = word, .other = "help", .cap = 5u}) ? count : help;
        order[count] = (own < READER_MENUS) ? (MENUS_READER | own) : menu;
        count += 1u;
    }
    help = (help < count) ? help : count;
    s_reader.ordered = 0u;
    for (unsigned int at = 0u; at <= count; at += 1u)
    {
        for (unsigned int own = 0u; (at == help) && (own < s_reader.menus); own += 1u)
        {
            if (!placed[own])
            {
                s_reader.order[s_reader.ordered] = MENUS_READER | own;
                s_reader.ordered += 1u;
            }
        }
        if (at < count)
        {
            s_reader.order[s_reader.ordered] = order[at];
            s_reader.ordered += 1u;
        }
    }
}

// The tables set out again from the JSON `json` of `tokens`. Each menu of the file with a title and items is the
// reader's, and a list holds each array. The code reads `hide` and `toolbar` too
static void reader_set(const char *json, const CfgJsonToken *tokens)
{
    const unsigned int menus = cfg_json_member(json, tokens, 0u, "menus");
    unsigned int token = menus + 1u;
    for (unsigned int each = 0u;
         (menus != 0u) && (tokens[menus].type == CFG_JSON_ARRAY) && (each < tokens[menus].count); each += 1u)
    {
        const unsigned int items = cfg_json_member(json, tokens, token, "items");
        const char *const title =
            EMBED_CALL(reader_member, ReaderCtx, .json = json, .tokens = tokens, .token = token, .label = "title");
        if ((tokens[token].type == CFG_JSON_OBJECT) && (title != NULL) && (items != 0u) &&
            (tokens[items].type == CFG_JSON_ARRAY) && (tokens[items].count != 0u))
        {
            if (s_reader.menus >= READER_MENUS)
            {
                s_reader.cut = 1;
                break;
            }
            const unsigned int list = reader_list(json, tokens, items);
            if (list != 0u)
            {
                s_reader.title[s_reader.menus] = title;
                s_reader.menu_list[s_reader.menus] = list - 1u;
                s_reader.menus += 1u;
            }
        }
        token = tokens[token].next;
    }
    const unsigned int hide = cfg_json_member(json, tokens, 0u, "hide");
    token = hide + 1u;
    for (unsigned int each = 0u; (hide != 0u) && (tokens[hide].type == CFG_JSON_ARRAY) && (each < tokens[hide].count);
         each += 1u)
    {
        if (s_reader.hides < READER_HIDE)
        {
            s_reader.hide[s_reader.hides] =
                EMBED_CALL(reader_string, ReaderCtx, .json = json, .tokens = tokens, .token = token);
            s_reader.hides += 1u;
        }
        s_reader.cut = s_reader.cut || (s_reader.hides >= READER_HIDE);
        token = tokens[token].next;
    }
    const unsigned int toolbar = cfg_json_member(json, tokens, 0u, "toolbar");
    s_reader.toolbar = ((toolbar != 0u) && (tokens[toolbar].type == CFG_JSON_ARRAY) && (tokens[toolbar].count != 0u))
                           ? reader_list(json, tokens, toolbar)
                           : 0u;
}

// The read of the file's text, as a job of the catalog: the code sets the tables out again where the text changed.
// The menus that are open close first, as their rows read the tables. A text that is no JSON, or no object, gives
// orior's menus alone, and why
typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned long long hash;
    VerbaLinea *err_msg;
    int changed;
    int done;
} ReaderReadJob;

static void reader_read_job(void *context)
{
    ReaderReadJob *const job = context;
    job->done = 1;
    if (s_reader.read && (s_reader.size == job->size) && (s_reader.hash == job->hash))
    {
        return;
    }
    menus_close(&(MenusCfg){.level = 0u});
    memor.set(&(MemoriaCfg){.dst = &s_reader, .val = 0, .bytes = sizeof(s_reader)});
    s_reader.read = 1;
    s_reader.size = job->size;
    s_reader.hash = job->hash;
    job->changed = 1;
    if (job->size == 0ULL)
    {
        return;
    }
    const unsigned int count =
        EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = job->text, .size = job->size) + 1u;
    CfgJsonToken *const tokens =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(CfgJsonToken), g_command_line_owner);
    CfgJsonParse parse;
    // the text is within READER_FILE, far below what a size_t counts
    const int parsed = (tokens != NULL) && cfg_json_parse_metadata(job->text, (size_t)job->size, tokens, count, &parse);
    if (!parsed || (tokens[0].type != CFG_JSON_OBJECT))
    {
        command_line_message_put(&(MessageCfg){
            .id = "reader-menus.no-json",
            .out = job->err_msg,
            .names = (const char *const[]){"reason"},
            .values = (const char *const[]){parsed ? command_line_message("reader-menus.no-object") : parse.reason},
            .count = 1u,
            .number_names = (const char *const[]){"line"},
            .numbers = (const unsigned long long[]){parsed ? 1ULL : parse.line},
            .number_count = 1u});
        job->done = 0;
    }
    else
    {
        reader_set(job->text, tokens);
        reader_ordered();
        if (s_reader.cut)
        {
            mmgr_line_put(job->err_msg, command_line_message("reader-menus.past-bounds"));
            job->done = 0;
        }
    }
    g_platform_guard->buf_release(tokens, g_command_line_owner);
}

// FNV-1a over `size` bytes of `bytes`, into `hash_out`: the read compares it with the last
EMBED_INLINE void reader_hash(const ReaderCtx *args)
{
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        hash ^= (unsigned char)args->bytes[at];
        hash *= 0x100000001b3ULL;
    }
    *args->hash_out = hash;
}

int reader_menus_read(const ReaderMenusCfg *args)
{
    *args->changed_out = 0;
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea where = {why, sizeof(why), 0ULL};
    const int named = path_err_msg_type_internal.home_menus(&(PathErrMsgTypeCtx){.path_out = path, .err_msg = &where});
    const int there = named && EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = there ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                          .size_pointer = &size, .owner = g_command_line_owner)
                                             : NULL;
    if (there && ((bytes == NULL) || (size > READER_FILE)))
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_command_line_owner);
        command_line_message_put(&(MessageCfg){.id = "home.cannot-open",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
        return 0;
    }
    // the text with its comments taken out is no longer than the file's
    char *const plain_text =
        (size != 0ULL) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_command_line_owner) : NULL;
    VerbaLinea plain = mmgr_line_over(plain_text, (plain_text != NULL) ? (size + 1ULL) : 0ULL);
    if (plain_text != NULL)
    {
        // the file's bytes are its text
        EMBED_CALL(devcontainer_text.plain_json, DevcontainerTextCfg, .text = (const char *)bytes, .size = size,
                   .plain = &plain);
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_command_line_owner);
    const unsigned long long plain_size = (plain_text != NULL) ? mmgr_line_finish(&plain) : 0ULL;
    unsigned long long hash = 0ULL;
    EMBED_CALL(reader_hash, ReaderCtx, .bytes = plain_text, .size = plain_size, .hash_out = &hash);
    ReaderReadJob job = {plain_text, plain_size, hash, args->err_msg, 0, 0};
    job_ring_run(&s_commands_menus_jobs, reader_read_job, &job);
    g_platform_guard->buf_release(plain_text, g_command_line_owner);
    *args->changed_out = job.changed;
    return job.done;
}

int reader_menus_file(const ReaderMenusCfg *args)
{
    return path_err_msg_type_internal.home_ensure_menus(
        &(PathErrMsgTypeCtx){.path_out = args->path_out, .err_msg = args->err_msg});
}

// One read of the toolbar as a job: what the caller asks, and what the job gives back
typedef struct
{
    const ReaderMenusCfg *args;
    int out;
} ReaderToolbarJob;

static void reader_toolbar_count_job(void *context)
{
    ReaderToolbarJob *const job = context;
    // the toolbar's count is the list's, which an int holds
    job->out = (s_reader.toolbar != 0u) ? (int)s_reader.list[s_reader.toolbar - 1u].count : 0;
}

unsigned int reader_toolbar_count(const ReaderMenusCfg *args)
{
    ReaderToolbarJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, reader_toolbar_count_job, &job);
    // a count is never negative
    return (unsigned int)job.out;
}

static void reader_toolbar_item_job(void *context)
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

int reader_toolbar_item(const ReaderMenusCfg *args)
{
    ReaderToolbarJob job = {args, 0};
    job_ring_run(&s_commands_menus_jobs, reader_toolbar_item_job, &job);
    return job.out;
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
