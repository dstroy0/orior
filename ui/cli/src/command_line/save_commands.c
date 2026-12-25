// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// save_commands.c: the save of the views to their files, by Save, Save All and auto save, with the settings of the
// three. A save that the reader asks for makes the text ready first. Auto save writes each text as it is
#include "save_commands.h"

#include "tab_commands.h"

#include "../code/line_history.h"
#include "../editor/history.h"
#include "../editor/view_tidy.h"
#include "../notebooks/notebook_cells.h"
#include "../preview/preview.h"
#include "../toolchains/format.h"

#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

static CliSaveSettings s_settings = {.autosave_ms = CLI_SAVE_REST_MS};

// whether a save ran that the view did not draw yet
static int s_saved;

static int save_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

void cli_save_commands_begin(void)
{
    s_settings = (CliSaveSettings){.autosave_ms = CLI_SAVE_REST_MS, .edited_ms = s_settings.edited_ms};
}

const CliSaveSettings *cli_save_commands_settings(void)
{
    return &s_settings;
}

// the rest that the text `value` gives in whole seconds, in milliseconds. A text that is no number, or 0, gives the
// rest of no setting
static unsigned long long save_rest(const char *value)
{
    const unsigned long long size = (value != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = value, .cap = 32ULL}) : 0ULL;
    unsigned long long end = 0ULL;
    const unsigned long long seconds = (size != 0ULL) ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = value,
                                                                   .at = 0ULL, .size = size, .end = &end)
                                                      : 0ULL;
    const int given = (size != 0ULL) && (end == size) && (seconds != 0ULL) && (seconds < (1ULL << 32u));
    return given ? seconds * 1000ULL : CLI_SAVE_REST_MS;
}

int cli_save_commands_setting(const char *key, const char *value)
{
    if (save_is(key, "auto-save-delay"))
    {
        s_settings.autosave_ms = save_rest(value);
        return 1;
    }
    int *const setting = save_is(key, "autosave")         ? &s_settings.autosave
                         : save_is(key, "format-on-save") ? &s_settings.format_on_save
                         : save_is(key, "trim")           ? &s_settings.trim
                         : save_is(key, "final-newline")  ? &s_settings.final_newline
                                                          : NULL;
    if (setting == NULL)
    {
        return 0;
    }
    *setting = (value != NULL) && (save_is(value, "true") || save_is(value, "on"));
    return 1;
}

// the text of `err_msg`, or the text `other` where it has none, as the notice of a refusal. Always 0
static int save_refused(VerbaLinea *err_msg, const char *why, const char *other)
{
    const int said = mmgr_line_finish(err_msg) != 0ULL;
    notice_post(&(NoticesCfg){.text = said ? why : other, .failed = 1});
    return 0;
}

// The text of the model written over the whole text of the view under the key `context`, as one step that undo takes
// back. The replacement goes from the first line to the end of the last line
static void save_notebook_put(const EachTextLengthCfg *args)
{
    const char *const key = args->context;
    DocumentMarks marks;
    if (!document_marks(key, &marks))
    {
        return;
    }
    const unsigned long long last = (marks.lines > 0ULL) ? marks.lines - 1ULL : 0ULL;
    unsigned long long units = 0ULL;
    (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = key, .line = last, .count = &units,
                     .dst = NULL, .capacity = 0ULL, .from = 0ULL);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                     .input = &(ViewInput){.type = VIEW_REPLACE,
                                           .text = args->text,
                                           .length = args->length,
                                           .from = (Position){0ULL, 0ULL},
                                           .to = (Position){last, units}},
                     .err_msg = &err_msg);
}

int cli_save_commands_notebook(const char *key)
{
    if (!EMBED_CALL(cli_notebook_cells_save.dirty, CliNotebookCellsSaveCfg, .key = key))
    {
        return 1;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // the key of the view outlives the call, as the callback reads it as its context
    return EMBED_CALL(cli_notebook_cells_save.save, CliNotebookCellsSaveCfg, .key = key, .err_msg = &err_msg,
                      .each = save_notebook_put, .context = (void *)(embed_word)key) ||
           save_refused(&err_msg, why, key);
}

// The text of the view under `key` made ready for the file `full` as the settings ask. A failure goes to a notice, and
// the save goes on. In Markdown two spaces at the end of a line break the line, and thus they stay
static void save_tidy(const char *key, const char *full)
{
    char language[NAME_MAX_LEN];
    char program[NAME_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int known = EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = full, .id = language);
    if (s_settings.format_on_save && known &&
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = language, .program = program) &&
        !EMBED_CALL(cli_view_format_table.format, CliViewFormatCfg, .key = key, .full = full, .language = language,
                    .err_msg = &err_msg))
    {
        (void)save_refused(&err_msg, why, command_line_message("window-notice.cannot-format"));
        err_msg.at = 0ULL;
    }
    const int trim = s_settings.trim && !(known && save_is(language, "markdown"));
    if ((trim || s_settings.final_newline) &&
        !EMBED_CALL(cli_view_tidy_table.tidy, CliViewTidyCfg, .key = key, .trim = trim,
                    .final_newline = s_settings.final_newline, .err_msg = &err_msg))
    {
        (void)save_refused(&err_msg, why, command_line_message("window-notice.cannot-clean-up"));
    }
}

// The view `at` written to its file, whose close then waits no more. Local History keeps the file as it is before the
// write and after it. A save is a break for the notices in the queue. 1, or 0 with a notice where the write fails
static int save_view(unsigned int at, int rested)
{
    char key[NAME_MAX_LEN];
    char relative[PATH_MAX_LEN];
    const char *const root = command_line_root();
    if (!editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) ||
        !view_path_at(&(ViewAtCfg){.at = at, .path_out = relative}) || (root == NULL) ||
        (EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = relative) == CLI_PREVIEW_PDF))
    {
        // a PDF file shows its pages, and its view has no text to save
        return 1;
    }
    s_saved = 1;
    // Git Blame reads the saved file again at the next step
    cli_line_history_stale();
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = relative, .joined = full);
    view_closing_set(&(ViewAtCfg){.at = at, .closing = 0});
    // the text of an open notebook goes into the view first, and a text that cannot go stops the save
    if (!cli_save_commands_notebook(key))
    {
        return 0;
    }
    if (!rested)
    {
        save_tidy(key, full);
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned long long before_size = 0ULL;
    unsigned char *const before = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                             .size_pointer = &before_size, .owner = g_view_owner);
    const int written = EMBED_CALL(view_save_table.save, ViewSaveCfg, .key = key, .full = full, .err_msg = &err_msg);
    if (written)
    {
        command_line_notices_break();
        unsigned long long size = 0ULL;
        unsigned char *const after = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                .size_pointer = &size, .owner = g_view_owner);
        if (after != NULL)
        {
            // a history that cannot keep the file does not fail the save
            char history_why[ERR_MSG_MAX_LEN];
            VerbaLinea history_msg = {history_why, sizeof(history_why), 0ULL};
            (void)EMBED_CALL(cli_history_before.save, CliHistoryBeforeCfg, .root = root, .path = relative,
                             .before = (const char *)before, .before_size = before_size, .text = (const char *)after,
                             .size = size, .err_msg = &history_msg);
        }
        g_platform_guard->buf_release(after, g_view_owner);
    }
    g_platform_guard->buf_release(before, g_view_owner);
    return written || save_refused(&err_msg, why, command_line_message("window-notice.cannot-save-file"));
}

int cli_save_commands_all(int rested)
{
    const unsigned int count = editor_view_count();
    char key[NAME_MAX_LEN];
    int done = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) && cli_tab_commands_changed(key) &&
            !save_view(at, rested))
        {
            done = 0;
        }
    }
    return done;
}

void cli_save_commands_edited(unsigned long long now_ms)
{
    s_settings.edited_ms = now_ms;
}

void cli_save_commands_step(unsigned long long now_ms)
{
    if (s_settings.autosave && (s_settings.edited_ms != 0ULL) &&
        ((now_ms - s_settings.edited_ms) >= s_settings.autosave_ms))
    {
        s_settings.edited_ms = 0ULL;
        (void)cli_save_commands_all(1);
    }
}

void cli_save_commands_left(void)
{
    if (s_settings.autosave)
    {
        s_settings.edited_ms = 0ULL;
        (void)cli_save_commands_all(0);
    }
}

int cli_save_commands_saved_taken(void)
{
    const int saved = s_saved;
    s_saved = 0;
    return saved;
}

int cli_save_commands_command(const CliViewCommandsCfg *args)
{
    if (save_is(args->name, "save-all"))
    {
        *args->ran_out = cli_save_commands_all(0);
        return 1;
    }
    if (!save_is(args->name, "save"))
    {
        return 0;
    }
    // the view on display is among the views where it is not negative
    const int displayed = editor_view_displayed();
    if (displayed < 0)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("editor.no-file"), .failed = 1});
        *args->ran_out = 0;
        return 1;
    }
    *args->ran_out = save_view((unsigned int)displayed, 0);
    return 1;
}
