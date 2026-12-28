// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// notebook_commands.c: the commands of a tab that is a notebook. The menu of a cell knows its own commands, and gets
// each name that is not Open As or the kernel
#include "notebook_commands.h"

#include "place_commands.h"
#include "save_commands.h"
#include "tab_commands.h"
#include "view_opens.h"

#include "../notebooks/notebook_cells.h"
#include "../notebooks/notebook_edit.h"
#include "../notebooks/notebook_kernel.h"

#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "base/system_calls/command_line_base.h"
#include "base/system_calls/system_calls.h"
#include "program/command_line/command_line.h"
#include "program/program_names.h"
#include "text/document/document.h"
#include "text/messages/messages.h"
#include "text/text.h"

static int s_shown;
static unsigned int s_width;

// what the open of a notebook reads from the text of its view
typedef struct
{
    const char *key;
    const char *path;
    VerbaLinea *err_msg;
    int opened;
} NotebookOpen;

static int notebook_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the text of `err_msg` as the notice of a refusal, or `other` where it is empty. Always 0
static int notebook_refused(VerbaLinea *err_msg, const char *why, const char *other)
{
    const int known = mmgr_line_finish(err_msg) != 0ULL;
    notice_post(&(NoticesCfg){.text = known ? why : other, .failed = 1});
    return 0;
}

static int notebook_not_opened(void)
{
    notice_post(&(NoticesCfg){.text = command_line_message("window-notice.cannot-open-file"), .failed = 1});
    return 0;
}

// the question for the words of the command, which keeps the word that it has
static int notebook_asked(const CliViewCommandsCfg *args)
{
    return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name,
                      .given = (args->count != 0u) ? args->words[0] : EMBED_NULL);
}

static int notebook_modeled(const char *key)
{
    return EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = key);
}

// the key of the view on display into `key`, empty where no view is on display
static void notebook_displayed(char key[NAME_MAX_LEN])
{
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    if ((displayed < 0) || !editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}))
    {
        key[0] = '\0';
    }
}

// ---- reddo ----

// the program reddo into `path`: the one in the folder of this program, or else the first on the PATH. 1, or 0 where
// the machine has none
static int reddo_program(char path[PATH_MAX_LEN])
{
    static const char *const s_names[1u] = {"reddo"};
    char own[PATH_MAX_LEN];
    char beside[PATH_MAX_LEN];
    if (EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = own,
                   .capacity_bytes = EMBED_SIZEOF(own)) &&
        EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = own, .out = beside) &&
        EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = beside, .names = s_names, .count = 1u,
                   .path = path))
    {
        return 1;
    }
    unsigned int count = 0u;
    char (*const folders)[PATH_MAX_LEN] = toolchains_path_allocated(&count, g_notebook_open_owner);
    int found = 0;
    for (unsigned int at = 0u; !found && (at < count); at += 1u)
    {
        found = EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = folders[at], .names = s_names,
                           .count = 1u, .path = path);
    }
    g_platform_guard->buf_release(folders, g_notebook_open_owner);
    return found;
}

// reddo started on the file `path` of the tree, at the width of the window of tab. 1, or 0 with a notice
static int reddo_started(const char *path)
{
    const char *const root = command_line_root();
    char program[PATH_MAX_LEN];
    char pixels[16];
    VerbaLinea wide = mmgr_line_over(pixels, EMBED_SIZEOF(pixels));
    mmgr_line_decimal(&wide, s_width, 1u);
    (void)mmgr_line_finish(&wide);
    const PlatformSetting settings[2u] = {{PROGRAM_SHARED_SETTING "_ROOT", root},
                                          {PROGRAM_SHARED_SETTING "_REDDO_WIDTH", pixels}};
    const char *const words[3u] = {program, path, EMBED_NULL};
    unsigned int id = 0u;
    // reddo starts outside the job of tab, which ends each process in it. Thus reddo runs on after tab lets it go
    const int started = (root != EMBED_NULL) && reddo_program(program) &&
                        EMBED_CALL(words_id_internal.started_outside, WordsIdCtx, .words = words, .id = &id,
                                   .settings = settings, .count = (s_width != 0u) ? 2u : 1u);
    return started || notebook_not_opened();
}

// ---- Open As ----

// The file `path` of the tree in a tab of its own. A far file waits for its text, and the window opens it as the text
// comes
static void notebook_tab_opened(const char *path)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_place_commands_left();
    const int opened =
        view_file_open(command_line_root(), path, CLI_VIEW_OPENS_ROWS, CLI_VIEW_OPENS_COLUMNS, EMBED_NULL, &err_msg);
    if (opened == VIEW_FILE_WAITS)
    {
        (void)cli_view_opens_file(path);
    }
    else if (opened >= 0)
    {
        cli_place_commands_came();
        s_shown = 1;
    }
}

static void notebook_text_opened(const EachTextLengthCfg *args)
{
    NotebookOpen *const open = args->context;
    open->opened = EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = open->key,
                              .path = open->path, .text = args->text, .size = args->length, .err_msg = open->err_msg);
}

// The view under `key` as a notebook, from its text. 1, or 0 with a notice where the text reads as no notebook. The
// view then stays as text
static int notebook_opened(const char *key, const char *path)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    NotebookOpen open = {key, path, &err_msg, 0};
    const int read =
        EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = notebook_text_opened, .context = &open);
    return (read && open.opened) ||
           notebook_refused(&err_msg, why, command_line_message("window-notice.cannot-open-file"));
}

// the view under `key` as text again. The cells go into its text first, and where they do not, the notebook stays. 1,
// or 0 with a notice
static int notebook_closed(const char *key)
{
    if (!cli_save_commands_notebook(key))
    {
        return 0;
    }
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = key);
    return 1;
}

// The words are the key of a tab or the path of a file, then `text`, `notebook`, `skeleton` or `game`. With one word
// the tab becomes a notebook, or text where it is a notebook. A file that no tab has opens in a tab first
static int notebook_open_as(const CliViewCommandsCfg *args)
{
    const char *const kind = (args->count > 1u) ? args->words[1] : "";
    const int skeleton = notebook_is(kind, "skeleton") || notebook_is(kind, "game");
    if ((kind[0] != '\0') && !skeleton && !notebook_is(kind, "notebook") && !notebook_is(kind, "text"))
    {
        return notebook_asked(args);
    }
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    if (!editor_view_key(&(ViewAtCfg){.at = cli_tab_commands_at(args->words[0]), .key_out = key}))
    {
        VerbaLinea line = {key, EMBED_SIZEOF(key), 0ULL};
        mmgr_line_put(&line, VIEW_KEY_HEAD);
        mmgr_line_put(&line, args->words[0]);
        if (mmgr_line_finish(&line) == 0ULL)
        {
            return notebook_not_opened();
        }
        if (cli_tab_commands_at(key) >= editor_view_count())
        {
            notebook_tab_opened(args->words[0]);
        }
    }
    const unsigned int at = cli_tab_commands_at(key);
    if ((at >= editor_view_count()) || !view_path_at(&(ViewAtCfg){.at = at, .path_out = path}))
    {
        return notebook_not_opened();
    }
    // the tab is a notebook or text, one of the two at a time. A skeleton or a game also opens in reddo
    const int modeled = notebook_modeled(key);
    const int notebook = (kind[0] != '\0') ? notebook_is(kind, "notebook") : !modeled;
    int done = 1;
    if (notebook != modeled)
    {
        done = notebook ? notebook_opened(key, path) : notebook_closed(key);
    }
    done = done && (!skeleton || reddo_started(path));
    // the tabs are fewer than an int counts
    if ((int)at != editor_view_displayed())
    {
        view_show(&(ViewAtCfg){.at = at});
    }
    s_shown = 1;
    return done;
}

// ---- the kernel and the cells ----

// the kernel that the word names for the notebook on display
static int notebook_kernel(const CliViewCommandsCfg *args)
{
    char key[NAME_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    notebook_displayed(key);
    return EMBED_CALL(cli_notebook_kernel_pick.pick, CliNotebookKernelPickCfg, .key = key, .name = args->words[0],
                      .err_msg = &err_msg) ||
           notebook_refused(&err_msg, why, args->name);
}

// the number that the word `at` gives, from 0, or CLI_NOTEBOOK_NONE where the word is not there or counts nothing
static unsigned int notebook_number(const CliViewCommandsCfg *args, unsigned int at)
{
    const char *const word = (at < args->count) ? args->words[at] : "";
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = word, .at = 0ULL, .size = size, .end = &end);
    // a number under CLI_NOTEBOOK_NONE fits an unsigned int
    return ((size == 0ULL) || (end != size) || (number == 0ULL) || (number > CLI_NOTEBOOK_NONE))
               ? CLI_NOTEBOOK_NONE
               : (unsigned int)number - 1u;
}

// the commands of the kernel, and the one that adds a cell. The menu of a cell knows none of these
static const char *const s_kernel_commands[] = {"notebook-add",     "notebook-interrupt",
                                                "notebook-restart", "notebook-restart-run-all",
                                                "notebook-run-all", "notebook-stop"};

static int notebook_kernel_named(const char *name)
{
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_kernel_commands) / EMBED_SIZEOF(s_kernel_commands[0]); at += 1u)
    {
        if (notebook_is(name, s_kernel_commands[at]))
        {
            return 1;
        }
    }
    return 0;
}

// the notice of the message `id`, which names the notebook under `key`. Always 0
static int notebook_missing(const char *id, const char *key)
{
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = &line,
                                           .names = (const char *const[]){"key"},
                                           .values = (const char *const[]){key},
                                           .count = 1u});
    return notebook_refused(&line, said, key);
}

// A command of the kernel of the notebook under `key`, or a cell added after `cell`. A restart and a run post their own
// notices where they fail
static int notebook_kernel_ran(const char *name, const char *key, unsigned int cell)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!notebook_modeled(key))
    {
        return notebook_missing("notebook-cells.no-notebook-open-under", key);
    }
    if (notebook_is(name, "notebook-add"))
    {
        return EMBED_CALL(cli_notebook_edit_cell.add, CliNotebookEditCellCfg, .key = key, .cell = cell,
                          .type = CLI_NOTEBOOK_CODE);
    }
    if (notebook_is(name, "notebook-interrupt"))
    {
        return EMBED_CALL(cli_notebook_kernel_stop.interrupt, CliNotebookKernelStopCfg, .key = key,
                          .err_msg = &err_msg) ||
               notebook_refused(&err_msg, why, name);
    }
    if (notebook_is(name, "notebook-restart"))
    {
        return EMBED_CALL(cli_notebook_kernel_stop.restart, CliNotebookKernelStopCfg, .key = key, .err_msg = &err_msg);
    }
    if (notebook_is(name, "notebook-restart-run-all"))
    {
        return EMBED_CALL(cli_notebook_kernel_run.restart_run_all, CliNotebookKernelRunCfg, .key = key,
                          .err_msg = &err_msg);
    }
    if (notebook_is(name, "notebook-run-all"))
    {
        return EMBED_CALL(cli_notebook_kernel_run.run_all, CliNotebookKernelRunCfg, .key = key, .err_msg = &err_msg);
    }
    return EMBED_CALL(cli_notebook_kernel_stop.stop, CliNotebookKernelStopCfg, .key = key, .err_msg = &err_msg) ||
           notebook_missing("notebook-kernel.no-kernel-runs", key);
}

// The command of a cell or of the kernel, for the notebook that the first word names or the one on display. The words
// after it are the cell and its output. With no word for the cell, the command acts on the cell whose menu opened last
static int notebook_cell(const CliViewCommandsCfg *args)
{
    char displayed[NAME_MAX_LEN];
    notebook_displayed(displayed);
    const char *const key = (args->count != 0u) ? args->words[0] : displayed;
    const unsigned int cell = notebook_number(args, 1u);
    if ((args->count > 1u) && (cell == CLI_NOTEBOOK_NONE))
    {
        return notebook_asked(args);
    }
    if (notebook_kernel_named(args->name))
    {
        return notebook_kernel_ran(args->name, key, cell);
    }
    return EMBED_CALL(cli_notebook_edit_menu.command, CliNotebookEditMenuCfg, .key = key, .cell = cell,
                      .output = notebook_number(args, 2u), .menu_word = args->name);
}

int cli_notebook_commands_command(const CliViewCommandsCfg *args)
{
    const int open_as = notebook_is(args->name, "tab-open-as");
    if (open_as || notebook_is(args->name, "notebook-kernel"))
    {
        *args->ran_out = (args->count == 0u) ? notebook_asked(args)
                         : open_as           ? notebook_open_as(args)
                                             : notebook_kernel(args);
        return 1;
    }
    if (EMBED_CALL(cli_notebook_edit_menu.named, CliNotebookEditMenuCfg, .menu_word = args->name) ||
        notebook_kernel_named(args->name))
    {
        *args->ran_out = notebook_cell(args);
        return 1;
    }
    return 0;
}

int cli_notebook_commands_shown_taken(void)
{
    const int shown = s_shown;
    s_shown = 0;
    return shown;
}

void cli_notebook_commands_width(unsigned int width)
{
    s_width = width;
}
