// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_run.c: the words given on the command line, run. The call takes --root out of them first. Then come the
// help, the completions, the words after a menu, the version, and the programs of their own. Then the commands that the
// terminal runs here, and the menus. A command that acts in the window goes to a window open on the tree. Where no
// window is open and the terminal can do it, it runs here, else the window opens to run it.
//
// A word that names a file of the tree opens in the window
#include "../../../../includes/machine/reach.h"
#include "../../../../includes/machine/report.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "at_terminal.h"
#include "../../../../includes/command_line/command_line_internal.h"
#include "../../../../includes/command_line/commands.h"
#include "../../../../includes/command_line/cli_internal.h"

// the bytes that the call writes what a command run at the terminal writes and the help in
#define CLI_RUN_OUT_CAPACITY (64ULL << 20u)
#define CLI_RUN_HELP_CAPACITY (1ULL << 20u)

// What one call works in: its scratch texts, a cell of the temporary tier that each entry takes and gives back
typedef struct
{
    char msg_buf[1u << 14u];
    const char *words[CLI_LAUNCH_ARGS];
} CliRunScratch;

typedef struct
{
    CliOutcome *outcome;
    int code;
    char *into;
    embed_word capacity;
    const char *text;
    const char *root;
    const char *menu;
    const char *command;
    const char *const *request;
    unsigned int count;
    const char *named;
    const char *const *words;
    CliRunScratch *scratch;
} CommandLineRunCtx;
// the outcome made an exit with `code`
EMBED_INLINE void run_exit(const CommandLineRunCtx *args)
{
    int code = args->code;
    args->outcome->window = 0;
    args->outcome->code = code;
}

// `text` copied into `into`, sized for `capacity`, cut where it does not fit
EMBED_INLINE void run_copy(const CommandLineRunCtx *args)
{
    VerbaLinea line = {args->into, args->capacity, 0ULL};
    mmgr_line_put(&line, args->text);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        args->into[0] = '\0';
    }
}

// the outcome made the window to open, on the tree at `root` where the caller gives one. Also the command of its menus
// to run once it is up, and its words
EMBED_INLINE void run_launch(const CommandLineRunCtx *args)
{
    const char *const *arguments = args->request;
    args->outcome->window = 1;
    args->outcome->code = 0;
    args->outcome->has_root = (args->root != NULL);
    EMBED_CALL(run_copy, CommandLineRunCtx, .into = args->outcome->root, .capacity = sizeof(args->outcome->root),
               .text = (args->root != NULL) ? args->root : "");
    EMBED_CALL(run_copy, CommandLineRunCtx, .into = args->outcome->menu, .capacity = sizeof(args->outcome->menu),
               .text = args->menu);
    EMBED_CALL(run_copy, CommandLineRunCtx, .into = args->outcome->command, .capacity = sizeof(args->outcome->command),
               .text = args->command);
    args->outcome->args = 0u;
    args->outcome->used = 0u;
    for (unsigned int at = 0u; (at < args->count) && (at < CLI_LAUNCH_ARGS); at += 1u)
    {
        const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = arguments[at], .cap = CLI_POOL_BYTES});
        if (args->outcome->used + size + 1u > CLI_LAUNCH_TEXT)
        {
            break;
        }
        memor.cpy(
            &(MemoriaCfg){.dst = args->outcome->text + args->outcome->used, .src = arguments[at], .bytes = size + 1u});
        args->outcome->arg_at[args->outcome->args] = args->outcome->used;
        args->outcome->args += 1u;
        // the text stored is far below what an unsigned int counts
        args->outcome->used += (unsigned int)size + 1u;
    }
}

const char *cli_launch_arg(const CliCommandLineCfg *args)
{
    return args->launch->text + args->launch->arg_at[args->at];
}

void cli_launch_words(const CliCommandLineLaunchOutCfg *args)
{
    const unsigned long long start = args->out->at;
    const char *const named[2] = {args->launch->menu, args->launch->command};
    for (unsigned int at = 0u; at < 2u + args->launch->args; at += 1u)
    {
        const char *const word_text = (at < 2u) ? named[at]
                                                : EMBED_CALL(cli_command_line_table.launch_arg, CliCommandLineCfg,
                                                             .launch = args->launch, .at = at - 2u);
        if (word_text[0] != '\0')
        {
            mmgr_line_put(args->out, (args->out->at > start) ? " " : "");
            mmgr_line_put(args->out, word_text);
        }
    }
}

// What one call of run_window works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliReachAnswer answer;
} CliRunWindowCell;

// run_window, working in `cell`
static void run_window_with(const CommandLineRunCtx *args, CliRunWindowCell *cell)
{
    const char *named = args->named;
    const char *menu = args->menu;
    const char *command = args->command;
    const char *const *arguments = args->request;
    unsigned int count = args->count;
    VerbaLinea err_msg = {args->scratch->msg_buf, sizeof(args->scratch->msg_buf), 0ULL};
    char found_text[CLI_PATH_MAX_LEN];
    const int found = (named != NULL) ? EMBED_CALL(cli_command_line_named.tree, CliCommandLineNamedCfg, .named = named,
                                                   .root = found_text, .err_msg = &err_msg)
                                      : EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = found_text);
    err_msg.at = 0ULL;
    if (command[0] != '\0')
    {
        const int requested = EMBED_CALL(cli_reach_menu.request, CliReachMenuCfg, .root = found ? found_text : NULL,
                                         .menu = menu, .command = command, .request = arguments, .count = count,
                                         .answer = &cell->answer, .err_msg = &err_msg);
        if (requested == 0)
        {
            EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx,
                       .text = args->scratch->msg_buf, .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
            EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_WRONG);
            return;
        }
        if (requested > 0)
        {
            const int answered = cell->answer.text[0] != '\0';
            if (answered && cell->answer.done)
            {
                EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = cell->answer.text);
            }
            if (answered && !cell->answer.done)
            {
                EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx, .text = cell->answer.text);
            }
            EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome,
                       .code = cell->answer.done ? 0 : CLI_WRONG);
            return;
        }
    }
    if (EMBED_CALL(cli_at_terminal_command.runs, CliAtTerminalCommandCfg, .command = command))
    {
        if (!found && !EMBED_CALL(cli_path_capacity_internal.folder_current, CliPathCapacityCtx, .path_out = found_text,
                                  .capacity_bytes = sizeof(found_text)))
        {
            EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                       .text = cli_message("command-line-programs.impero-finds-no-folder"));
            EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_WRONG);
            return;
        }
        PlatformText out;
        platform_text_begun(&out, CLI_RUN_OUT_CAPACITY, platform_place_g_cli_command_line_owner,
                            PLATFORM_TIER_TEMPORARY);
        err_msg.at = 0ULL;
        const int run_result =
            EMBED_CALL(cli_at_terminal_command.run, CliAtTerminalCommandCfg, .root = found_text, .command = command,
                       .request = arguments, .count = count, .out = &out.line, .err_msg = &err_msg);
        if (!run_result)
        {
            EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx,
                       .text = args->scratch->msg_buf, .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        }
        if (run_result && mmgr_line_ok(&out.line) && (platform_text_size(&out) > 0ULL))
        {
            EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = out.cell,
                       .size = platform_text_size(&out));
        }
        platform_text_ended(&out);
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = run_result ? 0 : CLI_WRONG);
        return;
    }
    char root_text[CLI_PATH_MAX_LEN];
    err_msg.at = 0ULL;
    if ((named != NULL) && !EMBED_CALL(cli_command_line_named.tree, CliCommandLineNamedCfg, .named = named,
                                       .root = root_text, .err_msg = &err_msg))
    {
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx,
                   .text = args->scratch->msg_buf, .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_NO_CODE);
        return;
    }
    EMBED_CALL(run_launch, CommandLineRunCtx, .outcome = args->outcome, .root = (named != NULL) ? root_text : NULL,
               .menu = menu, .command = command, .request = arguments, .count = count);
}

// the window that a command of its menus opens. The command goes to a window open on the tree, which runs the command
// itself, as reach.h specifies. Else it runs here where the terminal can do it, as at_terminal.h specifies. Else the
// window opens to run it
static void run_window(const CommandLineRunCtx *args)
{
    CliRunWindowCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_command_line_owner);
    if (cell == NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    run_window_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_command_line_owner);
}

// the help written to the output, its spaces at the end not
static void run_help(void)
{
    PlatformText help;
    platform_text_begun(&help, CLI_RUN_HELP_CAPACITY, platform_place_g_cli_command_line_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(cli_command_line_out_err_msg_shell_internal.help, CliCommandLineOutErrMsgShellCtx, .out = &help.line);
    const unsigned long long size = mmgr_line_ok(&help.line) ? platform_text_size(&help) : 0ULL;
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = help.cell,
               .size = (help.cell != NULL) ? EMBED_CALL(cli_text_size_byte.trimmed_end, CliTextSizeByteCfg,
                                                        .text = help.cell, .size = size)
                                           : 0ULL);
    platform_text_ended(&help);
}

// What one call of run_menus works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliItem item;
    char chain[CLI_LABEL_MAX_LEN * 4u];
} CliRunMenusCell;

// run_menus, working in `cell`
EMBED_INLINE void run_menus_with(const CommandLineRunCtx *args, CliRunMenusCell *cell)
{
    const char *named = args->named;
    const char *const *words = args->words;
    unsigned int count = args->count;
    const char *const first = words[0];
    if ((cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "list", .cap = CLI_POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "show", .cap = CLI_POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "bridge", .cap = CLI_POOL_BYTES})))
    {
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome,
                   .code = EMBED_CALL(cli_command_line_words_count_internal.console, CliCommandLineWordsCountCtx,
                                      .command = first, .named = named, .words = words + 1, .count = count - 1u));
        return;
    }
    unsigned int menu = 0u;
    VerbaLinea err_msg = {args->scratch->msg_buf, sizeof(args->scratch->msg_buf), 0ULL};
    if (!EMBED_CALL(cli_commands_word.menu_by_name, CliCommandsWordCfg, .word_text = first, .menu_pointer = &menu))
    {
        char file_text[CLI_PATH_MAX_LEN * 2u];
        VerbaLinea file = {file_text, sizeof(file_text), 0ULL};
        const int named_file = EMBED_CALL(cli_command_line_out_internal.file_word, CliCommandLineOutCtx, .named = named,
                                          .word_text = first, .out = &file, .err_msg = &err_msg);
        if (named_file > 0)
        {
            (void)mmgr_line_finish(&file);
            const char *const opened[1] = {file_text};
            EMBED_CALL(run_window, CommandLineRunCtx, .scratch = args->scratch, .outcome = args->outcome,
                       .named = named, .menu = "go", .command = "file", .request = opened, .count = 1u);
            return;
        }
        if (named_file == 0)
        {
            EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx,
                       .text = args->scratch->msg_buf, .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
            EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_NO_CODE);
            return;
        }
        VerbaLinea line = {args->scratch->msg_buf, sizeof(args->scratch->msg_buf), 0ULL};
        cli_message_put(&(CliMessageCfg){.id = "command-line-run.impero-takes-no-imp",
                                         .out = &line,
                                         .names = (const char *const[]){"first"},
                                         .values = (const char *const[]){first},
                                         .count = 1u});
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx,
                   .text = args->scratch->msg_buf, .size = mmgr_line_ok(&line) ? line.at : 0ULL);
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_WRONG);
        return;
    }
    if (count < 2u)
    {
        char root_text[CLI_PATH_MAX_LEN];
        const int has_root = EMBED_CALL(cli_command_line_named.tree, CliCommandLineNamedCfg, .named = named,
                                        .root = root_text, .err_msg = &err_msg);
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome,
                   .code = EMBED_CALL(cli_command_line_word_internal.menu_lines, CliCommandLineWordCtx,
                                      .root = has_root ? root_text : NULL, .menu = menu));
        return;
    }
    char word_text[CLI_LABEL_MAX_LEN];
    EMBED_CALL(cli_commands_menu_word.menu_word, CliCommandsMenuWordCfg, .menu = menu, .word_out = word_text);
    if (EMBED_CALL(cli_commands_menu.menu_command, CliCommandsMenuCfg, .menu = menu, .word_text = words[1],
                   .item = &cell->item))
    {
        // the chain walked down the tree: each word after names a node among the rows under the node before, while that
        // node has rows. The chain's commands join by dots, and the words after it are the command's own
        VerbaLinea chain = {cell->chain, sizeof(cell->chain), 0ULL};
        mmgr_line_put(&chain, cell->item.command);
        unsigned int used = 2u;
        int console = cell->item.console;
        while ((used < count) && (cell->item.list != 0u))
        {
            const unsigned int rows = cell->item.list;
            if (!EMBED_CALL(cli_commands_menu.item_command, CliCommandsMenuCfg, .list = rows, .word_text = words[used],
                            .item = &cell->item))
            {
                break;
            }
            mmgr_line_ch(&chain, '.');
            mmgr_line_put(&chain, cell->item.command);
            console = console || cell->item.console;
            used += 1u;
        }
        // a setting whose every key under its chain is its own takes the next word as the rest of the key
        if (cell->item.setting && cell->item.each && (used < count))
        {
            mmgr_line_ch(&chain, '.');
            mmgr_line_put(&chain, words[used]);
            used += 1u;
        }
        (void)mmgr_line_finish(&chain);
        // a chain that ends on a node with rows under it names no command. The call writes its rows out where no word
        // follows. It refuses the word that follows where none of them is it
        if (cell->item.list != 0u)
        {
            const unsigned int under_count = cli_rows_count(&(CliMenusCfg){.list = cell->item.list});
            CliItem *const under = cli_items_alloc(&(CliMenusCfg){.count = under_count});
            const unsigned int rows =
                (under != NULL)
                    ? cli_menu_rows(&(CliMenusCfg){.list = cell->item.list, .items = under, .capacity = under_count})
                    : 0u;
            // the command as `<word>.<chain>`, then the sentence that names it
            char command[CLI_PATH_MAX_LEN];
            VerbaLinea command_line = {command, sizeof(command), 0ULL};
            mmgr_line_put(&command_line, word_text);
            mmgr_line_ch(&command_line, '.');
            mmgr_line_put(&command_line, cell->chain);
            (void)mmgr_line_finish(&command_line);
            VerbaLinea line = {args->scratch->msg_buf, sizeof(args->scratch->msg_buf), 0ULL};
            cli_message_put(&(CliMessageCfg){
                .id = (used < count) ? "command-line-run.no-subcommand" : "command-line-run.expects-one-of",
                .out = &line,
                .names = (const char *const[]){"command", "word"},
                .values = (const char *const[]){command, (used < count) ? words[used] : ""},
                .count = 2u});
            for (unsigned int row = 0u; (used >= count) && (row < rows); row += 1u)
            {
                mmgr_line_put(&line, (row > 0u) ? ", " : "");
                mmgr_line_put(&line, under[row].command);
            }
            cli_items_release(&(CliMenusCfg){.items = under});
            EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx,
                       .text = args->scratch->msg_buf, .size = mmgr_line_ok(&line) ? line.at : 0ULL);
            EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_WRONG);
            return;
        }
        if (cell->item.setting)
        {
            EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome,
                       .code = EMBED_CALL(cli_command_line_words_count_internal.console_setting,
                                          CliCommandLineWordsCountCtx, .command = cell->chain, .named = named,
                                          .words = words + used, .count = count - used, .args_text = cell->item.args));
            return;
        }
        if (console)
        {
            EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome,
                       .code = EMBED_CALL(cli_command_line_words_count_internal.console, CliCommandLineWordsCountCtx,
                                          .command = cell->item.command, .named = named, .words = words + used,
                                          .count = count - used));
            return;
        }
        // a command that the window runs gets the words that it needs. Else the call refuses it here and never sends it
        // there
        if ((count - used) <
            EMBED_CALL(cli_commands_item.item_words_need, CliCommandsItemCfg, .item_read = &cell->item))
        {
            VerbaLinea line = {args->scratch->msg_buf, sizeof(args->scratch->msg_buf), 0ULL};
            mmgr_line_put(&line, word_text);
            mmgr_line_ch(&line, '.');
            mmgr_line_put(&line, cell->chain);
            mmgr_line_put(&line, " takes ");
            mmgr_line_put(&line, cell->item.args);
            EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx,
                       .text = args->scratch->msg_buf, .size = mmgr_line_ok(&line) ? line.at : 0ULL);
            EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_WRONG);
            return;
        }
        EMBED_CALL(run_window, CommandLineRunCtx, .scratch = args->scratch, .outcome = args->outcome, .named = named,
                   .menu = word_text, .command = cell->chain, .request = words + used, .count = count - used);
        return;
    }
    char group[1][CLI_LABEL_MAX_LEN];
    if (cellul.eq(&(CatenaFinitaCfg){.src = word_text, .other = "run", .cap = CLI_POOL_BYTES}))
    {
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome,
                   .code = EMBED_CALL(cli_command_line_words_count_internal.console, CliCommandLineWordsCountCtx,
                                      .command = "start", .named = named, .words = words + 1, .count = count - 1u));
        return;
    }
    if (EMBED_CALL(cli_commands_menu_groups.menu_groups, CliCommandsMenuGroupsCfg, .menu = menu, .groups = group,
                   .capacity = 1u) > 0u)
    {
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome,
                   .code =
                       EMBED_CALL(cli_command_line_words_count_menu_internal.menu_job, CliCommandLineWordsCountMenuCtx,
                                  .named = named, .menu = menu, .words = words + 1, .count = count - 1u));
        return;
    }
    char title[CLI_LABEL_MAX_LEN];
    EMBED_CALL(cli_commands_menu_title.menu_title, CliCommandsMenuTitleCfg, .menu = menu, .title = title);
    VerbaLinea line = {args->scratch->msg_buf, sizeof(args->scratch->msg_buf), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "command-line-run.no-imp-names-what",
                                     .out = &line,
                                     .names = (const char *const[]){"title", "words", "first"},
                                     .values = (const char *const[]){title, words[1], first},
                                     .count = 3u});
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = args->scratch->msg_buf,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_WRONG);
}

// the words run as the menus run them; the words before the menus were the command line's, and each still names what it
// named
EMBED_INLINE void run_menus(const CommandLineRunCtx *args)
{
    CliRunMenusCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_command_line_owner);
    if (cell == NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    run_menus_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_command_line_owner);
}

// the words that the command line runs before the menus: the help, the completions, and the words after a menu. Also
// the version and the programs of their own. 1 where `first` is one of them, with the outcome made, else 0
EMBED_INLINE int run_own(const CommandLineRunCtx *args)
{
    const char *named = args->named;
    const char *const *words = args->words;
    unsigned int count = args->count;
    const char *const first = words[0];
    if ((cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "-h", .cap = CLI_POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "--help", .cap = CLI_POOL_BYTES})) ||
        ((cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "help", .cap = CLI_POOL_BYTES})) && (count == 1u)))
    {
        run_help();
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = 0);
        return 1;
    }
    if ((cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "--completions", .cap = CLI_POOL_BYTES})) ||
        (cellul.starts(&(CatenaFinitaCfg){.src = first, .other = "--completions=", .cap = CLI_POOL_BYTES})))
    {
        const char *shell;
        if (first[13] == '=')
        {
            shell = first + 14;
        }
        else if (count > 1u)
        {
            shell = words[1];
        }
        else
        {
            shell = "";
        }
        char script_text[1u << 14u];
        VerbaLinea script = {script_text, sizeof(script_text), 0ULL};
        VerbaLinea err_msg = {args->scratch->msg_buf, sizeof(args->scratch->msg_buf), 0ULL};
        if (!EMBED_CALL(cli_command_line_out_err_msg_shell_internal.completions, CliCommandLineOutErrMsgShellCtx,
                        .shell = shell, .out = &script, .err_msg = &err_msg))
        {
            EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx,
                       .text = args->scratch->msg_buf, .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
            EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_WRONG);
            return 1;
        }
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = script_text,
                   .length = mmgr_line_ok(&script) ? script.at : 0ULL);
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = 0);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "__words", .cap = CLI_POOL_BYTES}))
    {
        EMBED_CALL(cli_command_line_named_internal.next_words, CliCommandLineNamedCtx, .named = named,
                   .menu_word = (count > 1u) ? words[1] : "");
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = 0);
        return 1;
    }
    if ((cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "--version", .cap = CLI_POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "-V", .cap = CLI_POOL_BYTES})))
    {
        EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = "imp " CLI_VERSION);
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = 0);
        return 1;
    }
    int code = 0;
    if (EMBED_CALL(cli_command_line_words_internal.line_program, CliCommandLineWordsCtx, .first = first, .named = named,
                   .words = words, .count = count, .code = &code))
    {
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = code);
        return 1;
    }
    return 0;
}

// cli_command_line_run, with its scratch texts in the cell `scratch`
static void cli_command_line_run_with(const CliCommandLineInputCfg *args, CliRunScratch *scratch)
{
    const char *named = NULL;
    unsigned int words = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const char *const word_text = args->supplied[at];
        if (cellul.eq(&(CatenaFinitaCfg){.src = word_text, .other = "--", .cap = CLI_POOL_BYTES}))
        {
            for (; (at < args->count) && (words < CLI_LAUNCH_ARGS); at += 1u)
            {
                scratch->words[words] = args->supplied[at];
                words += 1u;
            }
            break;
        }
        if (cellul.eq(&(CatenaFinitaCfg){.src = word_text, .other = "--root", .cap = CLI_POOL_BYTES}))
        {
            if (at + 1u >= args->count)
            {
                EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                           .text = cli_message("command-line-run.root-needs-folder"));
                EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_WRONG);
                return;
            }
            at += 1u;
            named = args->supplied[at];
        }
        else if (cellul.starts(&(CatenaFinitaCfg){.src = word_text, .other = "--root=", .cap = CLI_POOL_BYTES}))
        {
            named = word_text + 7;
        }
        else if (words < CLI_LAUNCH_ARGS)
        {
            scratch->words[words] = word_text;
            words += 1u;
        }
    }
    VerbaLinea err_msg = {scratch->msg_buf, sizeof(scratch->msg_buf), 0ULL};
    if (!EMBED_CALL(cli_commands.read, CliCommandsCfg, .err_msg = &err_msg))
    {
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = scratch->msg_buf,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_NO_CODE);
        return;
    }
    if (words == 0u)
    {
        if (named != NULL)
        {
            EMBED_CALL(run_window, CommandLineRunCtx, .scratch = scratch, .outcome = args->outcome, .named = named,
                       .menu = "", .command = "", .request = NULL, .count = 0u);
            return;
        }
        run_help();
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = 0);
        return;
    }
    if (EMBED_CALL(run_own, CommandLineRunCtx, .scratch = scratch, .outcome = args->outcome, .named = named,
                   .words = scratch->words, .count = words))
    {
        return;
    }
    // the first run at a terminal asks whether errors file on their own, where the installer did not ask. A run that
    // answers it itself asks nothing
    if ((words < 2u) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = scratch->words[1], .other = "auto-report", .cap = CLI_POOL_BYTES})))
    {
        cli_report_prompt_once();
    }
    EMBED_CALL(run_menus, CommandLineRunCtx, .scratch = scratch, .outcome = args->outcome, .named = named,
               .words = scratch->words, .count = words);
}

void cli_command_line_run(const CliCommandLineInputCfg *args)
{
    CliRunScratch *const scratch = g_platform_guard->temporary_buf_alloc(sizeof(*scratch), g_cli_command_line_owner);
    // where the cells cannot meet the call, it ends the run as a step that could not start
    if (scratch == NULL)
    {
        EMBED_CALL(run_exit, CommandLineRunCtx, .outcome = args->outcome, .code = CLI_NO_CODE);
        return;
    }
    // the cell starts zero, as the statics did
    memor.set(&(MemoriaCfg){.dst = scratch, .val = 0, .bytes = sizeof(*scratch)});
    cli_command_line_run_with(args, scratch);
    g_platform_guard->buf_release(scratch, g_cli_command_line_owner);
}
