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
// This file reads the list and its menus and items. The file commands_menus.c holds the menus open in the
// window.
#include "../messages/messages.h"
#include "commands_internal.h"
#include "reader_menus.h"

// the list as the program holds it, with a zero after it, read where it lies. Also its tokens, a cell of their count
// for as long as the program runs. Also each string token's text, read once, in one cell for as long as the program
// runs. The two cells are the process's own internal takes, persistent, taken once and never given back
const char *g_commands_text;
unsigned long long g_commands_size;
CfgJsonToken *g_commands_tokens;
unsigned int g_commands_count;
const char **g_commands_string;
// the token of each menu, in the order the list contains them, in a movable cell of their count
const CarcerMovableEntry *g_commands_menu;
unsigned int g_commands_menus;
// the array of the command line's own words, 0 where the list has none
static unsigned int s_line;

// The jobs of the commands and the menus, on a claim and job ring of their own. Only a job reads and writes them
JobRing g_commands_menus_jobs = JOB_RING_INIT(g_commands_menus_jobs);

static int commands_read_run(const CommandsCfg *args)
{
    if (g_commands_count != 0u)
    {
        return 1;
    }
    // the list's bytes read as the text they are
    g_commands_text = (const char *)g_commands_json;
    g_commands_size = g_commands_json_size;
    const unsigned int tokens = EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg,
                                           .text = g_commands_text, .size = g_commands_size) +
                                1u;
    // The process reads the list once and keeps its tokens and its strings to the end: the persistent tier
    g_commands_tokens = (g_commands_tokens != NULL)
                            ? g_commands_tokens
                            : g_platform_guard->persistent_buf_alloc(
                                  (unsigned long long)tokens * sizeof(*g_commands_tokens), g_command_line_owner);
    if (g_commands_tokens == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("commands.commands-json-not-enough"));
        return 0;
    }
    CfgJsonParse parse;
    // a list far below what a embed_word counts
    if (!cfg_json_parse_metadata(g_commands_text, (embed_word)g_commands_size, g_commands_tokens, tokens, &parse))
    {
        command_line_message_put(&(MessageCfg){.id = "commands.commands-json-line",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"reason"},
                                         .values = (const char *const[]){parse.reason},
                                         .count = 1u,
                                         .number_names = (const char *const[]){"line"},
                                         .numbers = (const unsigned long long[]){(unsigned long long)(parse.line)},
                                         .number_count = 1u});
        return 0;
    }
    g_commands_count = parse.tokens;
    g_commands_string = g_platform_guard->persistent_buf_alloc(
        ((unsigned long long)g_commands_count * sizeof(*g_commands_string)) + g_commands_size + g_commands_count,
        g_command_line_owner);
    if (g_commands_string == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("commands.commands-json-not-enough-2"));
        g_commands_count = 0u;
        return 0;
    }
    char *string_text = (char *)(void *)(g_commands_string + g_commands_count);
    unsigned long long string_left = g_commands_size + g_commands_count;
    for (unsigned int at = 0u; at < g_commands_count; at += 1u)
    {
        g_commands_string[at] = "";
        if (g_commands_tokens[at].type == CFG_JSON_STRING)
        {
            (void)cfg_json_string(g_commands_text, &g_commands_tokens[at], string_text, (embed_word)string_left);
            const unsigned long long used =
                cellul.len(&(CatenaFinitaCfg){.src = string_text, .cap = string_left}) + 1ULL;
            g_commands_string[at] = string_text;
            string_text += used;
            string_left -= used;
        }
    }
    // A label, a title, an input, a hint and a label of a scheme are catalog IDs in the list. Each string of them
    // takes the text of its ID in the message catalog, once
    static const char *const s_texts[6] = {"label", "title", "input", "hint", "dark", "light"};
    for (unsigned int at = 0u; at < g_commands_count; at += 1u)
    {
        for (unsigned int name = 0u; (g_commands_tokens[at].type == CFG_JSON_OBJECT) && (name < 6u); name += 1u)
        {
            const unsigned int value = cfg_json_member(g_commands_text, g_commands_tokens, at, s_texts[name]);
            if ((value != 0u) && (g_commands_tokens[value].type == CFG_JSON_STRING))
            {
                g_commands_string[value] = command_line_message(g_commands_string[value]);
            }
        }
    }
    const unsigned int menus = cfg_json_member(g_commands_text, g_commands_tokens, 0u, "menus");
    if ((menus == 0u) || (g_commands_tokens[menus].type != CFG_JSON_ARRAY))
    {
        mmgr_line_put(args->err_msg, command_line_message("commands.commands-json-contains-no"));
        g_commands_count = 0u;
        return 0;
    }
    const unsigned int line = cfg_json_member(g_commands_text, g_commands_tokens, 0u, "line");
    s_line = ((line != 0u) && (g_commands_tokens[line].type == CFG_JSON_ARRAY)) ? line : 0u;
    g_commands_menu =
        ((g_commands_menu == NULL) && (g_commands_tokens[menus].count != 0u))
            ? g_platform_guard->movable_buf_alloc(
                  (unsigned long long)g_commands_tokens[menus].count * sizeof(unsigned int), g_command_line_owner)
            : g_commands_menu;
    if ((g_commands_menu == NULL) && (g_commands_tokens[menus].count != 0u))
    {
        mmgr_line_put(args->err_msg, command_line_message("commands.commands-json-not-enough-3"));
        g_commands_count = 0u;
        return 0;
    }
    unsigned int at = menus + 1u;
    for (unsigned int each = 0u; each < g_commands_tokens[menus].count; each += 1u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_commands_menu,
                                .offset = (embed_word)g_commands_menus * sizeof(unsigned int),
                                .src = &at,
                                .bytes = sizeof(unsigned int)});
        g_commands_menus += 1u;
        at = g_commands_tokens[at].next;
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
    job_ring_run(&g_commands_menus_jobs, commands_read_job, &job);
    return job.out;
}

static unsigned int menus_run(void)
{
    return g_commands_menus;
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
    job_ring_run(&g_commands_menus_jobs, menus_job, &job);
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
    job_ring_run(&g_commands_menus_jobs, line_list_job, &job);
    return job.out;
}

// the string member `name` of the object at token `object` into `out`, sized for `capacity`; empty where it has none
EMBED_INLINE void command_line_member_text(const CommandsCtx *args)
{
    const unsigned int value = cfg_json_member(g_commands_text, g_commands_tokens, args->object, args->name);
    args->out[0] = '\0';
    if ((value != 0u) && (g_commands_tokens[value].type == CFG_JSON_STRING))
    {
        // the string as the read holds it, the text of its catalog ID where it is one
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->out, .src = g_commands_string[value], .cap = args->capacity});
    }
}

static void menu_title_run(const CommandsMenuTitleCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_commands_menu,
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
    job_ring_run(&g_commands_menus_jobs, menu_title_job, &job);
}

// The word of a menu is the catalog ID of its title past its "menu." part. The word is thus the same in each language
// of the catalog
static void menu_word_run(const CommandsMenuWordCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    static const char s_part[] = "menu.";
    char ident[LABEL_MAX_LEN] = "";
    const unsigned int value = cfg_json_member(g_commands_text, g_commands_tokens, menu_token, "title");
    if ((value != 0u) && (g_commands_tokens[value].type == CFG_JSON_STRING))
    {
        cfg_json_string(g_commands_text, &g_commands_tokens[value], ident, sizeof(ident));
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
    job_ring_run(&g_commands_menus_jobs, menu_word_job, &job);
}

static void menu_split_run(const CommandsMenuSplitCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_commands_menu,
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
    job_ring_run(&g_commands_menus_jobs, menu_split_job, &job);
}

static unsigned int menu_groups_run(const CommandsMenuGroupsCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(g_commands_text, g_commands_tokens, menu_token, "groups");
    if ((list == 0u) || (g_commands_tokens[list].type != CFG_JSON_ARRAY))
    {
        return 0u;
    }
    unsigned int count = 0u;
    unsigned int at = list + 1u;
    for (unsigned int each = 0u; (each < g_commands_tokens[list].count) && (count < args->capacity); each += 1u)
    {
        if (g_commands_tokens[at].type == CFG_JSON_STRING)
        {
            cfg_json_string(g_commands_text, &g_commands_tokens[at], args->groups[count], LABEL_MAX_LEN);
            count += 1u;
        }
        at = g_commands_tokens[at].next;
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
    job_ring_run(&g_commands_menus_jobs, menu_groups_job, &job);
    return job.out;
}

// the string member `name` of the object at token `object`, located as long as the program runs; empty where it has
// none
const char *member_string(const CommandsCtx *args)
{
    const unsigned int value = cfg_json_member(g_commands_text, g_commands_tokens, args->object, args->name);
    return ((value != 0u) && (g_commands_tokens[value].type == CFG_JSON_STRING)) ? g_commands_string[value] : "";
}

// the `bytes` more of `held` claimed. Returns where they start, or TEXT_NONE where the cells refuse the growth.
// Where they outgrow a cell, the code puts one of twice the capacity in its place until they fit. It copies the bytes
// through and gives the old back
unsigned long long commands_cell_claim(const CommandsCtx *args)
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
unsigned long long commands_text_put(const CommandsCtx *args)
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
    job_ring_run(&g_commands_menus_jobs, commands_keys_own_job, &job);
}

// The texts of the one row last read through menus_row or menus_own_read: its label, its args and its keys. The
// code copies them out of the cells that they stand in, which a move may move. The row's texts stand until the next
// read of a row
char g_commands_row_label[LABEL_MAX_LEN];
char g_commands_row_args[PATH_MAX_LEN];
static char s_row_keys[LABEL_MAX_LEN];

// the item of the object at token `at` read into `item`
void command_line_item_read(const CommandsCtx *args)
{
    args->item->label = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "label");
    args->item->command = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "command");
    args->item->keys = EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "keys");
    // The reader's own keys over the list's, its second keys among them. Where the item is one of a cell of items, they
    // are a copy of the own keys' text in the items' cell's tail. Else they are in the one row's keys
    const unsigned long long keys_at =
        (s_keys_own.count != 0u) ? EMBED_CALL(commands_own_keys_at, CommandsCtx, .command = args->item->command)
                                 : TEXT_NONE;
    args->item->also = (keys_at != TEXT_NONE)
                           ? ""
                           : EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "also");
    args->item->also_needs = (keys_at != TEXT_NONE)
                                 ? ""
                                 : EMBED_CALL(member_string, CommandsCtx, .object = args->at, .name = "also_needs");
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
    const unsigned int console = cfg_json_member(g_commands_text, g_commands_tokens, args->at, "console");
    args->item->console = (console != 0u) && (g_commands_tokens[console].type == CFG_JSON_TRUE);
    const unsigned int setting = cfg_json_member(g_commands_text, g_commands_tokens, args->at, "setting");
    args->item->setting = (setting != 0u) && (g_commands_tokens[setting].type == CFG_JSON_TRUE);
    const unsigned int each = cfg_json_member(g_commands_text, g_commands_tokens, args->at, "each");
    args->item->each = (each != 0u) && (g_commands_tokens[each].type == CFG_JSON_TRUE);
    const unsigned int machine = cfg_json_member(g_commands_text, g_commands_tokens, args->at, "machine");
    args->item->machine = (machine != 0u) && (g_commands_tokens[machine].type == CFG_JSON_TRUE);
    const unsigned int reader = cfg_json_member(g_commands_text, g_commands_tokens, args->at, "reader");
    args->item->reader = (reader != 0u) && (g_commands_tokens[reader].type == CFG_JSON_TRUE);
    const unsigned int terminal = cfg_json_member(g_commands_text, g_commands_tokens, args->at, "terminal");
    args->item->terminal = (terminal != 0u) && (g_commands_tokens[terminal].type == CFG_JSON_TRUE);
    const unsigned int hidden = cfg_json_member(g_commands_text, g_commands_tokens, args->at, "hidden");
    args->item->hidden = (hidden != 0u) && (g_commands_tokens[hidden].type == CFG_JSON_TRUE);
    args->item->fill = cfg_json_member(g_commands_text, g_commands_tokens, args->at, "fill") != 0u;
    const unsigned int nested = cfg_json_member(g_commands_text, g_commands_tokens, args->at, "items");
    args->item->list = ((nested != 0u) && (g_commands_tokens[nested].type == CFG_JSON_ARRAY)) ? nested : 0u;
    args->item->line = 0;
}

// the item among the entries of the array at token `list`, those of its groups among them, whose command is `word`,
// read into `item`: 1, or 0 where none is
static int flat_find(const CommandsCtx *args)
{
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < g_commands_tokens[args->list].count; each += 1u)
    {
        if (g_commands_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(g_commands_text, g_commands_tokens, at, "command");
            const unsigned int nested = cfg_json_member(g_commands_text, g_commands_tokens, at, "items");
            if ((command != 0u) && cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(member_string, CommandsCtx,
                                                                                  .object = at, .name = "command"),
                                                                .other = args->word_text,
                                                                .cap = POOL_BYTES}))
            {
                EMBED_CALL(command_line_item_read, CommandsCtx, .at = at, .item = args->item);
                return 1;
            }
            if ((command == 0u) && (nested != 0u) && (g_commands_tokens[nested].type == CFG_JSON_ARRAY) &&
                EMBED_CALL(flat_find, CommandsCtx, .list = nested, .word_text = args->word_text,
                           .item = args->item))
            {
                return 1;
            }
        }
        at = g_commands_tokens[at].next;
    }
    return 0;
}

// every item of the entries of the array at token `list`, those of its groups among them, in order, added to `items`
// from `count`: the count after
static unsigned int command_line_flat(const CommandsCtx *args)
{
    unsigned int count = args->count;
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < g_commands_tokens[args->list].count; each += 1u)
    {
        if (g_commands_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(g_commands_text, g_commands_tokens, at, "command");
            const unsigned int nested = cfg_json_member(g_commands_text, g_commands_tokens, at, "items");
            if ((command != 0u) && (count < args->capacity_u32))
            {
                EMBED_CALL(command_line_item_read, CommandsCtx, .at = at, .item = &args->items[count],
                           .keys_tail = args->keys_tail);
                count += 1u;
            }
            else if ((command == 0u) && (nested != 0u) && (g_commands_tokens[nested].type == CFG_JSON_ARRAY))
            {
                count = EMBED_CALL(command_line_flat, CommandsCtx, .list = nested, .items = args->items, .count = count,
                                   .capacity_u32 = args->capacity_u32, .keys_tail = args->keys_tail);
            }
        }
        at = g_commands_tokens[at].next;
    }
    return count;
}

// the count of the entries of the array at token `list`, those of its groups among them, that name a command
static unsigned int flat_count(const CommandsCtx *args)
{
    unsigned int count = 0u;
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < g_commands_tokens[args->list].count; each += 1u)
    {
        if (g_commands_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(g_commands_text, g_commands_tokens, at, "command");
            const unsigned int nested = cfg_json_member(g_commands_text, g_commands_tokens, at, "items");
            count += (command != 0u) ? 1u : 0u;
            count += ((command == 0u) && (nested != 0u) && (g_commands_tokens[nested].type == CFG_JSON_ARRAY))
                         ? EMBED_CALL(flat_count, CommandsCtx, .list = nested)
                         : 0u;
        }
        at = g_commands_tokens[at].next;
    }
    return count;
}

static unsigned int menu_items_count_run(const MenusCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(g_commands_text, g_commands_tokens, menu_token, "items");
    return ((list != 0u) && (g_commands_tokens[list].type == CFG_JSON_ARRAY))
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
    job_ring_run(&g_commands_menus_jobs, menu_items_count_job, &job);
    return job.out;
}

static unsigned int rows_count_run(const MenusCfg *args)
{
    if ((args->list & MENUS_READER) != 0u)
    {
        return reader_list_rows(&(ReaderMenusCfg){.list = args->list});
    }
    return (args->list != 0u) ? g_commands_tokens[args->list].count : 0u;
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
    job_ring_run(&g_commands_menus_jobs, rows_count_job, &job);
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
    job_ring_run(&g_commands_menus_jobs, items_alloc_job, &job);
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
    job_ring_run(&g_commands_menus_jobs, items_release_job, &job);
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
         (args->list != 0u) && (each < g_commands_tokens[args->list].count) && (count < args->capacity); each += 1u)
    {
        CommandLineItem *const item = &args->items[count];
        if (g_commands_tokens[at].type == CFG_JSON_OBJECT)
        {
            EMBED_CALL(command_line_item_read, CommandsCtx, .at = at, .item = item, .keys_tail = keys_tail);
            count += 1u;
        }
        else if (g_commands_tokens[at].type == CFG_JSON_STRING)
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
        at = g_commands_tokens[at].next;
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
    job_ring_run(&g_commands_menus_jobs, menu_rows_job, &job);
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
        &(CarcerMovableCfg){.cell = g_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(g_commands_text, g_commands_tokens, menu_token, "items");
    return ((list != 0u) && (g_commands_tokens[list].type == CFG_JSON_ARRAY)) ? list : 0u;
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
    job_ring_run(&g_commands_menus_jobs, menu_list_job, &job);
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
        &(CarcerMovableCfg){.cell = g_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int popup = cfg_json_member(g_commands_text, g_commands_tokens, menu_token, "popup");
    return (list != 0u) && (g_commands_tokens[list].count != 0u) &&
           (cfg_json_member(g_commands_text, g_commands_tokens, menu_token, "strip") == 0u) &&
           !((popup != 0u) && (g_commands_tokens[popup].type == CFG_JSON_TRUE));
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
    job_ring_run(&g_commands_menus_jobs, menu_displayed_job, &job);
    return job.out;
}

static unsigned int menu_items_run(const CommandsMenuCapacityCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(g_commands_text, g_commands_tokens, menu_token, "items");
    // the own keys' text lies after the items of a cell of command_line_items_alloc
    return ((list != 0u) && (g_commands_tokens[list].type == CFG_JSON_ARRAY))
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
    job_ring_run(&g_commands_menus_jobs, menu_items_job, &job);
    return job.out;
}

static int menu_command_run(const CommandsMenuCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(g_commands_text, g_commands_tokens, menu_token, "items");
    return (list != 0u) && (g_commands_tokens[list].type == CFG_JSON_ARRAY) &&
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
    job_ring_run(&g_commands_menus_jobs, menu_command_job, &job);
    return job.out;
}

static int item_command_run(const CommandsMenuCfg *args)
{
    return (args->list != 0u) && (g_commands_tokens[args->list].type == CFG_JSON_ARRAY) &&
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
    job_ring_run(&g_commands_menus_jobs, item_command_job, &job);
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
    job_ring_run(&g_commands_menus_jobs, setting_node_job, &job);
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
    for (unsigned int menu = 0u; menu < g_commands_menus; menu += 1u)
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
    job_ring_run(&g_commands_menus_jobs, chain_item_job, &job);
    return job.out;
}

static unsigned int item_words_need_run(const CommandsItemCfg *args)
{
    unsigned int needed = 0u;
    unsigned int depth = 0u;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->item_read->args, .cap = POOL_BYTES});
    for (unsigned long long at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                            .text = args->item_read->args, .at = 0ULL, .size = size, .set = "[]<");
         at < size; at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                    .text = args->item_read->args, .at = at + 1ULL, .size = size, .set = "[]<"))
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
    job_ring_run(&g_commands_menus_jobs, item_words_need_job, &job);
    return job.out;
}

static int menu_by_name_run(const CommandsWordCfg *args)
{
    unsigned int *menu = args->menu_pointer;
    for (unsigned int at = 0u; at < g_commands_menus; at += 1u)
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
    job_ring_run(&g_commands_menus_jobs, menu_by_name_job, &job);
    return job.out;
}

static const char *commands_text_run(const CommandsSizeCfg *args)
{
    unsigned long long *size = args->size;
    *size = g_commands_size;
    return g_commands_text;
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
    job_ring_run(&g_commands_menus_jobs, commands_text_job, &job);
    return job.out;
}
