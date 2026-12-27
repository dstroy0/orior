// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_menus.c: a menu at the command line. That is its commands, each marked where it acts in the window. Also
// the jobs of a menu of jobs, or their subjects where it splits them. Then a job of a menu of jobs, named after its
// subject where the menu splits them. It shows as the window shows it when the reader chooses it
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the max groups one menu of jobs names
#define CLI_MENU_GROUPS 64u

// What one call of command_line_menu_jobs works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char groups[CLI_MENU_GROUPS][LABEL_MAX_LEN];
} CliMenuJobsCell;

// command_line_menu_jobs, working in `cell`
static unsigned int cli_menu_jobs_with(const CommandLineCatalogMenuCtx *args, CliMenuJobsCell *cell)
{
    const unsigned int groups = EMBED_CALL(commands_menu_groups.menu_groups, CommandsMenuGroupsCfg, .menu = args->menu,
                                           .groups = cell->groups, .capacity = CLI_MENU_GROUPS);
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < args->catalog->jobs) && (count < LINE_JOBS); at += 1u)
    {
        for (unsigned int group = 0u; group < groups; group += 1u)
        {
            if (cellul.eq(&(CatenaFinitaCfg){
                    .src = args->catalog->job[at].group, .other = cell->groups[group], .cap = POOL_BYTES}))
            {
                args->list_entries[count] = at;
                count += 1u;
                break;
            }
        }
    }
    return count;
}

unsigned int command_line_menu_jobs(const CommandLineCatalogMenuCtx *args)
{
    CliMenuJobsCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_command_line_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const unsigned int done = cli_menu_jobs_with(args, cell);
    g_platform_guard->buf_release(cell, g_command_line_owner);
    return done;
}

typedef struct
{
    const Catalog *catalog;
    const unsigned int *list_entries;
    unsigned int count;
} CommandLineMenusCtx;
// the jobs `list_entries`, `count` of them, written by their subjects, a subject the one before has not written again
EMBED_INLINE void menus_subjects(const CommandLineMenusCtx *args)
{
    const Catalog *catalog = args->catalog;
    char subject[NAME_MAX_LEN];
    char last[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(command_line_catalog_job_internal.job_subject, CommandLineCatalogJobCtx, .catalog = catalog,
                   .job = args->list_entries[at], .subject = subject);
        if ((at == 0u) || (!cellul.eq(&(CatenaFinitaCfg){.src = subject, .other = last, .cap = POOL_BYTES})))
        {
            EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = subject);
        }
        memor.cpy(&(MemoriaCfg){.dst = last, .src = subject, .bytes = EMBED_SIZEOF(last)});
    }
}

// the max depth of the tree of commands that a menu's chains go to
#define CLI_MENU_CHAIN_DEPTH 8u

typedef struct
{
    const char *words;
    const CommandLineItem *items;
    unsigned int count;
    unsigned int depth;
} CommandLineChainsCtx;
// each of `count` rows, written as `imp <words> <command> <args>`, and marked where it acts in the window. A row with
// rows under it goes as its rows in its place, with its command added to the words
static void menus_chains(const CommandLineChainsCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const CommandLineItem *const item = &args->items[at];
        char line[LABEL_MAX_LEN * 4u];
        VerbaLinea usage = {line, EMBED_SIZEOF(line), 0ULL};
        mmgr_line_put(&usage, args->words);
        mmgr_line_ch(&usage, ' ');
        mmgr_line_put(&usage, item->command);
        if ((item->list != 0u) && (args->depth < CLI_MENU_CHAIN_DEPTH))
        {
            (void)mmgr_line_finish(&usage);
            const unsigned int count = command_line_rows_count(&(MenusCfg){.list = item->list});
            CommandLineItem *const under = command_line_items_alloc(&(MenusCfg){.count = count});
            const unsigned int rows =
                (under != EMBED_NULL)
                    ? command_line_menu_rows(&(MenusCfg){.list = item->list, .items = under, .capacity = count})
                    : 0u;
            menus_chains(
                &(CommandLineChainsCtx){.words = line, .items = under, .count = rows, .depth = args->depth + 1u});
            items_release(&(MenusCfg){.items = under});
            continue;
        }
        mmgr_line_ch(&usage, ' ');
        mmgr_line_put(&usage, item->args);
        usage.at = EMBED_CALL(text_size_byte.trimmed_end, TextSizeByteCfg, .text = line, .size = usage.at);
        mmgr_line_put(&usage, (item->console || item->setting) ? "" : "  *");
        EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = line,
                   .size = mmgr_line_ok(&usage) ? usage.at : 0ULL);
    }
}

// What one call of command_line_menu_lines works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned int list_result[LINE_JOBS];
} CliMenuLinesCell;

// command_line_menu_lines, working in `cell`
static int cli_menu_lines_with(const CommandLineWordCtx *args, CliMenuLinesCell *cell)
{
    char word_text[LABEL_MAX_LEN];
    EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = args->menu, .word_out = word_text);
    const unsigned int total = menu_items_count(&(MenusCfg){.menu = args->menu});
    CommandLineItem *const rows = command_line_items_alloc(&(MenusCfg){.count = total});
    const unsigned int items = (rows != EMBED_NULL)
                                   ? EMBED_CALL(commands_menu_capacity.menu_items, CommandsMenuCapacityCfg,
                                                .menu = args->menu, .items = rows, .capacity = total)
                                   : 0u;
    char words[LABEL_MAX_LEN];
    VerbaLinea first = {words, EMBED_SIZEOF(words), 0ULL};
    mmgr_line_put(&first, "imp ");
    mmgr_line_put(&first, word_text);
    (void)mmgr_line_finish(&first);
    menus_chains(&(CommandLineChainsCtx){.words = words, .items = rows, .count = items, .depth = 0u});
    items_release(&(MenusCfg){.items = rows});
    char split[LABEL_MAX_LEN];
    char group[1][LABEL_MAX_LEN];
    if (EMBED_CALL(commands_menu_groups.menu_groups, CommandsMenuGroupsCfg, .menu = args->menu, .groups = group,
                   .capacity = 1u) == 0u)
    {
        return 0;
    }
    if (args->root == EMBED_NULL)
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                   .text = command_line_message("command-line.no-orior-project-here"));
        return NO_CODE;
    }
    const Catalog *const catalog = command_line_word_internal.catalog(args);
    const unsigned int count = EMBED_CALL(command_line_catalog_menu_internal.menu_jobs, CommandLineCatalogMenuCtx,
                                          .catalog = catalog, .menu = args->menu, .list_entries = cell->list_result);
    EMBED_CALL(commands_menu_split.menu_split, CommandsMenuSplitCfg, .menu = args->menu, .split = split);
    if (split[0] != '\0')
    {
        EMBED_CALL(menus_subjects, CommandLineMenusCtx, .catalog = catalog, .list_entries = cell->list_result,
                   .count = count);
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx,
                   .text = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                      .text_u32 = catalog->job[cell->list_result[at]].id));
    }
    return 0;
}

int command_line_menu_lines(const CommandLineWordCtx *args)
{
    CliMenuLinesCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_command_line_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_menu_lines_with(args, cell);
    g_platform_guard->buf_release(cell, g_command_line_owner);
    return done;
}

// What one call of command_line_menu_job works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned int list_result[LINE_JOBS];
} CliMenuJobCell;

// command_line_menu_job, working in `cell`
static int cli_menu_job_with(const CommandLineWordsCountMenuCtx *args, CliMenuJobCell *cell)
{
    const char *named = args->named;
    static char s_root[PATH_MAX_LEN];
    char why[4096];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = named, .root = s_root, .err_msg = &err_msg))
    {
        EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = why,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return NO_CODE;
    }
    const Catalog *const catalog = EMBED_CALL(command_line_word_internal.catalog, CommandLineWordCtx, .root = s_root);
    unsigned int jobs = EMBED_CALL(command_line_catalog_menu_internal.menu_jobs, CommandLineCatalogMenuCtx,
                                   .catalog = catalog, .menu = args->menu, .list_entries = cell->list_result);
    unsigned int next = 0u;
    char split[LABEL_MAX_LEN];
    EMBED_CALL(commands_menu_split.menu_split, CommandsMenuSplitCfg, .menu = args->menu, .split = split);
    if (split[0] != '\0')
    {
        if (args->count == 0u)
        {
            return EMBED_CALL(command_line_word_internal.menu_lines, CommandLineWordCtx, .root = s_root,
                              .menu = args->menu);
        }
        const char *const name = args->words[0];
        next = 1u;
        unsigned int listing_count = 0u;
        char subject[NAME_MAX_LEN];
        for (unsigned int at = 0u; at < jobs; at += 1u)
        {
            EMBED_CALL(command_line_catalog_job_internal.job_subject, CommandLineCatalogJobCtx, .catalog = catalog,
                       .job = cell->list_result[at], .subject = subject);
            if (cellul.eq(&(CatenaFinitaCfg){.src = subject, .other = name, .cap = POOL_BYTES}))
            {
                cell->list_result[listing_count] = cell->list_result[at];
                listing_count += 1u;
            }
        }
        jobs = listing_count;
        if (jobs == 0u)
        {
            char title[LABEL_MAX_LEN];
            char word_text[LABEL_MAX_LEN];
            EMBED_CALL(commands_menu_title.menu_title, CommandsMenuTitleCfg, .menu = args->menu, .title = title);
            EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = args->menu, .word_out = word_text);
            err_msg.at = 0ULL;
            command_line_message_put(&(MessageCfg){.id = "command-line-menus.no-imp-names-what",
                                                   .out = &err_msg,
                                                   .names = (const char *const[]){"title", "name", "word"},
                                                   .values = (const char *const[]){title, name, word_text},
                                                   .count = 3u});
            EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = why,
                       .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
            return NO_CODE;
        }
        if (args->count == next)
        {
            for (unsigned int at = 0u; at < jobs; at += 1u)
            {
                EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx,
                           .text = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                              .text_u32 = catalog->job[cell->list_result[at]].id));
            }
            return 0;
        }
    }
    if (args->count == next)
    {
        return EMBED_CALL(command_line_word_internal.menu_lines, CommandLineWordCtx, .root = s_root,
                          .menu = args->menu);
    }
    err_msg.at = 0ULL;
    const unsigned int job =
        EMBED_CALL(command_line_catalog_among_internal.job_by_name, CommandLineCatalogAmongCtx, .catalog = catalog,
                   .among = cell->list_result, .among_count = jobs, .name = args->words[next], .err_msg = &err_msg);
    if (job == CATALOG_NONE)
    {
        EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = why,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return NO_CODE;
    }
    EMBED_CALL(command_line_root_internal.job_show, CommandLineRootCtx, .root = s_root, .catalog = catalog, .job = job);
    return 0;
}

int command_line_menu_job(const CommandLineWordsCountMenuCtx *args)
{
    CliMenuJobCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_command_line_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_menu_job_with(args, cell);
    g_platform_guard->buf_release(cell, g_command_line_owner);
    return done;
}
