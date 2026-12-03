// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_help.c: the help, made from the menus. That is a line for each command, with the ones that act in the
// window marked. Its usage goes in a left column, and what it does wraps beside it. Also the keys of every command that
// has some, by menu. Then the words that can follow a menu: its commands and its jobs or their subjects. Last, the
// completion script for bash, zsh, fish or PowerShell, which queries impero itself for the words after the first
#include "../messages/messages.h"
#include "../text/text.h"
#include "callback_cfg.h"
#include "command_line_internal.h"
#include "commands.h"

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

void cli_help_wrap(const CliCommandLineTextEachCtx *args)
{
    const char *text = args->text;
    char line_text[CLI_HELP_ROW * 2u];
    VerbaLinea line = {line_text, sizeof(line_text), 0ULL};
    unsigned long long characters = 0ULL;
    int any = 0;
    const char *word_text = text;
    for (;;)
    {
        const char *const space = cellul.chr(&(CatenaFinitaCfg){.src = word_text, .cap = CLI_POOL_BYTES, .byte = ' '});
        const unsigned long long size = (space != NULL)
                                            ? (unsigned long long)(space - word_text)
                                            : cellul.len(&(CatenaFinitaCfg){.src = word_text, .cap = CLI_POOL_BYTES});
        const unsigned long long length =
            EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = word_text, .size = size);
        const unsigned long long lead = any ? args->indent : 0ULL;
        if ((line.at > 0ULL) && (lead + characters + 1ULL + length > args->width))
        {
            char out[CLI_HELP_ROW * 2u + 128u];
            VerbaLinea led = {out, sizeof(out), 0ULL};
            for (unsigned long long at = 0ULL; at < lead; at += 1ULL)
            {
                mmgr_line_ch(&led, ' ');
            }
            mmgr_line_put_n(&led, line_text, line.at);
            EMBED_CALL(args->each, CliEachLineSizeCfg, .context = args->context, .line = out,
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
        if (space == NULL)
        {
            break;
        }
        word_text = space + 1;
    }
    char out[CLI_HELP_ROW * 2u + 128u];
    VerbaLinea led = {out, sizeof(out), 0ULL};
    for (unsigned long long at = 0ULL, lead = any ? args->indent : 0ULL; at < lead; at += 1ULL)
    {
        mmgr_line_ch(&led, ' ');
    }
    mmgr_line_put_n(&led, line_text, mmgr_line_ok(&line) ? line.at : 0ULL);
    EMBED_CALL(args->each, CliEachLineSizeCfg, .context = args->context, .line = out,
               .size = mmgr_line_ok(&led) ? led.at : 0ULL);
}

// a line of a usage that is alone, written led by two spaces
static void help_alone(const CliEachLineSizeCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_put(out, "  ");
    mmgr_line_put_n(out, args->line, args->size);
    mmgr_line_ch(out, '\n');
}

// a line of what a row describes, the row's usage to its left on its first where it is not alone
static void help_adjacent(const CliEachLineSizeCfg *args)
{
    unsigned long long size = args->size;
    CliHelpLines *const lines = args->context;
    const char *const left = ((lines->count == 0u) && (lines->left != NULL)) ? lines->left : "";
    mmgr_line_put(lines->out, "  ");
    mmgr_line_put(lines->out, left);
    for (unsigned long long at = EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = left,
                                            .size = cellul.len(&(CatenaFinitaCfg){.src = left, .cap = CLI_POOL_BYTES}));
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
// a row of the help: where `made->out` is NULL its usage counted toward the left column's width, else written
EMBED_INLINE void help_row(const CommandLineHelpCtx *args)
{
    const unsigned long long characters =
        EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = args->usage,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->usage, .cap = CLI_POOL_BYTES}));
    if (args->made->out == NULL)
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
        EMBED_CALL(cli_command_line_text_each_internal.help_wrap, CliCommandLineTextEachCtx, .text = args->usage,
                   .width = CLI_HELP_WIDTH - 2ULL, .indent = 2ULL, .each = help_alone, .context = args->made->out);
    }
    CliHelpLines lines = {alone ? NULL : args->usage, args->made->pad, args->made->out, 0u};
    EMBED_CALL(cli_command_line_text_each_internal.help_wrap, CliCommandLineTextEachCtx, .text = args->desc,
               .width = CLI_HELP_WIDTH - args->made->pad - 4ULL, .indent = 0ULL, .each = help_adjacent,
               .context = &lines);
}

// What one call of help_rows works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char groups[CLI_HELP_GROUPS][CLI_LABEL_MAX_LEN];
} CliHelpRowsCell;

// help_rows, working in `cell`
static void help_rows_with(const CommandLineHelpCtx *args, CliHelpRowsCell *cell)
{
    char usage_text[CLI_HELP_ROW];
    char desc_buf[CLI_HELP_ROW];
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp", .desc = "open the window");
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        char word_text[CLI_LABEL_MAX_LEN];
        EMBED_CALL(cli_commands_menu_word.menu_word, CliCommandsMenuWordCfg, .menu = menu, .word_out = word_text);
        const unsigned int count = cli_menu_items_count(&(CliMenusCfg){.menu = menu});
        CliItem *const rows = cli_items_alloc(&(CliMenusCfg){.count = count});
        const unsigned int items = (rows != NULL)
                                       ? EMBED_CALL(cli_commands_menu_capacity.menu_items, CliCommandsMenuCapacityCfg,
                                                    .menu = menu, .items = rows, .capacity = count)
                                       : 0u;
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            VerbaLinea usage = {usage_text, sizeof(usage_text), 0ULL};
            mmgr_line_put(&usage, "imp ");
            mmgr_line_put(&usage, word_text);
            mmgr_line_ch(&usage, ' ');
            mmgr_line_put(&usage, rows[at].command);
            mmgr_line_ch(&usage, ' ');
            mmgr_line_put(&usage, rows[at].args);
            usage.at = EMBED_CALL(cli_text_size_byte.trimmed_end, CliTextSizeByteCfg, .text = usage_text,
                                  .size = mmgr_line_ok(&usage) ? usage.at : 0ULL);
            (void)mmgr_line_finish(&usage);
            VerbaLinea desc = {desc_buf, sizeof(desc_buf), 0ULL};
            mmgr_line_put(&desc, rows[at].console ? "" : "* ");
            mmgr_line_put(&desc, rows[at].label);
            (void)mmgr_line_finish(&desc);
            EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = usage_text, .desc = desc_buf);
        }
        cli_items_release(&(CliMenusCfg){.items = rows});
        const unsigned int groups = EMBED_CALL(cli_commands_menu_groups.menu_groups, CliCommandsMenuGroupsCfg,
                                               .menu = menu, .groups = cell->groups, .capacity = CLI_HELP_GROUPS);
        if (groups > 0u)
        {
            char split[CLI_LABEL_MAX_LEN];
            EMBED_CALL(cli_commands_menu_split.menu_split, CliCommandsMenuSplitCfg, .menu = menu, .split = split);
            VerbaLinea usage = {usage_text, sizeof(usage_text), 0ULL};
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
            VerbaLinea desc = {desc_buf, sizeof(desc_buf), 0ULL};
            mmgr_line_put(&desc, "the ");
            for (unsigned int group = 0u; group < groups; group += 1u)
            {
                mmgr_line_put(&desc, (group > 0u) ? " and " : "");
                mmgr_line_put(&desc, cell->groups[group]);
            }
            mmgr_line_put(&desc, " jobs, or one of them");
            (void)mmgr_line_finish(&desc);
            EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = usage_text, .desc = desc_buf);
        }
    }
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp run <job> [key=value] [-- words]",
               .desc = "start a job, as imp run start");
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp list | show <job> | bridge [key]",
               .desc = "as imp run list, run show and go bridge");
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp <file>[:line[:column]]",
               .desc = "* open a file of the project in the window, at a line and column");
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp --completions <shell>",
               .desc = "the completions for bash, zsh, fish or powershell");
    EMBED_CALL(help_row, CommandLineHelpCtx, .made = args->made, .usage = "imp help", .desc = "this");
}

// every row of the help, each passed to help_row
static void help_rows(const CommandLineHelpCtx *args)
{
    CliHelpRowsCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_command_line_owner);
    if (cell == NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    help_rows_with(args, cell);
    g_platform_guard->persistent_buf_release(cell, g_cli_command_line_owner);
}

void cli_help(const CliCommandLineOutErrMsgShellCtx *args)
{
    VerbaLinea *out = args->out;
    CliHelpCreated made = {0ULL, NULL};
    EMBED_CALL(help_rows, CommandLineHelpCtx, .made = &made);
    made.pad = (made.pad > 0ULL) ? made.pad : CLI_HELP_COLUMN;
    made.out = out;
    mmgr_line_put(out,
                  "orior: the window, and every job it runs, from one program. A menu's title and one of its\n"
                  "commands are the words for it here. A command marked * acts in the window, which it opens.\n\n");
    EMBED_CALL(help_rows, CommandLineHelpCtx, .made = &made);
    mmgr_line_put(out,
                  "\n  --root <folder>  the orior project to work on; else ORIOR_ROOT, else the project the working\n"
                  "                   folder or the program sits in\n\n"
                  "Driving the window from here: a command marked * goes through the window's door to the window\n"
                  "open on the project, which runs it as its menu does and answers; with no window open, impero runs\n"
                  "it here where the terminal can, else opens the window. `imp <menu>` lists a menu's commands.\n"
                  "  imp help pointer <x> <y>               the window's own pointer moved to a place\n"
                  "  imp help pointer press|release|click [left|middle|right]\n"
                  "  imp help pointer drag <x> <y> [<x> <y>...]    the left button down, each place, up at the last\n"
                  "  imp help pointer wheel up|down [notches]\n"
                  "  imp help pointer off                   the pointer given back to the system\n"
                  "  imp help pointer --as <name> ...       the same words drive a hand of that name, a pointer of\n"
                  "                                         its own with its own surface and mark; off takes it away\n"
                  "  imp edit macro-record, macro-play [times] [name], macro-retain [name]\n"
                  "                                         the window's keys recorded, played back and kept\n"
                  "Over ssh, as text: a session is `imp sessions relay` started on the host, and one window holds\n"
                  "any number of them. The far end is impero: where a window is open on the host the command goes\n"
                  "to it, else impero runs it there.\n"
                  "  imp sessions session-join user@host[:folder]     a host joined, the folder its window is on\n"
                  "  imp sessions session-send <menu> <command> [words]\n"
                  "                                         one command sent to every host, each answering on a\n"
                  "                                         line under its address\n"
                  "  imp sessions sessions                  the hosts joined\n"
                  "  imp sessions session-leave <address>   a host left\n"
                  "A door macro is a sequence of door commands recorded on this window and replayed on every host.\n"
                  "  imp sessions door-record <name>        every command the door runs from now is a step\n"
                  "  imp sessions door-stop                 the recording ends; door-macros lists them, door-forget\n"
                  "                                         <name> drops one\n"
                  "  imp sessions door-send <name> [times] [--as <sender>]\n"
                  "                                         the steps sent to every host in order, as often as\n"
                  "                                         asked; a pointer step moves the hand named for the\n"
                  "                                         sender, this machine unless --as names another\n"
                  "With `--git` on the join the project goes with the session: this window's project is served from a\n"
                  "file server here, git daemon on the loopback, led to the host over ssh, and the far end clones\n"
                  "it into the address's folder, or names the server as the remote `session` of the project there.\n"
                  "  imp sessions session-join user@host:folder --git\n"
                  "  imp sessions session-send sessions pull [ref]\n"
                  "                                         every host fetches a state of the project, HEAD where\n"
                  "                                         none is named, checks it out and answers the commit\n\n"
                  "A job is named by its id, by the end of its id after a slash, or by its title, where that\n"
                  "names only one. A run exits with the code of its last step. A key given twice gives two "
                  "values.\n");
}

void cli_keys(void)
{
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        const unsigned int total = cli_menu_items_count(&(CliMenusCfg){.menu = menu});
        CliItem *const rows = cli_items_alloc(&(CliMenusCfg){.count = total});
        const unsigned int items = (rows != NULL)
                                       ? EMBED_CALL(cli_commands_menu_capacity.menu_items, CliCommandsMenuCapacityCfg,
                                                    .menu = menu, .items = rows, .capacity = total)
                                       : 0u;
        unsigned long long pad = 0ULL;
        unsigned int count = 0u;
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            if (rows[at].keys[0] != '\0')
            {
                const unsigned long long characters =
                    EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = rows[at].label,
                               .size = cellul.len(&(CatenaFinitaCfg){.src = rows[at].label, .cap = CLI_POOL_BYTES}));
                pad = (characters > pad) ? characters : pad;
                count += 1u;
            }
        }
        if (count == 0u)
        {
            cli_items_release(&(CliMenusCfg){.items = rows});
            continue;
        }
        char title[CLI_LABEL_MAX_LEN];
        EMBED_CALL(cli_commands_menu_title.menu_title, CliCommandsMenuTitleCfg, .menu = menu, .title = title);
        EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = title);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            if (rows[at].keys[0] == '\0')
            {
                continue;
            }
            char line[CLI_LABEL_MAX_LEN * 3u];
            VerbaLinea row = {line, sizeof(line), 0ULL};
            mmgr_line_put(&row, "  ");
            mmgr_line_put(&row, rows[at].label);
            for (unsigned long long characters =
                     EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = rows[at].label,
                                .size = cellul.len(&(CatenaFinitaCfg){.src = rows[at].label, .cap = CLI_POOL_BYTES}));
                 characters < pad; characters += 1ULL)
            {
                mmgr_line_ch(&row, ' ');
            }
            mmgr_line_put(&row, "  ");
            mmgr_line_put(&row, rows[at].keys);
            EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = line,
                       .size = mmgr_line_ok(&row) ? row.at : 0ULL);
        }
        cli_items_release(&(CliMenusCfg){.items = rows});
    }
}

// What one call of cli_next_words works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned int list_result[CLI_LINE_JOBS];
} CliNextWordsCell;

// cli_next_words, working in `cell`
static void cli_next_words_with(const CliCommandLineNamedCtx *args, CliNextWordsCell *cell)
{
    const char *named = args->named;
    unsigned int menu = 0u;
    if (!EMBED_CALL(cli_commands_word.menu_by_name, CliCommandsWordCfg, .word_text = args->menu_word,
                    .menu_pointer = &menu))
    {
        return;
    }
    const unsigned int total = cli_menu_items_count(&(CliMenusCfg){.menu = menu});
    CliItem *const rows = cli_items_alloc(&(CliMenusCfg){.count = total});
    const unsigned int items = (rows != NULL)
                                   ? EMBED_CALL(cli_commands_menu_capacity.menu_items, CliCommandsMenuCapacityCfg,
                                                .menu = menu, .items = rows, .capacity = total)
                                   : 0u;
    for (unsigned int at = 0u; at < items; at += 1u)
    {
        EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = rows[at].command);
    }
    cli_items_release(&(CliMenusCfg){.items = rows});
    char group[1][CLI_LABEL_MAX_LEN];
    char root_text[CLI_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if ((EMBED_CALL(cli_commands_menu_groups.menu_groups, CliCommandsMenuGroupsCfg, .menu = menu, .groups = group,
                    .capacity = 1u) == 0u) ||
        !EMBED_CALL(cli_command_line_named.tree, CliCommandLineNamedCfg, .named = named, .root = root_text,
                    .err_msg = &err_msg))
    {
        return;
    }
    const CliCatalog *const catalog =
        EMBED_CALL(cli_command_line_word_internal.catalog, CliCommandLineWordCtx, .root = root_text);
    const unsigned int count =
        EMBED_CALL(cli_command_line_catalog_menu_internal.menu_jobs, CliCommandLineCatalogMenuCtx, .catalog = catalog,
                   .menu = menu, .list_entries = cell->list_result);
    char split[CLI_LABEL_MAX_LEN];
    EMBED_CALL(cli_commands_menu_split.menu_split, CliCommandsMenuSplitCfg, .menu = menu, .split = split);
    char subject[CLI_NAME_MAX_LEN];
    char last[CLI_NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (split[0] == '\0')
        {
            EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx,
                       .text = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                          .text_u32 = catalog->job[cell->list_result[at]].id));
            continue;
        }
        EMBED_CALL(cli_command_line_catalog_job_internal.job_subject, CliCommandLineCatalogJobCtx, .catalog = catalog,
                   .job = cell->list_result[at], .subject = subject);
        if ((at == 0u) || (!cellul.eq(&(CatenaFinitaCfg){.src = subject, .other = last, .cap = CLI_POOL_BYTES})))
        {
            EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = subject);
        }
        memor.cpy(&(MemoriaCfg){.dst = last, .src = subject, .bytes = sizeof(last)});
    }
}

void cli_next_words(const CliCommandLineNamedCtx *args)
{
    CliNextWordsCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_command_line_owner);
    if (cell == NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    cli_next_words_with(args, cell);
    g_platform_guard->persistent_buf_release(cell, g_cli_command_line_owner);
}

// the first words, every menu's then the command line's own, joined by spaces. Where `quoted` is 1, the call quotes
// each for PowerShell and joins them by a comma and a space
EMBED_INLINE void help_first(const CommandLineHelpCtx *args)
{
    const unsigned int count = cli_rows_count(&(CliMenusCfg){.list = cli_line_list()});
    CliItem *const own_rows = cli_items_alloc(&(CliMenusCfg){.count = count});
    const unsigned int own =
        (own_rows != NULL)
            ? cli_menu_rows(&(CliMenusCfg){.list = cli_line_list(), .items = own_rows, .capacity = count})
            : 0u;
    const char *const between = args->quoted ? ", " : " ";
    const char *const quote = args->quoted ? "'" : "";
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        char word_text[CLI_LABEL_MAX_LEN];
        EMBED_CALL(cli_commands_menu_word.menu_word, CliCommandsMenuWordCfg, .menu = menu, .word_out = word_text);
        mmgr_line_put(args->out, (menu > 0u) ? between : "");
        mmgr_line_put(args->out, quote);
        mmgr_line_put(args->out, word_text);
        mmgr_line_put(args->out, quote);
    }
    for (unsigned int at = 0u; at < own; at += 1u)
    {
        mmgr_line_put(args->out, ((at > 0u) || (cli_menus() > 0u)) ? between : "");
        mmgr_line_put(args->out, quote);
        mmgr_line_put(args->out, own_rows[at].command);
        mmgr_line_put(args->out, quote);
    }
    cli_items_release(&(CliMenusCfg){.items = own_rows});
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

int cli_completions(const CliCommandLineOutErrMsgShellCtx *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->shell, .other = "bash", .cap = CLI_POOL_BYTES}))
    {
        EMBED_CALL(help_bash, CommandLineHelpCtx, .out = args->out);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->shell, .other = "zsh", .cap = CLI_POOL_BYTES}))
    {
        mmgr_line_put(args->out, "autoload -U +X bashcompinit && bashcompinit\n");
        EMBED_CALL(help_bash, CommandLineHelpCtx, .out = args->out);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->shell, .other = "fish", .cap = CLI_POOL_BYTES}))
    {
        mmgr_line_put(args->out, "complete -c imp -n __fish_use_subcommand -a \"");
        EMBED_CALL(help_first, CommandLineHelpCtx, .out = args->out, .quoted = 0);
        mmgr_line_put(args->out, "\"\ncomplete -c imp -n 'not __fish_use_subcommand' -a "
                                 "'(imp __words (commandline -opc)[2])'\n");
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->shell, .other = "powershell", .cap = CLI_POOL_BYTES}))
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
    cli_message_put(&(CliMessageCfg){.id = "command-line-help.impero-no-completions-bash",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"shell"},
                                     .values = (const char *const[]){args->shell},
                                     .count = 1u});
    return 0;
}
