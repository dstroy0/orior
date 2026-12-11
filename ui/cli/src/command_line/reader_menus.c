// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// reader_menus.c: the reader's menus and toolbar, read from menus.json and set out at fixed bounds. The items of one
// list lie next to each other in the table. The list of an item lies after the list that holds it. The order of the
// bar's titles goes into a table of its own as the code reads the file. A job of the catalog sets the tables out, and
// only such a job reads them
#include "reader_menus.h"
#include "../deploy/devcontainer.h"
#include "../messages/messages.h"
#include "commands_internal.h"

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
// - the bar's titles in order, each a menu of the catalog or one with CLI_MENUS_READER, and how many.
// - the texts of the labels, titles and icons, the bytes that they use, and whether the file passed a bound.
static struct
{
    unsigned long long size;
    unsigned long long hash;
    int read;
    CliItem item[CLI_READER_ITEMS];
    const char *icon[CLI_READER_ITEMS];
    unsigned int items;
    ReaderList list[CLI_READER_LISTS];
    unsigned int lists;
    const char *title[CLI_READER_MENUS];
    unsigned int menu_list[CLI_READER_MENUS];
    unsigned int menus;
    const char *hide[CLI_READER_HIDE];
    unsigned int hides;
    unsigned int toolbar;
    unsigned int order[CLI_MENUS_MAX + CLI_READER_MENUS];
    unsigned int ordered;
    char text[CLI_READER_TEXT];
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
    if ((args->length + 1ULL) > (unsigned long long)(CLI_READER_TEXT - s_reader.text_used))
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
    char value[CLI_LABEL_MAX_LEN];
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
static const CliItem s_line = {.label = "",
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
static CliItem reader_named(const char *command, const char *label)
{
    CliItem item;
    if (cli_menus_named(&(CliMenusCfg){.name = command, .item = &item}))
    {
        item.label = (label != NULL) ? label : item.label;
        return item;
    }
    char said[CLI_LABEL_MAX_LEN];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "reader-menus.no-such-command",
                                     .out = &line,
                                     .names = (const char *const[]){"name"},
                                     .values = (const char *const[]){(label != NULL) ? label : command},
                                     .count = 1u});
    const unsigned long long length = mmgr_line_finish(&line);
    CliItem refused = s_line;
    refused.line = 0;
    refused.label = EMBED_CALL(reader_text, ReaderCtx, .src = said, .length = length);
    refused.needs = "never";
    return refused;
}

static unsigned int reader_list(const char *json, const CfgJsonToken *tokens, unsigned int array);

// The item of the token `token`: a line for "-", a command by its name, or an object. An object with `items` is a list
// under its label. An object with `command` is that command, under its `label` where it gives one, with its `icon`
static CliItem reader_item(const char *json, const CfgJsonToken *tokens, unsigned int token, const char **icon)
{
    const CfgJsonToken *const read = &tokens[token];
    *icon = "";
    if (read->type == CFG_JSON_STRING)
    {
        const char *const name = EMBED_CALL(reader_string, ReaderCtx, .json = json, .tokens = tokens, .token = token);
        return cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "-", .cap = 2u}) ? s_line : reader_named(name, NULL);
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
        CliItem list = s_line;
        list.line = 0;
        list.label = (label != NULL) ? label : "\xe2\x80\xa6";
        const unsigned int under = reader_list(json, tokens, items);
        list.list = (under != 0u) ? (CLI_MENUS_READER | (under - 1u)) : 0u;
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
    if (s_reader.lists >= CLI_READER_LISTS)
    {
        s_reader.cut = 1;
        return 0u;
    }
    const unsigned int number = s_reader.lists;
    s_reader.lists += 1u;
    const unsigned int room = CLI_READER_ITEMS - s_reader.items;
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
        among = cellul.eq(&(CatenaFinitaCfg){.src = names[at], .other = title, .cap = CLI_LABEL_MAX_LEN}) ||
                cellul.eq(&(CatenaFinitaCfg){.src = names[at], .other = word, .cap = CLI_LABEL_MAX_LEN});
    }
    return among;
}

// The reader's menu that takes the place of orior's menu of `title` and `word`, CLI_READER_MENUS where none does
static unsigned int reader_menu_of(const char *title, const char *word)
{
    for (unsigned int at = 0u; at < s_reader.menus; at += 1u)
    {
        if (reader_among(title, word, &s_reader.title[at], 1u))
        {
            return at;
        }
    }
    return CLI_READER_MENUS;
}

// The bar's titles in order. Each of orior's menus that the bar shows is there, or the reader's menu that takes its
// place, unless `hide` names it. The reader's other menus go before Help, else at the end
static void reader_ordered(void)
{
    int placed[CLI_READER_MENUS] = {0};
    unsigned int order[CLI_MENUS_MAX];
    unsigned int count = 0u;
    unsigned int help = CLI_MENUS_MAX;
    const unsigned int menus = cli_menus();
    for (unsigned int menu = 0u; (menu < menus) && (count < CLI_MENUS_MAX); menu += 1u)
    {
        if (!cli_menu_displayed(&(CliMenusCfg){.menu = menu}))
        {
            continue;
        }
        const char *const title = cli_menu_title_text(&(CliMenusCfg){.menu = menu});
        char word[CLI_LABEL_MAX_LEN];
        cli_menu_word(&(CliCommandsMenuWordCfg){.menu = menu, .word_out = word});
        const unsigned int own = reader_menu_of(title, word);
        if (own < CLI_READER_MENUS)
        {
            placed[own] = 1;
        }
        if (reader_among(title, word, s_reader.hide, s_reader.hides))
        {
            continue;
        }
        help = cellul.eq(&(CatenaFinitaCfg){.src = word, .other = "help", .cap = 5u}) ? count : help;
        order[count] = (own < CLI_READER_MENUS) ? (CLI_MENUS_READER | own) : menu;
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
                s_reader.order[s_reader.ordered] = CLI_MENUS_READER | own;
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
            if (s_reader.menus >= CLI_READER_MENUS)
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
    for (unsigned int each = 0u;
         (hide != 0u) && (tokens[hide].type == CFG_JSON_ARRAY) && (each < tokens[hide].count); each += 1u)
    {
        if (s_reader.hides < CLI_READER_HIDE)
        {
            s_reader.hide[s_reader.hides] =
                EMBED_CALL(reader_string, ReaderCtx, .json = json, .tokens = tokens, .token = token);
            s_reader.hides += 1u;
        }
        s_reader.cut = s_reader.cut || (s_reader.hides >= CLI_READER_HIDE);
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
    cli_menus_close(&(CliMenusCfg){.level = 0u});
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
        EMBED_CALL(cli_json_tree_text.json_tokens_count, CliJsonTreeTextCfg, .text = job->text, .size = job->size) +
        1u;
    CfgJsonToken *const tokens = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * sizeof(CfgJsonToken), g_cli_command_line_owner);
    CfgJsonParse parse;
    // the text is within CLI_READER_FILE, far below what a size_t counts
    const int parsed = (tokens != NULL) && cfg_json_parse_metadata(job->text, (size_t)job->size, tokens, count, &parse);
    if (!parsed || (tokens[0].type != CFG_JSON_OBJECT))
    {
        cli_message_put(&(CliMessageCfg){.id = "reader-menus.no-json",
                                         .out = job->err_msg,
                                         .names = (const char *const[]){"reason"},
                                         .values = (const char *const[]){parsed ? "no object" : parse.reason},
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
            mmgr_line_put(job->err_msg, cli_message("reader-menus.past-bounds"));
            job->done = 0;
        }
    }
    g_platform_guard->buf_release(tokens, g_cli_command_line_owner);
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

int cli_reader_menus_read(const CliReaderMenusCfg *args)
{
    *args->changed_out = 0;
    char path[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea where = {why, sizeof(why), 0ULL};
    const int named = cli_path_err_msg_type_internal.home_menus(&(CliPathErrMsgTypeCtx){.path_out = path,
                                                                                         .err_msg = &where});
    const int there = named && EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        there ? EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path, .size_pointer = &size,
                           .owner = g_cli_command_line_owner)
              : NULL;
    if (there && ((bytes == NULL) || (size > CLI_READER_FILE)))
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_command_line_owner);
        cli_message_put(&(CliMessageCfg){.id = "home.cannot-open",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){path},
                                         .count = 1u});
        return 0;
    }
    // the text with its comments taken out is no longer than the file's
    char *const plain_text =
        (size != 0ULL) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_command_line_owner) : NULL;
    VerbaLinea plain = mmgr_line_over(plain_text, (plain_text != NULL) ? (size + 1ULL) : 0ULL);
    if (plain_text != NULL)
    {
        // the file's bytes are its text
        EMBED_CALL(cli_devcontainer_text.plain_json, CliDevcontainerTextCfg, .text = (const char *)bytes,
                   .size = size, .plain = &plain);
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_command_line_owner);
    const unsigned long long plain_size = (plain_text != NULL) ? mmgr_line_finish(&plain) : 0ULL;
    unsigned long long hash = 0ULL;
    EMBED_CALL(reader_hash, ReaderCtx, .bytes = plain_text, .size = plain_size, .hash_out = &hash);
    ReaderReadJob job = {plain_text, plain_size, hash, args->err_msg, 0, 0};
    cli_job_ring_run(&g_commands_menus_jobs, reader_read_job, &job);
    g_platform_guard->buf_release(plain_text, g_cli_command_line_owner);
    *args->changed_out = job.changed;
    return job.done;
}

int cli_reader_menus_file(const CliReaderMenusCfg *args)
{
    return cli_path_err_msg_type_internal.home_ensure_menus(
        &(CliPathErrMsgTypeCtx){.path_out = args->path_out, .err_msg = args->err_msg});
}

// One read of the toolbar as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliReaderMenusCfg *args;
    int out;
} ReaderToolbarJob;

static void reader_toolbar_count_job(void *context)
{
    ReaderToolbarJob *const job = context;
    // the toolbar's count is the list's, which an int holds
    job->out = (s_reader.toolbar != 0u) ? (int)s_reader.list[s_reader.toolbar - 1u].count : 0;
}

unsigned int cli_reader_toolbar_count(const CliReaderMenusCfg *args)
{
    ReaderToolbarJob job = {args, 0};
    cli_job_ring_run(&g_commands_menus_jobs, reader_toolbar_count_job, &job);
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

int cli_reader_toolbar_item(const CliReaderMenusCfg *args)
{
    ReaderToolbarJob job = {args, 0};
    cli_job_ring_run(&g_commands_menus_jobs, reader_toolbar_item_job, &job);
    return job.out;
}

int cli_reader_titles(const CliReaderMenusCfg *args)
{
    // the reader's menus or `hide` change the bar; with neither, the catalog's own titles hold
    *args->count_out = s_reader.ordered;
    return (s_reader.menus != 0u) || (s_reader.hides != 0u);
}

unsigned int cli_reader_title_menu(const CliReaderMenusCfg *args)
{
    return (args->at < s_reader.ordered) ? s_reader.order[args->at] : 0u;
}

const char *cli_reader_title_text(const CliReaderMenusCfg *args)
{
    const unsigned int own = args->menu & ~CLI_MENUS_READER;
    return (own < s_reader.menus) ? s_reader.title[own] : "";
}

unsigned int cli_reader_list(const CliReaderMenusCfg *args)
{
    const unsigned int own = args->menu & ~CLI_MENUS_READER;
    return (own < s_reader.menus) ? (CLI_MENUS_READER | s_reader.menu_list[own]) : 0u;
}

unsigned int cli_reader_list_rows(const CliReaderMenusCfg *args)
{
    const unsigned int own = args->list & ~CLI_MENUS_READER;
    return (own < s_reader.lists) ? s_reader.list[own].count : 0u;
}

int cli_reader_list_row(const CliReaderMenusCfg *args)
{
    const unsigned int own = args->list & ~CLI_MENUS_READER;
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
