// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// commands.c: the commands, as commands.json lists them: the window's menus, and the command line's words. A menu is a
// title and its items. A menu of jobs names the catalog's groups that it lists, split by what each job works on where
// `split` asks for that. An item is a label, the command it runs, the keys that run it in the window, and the words it
// takes after its name. Also whether the command line runs it itself, in the terminal, or opens the window to run it
// there.
//
// The window reads the same file for the rest of an item. That is what it needs before it can act, and a label that
// changes with the scheme. The list is in the program, as the window has the same one, and the code reads it once
#include "commands.h"
#include "../../../../includes/formats/cfg_json/cfg_json.h"
#include "../text/json_tree.h"
#include "../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "job_ring.h"
#include "pool.h"

// the list as the program holds it, with a zero after it, read where it lies. Also its tokens, a cell of their count
// for as long as the program runs. Also each string token's text, read once, in one cell for as long as the program
// runs. The two cells are the process's own internal takes, persistent, taken once and never given back
static const char *s_text;
static unsigned long long s_size;
static CfgJsonToken *s_tokens;
static unsigned int s_count;
static const char **s_string;
// the token of each menu, in the order the list contains them, in a movable cell of their count
static const CarcerMovableEntry *s_menu;
static unsigned int s_menus;
// the array of the command line's own words, 0 where the list has none
static unsigned int s_line;

// The jobs of the commands and the menus, on a claim and job ring of their own. Only a job reads and writes them
static CliJobRing s_menus_jobs = CLI_JOB_RING_INIT(s_menus_jobs);

static int cli_commands_read_run(const CliCommandsCfg *args)
{
    if (s_count != 0u)
    {
        return 1;
    }
    // the list's bytes read as the text they are
    s_text = (const char *)g_cli_commands_json;
    s_size = g_cli_commands_json_size;
    const unsigned int tokens =
        EMBED_CALL(cli_json_tree_text.json_tokens_count, CliJsonTreeTextCfg, .text = s_text, .size = s_size) + 1u;
    s_tokens = (s_tokens != NULL) ? s_tokens
                                  : g_platform_guard->persistent_buf_alloc(
                                        (unsigned long long)tokens * sizeof(*s_tokens), g_cli_command_line_owner);
    if (s_tokens == NULL)
    {
        mmgr_line_put(args->err_msg, "commands.json: not enough memory for its tokens");
        return 0;
    }
    CfgJsonParse parse;
    // a list far below what a embed_word counts
    if (!cfg_json_parse_metadata(s_text, (embed_word)s_size, s_tokens, tokens, &parse))
    {
        mmgr_line_put(args->err_msg, "commands.json: ");
        mmgr_line_put(args->err_msg, parse.reason);
        mmgr_line_put(args->err_msg, " at line ");
        mmgr_line_decimal(args->err_msg, parse.line, 0u);
        return 0;
    }
    s_count = parse.tokens;
    s_string = g_platform_guard->persistent_buf_alloc(
        ((unsigned long long)s_count * sizeof(*s_string)) + s_size + s_count, g_cli_command_line_owner);
    if (s_string == NULL)
    {
        mmgr_line_put(args->err_msg, "commands.json: not enough memory for its texts");
        s_count = 0u;
        return 0;
    }
    char *string_text = (char *)(void *)(s_string + s_count);
    unsigned long long string_left = s_size + s_count;
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        s_string[at] = "";
        if (s_tokens[at].type == CFG_JSON_STRING)
        {
            (void)cfg_json_string(s_text, &s_tokens[at], string_text, (embed_word)string_left);
            const unsigned long long used =
                cellul.len(&(CatenaFinitaCfg){.src = string_text, .cap = string_left}) + 1ULL;
            s_string[at] = string_text;
            string_text += used;
            string_left -= used;
        }
    }
    const unsigned int menus = cfg_json_member(s_text, s_tokens, 0u, "menus");
    if ((menus == 0u) || (s_tokens[menus].type != CFG_JSON_ARRAY))
    {
        mmgr_line_put(args->err_msg, "commands.json contains no menus");
        s_count = 0u;
        return 0;
    }
    const unsigned int line = cfg_json_member(s_text, s_tokens, 0u, "line");
    s_line = ((line != 0u) && (s_tokens[line].type == CFG_JSON_ARRAY)) ? line : 0u;
    s_menu = ((s_menu == NULL) && (s_tokens[menus].count != 0u))
                 ? g_platform_guard->movable_buf_alloc((unsigned long long)s_tokens[menus].count * sizeof(unsigned int),
                                                       g_cli_command_line_owner)
                 : s_menu;
    if ((s_menu == NULL) && (s_tokens[menus].count != 0u))
    {
        mmgr_line_put(args->err_msg, "commands.json: not enough memory for its menus");
        s_count = 0u;
        return 0;
    }
    unsigned int at = menus + 1u;
    for (unsigned int each = 0u; each < s_tokens[menus].count; each += 1u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_menu,
                                .offset = (embed_word)s_menus * sizeof(unsigned int),
                                .src = &at,
                                .bytes = sizeof(unsigned int)});
        s_menus += 1u;
        at = s_tokens[at].next;
    }
    return 1;
}

// One cli_commands_read as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommandsCfg *args;
    int out;
} CliCommandsReadJob;

static void cli_commands_read_job(void *context)
{
    CliCommandsReadJob *const job = context;
    job->out = cli_commands_read_run(job->args);
}

int cli_commands_read(const CliCommandsCfg *args)
{
    CliCommandsReadJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_commands_read_job, &job);
    return job.out;
}

static unsigned int cli_menus_run(void)
{
    return s_menus;
}

// One cli_menus as a job: what the job gives back
typedef struct
{
    unsigned int out;
} CliMenusJob;

static void cli_menus_job(void *context)
{
    CliMenusJob *const job = context;
    job->out = cli_menus_run();
}

unsigned int cli_menus(void)
{
    CliMenusJob job = {0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_job, &job);
    return job.out;
}

static unsigned int cli_line_list_run(void)
{
    return s_line;
}

// One cli_line_list as a job: what the job gives back
typedef struct
{
    unsigned int out;
} CliLineListJob;

static void cli_line_list_job(void *context)
{
    CliLineListJob *const job = context;
    job->out = cli_line_list_run();
}

unsigned int cli_line_list(void)
{
    CliLineListJob job = {0};
    cli_job_ring_run(&s_menus_jobs, cli_line_list_job, &job);
    return job.out;
}

typedef struct CommandsCell CommandsCell;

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
} CommandsCtx;
// the string member `name` of the object at token `object` into `out`, sized for `capacity`; empty where it has none
EMBED_INLINE void cli_member_text(const CommandsCtx *args)
{
    const unsigned int value = cfg_json_member(s_text, s_tokens, args->object, args->name);
    args->out[0] = '\0';
    if ((value != 0u) && (s_tokens[value].type == CFG_JSON_STRING))
    {
        cfg_json_string(s_text, &s_tokens[value], args->out, args->capacity);
    }
}

static void cli_menu_title_run(const CliCommandsMenuTitleCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    EMBED_CALL(cli_member_text, CommandsCtx, .object = menu_token, .name = "title", .out = args->title,
               .capacity = CLI_LABEL_MAX_LEN);
}

// One cli_menu_title as a job: what the caller asks
typedef struct
{
    const CliCommandsMenuTitleCfg *args;
} CliMenuTitleJob;

static void cli_menu_title_job(void *context)
{
    CliMenuTitleJob *const job = context;
    cli_menu_title_run(job->args);
}

void cli_menu_title(const CliCommandsMenuTitleCfg *args)
{
    CliMenuTitleJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menu_title_job, &job);
}

static void cli_menu_word_run(const CliCommandsMenuWordCfg *args)
{
    EMBED_CALL(cli_commands_menu_title.menu_title, CliCommandsMenuTitleCfg, .menu = args->menu,
               .title = args->word_out);
    EMBED_CALL(cli_text_size_from.lower, CliTextSizeFromCfg, .text_out = args->word_out,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->word_out, .cap = CLI_POOL_BYTES}));
}

// One cli_menu_word as a job: what the caller asks
typedef struct
{
    const CliCommandsMenuWordCfg *args;
} CliMenuWordJob;

static void cli_menu_word_job(void *context)
{
    CliMenuWordJob *const job = context;
    cli_menu_word_run(job->args);
}

void cli_menu_word(const CliCommandsMenuWordCfg *args)
{
    CliMenuWordJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menu_word_job, &job);
}

static void cli_menu_split_run(const CliCommandsMenuSplitCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    EMBED_CALL(cli_member_text, CommandsCtx, .object = menu_token, .name = "split", .out = args->split,
               .capacity = CLI_LABEL_MAX_LEN);
}

// One cli_menu_split as a job: what the caller asks
typedef struct
{
    const CliCommandsMenuSplitCfg *args;
} CliMenuSplitJob;

static void cli_menu_split_job(void *context)
{
    CliMenuSplitJob *const job = context;
    cli_menu_split_run(job->args);
}

void cli_menu_split(const CliCommandsMenuSplitCfg *args)
{
    CliMenuSplitJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menu_split_job, &job);
}

static unsigned int cli_menu_groups_run(const CliCommandsMenuGroupsCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(s_text, s_tokens, menu_token, "groups");
    if ((list == 0u) || (s_tokens[list].type != CFG_JSON_ARRAY))
    {
        return 0u;
    }
    unsigned int count = 0u;
    unsigned int at = list + 1u;
    for (unsigned int each = 0u; (each < s_tokens[list].count) && (count < args->capacity); each += 1u)
    {
        if (s_tokens[at].type == CFG_JSON_STRING)
        {
            cfg_json_string(s_text, &s_tokens[at], args->groups[count], CLI_LABEL_MAX_LEN);
            count += 1u;
        }
        at = s_tokens[at].next;
    }
    return count;
}

// One cli_menu_groups as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommandsMenuGroupsCfg *args;
    unsigned int out;
} CliMenuGroupsJob;

static void cli_menu_groups_job(void *context)
{
    CliMenuGroupsJob *const job = context;
    job->out = cli_menu_groups_run(job->args);
}

unsigned int cli_menu_groups(const CliCommandsMenuGroupsCfg *args)
{
    CliMenuGroupsJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menu_groups_job, &job);
    return job.out;
}

// the string member `name` of the object at token `object`, located as long as the program runs; empty where it has
// none
EMBED_INLINE const char *cli_member_string(const CommandsCtx *args)
{
    const unsigned int value = cfg_json_member(s_text, s_tokens, args->object, args->name);
    return ((value != 0u) && (s_tokens[value].type == CFG_JSON_STRING)) ? s_string[value] : "";
}

// A movable cell of records that grows as the code adds records: the cell, how many bytes are in use, and its capacity
struct CommandsCell
{
    const CarcerMovableEntry *cell;
    unsigned long long used;
    unsigned long long capacity;
};

// the `bytes` more of `held` claimed. Returns where they start, or CLI_TEXT_NONE where the cells refuse the growth.
// Where they outgrow a cell, the code puts one of twice the capacity in its place until they fit. It copies the bytes
// through and gives the old back
#define CLI_TEXT_NONE 0xffffffffffffffffULL
static unsigned long long commands_cell_claim(const CommandsCtx *args)
{
    if (args->held->used + args->bytes > args->held->capacity)
    {
        unsigned long long capacity = (args->held->capacity != 0ULL) ? args->held->capacity : 1024ULL;
        while (capacity < args->held->used + args->bytes)
        {
            capacity *= 2ULL;
        }
        const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(capacity, g_cli_command_line_owner);
        if (grown == NULL)
        {
            return CLI_TEXT_NONE;
        }
        for (unsigned long long at = 0ULL; at < args->held->used; at += CLI_LABEL_MAX_LEN)
        {
            char piece[CLI_LABEL_MAX_LEN];
            const unsigned long long left = args->held->used - at;
            const unsigned long long size = (left < sizeof(piece)) ? left : sizeof(piece);
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = args->held->cell, .offset = (embed_word)at, .dst = piece, .bytes = (embed_word)size});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = grown, .offset = (embed_word)at, .src = piece, .bytes = (embed_word)size});
        }
        if (args->held->cell != NULL)
        {
            (void)g_platform_guard->movable_buf_release(args->held->cell, g_cli_command_line_owner);
        }
        args->held->cell = grown;
        args->held->capacity = capacity;
    }
    const unsigned long long at = args->held->used;
    args->held->used += args->bytes;
    return at;
}

// `length` bytes of `text` and a zero after them written at the end of `held`: where they start, or CLI_TEXT_NONE
// where the cells refuse the growth
static unsigned long long commands_text_put(const CommandsCtx *args)
{
    const unsigned long long at =
        EMBED_CALL(commands_cell_claim, CommandsCtx, .held = args->held, .bytes = args->length + 1ULL);
    if (at == CLI_TEXT_NONE)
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

// where the keys the reader gives the command `command` start in the own keys' text, or CLI_TEXT_NONE where the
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
        char named[CLI_LABEL_MAX_LEN];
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
        if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->command, .cap = CLI_LABEL_MAX_LEN}))
        {
            return pair.keys_at;
        }
    }
    return CLI_TEXT_NONE;
}

static void cli_commands_keys_own_run(const CliMenusCfg *args)
{
    const unsigned long long command_length =
        cellul.len(&(CatenaFinitaCfg){.src = args->command, .cap = CLI_LABEL_MAX_LEN});
    const unsigned long long keys_length = cellul.len(&(CatenaFinitaCfg){.src = args->keys, .cap = CLI_LABEL_MAX_LEN});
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
        char named[CLI_LABEL_MAX_LEN];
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
        named_already = cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->command, .cap = CLI_LABEL_MAX_LEN});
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
    if ((pair_at == CLI_TEXT_NONE) || (command_at == CLI_TEXT_NONE) || (keys_at == CLI_TEXT_NONE))
    {
        return;
    }
    pair = (CommandsOwnKey){command_at, keys_at};
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_keys_own.pair.cell, .offset = (embed_word)pair_at, .src = &pair, .bytes = sizeof(pair)});
    s_keys_own.count += (at == s_keys_own.count) ? 1u : 0u;
}

// One cli_commands_keys_own as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliCommandsKeysOwnJob;

static void cli_commands_keys_own_job(void *context)
{
    CliCommandsKeysOwnJob *const job = context;
    cli_commands_keys_own_run(job->args);
}

void cli_commands_keys_own(const CliMenusCfg *args)
{
    CliCommandsKeysOwnJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_commands_keys_own_job, &job);
}

// The texts of the one row last read through cli_menus_row or cli_menus_own_read: its label, its args and its keys. The
// code copies them out of the cells that they stand in, which a move may move. The row's texts stand until the next
// read of a row
static char s_row_label[CLI_LABEL_MAX_LEN];
static char s_row_args[CLI_PATH_MAX_LEN];
static char s_row_keys[CLI_LABEL_MAX_LEN];

// the item of the object at token `at` read into `item`
EMBED_INLINE void cli_item_read(const CommandsCtx *args)
{
    args->item->label = EMBED_CALL(cli_member_string, CommandsCtx, .object = args->at, .name = "label");
    args->item->command = EMBED_CALL(cli_member_string, CommandsCtx, .object = args->at, .name = "command");
    args->item->keys = EMBED_CALL(cli_member_string, CommandsCtx, .object = args->at, .name = "keys");
    // the reader's own keys over the list's. Where the item is one of a cell of items, they are a copy of the own keys'
    // text in the items' cell's tail. Else they are in the one row's keys
    const unsigned long long keys_at =
        (s_keys_own.count != 0u) ? EMBED_CALL(commands_own_keys_at, CommandsCtx, .command = args->item->command)
                                 : CLI_TEXT_NONE;
    if ((keys_at != CLI_TEXT_NONE) && (args->keys_tail != NULL))
    {
        args->item->keys = args->keys_tail + keys_at;
    }
    else if (keys_at != CLI_TEXT_NONE)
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
    args->item->args = EMBED_CALL(cli_member_string, CommandsCtx, .object = args->at, .name = "args");
    args->item->input = EMBED_CALL(cli_member_string, CommandsCtx, .object = args->at, .name = "input");
    args->item->hint = EMBED_CALL(cli_member_string, CommandsCtx, .object = args->at, .name = "hint");
    args->item->action = EMBED_CALL(cli_member_string, CommandsCtx, .object = args->at, .name = "action");
    args->item->needs = EMBED_CALL(cli_member_string, CommandsCtx, .object = args->at, .name = "needs");
    args->item->checks = EMBED_CALL(cli_member_string, CommandsCtx, .object = args->at, .name = "checks");
    const unsigned int console = cfg_json_member(s_text, s_tokens, args->at, "console");
    args->item->console = (console != 0u) && (s_tokens[console].type == CFG_JSON_TRUE);
    const unsigned int setting = cfg_json_member(s_text, s_tokens, args->at, "setting");
    args->item->setting = (setting != 0u) && (s_tokens[setting].type == CFG_JSON_TRUE);
    const unsigned int each = cfg_json_member(s_text, s_tokens, args->at, "each");
    args->item->each = (each != 0u) && (s_tokens[each].type == CFG_JSON_TRUE);
    const unsigned int machine = cfg_json_member(s_text, s_tokens, args->at, "machine");
    args->item->machine = (machine != 0u) && (s_tokens[machine].type == CFG_JSON_TRUE);
    const unsigned int reader = cfg_json_member(s_text, s_tokens, args->at, "reader");
    args->item->reader = (reader != 0u) && (s_tokens[reader].type == CFG_JSON_TRUE);
    const unsigned int terminal = cfg_json_member(s_text, s_tokens, args->at, "terminal");
    args->item->terminal = (terminal != 0u) && (s_tokens[terminal].type == CFG_JSON_TRUE);
    const unsigned int hidden = cfg_json_member(s_text, s_tokens, args->at, "hidden");
    args->item->hidden = (hidden != 0u) && (s_tokens[hidden].type == CFG_JSON_TRUE);
    args->item->fill = cfg_json_member(s_text, s_tokens, args->at, "fill") != 0u;
    const unsigned int nested = cfg_json_member(s_text, s_tokens, args->at, "items");
    args->item->list = ((nested != 0u) && (s_tokens[nested].type == CFG_JSON_ARRAY)) ? nested : 0u;
    args->item->line = 0;
}

// the item among the entries of the array at token `list`, those of its groups among them, whose command is `word`,
// read into `item`: 1, or 0 where none is
static int cli_flat_find(const CommandsCtx *args)
{
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < s_tokens[args->list].count; each += 1u)
    {
        if (s_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(s_text, s_tokens, at, "command");
            const unsigned int nested = cfg_json_member(s_text, s_tokens, at, "items");
            if ((command != 0u) && cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_member_string, CommandsCtx,
                                                                                  .object = at, .name = "command"),
                                                                .other = args->word_text,
                                                                .cap = CLI_POOL_BYTES}))
            {
                EMBED_CALL(cli_item_read, CommandsCtx, .at = at, .item = args->item);
                return 1;
            }
            if ((command == 0u) && (nested != 0u) && (s_tokens[nested].type == CFG_JSON_ARRAY) &&
                EMBED_CALL(cli_flat_find, CommandsCtx, .list = nested, .word_text = args->word_text,
                           .item = args->item))
            {
                return 1;
            }
        }
        at = s_tokens[at].next;
    }
    return 0;
}

// every item of the entries of the array at token `list`, those of its groups among them, in order, added to `items`
// from `count`: the count after
static unsigned int cli_flat(const CommandsCtx *args)
{
    unsigned int count = args->count;
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < s_tokens[args->list].count; each += 1u)
    {
        if (s_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(s_text, s_tokens, at, "command");
            const unsigned int nested = cfg_json_member(s_text, s_tokens, at, "items");
            if ((command != 0u) && (count < args->capacity_u32))
            {
                EMBED_CALL(cli_item_read, CommandsCtx, .at = at, .item = &args->items[count],
                           .keys_tail = args->keys_tail);
                count += 1u;
            }
            else if ((command == 0u) && (nested != 0u) && (s_tokens[nested].type == CFG_JSON_ARRAY))
            {
                count = EMBED_CALL(cli_flat, CommandsCtx, .list = nested, .items = args->items, .count = count,
                                   .capacity_u32 = args->capacity_u32, .keys_tail = args->keys_tail);
            }
        }
        at = s_tokens[at].next;
    }
    return count;
}

// the count of the entries of the array at token `list`, those of its groups among them, that name a command
static unsigned int cli_flat_count(const CommandsCtx *args)
{
    unsigned int count = 0u;
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < s_tokens[args->list].count; each += 1u)
    {
        if (s_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(s_text, s_tokens, at, "command");
            const unsigned int nested = cfg_json_member(s_text, s_tokens, at, "items");
            count += (command != 0u) ? 1u : 0u;
            count += ((command == 0u) && (nested != 0u) && (s_tokens[nested].type == CFG_JSON_ARRAY))
                         ? EMBED_CALL(cli_flat_count, CommandsCtx, .list = nested)
                         : 0u;
        }
        at = s_tokens[at].next;
    }
    return count;
}

static unsigned int cli_menu_items_count_run(const CliMenusCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(s_text, s_tokens, menu_token, "items");
    return ((list != 0u) && (s_tokens[list].type == CFG_JSON_ARRAY))
               ? EMBED_CALL(cli_flat_count, CommandsCtx, .list = list)
               : 0u;
}

// One cli_menu_items_count as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    unsigned int out;
} CliMenuItemsCountJob;

static void cli_menu_items_count_job(void *context)
{
    CliMenuItemsCountJob *const job = context;
    job->out = cli_menu_items_count_run(job->args);
}

unsigned int cli_menu_items_count(const CliMenusCfg *args)
{
    CliMenuItemsCountJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menu_items_count_job, &job);
    return job.out;
}

static unsigned int cli_rows_count_run(const CliMenusCfg *args)
{
    return (args->list != 0u) ? s_tokens[args->list].count : 0u;
}

// One cli_rows_count as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    unsigned int out;
} CliRowsCountJob;

static void cli_rows_count_job(void *context)
{
    CliRowsCountJob *const job = context;
    job->out = cli_rows_count_run(job->args);
}

unsigned int cli_rows_count(const CliMenusCfg *args)
{
    CliRowsCountJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_rows_count_job, &job);
    return job.out;
}

static CliItem *cli_items_alloc_run(const CliMenusCfg *args)
{
    if (args->count == 0u)
    {
        return NULL;
    }
    // the items, and after them a copy of the own keys' text, which the items' keys point into
    CliItem *const items = g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)args->count * sizeof(CliItem)) + s_keys_own.text.used, g_cli_command_line_owner);
    if ((items != NULL) && (s_keys_own.text.used != 0ULL))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_keys_own.text.cell,
                                                                     .dst = (void *)(items + args->count),
                                                                     .bytes = (embed_word)s_keys_own.text.used});
    }
    return items;
}

// One cli_items_alloc as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    CliItem *out;
} CliItemsAllocJob;

static void cli_items_alloc_job(void *context)
{
    CliItemsAllocJob *const job = context;
    job->out = cli_items_alloc_run(job->args);
}

CliItem *cli_items_alloc(const CliMenusCfg *args)
{
    CliItemsAllocJob job = {args, NULL};
    cli_job_ring_run(&s_menus_jobs, cli_items_alloc_job, &job);
    return job.out;
}

static void cli_items_release_run(const CliMenusCfg *args)
{
    g_platform_guard->persistent_buf_release(args->items, g_cli_command_line_owner);
}

// One cli_items_release as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliItemsReleaseJob;

static void cli_items_release_job(void *context)
{
    CliItemsReleaseJob *const job = context;
    cli_items_release_run(job->args);
}

void cli_items_release(const CliMenusCfg *args)
{
    CliItemsReleaseJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_items_release_job, &job);
}

static unsigned int cli_menu_rows_run(const CliMenusCfg *args)
{
    unsigned int count = 0u;
    unsigned int at = args->list + 1u;
    // the own keys' text lies after the args->items of a cell of cli_items_alloc
    const char *const keys_tail = (const char *)(const void *)(args->items + args->capacity);
    for (unsigned int each = 0u; (args->list != 0u) && (each < s_tokens[args->list].count) && (count < args->capacity);
         each += 1u)
    {
        CliItem *const item = &args->items[count];
        if (s_tokens[at].type == CFG_JSON_OBJECT)
        {
            EMBED_CALL(cli_item_read, CommandsCtx, .at = at, .item = item, .keys_tail = keys_tail);
            count += 1u;
        }
        else if (s_tokens[at].type == CFG_JSON_STRING)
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
        at = s_tokens[at].next;
    }
    return count;
}

// One cli_menu_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    unsigned int out;
} CliMenuRowsJob;

static void cli_menu_rows_job(void *context)
{
    CliMenuRowsJob *const job = context;
    job->out = cli_menu_rows_run(job->args);
}

unsigned int cli_menu_rows(const CliMenusCfg *args)
{
    CliMenuRowsJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menu_rows_job, &job);
    return job.out;
}

static unsigned int cli_menu_list_run(const CliMenusCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(s_text, s_tokens, menu_token, "items");
    return ((list != 0u) && (s_tokens[list].type == CFG_JSON_ARRAY)) ? list : 0u;
}

// One cli_menu_list as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    unsigned int out;
} CliMenuListJob;

static void cli_menu_list_job(void *context)
{
    CliMenuListJob *const job = context;
    job->out = cli_menu_list_run(job->args);
}

unsigned int cli_menu_list(const CliMenusCfg *args)
{
    CliMenuListJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menu_list_job, &job);
    return job.out;
}

static int cli_menu_displayed_run(const CliMenusCfg *args)
{
    const unsigned int list = cli_menu_list(&(CliMenusCfg){.menu = args->menu});
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int popup = cfg_json_member(s_text, s_tokens, menu_token, "popup");
    return (list != 0u) && (s_tokens[list].count != 0u) &&
           (cfg_json_member(s_text, s_tokens, menu_token, "strip") == 0u) &&
           !((popup != 0u) && (s_tokens[popup].type == CFG_JSON_TRUE));
}

// One cli_menu_displayed as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenuDisplayedJob;

static void cli_menu_displayed_job(void *context)
{
    CliMenuDisplayedJob *const job = context;
    job->out = cli_menu_displayed_run(job->args);
}

int cli_menu_displayed(const CliMenusCfg *args)
{
    CliMenuDisplayedJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menu_displayed_job, &job);
    return job.out;
}

static unsigned int cli_menu_items_run(const CliCommandsMenuCapacityCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(s_text, s_tokens, menu_token, "items");
    // the own keys' text lies after the items of a cell of cli_items_alloc
    return ((list != 0u) && (s_tokens[list].type == CFG_JSON_ARRAY))
               ? EMBED_CALL(cli_flat, CommandsCtx, .list = list, .items = args->items, .count = 0u,
                            .capacity_u32 = args->capacity,
                            .keys_tail = (const char *)(const void *)(args->items + args->capacity))
               : 0u;
}

// One cli_menu_items as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommandsMenuCapacityCfg *args;
    unsigned int out;
} CliMenuItemsJob;

static void cli_menu_items_job(void *context)
{
    CliMenuItemsJob *const job = context;
    job->out = cli_menu_items_run(job->args);
}

unsigned int cli_menu_items(const CliCommandsMenuCapacityCfg *args)
{
    CliMenuItemsJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menu_items_job, &job);
    return job.out;
}

static int cli_menu_command_run(const CliCommandsMenuCfg *args)
{
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    const unsigned int list = cfg_json_member(s_text, s_tokens, menu_token, "items");
    return (list != 0u) && (s_tokens[list].type == CFG_JSON_ARRAY) &&
           EMBED_CALL(cli_flat_find, CommandsCtx, .list = list, .word_text = args->word_text, .item = args->item);
}

// One cli_menu_command as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommandsMenuCfg *args;
    int out;
} CliMenuCommandJob;

static void cli_menu_command_job(void *context)
{
    CliMenuCommandJob *const job = context;
    job->out = cli_menu_command_run(job->args);
}

int cli_menu_command(const CliCommandsMenuCfg *args)
{
    CliMenuCommandJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menu_command_job, &job);
    return job.out;
}

static int cli_item_command_run(const CliCommandsMenuCfg *args)
{
    return (args->list != 0u) && (s_tokens[args->list].type == CFG_JSON_ARRAY) &&
           EMBED_CALL(cli_flat_find, CommandsCtx, .list = args->list, .word_text = args->word_text, .item = args->item);
}

// One cli_item_command as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommandsMenuCfg *args;
    int out;
} CliItemCommandJob;

static void cli_item_command_job(void *context)
{
    CliItemCommandJob *const job = context;
    job->out = cli_item_command_run(job->args);
}

int cli_item_command(const CliCommandsMenuCfg *args)
{
    CliItemCommandJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_item_command_job, &job);
    return job.out;
}

// the node among the rows of `list` and the rows under them whose chain is `word_text`, with its parts joined by dots,
// read into `item`. A node marked `each` is the node of every key that its chain starts. Returns 1, or 0 where none is
static int cli_chain_walk(const CommandsCtx *args)
{
    unsigned int list = args->list;
    const char *part = args->word_text;
    while (list != 0u)
    {
        // the key's next part, up to its next dot or its end
        char named[CLI_LABEL_MAX_LEN];
        const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = part, .cap = sizeof(named) - 1ULL});
        const char *const dot = memor.chr(&(MemoriaCfg){.src = part, .val = '.', .bytes = whole});
        const unsigned long long length = (dot != NULL) ? (unsigned long long)(dot - part) : whole;
        memor.cpy(&(MemoriaCfg){.dst = named, .src = part, .bytes = length});
        named[length] = '\0';
        if (!EMBED_CALL(cli_flat_find, CommandsCtx, .list = list, .word_text = named, .item = args->item))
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

static int cli_setting_node_run(const CliCommandsMenuCfg *args)
{
    char why[CLI_LABEL_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned int menu = 0u;
    return cli_commands_read(&(CliCommandsCfg){.err_msg = &err_msg}) &&
           cli_menu_by_name(&(CliCommandsWordCfg){.word_text = CLI_SETTINGS_MENU, .menu_pointer = &menu}) &&
           EMBED_CALL(cli_chain_walk, CommandsCtx, .list = cli_menu_list(&(CliMenusCfg){.menu = menu}),
                      .word_text = args->word_text, .item = args->item);
}

// One cli_setting_node as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommandsMenuCfg *args;
    int out;
} CliSettingNodeJob;

static void cli_setting_node_job(void *context)
{
    CliSettingNodeJob *const job = context;
    job->out = cli_setting_node_run(job->args);
}

int cli_setting_node(const CliCommandsMenuCfg *args)
{
    CliSettingNodeJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_setting_node_job, &job);
    return job.out;
}

static int cli_chain_item_run(const CliCommandsMenuCfg *args)
{
    char why[CLI_LABEL_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!cli_commands_read(&(CliCommandsCfg){.err_msg = &err_msg}))
    {
        return 0;
    }
    for (unsigned int menu = 0u; menu < s_menus; menu += 1u)
    {
        if (EMBED_CALL(cli_chain_walk, CommandsCtx, .list = cli_menu_list(&(CliMenusCfg){.menu = menu}),
                       .word_text = args->word_text, .item = args->item))
        {
            return 1;
        }
    }
    return 0;
}

// One cli_chain_item as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommandsMenuCfg *args;
    int out;
} CliChainItemJob;

static void cli_chain_item_job(void *context)
{
    CliChainItemJob *const job = context;
    job->out = cli_chain_item_run(job->args);
}

int cli_chain_item(const CliCommandsMenuCfg *args)
{
    CliChainItemJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_chain_item_job, &job);
    return job.out;
}

static unsigned int cli_item_words_need_run(const CliCommandsItemCfg *args)
{
    unsigned int needed = 0u;
    unsigned int depth = 0u;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->item_read->args, .cap = CLI_POOL_BYTES});
    for (unsigned long long at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                            .text = args->item_read->args, .at = 0ULL, .size = size, .set = "[]<");
         at < size; at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                    .text = args->item_read->args, .at = at + 1ULL, .size = size, .set = "[]<"))
    {
        const char mark = args->item_read->args[at];
        depth += (mark == '[') ? 1u : 0u;
        depth -= ((mark == ']') && (depth > 0u)) ? 1u : 0u;
        needed += ((mark == '<') && (depth == 0u)) ? 1u : 0u;
    }
    return needed;
}

// One cli_item_words_need as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommandsItemCfg *args;
    unsigned int out;
} CliItemWordsNeedJob;

static void cli_item_words_need_job(void *context)
{
    CliItemWordsNeedJob *const job = context;
    job->out = cli_item_words_need_run(job->args);
}

unsigned int cli_item_words_need(const CliCommandsItemCfg *args)
{
    CliItemWordsNeedJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_item_words_need_job, &job);
    return job.out;
}

static int cli_menu_by_name_run(const CliCommandsWordCfg *args)
{
    unsigned int *menu = args->menu_pointer;
    for (unsigned int at = 0u; at < s_menus; at += 1u)
    {
        char named[CLI_LABEL_MAX_LEN];
        EMBED_CALL(cli_commands_menu_word.menu_word, CliCommandsMenuWordCfg, .menu = at, .word_out = named);
        if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = args->word_text, .cap = CLI_POOL_BYTES}))
        {
            *menu = at;
            return 1;
        }
    }
    return 0;
}

// One cli_menu_by_name as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommandsWordCfg *args;
    int out;
} CliMenuByNameJob;

static void cli_menu_by_name_job(void *context)
{
    CliMenuByNameJob *const job = context;
    job->out = cli_menu_by_name_run(job->args);
}

int cli_menu_by_name(const CliCommandsWordCfg *args)
{
    CliMenuByNameJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menu_by_name_job, &job);
    return job.out;
}

static const char *cli_commands_text_run(const CliCommandsSizeCfg *args)
{
    unsigned long long *size = args->size;
    *size = s_size;
    return s_text;
}

// One cli_commands_text as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommandsSizeCfg *args;
    const char *out;
} CliCommandsTextJob;

static void cli_commands_text_job(void *context)
{
    CliCommandsTextJob *const job = context;
    job->out = cli_commands_text_run(job->args);
}

const char *cli_commands_text(const CliCommandsSizeCfg *args)
{
    CliCommandsTextJob job = {args, NULL};
    cli_job_ring_run(&s_menus_jobs, cli_commands_text_job, &job);
    return job.out;
}

// the menus open, which only the jobs of the menus read and write
static CliMenusOpen s_menus_open = {.open = -1};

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
        g_platform_guard->movable_buf_alloc(sizeof(s_menus_open), g_cli_command_line_owner);
    if ((cell == NULL) || !g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                              .cell = cell, .offset = 0ULL, .src = &s_menus_open, .bytes = sizeof(s_menus_open)}))
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_command_line_owner);
        return;
    }
    // the token goes through the atomic word as the integer of its address
    const CarcerMovableEntry *const before = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
        embed_atomic_word_exchange, EmbedAtomicWordExchangeCfg, .word = &s_menus_put,
        .value = (embed_atomic_word_value)(embed_word)cell);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_menus_put_turnstiles);
    (void)g_platform_guard->movable_buf_release(before, g_cli_command_line_owner);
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

unsigned int cli_menus_levels(void)
{
    unsigned int levels = 0u;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(CliMenusOpen, levels), .dst = &levels,
               .bytes = sizeof(levels));
    return levels;
}

int cli_menus_open_title(void)
{
    int open = -1;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(CliMenusOpen, open), .dst = &open,
               .bytes = sizeof(open));
    return open;
}

unsigned int cli_menus_place(void)
{
    unsigned int place = 0u;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(CliMenusOpen, place), .dst = &place,
               .bytes = sizeof(place));
    return place;
}

int cli_menus_x(void)
{
    int x = 0;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(CliMenusOpen, x), .dst = &x,
               .bytes = sizeof(x));
    return x;
}

int cli_menus_y(void)
{
    int y = 0;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(CliMenusOpen, y), .dst = &y,
               .bytes = sizeof(y));
    return y;
}

unsigned long long cli_menus_rest_due(void)
{
    unsigned long long due_ms = 0ULL;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(CliMenusOpen, rest_due_ms), .dst = &due_ms,
               .bytes = sizeof(due_ms));
    return due_ms;
}

unsigned int cli_menus_level_rows(const CliMenusCfg *args)
{
    unsigned int rows = 0u;
    if (args->level < CLI_MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(CliMenusOpen, level) + ((unsigned long long)args->level * sizeof(CliMenuOpen)) +
                             offsetof(CliMenuOpen, rows),
                   .dst = &rows, .bytes = sizeof(rows));
    }
    return rows;
}

int cli_menus_level_pointed(const CliMenusCfg *args)
{
    int pointed = -1;
    if (args->level < CLI_MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(CliMenusOpen, level) + ((unsigned long long)args->level * sizeof(CliMenuOpen)) +
                             offsetof(CliMenuOpen, pointed),
                   .dst = &pointed, .bytes = sizeof(pointed));
    }
    return pointed;
}

int cli_menus_level_opened(const CliMenusCfg *args)
{
    int opened = -1;
    if (args->level < CLI_MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(CliMenusOpen, level) + ((unsigned long long)args->level * sizeof(CliMenuOpen)) +
                             offsetof(CliMenuOpen, opened),
                   .dst = &opened, .bytes = sizeof(opened));
    }
    return opened;
}

unsigned int cli_menus_level_serial(const CliMenusCfg *args)
{
    unsigned int serial = 0u;
    if (args->level < CLI_MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(CliMenusOpen, level) + ((unsigned long long)args->level * sizeof(CliMenuOpen)) +
                             offsetof(CliMenuOpen, serial),
                   .dst = &serial, .bytes = sizeof(serial));
    }
    return serial;
}

static void cli_menus_answers_run(const CliMenusOpenCfg *args)
{
    s_menus_open.disabled = args->disabled;
    s_menus_open.checked = args->checked;
    s_menus_open.fill = args->fill;
}

// One cli_menus_answers as a job: what the caller asks
typedef struct
{
    const CliMenusOpenCfg *args;
} CliMenusAnswersJob;

static void cli_menus_answers_job(void *context)
{
    CliMenusAnswersJob *const job = context;
    cli_menus_answers_run(job->args);
    commands_menus_put();
}

void cli_menus_answers(const CliMenusOpenCfg *args)
{
    CliMenusAnswersJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_answers_job, &job);
}

static int cli_menus_disabled_run(const CliMenusCfg *args)
{
    return (s_menus_open.disabled != NULL) && s_menus_open.disabled(args->rows);
}

// One cli_menus_disabled as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusDisabledJob;

static void cli_menus_disabled_job(void *context)
{
    CliMenusDisabledJob *const job = context;
    job->out = cli_menus_disabled_run(job->args);
}

int cli_menus_disabled(const CliMenusCfg *args)
{
    CliMenusDisabledJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_disabled_job, &job);
    return job.out;
}

static int cli_menus_checked_run(const CliMenusCfg *args)
{
    return (s_menus_open.checked != NULL) && s_menus_open.checked(args->rows);
}

// One cli_menus_checked as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusCheckedJob;

static void cli_menus_checked_job(void *context)
{
    CliMenusCheckedJob *const job = context;
    job->out = cli_menus_checked_run(job->args);
}

int cli_menus_checked(const CliMenusCfg *args)
{
    CliMenusCheckedJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_checked_job, &job);
    return job.out;
}

static unsigned int cli_menu_titles_run(void)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < s_menus; at += 1u)
    {
        count += cli_menu_displayed(&(CliMenusCfg){.menu = at}) ? 1u : 0u;
    }
    return count;
}

// One cli_menu_titles as a job: what the job gives back
typedef struct
{
    unsigned int out;
} CliMenuTitlesJob;

static void cli_menu_titles_job(void *context)
{
    CliMenuTitlesJob *const job = context;
    job->out = cli_menu_titles_run();
}

unsigned int cli_menu_titles(void)
{
    CliMenuTitlesJob job = {0};
    cli_job_ring_run(&s_menus_jobs, cli_menu_titles_job, &job);
    return job.out;
}

static unsigned int cli_menu_title_menu_run(const CliMenusCfg *args)
{
    unsigned int seen = 0u;
    for (unsigned int menu = 0u; menu < s_menus; menu += 1u)
    {
        if (cli_menu_displayed(&(CliMenusCfg){.menu = menu}))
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

// One cli_menu_title_menu as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    unsigned int out;
} CliMenuTitleMenuJob;

static void cli_menu_title_menu_job(void *context)
{
    CliMenuTitleMenuJob *const job = context;
    job->out = cli_menu_title_menu_run(job->args);
}

unsigned int cli_menu_title_menu(const CliMenusCfg *args)
{
    CliMenuTitleMenuJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menu_title_menu_job, &job);
    return job.out;
}

static const char *cli_menu_title_text_run(const CliMenusCfg *args)
{
    if (args->menu >= s_menus)
    {
        return "";
    }
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    return EMBED_CALL(cli_member_string, CommandsCtx, .object = menu_token, .name = "title");
}

// One cli_menu_title_text as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    const char *out;
} CliMenuTitleTextJob;

static void cli_menu_title_text_job(void *context)
{
    CliMenuTitleTextJob *const job = context;
    job->out = cli_menu_title_text_run(job->args);
}

const char *cli_menu_title_text(const CliMenusCfg *args)
{
    CliMenuTitleTextJob job = {args, NULL};
    cli_job_ring_run(&s_menus_jobs, cli_menu_title_text_job, &job);
    return job.out;
}

// the row `at` of the list `list` as a menu shows it. That is a line, or an item that is neither hidden nor filled in
// when the menu opens. The code reads it into `item`, where `item` is not NULL. Returns 1, or 0 past them
static int commands_list_row(const CommandsCtx *args)
{
    unsigned int seen = 0u;
    unsigned int token = args->list + 1u;
    for (unsigned int each = 0u; (args->list != 0u) && (each < s_tokens[args->list].count); each += 1u)
    {
        CliItem read;
        if (s_tokens[token].type == CFG_JSON_OBJECT)
        {
            EMBED_CALL(cli_item_read, CommandsCtx, .at = token, .item = &read);
        }
        else
        {
            read = (CliItem){.label = "", .command = "", .keys = "", .args = "", .needs = "", .checks = "", .line = 1};
        }
        const int shows = (s_tokens[token].type == CFG_JSON_STRING) ||
                          ((s_tokens[token].type == CFG_JSON_OBJECT) && !read.hidden && !read.fill);
        if (shows && (seen == args->at))
        {
            if (args->item != NULL)
            {
                *args->item = read;
            }
            return 1;
        }
        seen += shows ? 1u : 0u;
        token = s_tokens[token].next;
    }
    return 0;
}

// the name of the `fill` row of the list `list`, the first where it has more than one: the name, or "" where it has
// none
static const char *commands_list_fill(const CommandsCtx *args)
{
    unsigned int token = args->list + 1u;
    for (unsigned int each = 0u; (args->list != 0u) && (each < s_tokens[args->list].count); each += 1u)
    {
        const char *const name = (s_tokens[token].type == CFG_JSON_OBJECT)
                                     ? EMBED_CALL(cli_member_string, CommandsCtx, .object = token, .name = "fill")
                                     : "";
        if (name[0] != '\0')
        {
            return name;
        }
        token = s_tokens[token].next;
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

static int cli_menus_row_run(const CliMenusCfg *args)
{
    const CliMenuOpen *const menu = &s_menus_open.level[args->level];
    if ((args->level >= s_menus_open.levels) || (args->at >= menu->rows))
    {
        return 0;
    }
    if (menu->own_rows)
    {
        return cli_menus_own_read(&(CliMenusCfg){.at = args->at, .item = args->item});
    }
    // the rows the window filled in come after the list's rows
    if ((menu->filled != 0u) && (args->at >= menu->rows - menu->filled))
    {
        return cli_menus_own_read(&(CliMenusCfg){.at = args->at - (menu->rows - menu->filled), .item = args->item});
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
    const unsigned int title_menu = cli_menu_title_menu(&(CliMenusCfg){.at = s_menus_open.displayed + args->at});
    *args->item = (CliItem){.label = cli_menu_title_text(&(CliMenusCfg){.menu = title_menu}),
                            .command = "",
                            .keys = "",
                            .args = "",
                            .needs = "",
                            .checks = "",
                            .list = cli_menu_list(&(CliMenusCfg){.menu = title_menu})};
    return 1;
}

// One cli_menus_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusRowJob;

static void cli_menus_row_job(void *context)
{
    CliMenusRowJob *const job = context;
    job->out = cli_menus_row_run(job->args);
}

int cli_menus_row(const CliMenusCfg *args)
{
    CliMenusRowJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_row_job, &job);
    return job.out;
}

static int cli_menus_selectable_run(const CliMenusCfg *args)
{
    CliItem item;
    if (!cli_menus_row(&(CliMenusCfg){.level = args->level, .at = args->at, .item = &item}) || item.line)
    {
        return 0;
    }
    const int disabled = (item.list == 0u) && ((item.command[0] == '\0') ||
                                               ((s_menus_open.disabled != NULL) && s_menus_open.disabled(&item)));
    return !disabled;
}

// One cli_menus_selectable as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusSelectableJob;

static void cli_menus_selectable_job(void *context)
{
    CliMenusSelectableJob *const job = context;
    job->out = cli_menus_selectable_run(job->args);
}

int cli_menus_selectable(const CliMenusCfg *args)
{
    CliMenusSelectableJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_selectable_job, &job);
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
        if (cli_menus_selectable(&(CliMenusCfg){.level = args->level, .at = (unsigned int)at}))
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
    s_menus_open.level[args->level] = (CliMenuOpen){args->list, args->own, 0, args->rows, -1, -1, s_menus_open.serials};
}

static void cli_menus_close_run(const CliMenusCfg *args)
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

// One cli_menus_close as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliMenusCloseJob;

static void cli_menus_close_job(void *context)
{
    CliMenusCloseJob *const job = context;
    cli_menus_close_run(job->args);
    commands_menus_put();
}

void cli_menus_close(const CliMenusCfg *args)
{
    CliMenusCloseJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_close_job, &job);
}

static void cli_menus_bar_run(const CliMenusCfg *args)
{
    s_menus_open.displayed = args->displayed;
    s_menus_open.folded = args->folded;
}

// One cli_menus_bar as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliMenusBarJob;

static void cli_menus_bar_job(void *context)
{
    CliMenusBarJob *const job = context;
    cli_menus_bar_run(job->args);
    commands_menus_put();
}

void cli_menus_bar(const CliMenusCfg *args)
{
    CliMenusBarJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_bar_job, &job);
}

static void cli_menus_title_open_run(const CliMenusCfg *args)
{
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    const unsigned int titles = cli_menu_titles();
    if (s_menus_open.folded && (args->at >= s_menus_open.displayed))
    {
        EMBED_CALL(commands_level_open, CommandsCtx, .level = 0u, .list = 0u, .own = NULL,
                   .rows = (titles > s_menus_open.displayed) ? (titles - s_menus_open.displayed) : 0u);
    }
    else
    {
        const unsigned int list =
            (args->at < titles)
                ? cli_menu_list(&(CliMenusCfg){.menu = cli_menu_title_menu(&(CliMenusCfg){.at = args->at})})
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

// One cli_menus_title_open as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliMenusTitleOpenJob;

static void cli_menus_title_open_job(void *context)
{
    CliMenusTitleOpenJob *const job = context;
    cli_menus_title_open_run(job->args);
    commands_menus_put();
}

void cli_menus_title_open(const CliMenusCfg *args)
{
    CliMenusTitleOpenJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_title_open_job, &job);
}

static void cli_menus_row_open_run(const CliMenusCfg *args)
{
    CliItem item;
    if (!cli_menus_row(&(CliMenusCfg){.level = args->level, .at = args->at, .item = &item}) || (item.list == 0u) ||
        (args->level >= (CLI_MENU_LEVELS - 1u)))
    {
        return;
    }
    cli_menus_close(&(CliMenusCfg){.level = args->level + 1u});
    EMBED_CALL(commands_level_open, CommandsCtx, .level = args->level + 1u, .list = item.list, .own = NULL,
               .rows = EMBED_CALL(commands_list_rows, CommandsCtx, .list = item.list));
    // A list with a `fill` row gets the window's rows for its name after its own rows. A point menu of the part's own
    // rows closes the menus first. The filled rows and a point menu then never share the rows' cell
    const char *const fill = EMBED_CALL(commands_list_fill, CommandsCtx, .list = item.list);
    if ((fill[0] != '\0') && (s_menus_open.fill != NULL))
    {
        cli_menus_own_begin();
        s_menus_open.fill(fill);
        CliMenuOpen *const opened = &s_menus_open.level[args->level + 1u];
        opened->filled = cli_menus_own_count();
        opened->rows += opened->filled;
    }
    s_menus_open.levels = args->level + 2u;
    // the row is among the rows, which an int counts
    s_menus_open.level[args->level].opened = (int)args->at;
    s_menus_open.level[args->level + 1u].pointed =
        args->marked ? EMBED_CALL(commands_row_step, CommandsCtx, .level = args->level + 1u, .from = -1, .by = 1) : -1;
}

// One cli_menus_row_open as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliMenusRowOpenJob;

static void cli_menus_row_open_job(void *context)
{
    CliMenusRowOpenJob *const job = context;
    cli_menus_row_open_run(job->args);
    commands_menus_put();
}

void cli_menus_row_open(const CliMenusCfg *args)
{
    CliMenusRowOpenJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_row_open_job, &job);
}

static void cli_menus_own_open_run(const CliMenusCfg *args)
{
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    EMBED_CALL(commands_level_open, CommandsCtx, .level = 0u, .list = 0u, .own = args->rows, .rows = args->count);
    s_menus_open.level[0].own_rows = args->rows == NULL;
    s_menus_open.levels = 1u;
    s_menus_open.place = args->place;
    s_menus_open.x = args->x;
    s_menus_open.y = args->y;
    s_menus_open.level[0].pointed = EMBED_CALL(commands_row_step, CommandsCtx, .level = 0u, .from = -1, .by = 1);
}

// One cli_menus_own_open as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliMenusOwnOpenJob;

static void cli_menus_own_open_job(void *context)
{
    CliMenusOwnOpenJob *const job = context;
    cli_menus_own_open_run(job->args);
    commands_menus_put();
}

void cli_menus_own_open(const CliMenusCfg *args)
{
    CliMenusOwnOpenJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_own_open_job, &job);
}

// A row of a part's own, as built: the item, and where its label and its args stand in the own rows' text. The code
// copies each there, since the part's texts may move or go while the menu is open. That is CLI_TEXT_NONE where the item
// has none
typedef struct
{
    CliItem item;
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

// `text` copied to the end of the own rows' text: where the copy starts, or CLI_TEXT_NONE where `text` is NULL or
// the cells refuse the copy
static unsigned long long commands_own_text(const CommandsCtx *args)
{
    return (args->text != NULL)
               ? EMBED_CALL(commands_text_put, CommandsCtx, .held = &s_own.text, .text = args->text,
                            .length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = args->cap}))
               : CLI_TEXT_NONE;
}

static void cli_menus_own_begin_run(void)
{
    s_own.count = 0u;
    s_own.row.used = 0ULL;
    s_own.text.used = 0ULL;
}

// cli_menus_own_begin as a job, with no context
static void cli_menus_own_begin_job(void *context)
{
    (void)context;
    cli_menus_own_begin_run();
}

void cli_menus_own_begin(void)
{
    cli_job_ring_run(&s_menus_jobs, cli_menus_own_begin_job, NULL);
}

static void cli_menus_own_row_run(const CliMenusCfg *args)
{
    const unsigned long long at =
        EMBED_CALL(commands_cell_claim, CommandsCtx, .held = &s_own.row, .bytes = sizeof(CommandsOwnRow));
    if (at == CLI_TEXT_NONE)
    {
        return;
    }
    const CommandsOwnRow row = {
        *args->item, EMBED_CALL(commands_own_text, CommandsCtx, .text = args->item->label, .cap = CLI_LABEL_MAX_LEN),
        EMBED_CALL(commands_own_text, CommandsCtx, .text = args->item->args, .cap = CLI_PATH_MAX_LEN)};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_own.row.cell, .offset = (embed_word)at, .src = &row, .bytes = sizeof(row)});
    s_own.count += 1u;
}

// One cli_menus_own_row as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliMenusOwnRowJob;

static void cli_menus_own_row_job(void *context)
{
    CliMenusOwnRowJob *const job = context;
    cli_menus_own_row_run(job->args);
}

void cli_menus_own_row(const CliMenusCfg *args)
{
    CliMenusOwnRowJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_own_row_job, &job);
}

static void cli_menus_own_line_run(void)
{
    cli_menus_own_row(&(CliMenusCfg){
        .item = &(CliItem){.label = "", .command = "", .keys = "", .args = "", .needs = "", .checks = "", .line = 1}});
}

// cli_menus_own_line as a job, with no context
static void cli_menus_own_line_job(void *context)
{
    (void)context;
    cli_menus_own_line_run();
}

void cli_menus_own_line(void)
{
    cli_job_ring_run(&s_menus_jobs, cli_menus_own_line_job, NULL);
}

static int cli_menus_own_named_run(const CliMenusCfg *args)
{
    CliItem item;
    if (!cli_menus_named(&(CliMenusCfg){.name = args->command, .item = &item}))
    {
        return 0;
    }
    item.args = args->item_args;
    cli_menus_own_row(&(CliMenusCfg){.item = &item});
    return 1;
}

// One cli_menus_own_named as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusOwnNamedJob;

static void cli_menus_own_named_job(void *context)
{
    CliMenusOwnNamedJob *const job = context;
    job->out = cli_menus_own_named_run(job->args);
}

int cli_menus_own_named(const CliMenusCfg *args)
{
    CliMenusOwnNamedJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_own_named_job, &job);
    return job.out;
}

static int cli_menus_popup_run(const CliMenusCfg *args)
{
    for (unsigned int menu = 0u; menu < s_menus; menu += 1u)
    {
        if (cli_menu_displayed(&(CliMenusCfg){.menu = menu}) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = cli_menu_title_text(&(CliMenusCfg){.menu = menu}),
                                          .other = args->title,
                                          .cap = CLI_LABEL_MAX_LEN}))
        {
            continue;
        }
        const unsigned int list = cli_menu_list(&(CliMenusCfg){.menu = menu});
        const unsigned int rows = EMBED_CALL(commands_list_rows, CommandsCtx, .list = list);
        for (unsigned int at = 0u; at < rows; at += 1u)
        {
            CliItem item;
            (void)EMBED_CALL(commands_list_row, CommandsCtx, .list = list, .at = at, .item = &item);
            // a row runs with the part's word in place of the pattern the list gives
            item.args = item.line ? "" : args->item_args;
            cli_menus_own_row(&(CliMenusCfg){.item = &item});
        }
        return 1;
    }
    return 0;
}

// One cli_menus_popup as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusPopupJob;

static void cli_menus_popup_job(void *context)
{
    CliMenusPopupJob *const job = context;
    job->out = cli_menus_popup_run(job->args);
}

int cli_menus_popup(const CliMenusCfg *args)
{
    CliMenusPopupJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_popup_job, &job);
    return job.out;
}

static void cli_menus_own_relabel_run(const CliMenusCfg *args)
{
    if (args->at >= s_own.count)
    {
        return;
    }
    CommandsOwnRow row;
    memor.set(&(MemoriaCfg){.dst = &row, .val = 0, .bytes = sizeof(row)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_own.row.cell, .offset = (embed_word)args->at * sizeof(row), .dst = &row, .bytes = sizeof(row)});
    row.label_at = EMBED_CALL(commands_own_text, CommandsCtx, .text = args->label, .cap = CLI_LABEL_MAX_LEN);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_own.row.cell, .offset = (embed_word)args->at * sizeof(row), .src = &row, .bytes = sizeof(row)});
}

// One cli_menus_own_relabel as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliMenusOwnRelabelJob;

static void cli_menus_own_relabel_job(void *context)
{
    CliMenusOwnRelabelJob *const job = context;
    cli_menus_own_relabel_run(job->args);
}

void cli_menus_own_relabel(const CliMenusCfg *args)
{
    CliMenusOwnRelabelJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_own_relabel_job, &job);
}

static unsigned int cli_menus_own_count_run(void)
{
    return s_own.count;
}

// One cli_menus_own_count as a job: what the job gives back
typedef struct
{
    unsigned int out;
} CliMenusOwnCountJob;

static void cli_menus_own_count_job(void *context)
{
    CliMenusOwnCountJob *const job = context;
    job->out = cli_menus_own_count_run();
}

unsigned int cli_menus_own_count(void)
{
    CliMenusOwnCountJob job = {0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_own_count_job, &job);
    return job.out;
}

static int cli_menus_own_read_run(const CliMenusCfg *args)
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
    if (row.label_at != CLI_TEXT_NONE)
    {
        const unsigned long long label_measured = g_platform_guard->movable_buf_measure(
            &(CarcerMovableCfg){.cell = s_own.text.cell,
                                .offset = (embed_word)row.label_at,
                                .bytes = (embed_word)(s_own.text.used - row.label_at)});
        const unsigned long long label_length =
            (label_measured < sizeof(s_row_label)) ? label_measured : (sizeof(s_row_label) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_own.text.cell,
                                                                     .offset = (embed_word)row.label_at,
                                                                     .dst = s_row_label,
                                                                     .bytes = (embed_word)label_length});
        s_row_label[label_length] = '\0';
        args->item->label = s_row_label;
    }
    if (row.args_at != CLI_TEXT_NONE)
    {
        const unsigned long long args_measured = g_platform_guard->movable_buf_measure(
            &(CarcerMovableCfg){.cell = s_own.text.cell,
                                .offset = (embed_word)row.args_at,
                                .bytes = (embed_word)(s_own.text.used - row.args_at)});
        const unsigned long long args_length =
            (args_measured < sizeof(s_row_args)) ? args_measured : (sizeof(s_row_args) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_own.text.cell,
                                                                     .offset = (embed_word)row.args_at,
                                                                     .dst = s_row_args,
                                                                     .bytes = (embed_word)args_length});
        s_row_args[args_length] = '\0';
        args->item->args = s_row_args;
    }
    return 1;
}

// One cli_menus_own_read as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusOwnReadJob;

static void cli_menus_own_read_job(void *context)
{
    CliMenusOwnReadJob *const job = context;
    job->out = cli_menus_own_read_run(job->args);
}

int cli_menus_own_read(const CliMenusCfg *args)
{
    CliMenusOwnReadJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_own_read_job, &job);
    return job.out;
}

static const char *cli_menus_own_word_run(const CliMenusCfg *args)
{
    // the catalog's items carry the pattern of their args->item_args in the catalog's strings. A part's row carries the
    // word that it runs with, which stands in the part's own texts
    const char *const strings = (s_string != NULL) ? (const char *)(const void *)(s_string + s_count) : NULL;
    const int catalog = (strings != NULL) && ((embed_word)args->item_args >= (embed_word)strings) &&
                        ((embed_word)args->item_args < (embed_word)(strings + s_size + s_count));
    return ((args->item_args == NULL) || (args->item_args[0] == '\0') || catalog) ? NULL : args->item_args;
}

// One cli_menus_own_word as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    const char *out;
} CliMenusOwnWordJob;

static void cli_menus_own_word_job(void *context)
{
    CliMenusOwnWordJob *const job = context;
    job->out = cli_menus_own_word_run(job->args);
}

const char *cli_menus_own_word(const CliMenusCfg *args)
{
    CliMenusOwnWordJob job = {args, NULL};
    cli_job_ring_run(&s_menus_jobs, cli_menus_own_word_job, &job);
    return job.out;
}

static void cli_menus_title_press_run(const CliMenusCfg *args)
{
    // a title's place on the bar is far inside what an int represents
    if (s_menus_open.open == (int)args->at)
    {
        cli_menus_close(&(CliMenusCfg){.level = 0u});
    }
    else
    {
        cli_menus_title_open(&(CliMenusCfg){.at = args->at, .marked = 1});
    }
}

// One cli_menus_title_press as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliMenusTitlePressJob;

static void cli_menus_title_press_job(void *context)
{
    CliMenusTitlePressJob *const job = context;
    cli_menus_title_press_run(job->args);
}

void cli_menus_title_press(const CliMenusCfg *args)
{
    CliMenusTitlePressJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_title_press_job, &job);
}

// the row `at` of the menu at `level` chosen into `chosen`, every menu closed: 1 where it has a command
static int commands_choose(const CommandsCtx *args)
{
    const int read = cli_menus_row(&(CliMenusCfg){.level = args->level, .at = args->at, .item = args->chosen});
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    return read && (args->chosen->command[0] != '\0');
}

static int cli_menus_row_press_run(const CliMenusCfg *args)
{
    CliItem item;
    if (!cli_menus_selectable(&(CliMenusCfg){.level = args->level, .at = args->at}) ||
        !cli_menus_row(&(CliMenusCfg){.level = args->level, .at = args->at, .item = &item}))
    {
        return 0;
    }
    if (item.list != 0u)
    {
        // a row's place is far inside what an int represents
        s_menus_open.level[args->level].pointed = (int)args->at;
        cli_menus_row_open(&(CliMenusCfg){.level = args->level, .at = args->at, .marked = 1});
        return 0;
    }
    return EMBED_CALL(commands_choose, CommandsCtx, .level = args->level, .at = args->at, .chosen = args->chosen);
}

// One cli_menus_row_press as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusRowPressJob;

static void cli_menus_row_press_job(void *context)
{
    CliMenusRowPressJob *const job = context;
    job->out = cli_menus_row_press_run(job->args);
    commands_menus_put();
}

int cli_menus_row_press(const CliMenusCfg *args)
{
    CliMenusRowPressJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_row_press_job, &job);
    return job.out;
}

static void cli_menus_title_move_run(const CliMenusCfg *args)
{
    // a title's place on the bar is far inside what an int represents
    if ((s_menus_open.open >= 0) && ((int)args->at != s_menus_open.open))
    {
        cli_menus_title_open(&(CliMenusCfg){.at = args->at, .marked = 0});
    }
}

// One cli_menus_title_move as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliMenusTitleMoveJob;

static void cli_menus_title_move_job(void *context)
{
    CliMenusTitleMoveJob *const job = context;
    cli_menus_title_move_run(job->args);
}

void cli_menus_title_move(const CliMenusCfg *args)
{
    CliMenusTitleMoveJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_title_move_job, &job);
}

static void cli_menus_row_move_run(const CliMenusCfg *args)
{
    CliItem item;
    if ((args->level >= s_menus_open.levels) ||
        !cli_menus_selectable(&(CliMenusCfg){.level = args->level, .at = args->at}) ||
        !cli_menus_row(&(CliMenusCfg){.level = args->level, .at = args->at, .item = &item}))
    {
        return;
    }
    CliMenuOpen *const menu = &s_menus_open.level[args->level];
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
    s_menus_open.rest_due_ms = (opens || closes) ? (cli_clock_milliseconds() + CLI_MENU_REST_MS) : 0ULL;
}

// One cli_menus_row_move as a job: what the caller asks
typedef struct
{
    const CliMenusCfg *args;
} CliMenusRowMoveJob;

static void cli_menus_row_move_job(void *context)
{
    CliMenusRowMoveJob *const job = context;
    cli_menus_row_move_run(job->args);
    commands_menus_put();
}

void cli_menus_row_move(const CliMenusCfg *args)
{
    CliMenusRowMoveJob job = {args};
    cli_job_ring_run(&s_menus_jobs, cli_menus_row_move_job, &job);
}

static int cli_menus_rest_run(void)
{
    if ((s_menus_open.rest_due_ms == 0ULL) || (cli_clock_milliseconds() < s_menus_open.rest_due_ms))
    {
        return 0;
    }
    s_menus_open.rest_due_ms = 0ULL;
    if (s_menus_open.rest_index >= 0)
    {
        // the index saved is a row's
        cli_menus_row_open(
            &(CliMenusCfg){.level = s_menus_open.rest_level, .at = (unsigned int)s_menus_open.rest_index, .marked = 0});
    }
    else
    {
        cli_menus_close(&(CliMenusCfg){.level = s_menus_open.rest_level + 1u});
    }
    return 1;
}

// One cli_menus_rest as a job: what the job gives back
typedef struct
{
    int out;
} CliMenusRestJob;

static void cli_menus_rest_job(void *context)
{
    CliMenusRestJob *const job = context;
    job->out = cli_menus_rest_run();
    commands_menus_put();
}

int cli_menus_rest(void)
{
    CliMenusRestJob job = {0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_rest_job, &job);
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
    const unsigned int titles = cli_menu_titles();
    for (unsigned int at = 0u; (at < titles) && (at < s_menus_open.displayed); at += 1u)
    {
        const char *const text =
            cli_menu_title_text(&(CliMenusCfg){.menu = cli_menu_title_menu(&(CliMenusCfg){.at = at})});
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
    CliMenuOpen *const menu = &s_menus_open.level[args->level];
    const unsigned int slots = s_menus_open.displayed + (s_menus_open.folded ? 1u : 0u);
    CliItem row;
    const int pointed =
        (menu->pointed >= 0) &&
        cli_menus_row(&(CliMenusCfg){.level = args->level, .at = (unsigned int)menu->pointed, .item = &row});
    if (EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Right"))
    {
        if (pointed && (row.list != 0u))
        {
            cli_menus_row_open(&(CliMenusCfg){.level = args->level, .at = (unsigned int)menu->pointed, .marked = 1});
        }
        else if ((args->level == 0u) && (slots != 0u) && (s_menus_open.open >= 0))
        {
            // the title open is among the titles
            cli_menus_title_open(&(CliMenusCfg){.at = ((unsigned int)s_menus_open.open + 1u) % slots, .marked = 1});
        }
        return 1;
    }
    if (EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Left"))
    {
        if (args->level > 0u)
        {
            cli_menus_close(&(CliMenusCfg){.level = args->level});
        }
        else if ((slots != 0u) && (s_menus_open.open >= 0))
        {
            // the title open is among the titles
            cli_menus_title_open(
                &(CliMenusCfg){.at = ((unsigned int)s_menus_open.open + slots - 1u) % slots, .marked = 1});
        }
        return 1;
    }
    if (EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Enter") ||
        EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Space"))
    {
        if (pointed && (row.list != 0u))
        {
            cli_menus_row_open(&(CliMenusCfg){.level = args->level, .at = (unsigned int)menu->pointed, .marked = 1});
        }
        else if (pointed &&
                 cli_menus_selectable(&(CliMenusCfg){.level = args->level, .at = (unsigned int)menu->pointed}))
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
            CliItem item;
            if (cli_menus_selectable(&(CliMenusCfg){.level = args->level, .at = (unsigned int)at}) &&
                cli_menus_row(&(CliMenusCfg){.level = args->level, .at = (unsigned int)at, .item = &item}) &&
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

static int cli_menus_key_run(const CliMenusCfg *args)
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
            cli_menus_title_open(&(CliMenusCfg){.at = (unsigned int)title, .marked = 1});
            return 1;
        }
        return 0;
    }
    if ((s_menus_open.levels == 0u) || alt || modded)
    {
        return 0;
    }
    const unsigned int level = s_menus_open.levels - 1u;
    CliMenuOpen *const menu = &s_menus_open.level[level];
    if (EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Escape") ||
        EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Tab"))
    {
        cli_menus_close(
            &(CliMenusCfg){.level = EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Tab") ? 0u : level});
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

// One cli_menus_key as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusKeyJob;

static void cli_menus_key_job(void *context)
{
    CliMenusKeyJob *const job = context;
    job->out = cli_menus_key_run(job->args);
    commands_menus_put();
}

int cli_menus_key(const CliMenusCfg *args)
{
    CliMenusKeyJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_key_job, &job);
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

static int cli_menus_keys_name_run(const CliMenusCfg *args)
{
    unsigned int keys_mods = 0u;
    unsigned long long keys_rest = 0ULL;
    const char *const keys_key =
        EMBED_CALL(commands_mods_read, CommandsCtx, .name = args->keys,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->keys, .cap = CLI_LABEL_MAX_LEN}),
                   .mods = &keys_mods, .rest = &keys_rest);
    unsigned int mods = 0u;
    unsigned long long rest = 0ULL;
    const char *const key = EMBED_CALL(commands_mods_read, CommandsCtx, .name = args->name,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = 64ULL}),
                                       .mods = &mods, .rest = &rest);
    return (keys_rest != 0ULL) && (keys_rest == rest) && (keys_mods == mods) &&
           (memor.cmp(&(MemoriaCfg){.src = keys_key, .other = key, .bytes = rest}) == 0);
}

// One cli_menus_keys_name as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusKeysNameJob;

static void cli_menus_keys_name_job(void *context)
{
    CliMenusKeysNameJob *const job = context;
    job->out = cli_menus_keys_name_run(job->args);
}

int cli_menus_keys_name(const CliMenusCfg *args)
{
    CliMenusKeysNameJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_keys_name_job, &job);
    return job.out;
}

// the item among the entries of the array at token `list`, those of its groups among them, read into `item`. That item
// has the keys `name`, and the reader can choose it. Where `by_command` is 1, the item's command is `name`. Returns 1,
// or 0 where none is
static int commands_flat_keyed(const CommandsCtx *args)
{
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < s_tokens[args->list].count; each += 1u)
    {
        if (s_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(s_text, s_tokens, at, "command");
            const unsigned int nested = cfg_json_member(s_text, s_tokens, at, "items");
            if (command != 0u)
            {
                EMBED_CALL(cli_item_read, CommandsCtx, .at = at, .item = args->item);
                const int matched =
                    args->by_command
                        ? cellul.eq(&(CatenaFinitaCfg){.src = args->item->command, .other = args->name, .cap = 64ULL})
                        : ((args->item->keys[0] != '\0') &&
                           cli_menus_keys_name(&(CliMenusCfg){.keys = args->item->keys, .name = args->name}) &&
                           ((s_menus_open.disabled == NULL) || !s_menus_open.disabled(args->item)));
                if (matched)
                {
                    return 1;
                }
            }
            else if ((nested != 0u) && (s_tokens[nested].type == CFG_JSON_ARRAY) &&
                     EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = nested, .name = args->name,
                                .by_command = args->by_command, .item = args->item))
            {
                return 1;
            }
        }
        at = s_tokens[at].next;
    }
    return 0;
}

static int cli_menus_keyed_run(const CliMenusCfg *args)
{
    for (unsigned int menu = 0u; menu < s_menus; menu += 1u)
    {
        const unsigned int list = cli_menu_list(&(CliMenusCfg){.menu = menu});
        if ((list != 0u) && EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = list, .name = args->name,
                                       .by_command = 0, .item = args->item))
        {
            return 1;
        }
    }
    return 0;
}

// One cli_menus_keyed as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusKeyedJob;

static void cli_menus_keyed_job(void *context)
{
    CliMenusKeyedJob *const job = context;
    job->out = cli_menus_keyed_run(job->args);
}

int cli_menus_keyed(const CliMenusCfg *args)
{
    CliMenusKeyedJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_keyed_job, &job);
    return job.out;
}

static int cli_menus_named_run(const CliMenusCfg *args)
{
    for (unsigned int menu = 0u; menu < s_menus; menu += 1u)
    {
        const unsigned int list = cli_menu_list(&(CliMenusCfg){.menu = menu});
        if ((list != 0u) && EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = list, .name = args->name,
                                       .by_command = 1, .item = args->item))
        {
            return 1;
        }
    }
    return 0;
}

// One cli_menus_named as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliMenusCfg *args;
    int out;
} CliMenusNamedJob;

static void cli_menus_named_job(void *context)
{
    CliMenusNamedJob *const job = context;
    job->out = cli_menus_named_run(job->args);
}

int cli_menus_named(const CliMenusCfg *args)
{
    CliMenusNamedJob job = {args, 0};
    cli_job_ring_run(&s_menus_jobs, cli_menus_named_job, &job);
    return job.out;
}
