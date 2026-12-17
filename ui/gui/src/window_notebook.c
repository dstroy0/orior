// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_notebook.c: a tab's file as a notebook. The tab stays a view of the file's text, and the notebook's model
// opens under the same key. The notebook view shows over the editor while the tab with a model shows. A save puts the
// model's text into the view first, and the view writes the file as it writes any file. Open As Text puts the model's
// text into the view and closes the model
#include "../../../includes/messages/messages.h"
#include "../../cli/src/notebooks/notebook_cells.h"
#include "../../cli/src/notebooks/notebook_edit.h"
#include "../../cli/src/notebooks/notebook_kernel.h"
#include "notebook.h"
#include "window_internal.h"

// what the model's open reads from the text of the tab's view
typedef struct
{
    const char *key;
    const char *path;
    VerbaLinea *err_msg;
    int opened;
} WindowNotebookOpen;

// the text of the view, opened as the model under the view's key
static void window_notebook_text_opened(const CliEachTextLengthCfg *args)
{
    WindowNotebookOpen *const open = args->context;
    open->opened = EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = open->key,
                              .path = open->path, .text = args->text, .size = args->length, .err_msg = open->err_msg);
}

// The model's text written over the whole text of the view under the key `context`, as one step that undo takes back.
// The replacement runs from the first line to the last line's end
static void window_notebook_text_put(const CliEachTextLengthCfg *args)
{
    const char *const key = args->context;
    CliDocumentMarks marks;
    if (!cli_document_marks(key, &marks))
    {
        return;
    }
    const unsigned long long last = (marks.lines > 0ULL) ? marks.lines - 1ULL : 0ULL;
    unsigned long long units = 0ULL;
    (void)EMBED_CALL(cli_document_line.line_units, CliDocumentLineUnitsCfg, .key = key, .line = last, .count = &units,
                     .dst = NULL, .capacity = 0ULL, .from = 0ULL);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key,
                     .input = &(CliViewInput){.type = CLI_VIEW_REPLACE,
                                              .text = args->text,
                                              .length = args->length,
                                              .from = (CliPosition){0ULL, 0ULL},
                                              .to = (CliPosition){last, units}},
                     .err_msg = &err_msg);
}

// The text of the model under `key` put into its view where the model has changes the view does not hold. 1, or 0
// with a notice where the model's text could not go
int window_notebook_put(const GuiWindowCtx *args)
{
    if (!EMBED_CALL(cli_notebook_cells_save.dirty, CliNotebookCellsSaveCfg, .key = args->key))
    {
        return 1;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // the view's key outlives the call, as the callback reads it as its context
    if (!EMBED_CALL(cli_notebook_cells_save.save, CliNotebookCellsSaveCfg, .key = args->key, .err_msg = &err_msg,
                    .each = window_notebook_text_put, .context = (void *)(embed_word)args->key))
    {
        cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : args->key, .failed = 1});
        return 0;
    }
    return 1;
}

// whether the tab under `key` has changes not saved: in its text, or in the notebook open under its key
int window_tab_changed(const GuiWindowCtx *args)
{
    return EMBED_CALL(cli_view_table.modified, CliViewCfg, .key = args->key) ||
           EMBED_CALL(cli_notebook_cells_save.dirty, CliNotebookCellsSaveCfg, .key = args->key);
}

// The model under `key` closed with its view, as its tab closes. The model's changes go with it, as a tab's text
// changes go with the tab
void window_notebook_closed(const GuiWindowCtx *args)
{
    if (!EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = args->key))
    {
        return;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = gui_notebook_shown(), .other = args->key, .cap = CLI_NAME_MAX_LEN}) &&
        (g_window_work.open == &gui_notebook_table))
    {
        EMBED_CALL(gui_work.close, GuiWorkCfg, .work = &g_window_work, .frame = &args->window->frame);
    }
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = args->key);
}

// The step of the models, and the view that follows the tab on display. The notebook view opens over the tab whose
// key has a model, where no other view is over the editor. It closes where the tab on display has no model
void window_notebook_follow(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = NULL))
    {
        window->pending = 1;
    }
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const int modeled =
        (key != NULL) && EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = key);
    const int shown = g_window_work.open == &gui_notebook_table;
    const int same = shown && modeled &&
                     cellul.eq(&(CatenaFinitaCfg){.src = gui_notebook_shown(), .other = key, .cap = CLI_NAME_MAX_LEN});
    if (modeled && !same && ((g_window_work.open == NULL) || shown))
    {
        gui_notebook_show(key);
        EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &g_window_work, .table = &gui_notebook_table,
                   .frame = &window->frame);
        window->pending = 1;
    }
    else if (!modeled && shown)
    {
        EMBED_CALL(gui_work.close, GuiWorkCfg, .work = &g_window_work, .frame = &window->frame);
        window->pending = 1;
    }
}

// The tab under `key`, the file at `value` from the tree's top, opened as a notebook from its view's text: 1. A text
// that reads as no notebook stays as text, with why in a notice: 0
EMBED_INLINE int window_notebook_opened(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    WindowNotebookOpen open = {args->key, args->value, &err_msg, 0};
    const int read = EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = args->key,
                                .each = window_notebook_text_opened, .context = &open);
    if (!read || !open.opened)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.cannot-open-file"),
            .failed = 1});
        return 0;
    }
    return 1;
}

// Open As with `words`, `count` of them: the tab's key, then `text`, `notebook` or `skeleton`. With no second word the
// tab opens as a notebook, or as text where it is one. A key that no tab has is a file's path from the tree's top. Its
// view's key is the key, and the file opens in a tab first. 1 where the tab opened as asked, 2 where the command
// refused with a notice
EMBED_INLINE int window_notebook_open_as(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char key[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {key, sizeof(key), 0ULL};
    const unsigned int named = EMBED_CALL(window_tab_at, GuiWindowCtx, .name = args->words[0]);
    if (named >= cli_view_count())
    {
        mmgr_line_put(&line, CLI_VIEW_KEY_HEAD);
    }
    mmgr_line_put(&line, args->words[0]);
    (void)mmgr_line_finish(&line);
    // a file that no tab has opens in a tab of its own first
    if ((named >= cli_view_count()) && (EMBED_CALL(window_tab_at, GuiWindowCtx, .name = key) >= cli_view_count()))
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = args->words[0], .place = NULL);
    }
    const unsigned int at = EMBED_CALL(window_tab_at, GuiWindowCtx, .name = key);
    if ((at >= cli_view_count()) || !cli_view_path_at(&(CliViewAtCfg){.at = at, .path_out = path}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("window-notice.cannot-open-file"), .failed = 1});
        return 2;
    }
    const int modeled = EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = key);
    const int notebook =
        (args->count > 1u) ? EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "notebook") : !modeled;
    const int skeleton =
        (args->count > 1u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "skeleton");
    if ((args->count > 1u) && !notebook && !skeleton &&
        !EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "text"))
    {
        // a word that is none of them: the box of the words opens for a person, else a notice names the words it takes
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = args->name) ? 1 : 2;
    }
    // the tab is a skeleton, a notebook or text, and one of the three at a time
    int done = 1;
    if (notebook && !modeled)
    {
        done = EMBED_CALL(window_notebook_opened, GuiWindowCtx, .key = key, .value = path);
    }
    else if (!notebook && modeled)
    {
        done = EMBED_CALL(window_notebook_put, GuiWindowCtx, .key = key);
        if (done)
        {
            EMBED_CALL(window_notebook_closed, GuiWindowCtx, .window = window, .key = key);
            EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 1);
        }
    }
    // a notebook that keeps its model keeps the tab from the skeleton editor
    done = done && EMBED_CALL(window_skeleton_set, GuiWindowCtx, .window = window, .key = key,
                              .on = skeleton &&
                                    !EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = key));
    if ((int)at != cli_view_displayed())
    {
        EMBED_CALL(window_tab_show, GuiWindowCtx, .window = window, .at = at);
    }
    EMBED_CALL(window_notebook_follow, GuiWindowCtx, .window = window);
    EMBED_CALL(window_skeleton_follow, GuiWindowCtx, .window = window);
    return done ? 1 : 2;
}

// whether `name` is a notebook's command: Open As, or a row of a cell's menu or of the kernels' menu
int window_notebook_is(const GuiWindowCtx *args)
{
    return EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "tab-open-as") ||
           EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "notebook-kernel") ||
           EMBED_CALL(cli_notebook_edit_menu.named, CliNotebookEditMenuCfg, .menu_word = args->name);
}

// The notebook's command `name` with its `words`, `count` of them. Open As opens a tab as text or as a notebook. A row
// of a cell's menu runs with the notebook's key, and a row of the kernels' menu with the kernel's name. 1 where it ran,
// 2 where it refused with a notice
int window_notebook_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    window->pending = 1;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-open-as"))
    {
        return (args->count == 0u)
                   ? (EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name) ? 1 : 2)
                   : EMBED_CALL(window_notebook_open_as, GuiWindowCtx, .window = window, .name = name,
                                .words = args->words, .count = args->count);
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "notebook-kernel"))
    {
        if ((args->count != 0u) && EMBED_CALL(cli_notebook_kernel_pick.pick, CliNotebookKernelPickCfg,
                                              .key = gui_notebook_shown(), .name = args->words[0], .err_msg = &err_msg))
        {
            return 1;
        }
        cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : name, .failed = 1});
        return 2;
    }
    const char *const key = (args->count != 0u) ? args->words[0] : gui_notebook_shown();
    return EMBED_CALL(cli_notebook_edit_menu.command, CliNotebookEditMenuCfg, .key = key, .cell = CLI_NOTEBOOK_NONE,
                      .output = CLI_NOTEBOOK_NONE, .menu_word = name)
               ? 1
               : 2;
}
