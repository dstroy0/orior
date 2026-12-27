// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_help.c: the help, made from the menus. That is a line for each command, with the ones that act in the
// window marked. Its usage goes in a left column, and what it does wraps beside it. Also the keys of every command that
// has some, by menu. Then the words that can follow a menu: its commands and its jobs or their subjects. Last, the
// completion script for bash, zsh, fish or PowerShell, which queries impero itself for the words after the first
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// What the call makes the help into: the widest usage that the left column takes, and where the call writes the help
typedef struct
{
    unsigned long long pad;
    VerbaLinea *out;
} CliHelpCreated;
// the widest that a usage in the help's left column is. A wider one goes on lines of its own, with its label under it
// in the column
#define CLI_HELP_COLUMN 44ULL

// the max groups one menu of jobs names
#define CLI_HELP_GROUPS 64u

// the longest row of the help, its usage or what it describes
#define CLI_HELP_ROW 4096u

// A row's lines as the wrap makes them: the row's usage, written to the left of its first line, where it is not alone.
// Also the help made
typedef struct
{
    const char *left;
    unsigned long long pad;
    VerbaLinea *out;
    unsigned int count;
} CliHelpLines;

void command_line_help_wrap(const CommandLineTextEachCtx *args)
{
    const char *text = args->text;
    char line_text[CLI_HELP_ROW * 2u];
    VerbaLinea line = {line_text, EMBED_SIZEOF(line_text), 0ULL};
    unsigned long long characters = 0ULL;
    int any = 0;
    const char *word_text = text;
    for (;;)
    {
        const char *const space = cellul.chr(&(CatenaFinitaCfg){.src = word_text, .cap = POOL_BYTES, .byte = ' '});
        const unsigned long long size = (space != EMBED_NULL)
                                            ? (unsigned long long)(space - word_text)
                                            : cellul.len(&(CatenaFinitaCfg){.src = word_text, .cap = POOL_BYTES});
        const unsigned long long length =
            EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = word_text, .size = size);
        const unsigned long long lead = any ? args->indent : 0ULL;
        if ((line.at > 0ULL) && (lead + characters + 1ULL + length > args->width))
        {
            char out[CLI_HELP_ROW * 2u + 128u];
            VerbaLinea led = {out, EMBED_SIZEOF(out), 0ULL};
            for (unsigned long long at = 0ULL; at < lead; at += 1ULL)
            {
                mmgr_line_ch(&led, ' ');
            }
            mmgr_line_put_n(&led, line_text, line.at);
            EMBED_CALL(args->each, EachLineSizeCfg, .context = args->context, .line = out,
                       .size = mmgr_line_ok(&led) ? led.at : 0ULL);
            any = 1;
            line.at = 0ULL;
            characters = 0ULL;
        }
        if (line.at > 0ULL)
        {
            mmgr_line_ch(&line, ' ');
            characters += 1ULL;
        }
        mmgr_line_put_n(&line, word_text, size);
        characters += length;
        if (space == EMBED_NULL)
        {
            break;
        }
        word_text = space + 1;
    }
    char out[CLI_HELP_ROW * 2u + 128u];
    VerbaLinea led = {out, EMBED_SIZEOF(out), 0ULL};
    for (unsigned long long at = 0ULL, lead = any ? args->indent : 0ULL; at < lead; at += 1ULL)
    {
        mmgr_line_ch(&led, ' ');
    }
    mmgr_line_put_n(&led, line_text, mmgr_line_ok(&line) ? line.at : 0ULL);
    EMBED_CALL(args->each, EachLineSizeCfg, .context = args->context, .line = out,
               .size = mmgr_line_ok(&led) ? led.at : 0ULL);
}

// a line of a usage that is alone, written led by two spaces
static void help_alone(const EachLineSizeCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_put(out, "  ");
    mmgr_line_put_n(out, args->line, args->size);
    mmgr_line_ch(out, '\n');
}

// a line of what a row describes, the row's usage to its left on its first where it is not alone
static void help_adjacent(const EachLineSizeCfg *args)
{
    unsigned long long size = args->size;
    CliHelpLines *const lines = args->context;
    const char *const left = ((lines->count == 0u) && (lines->left != EMBED_NULL)) ? lines->left : "";
    mmgr_line_put(lines->out, "  ");
    mmgr_line_put(lines->out, left);
    for (unsigned long long at = EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = left,
                                            .size = cellul.len(&(CatenaFinitaCfg){.src = left, .cap = POOL_BYTES}));
         at < lines->pad; at += 1ULL)
    {
        mmgr_line_ch(lines->out, ' ');
    }
    mmgr_line_put(lines->out, "  ");
    mmgr_line_put_n(lines->out, args->line, size);
    mmgr_line_ch(lines->out, '\n');
    lines->count += 1u;
}

typedef struct
{
    CliHelpCreated *made;
    const char *usage;
    const char *desc;
    VerbaLinea *out;
    int quoted;
} CommandLineHelpCtx;
// a row of the help: where `made->out` is EMBED_NULL its usage counted toward the left column's width, else written
EMBED_INLINE void help_row(const CommandLineHelpCtx *args)
{
    const unsigned long long characters =
        EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = args->usage,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->usage, .cap = POOL_BYTES}));
    if (args->made->out == EMBED_NULL)
    {
        if ((characters <= CLI_HELP_COLUMN) && (characters > args->made->pad))
        {
            args->made->pad = characters;
        }
        return;
    }
    const int alone = characters > args->made->pad;
    if (alone)
    {
        EMBED_CALL(command_line_text_each_internal.help_wrap, CommandLineTextEachCtx, .text = args->usage,
                   .width = HELP_WIDTH - 2ULL, .indent = 2ULL, .each = help_alone, .context = args->made->out);
    }
    CliHelpLines lines = {alone ? EMBED_NULL : args->usage, args->made->pad, args->made->out, 0u};
    EMBED_CALL(command_line_text_each_internal.help_wrap, CommandLineTextEachCtx, .text = args->desc,
               .width = HELP_WIDTH - args->made->pad - 4ULL, .indent = 0ULL, .each = help_adjacent, .context = &lines);
}

// What one call of help_rows works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char groups[CLI_HELP_GROUPS][LABEL_MAX_LEN];
} CliHelpRowsCell;

// help_rows, working in `cell`
static void help_rows_with(const CommandLineHelpCtx *args, CliHelpRowsCell *cell)
{
    char usage_text[CLI_HELP_ROW];
    char desc_buf[CLI_HELP_ROW];
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp",
               .desc = command_line_message("command-line-help.open-window"));
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        char word_text[LABEL_MAX_LEN];
        EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = menu, .word_out = word_text);
        const unsigned int count = menu_items_count(&(MenusCfg){.menu = menu});
        CommandLineItem *const rows = command_line_items_alloc(&(MenusCfg){.count = count});
        const unsigned int items = (rows != EMBED_NULL)
                                       ? EMBED_CALL(commands_menu_capacity.menu_items, CommandsMenuCapacityCfg,
                                                    .menu = menu, .items = rows, .capacity = count)
                                       : 0u;
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            VerbaLinea usage = {usage_text, EMBED_SIZEOF(usage_text), 0ULL};
            mmgr_line_put(&usage, "imp ");
            mmgr_line_put(&usage, word_text);
            mmgr_line_ch(&usage, ' ');
            mmgr_line_put(&usage, rows[at].command);
            mmgr_line_ch(&usage, ' ');
            mmgr_line_put(&usage, rows[at].args);
            usage.at = EMBED_CALL(text_size_byte.trimmed_end, TextSizeByteCfg, .text = usage_text,
                                  .size = mmgr_line_ok(&usage) ? usage.at : 0ULL);
            (void)mmgr_line_finish(&usage);
            VerbaLinea desc = {desc_buf, EMBED_SIZEOF(desc_buf), 0ULL};
            mmgr_line_put(&desc, rows[at].console ? "" : "* ");
            mmgr_line_put(&desc, rows[at].label);
            (void)mmgr_line_finish(&desc);
            EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = usage_text, .desc = desc_buf);
        }
        items_release(&(MenusCfg){.items = rows});
        const unsigned int groups = EMBED_CALL(commands_menu_groups.menu_groups, CommandsMenuGroupsCfg, .menu = menu,
                                               .groups = cell->groups, .capacity = CLI_HELP_GROUPS);
        if (groups > 0u)
        {
            char split[LABEL_MAX_LEN];
            EMBED_CALL(commands_menu_split.menu_split, CommandsMenuSplitCfg, .menu = menu, .split = split);
            VerbaLinea usage = {usage_text, EMBED_SIZEOF(usage_text), 0ULL};
            mmgr_line_put(&usage, "imp ");
            mmgr_line_put(&usage, word_text);
            if (split[0] != '\0')
            {
                mmgr_line_put(&usage, " [");
                mmgr_line_put(&usage, split);
                mmgr_line_ch(&usage, ']');
            }
            mmgr_line_put(&usage, " [job]");
            (void)mmgr_line_finish(&usage);
            char named[ERR_MSG_MAX_LEN];
            VerbaLinea named_line = {named, EMBED_SIZEOF(named), 0ULL};
            for (unsigned int group = 0u; group < groups; group += 1u)
            {
                mmgr_line_put(&named_line, (group > 0u) ? command_line_message("list.and") : "");
                mmgr_line_put(&named_line, cell->groups[group]);
            }
            (void)mmgr_line_finish(&named_line);
            VerbaLinea desc = {desc_buf, EMBED_SIZEOF(desc_buf), 0ULL};
            command_line_message_put(&(MessageCfg){.id = "command-line-help.group-jobs",
                                                   .out = &desc,
                                                   .names = (const char *const[]){"groups"},
                                                   .values = (const char *const[]){named},
                                                   .count = 1u});
            (void)mmgr_line_finish(&desc);
            EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = usage_text, .desc = desc_buf);
        }
    }
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp run <job> [key=value] [-- words]",
               .desc = command_line_message("command-line-help.run-job"));
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp list | show <job> | bridge [key]",
               .desc = command_line_message("command-line-help.list-show-bridge"));
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp <file>[:line[:column]]",
               .desc = command_line_message("command-line-help.open-file"));
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp --completions <shell>",
               .desc = command_line_message("command-line-help.completions"));
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp help",
               .desc = command_line_message("command-line-help.help"));
}

// every row of the help, each passed to help_row
static void help_rows(const CommandLineHelpCtx *args)
{
    CliHelpRowsCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_command_line_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    help_rows_with(args, cell);
    g_platform_guard->buf_release(cell, g_command_line_owner);
}

void command_line_help(const CommandLineOutErrMsgShellCtx *args)
{
    VerbaLinea *out = args->out;
    CliHelpCreated made = {0ULL, EMBED_NULL};
    EMBED_CALL(help_rows, CommandLineHelpCtx, .made = &made);
    made.pad = (made.pad > 0ULL) ? made.pad : CLI_HELP_COLUMN;
    made.out = out;
    mmgr_line_put(out, command_line_message("command-line-help.intro"));
    EMBED_CALL(help_rows, CommandLineHelpCtx, .made = &made);
    mmgr_line_put(out, command_line_message("command-line-help.footer"));
}

void command_line_keys(void)
{
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        const unsigned int total = menu_items_count(&(MenusCfg){.menu = menu});
        CommandLineItem *const rows = command_line_items_alloc(&(MenusCfg){.count = total});
        const unsigned int items = (rows != EMBED_NULL)
                                       ? EMBED_CALL(commands_menu_capacity.menu_items, CommandsMenuCapacityCfg,
                                                    .menu = menu, .items = rows, .capacity = total)
                                       : 0u;
        unsigned long long pad = 0ULL;
        unsigned int count = 0u;
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            if (rows[at].keys[0] != '\0')
            {
                const unsigned long long characters =
                    EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = rows[at].label,
                               .size = cellul.len(&(CatenaFinitaCfg){.src = rows[at].label, .cap = POOL_BYTES}));
                pad = (characters > pad) ? characters : pad;
                count += 1u;
            }
        }
        if (count == 0u)
        {
            items_release(&(MenusCfg){.items = rows});
            continue;
        }
        char title[LABEL_MAX_LEN];
        EMBED_CALL(commands_menu_title.menu_title, CommandsMenuTitleCfg, .menu = menu, .title = title);
        EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = title);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            if (rows[at].keys[0] == '\0')
            {
                continue;
            }
            char line[LABEL_MAX_LEN * 3u];
            VerbaLinea row = {line, EMBED_SIZEOF(line), 0ULL};
            mmgr_line_put(&row, "  ");
            mmgr_line_put(&row, rows[at].label);
            for (unsigned long long characters =
                     EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = rows[at].label,
                                .size = cellul.len(&(CatenaFinitaCfg){.src = rows[at].label, .cap = POOL_BYTES}));
                 characters < pad; characters += 1ULL)
            {
                mmgr_line_ch(&row, ' ');
            }
            mmgr_line_put(&row, "  ");
            mmgr_line_put(&row, rows[at].keys);
            EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = line,
                       .size = mmgr_line_ok(&row) ? row.at : 0ULL);
        }
        items_release(&(MenusCfg){.items = rows});
    }
}

// What one call of command_line_next_words works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned int list_result[LINE_JOBS];
} CliNextWordsCell;

// command_line_next_words, working in `cell`
static void cli_next_words_with(const CommandLineNamedCtx *args, CliNextWordsCell *cell)
{
    const char *named = args->named;
    unsigned int menu = 0u;
    if (!EMBED_CALL(commands_word.menu_by_name, CommandsWordCfg, .word_text = args->menu_word, .menu_pointer = &menu))
    {
        return;
    }
    const unsigned int total = menu_items_count(&(MenusCfg){.menu = menu});
    CommandLineItem *const rows = command_line_items_alloc(&(MenusCfg){.count = total});
    const unsigned int items = (rows != EMBED_NULL)
                                   ? EMBED_CALL(commands_menu_capacity.menu_items, CommandsMenuCapacityCfg,
                                                .menu = menu, .items = rows, .capacity = total)
                                   : 0u;
    for (unsigned int at = 0u; at < items; at += 1u)
    {
        EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = rows[at].command);
    }
    items_release(&(MenusCfg){.items = rows});
    char group[1][LABEL_MAX_LEN];
    char root_text[PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if ((EMBED_CALL(commands_menu_groups.menu_groups, CommandsMenuGroupsCfg, .menu = menu, .groups = group,
                    .capacity = 1u) == 0u) ||
        !EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = named, .root = root_text,
                    .err_msg = &err_msg))
    {
        return;
    }
    const Catalog *const catalog =
        EMBED_CALL(command_line_word_internal.catalog, CommandLineWordCtx, .root = root_text);
    const unsigned int count = EMBED_CALL(command_line_catalog_menu_internal.menu_jobs, CommandLineCatalogMenuCtx,
                                          .catalog = catalog, .menu = menu, .list_entries = cell->list_result);
    char split[LABEL_MAX_LEN];
    EMBED_CALL(commands_menu_split.menu_split, CommandsMenuSplitCfg, .menu = menu, .split = split);
    char subject[NAME_MAX_LEN];
    char last[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (split[0] == '\0')
        {
            EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx,
                       .text = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                          .text_u32 = catalog->job[cell->list_result[at]].id));
            continue;
        }
        EMBED_CALL(command_line_catalog_job_internal.job_subject, CommandLineCatalogJobCtx, .catalog = catalog,
                   .job = cell->list_result[at], .subject = subject);
        if ((at == 0u) || (!cellul.eq(&(CatenaFinitaCfg){.src = subject, .other = last, .cap = POOL_BYTES})))
        {
            EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = subject);
        }
        memor.cpy(&(MemoriaCfg){.dst = last, .src = subject, .bytes = EMBED_SIZEOF(last)});
    }
}

void command_line_next_words(const CommandLineNamedCtx *args)
{
    CliNextWordsCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_command_line_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    cli_next_words_with(args, cell);
    g_platform_guard->buf_release(cell, g_command_line_owner);
}

// the first words, every menu's then the command line's own, joined by spaces. Where `quoted` is 1, the call quotes
// each for PowerShell and joins them by a comma and a space
EMBED_INLINE void help_first(const CommandLineHelpCtx *args)
{
    const unsigned int count = command_line_rows_count(&(MenusCfg){.list = line_list()});
    CommandLineItem *const own_rows = command_line_items_alloc(&(MenusCfg){.count = count});
    const unsigned int own =
        (own_rows != EMBED_NULL)
            ? command_line_menu_rows(&(MenusCfg){.list = line_list(), .items = own_rows, .capacity = count})
            : 0u;
    const char *const between = args->quoted ? ", " : " ";
    const char *const quote = args->quoted ? "'" : "";
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        char word_text[LABEL_MAX_LEN];
        EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = menu, .word_out = word_text);
        mmgr_line_put(args->out, (menu > 0u) ? between : "");
        mmgr_line_put(args->out, quote);
        mmgr_line_put(args->out, word_text);
        mmgr_line_put(args->out, quote);
    }
    for (unsigned int at = 0u; at < own; at += 1u)
    {
        mmgr_line_put(args->out, ((at > 0u) || (command_line_menus() > 0u)) ? between : "");
        mmgr_line_put(args->out, quote);
        mmgr_line_put(args->out, own_rows[at].command);
        mmgr_line_put(args->out, quote);
    }
    items_release(&(MenusCfg){.items = own_rows});
}

// the bash script
EMBED_INLINE void help_bash(const CommandLineHelpCtx *args)
{
    mmgr_line_put(args->out, "_orior() {\n  local cur=${COMP_WORDS[COMP_CWORD]}\n  if [ \"$COMP_CWORD\" -eq 1 ]; then\n"
                             "    COMPREPLY=($(compgen -W \"");
    EMBED_CALL(help_first, CommandLineHelpCtx, .out = args->out, .quoted = 0);
    mmgr_line_put(args->out, "\" -- \"$cur\"))\n  else\n    COMPREPLY=($(compgen -W \"$(imp __words "
                             "\"${COMP_WORDS[1]}\" 2>/dev/null)\" -- \"$cur\"))\n  fi\n}\n"
                             "complete -o default -F _orior orior\n");
}

int command_line_completions(const CommandLineOutErrMsgShellCtx *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->shell, .other = "bash", .cap = POOL_BYTES}))
    {
        EMBED_CALL(help_bash, CommandLineHelpCtx, .out = args->out);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->shell, .other = "zsh", .cap = POOL_BYTES}))
    {
        mmgr_line_put(args->out, "autoload -U +X bashcompinit && bashcompinit\n");
        EMBED_CALL(help_bash, CommandLineHelpCtx, .out = args->out);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->shell, .other = "fish", .cap = POOL_BYTES}))
    {
        mmgr_line_put(args->out, "complete -c imp -n __fish_use_subcommand -a \"");
        EMBED_CALL(help_first, CommandLineHelpCtx, .out = args->out, .quoted = 0);
        mmgr_line_put(args->out, "\"\ncomplete -c imp -n 'not __fish_use_subcommand' -a "
                                 "'(imp __words (commandline -opc)[2])'\n");
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->shell, .other = "powershell", .cap = POOL_BYTES}))
    {
        mmgr_line_put(args->out, "Register-ArgumentCompleter -Native -CommandName imp -ScriptBlock {\n"
                                 "  param($word, $ast, $at)\n"
                                 "  $given = @($ast.CommandElements | ForEach-Object { $_.ToString() })\n"
                                 "  if ($given.Count -le 1 -or ($given.Count -eq 2 -and $word)) { $all = @(");
        EMBED_CALL(help_first, CommandLineHelpCtx, .out = args->out, .quoted = 1);
        mmgr_line_put(args->out,
                      ") } else { $all = @(& imp __words $given[1]) }\n"
                      "  $all | Where-Object { $_ -like \"$word*\" } | ForEach-Object { "
                      "[System.Management.Automation.CompletionResult]::new($_, $_, 'ParameterValue', $_) }\n"
                      "}\n");
        return 1;
    }
    command_line_message_put(&(MessageCfg){.id = "command-line-help.impero-no-completions-bash",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"shell"},
                                           .values = (const char *const[]){args->shell},
                                           .count = 1u});
    return 0;
}
