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

// the milliseconds between two looks at a save that goes on
#define SAVE_GOING_MS 15ULL

static CliSaveSettings s_settings = {.autosave_ms = CLI_SAVE_REST_MS};

// whether a save ran that the view did not draw yet
static int s_saved;

// The saves that go on, at most this many. Each has the key of its view, and the tree and the path that Local History
// keeps the file under. The worker reads the two while the save goes on, and the place stays taken until its end
#define SAVE_GOING_MAX 8u
typedef struct
{
    int taken;
    char key[NAME_MAX_LEN];
    char root[PATH_MAX_LEN];
    char relative[PATH_MAX_LEN];
} SaveGoing;
static SaveGoing s_going[SAVE_GOING_MAX];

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

// Local History given the file as it is and the new file beside it, on the worker of the save. A history that cannot
// keep the file does not fail the save
static void save_history_kept(const ViewWrittenCfg *args)
{
    // Explicit cast reads the context as the save that goes on
    const SaveGoing *const going = (const SaveGoing *)args->context;
    unsigned long long before_size = 0ULL;
    unsigned long long size = 0ULL;
    unsigned char *const before = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->file,
                                             .size_pointer = &before_size, .owner = g_view_owner);
    unsigned char *const after = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->adjacent,
                                            .size_pointer = &size, .owner = g_view_owner);
    if (after != NULL)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(cli_history_before.save, CliHistoryBeforeCfg, .root = going->root, .path = going->relative,
                         .before = (const char *)before, .before_size = before_size, .text = (const char *)after,
                         .size = size, .err_msg = &err_msg);
    }
    g_platform_guard->buf_release(after, g_view_owner);
    g_platform_guard->buf_release(before, g_view_owner);
}

// The save of the view under `key` begun on a worker, where its text has such a save and a place is free. The answer is
// VIEW_SAVE_NONE where the caller saves the view itself
static ViewSaveState save_begun(const char *key, const char *relative, const char *root, VerbaLinea *err_msg)
{
    SaveGoing *going = NULL;
    for (unsigned int at = 0u; at < SAVE_GOING_MAX; at += 1u)
    {
        // a second save of the view takes the place of the first, which the begin ends
        const int same = s_going[at].taken &&
                         cellul.eq(&(CatenaFinitaCfg){.src = s_going[at].key, .other = key, .cap = NAME_MAX_LEN});
        going = (same || (!s_going[at].taken && (going == NULL))) ? &s_going[at] : going;
        if (same)
        {
            break;
        }
    }
    if (going == NULL)
    {
        return VIEW_SAVE_NONE;
    }
    if (!going->taken)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = going->key, .src = key, .cap = NAME_MAX_LEN});
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = going->root, .src = root, .cap = PATH_MAX_LEN});
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = going->relative, .src = relative, .cap = PATH_MAX_LEN});
    }
    const ViewSaveState state = EMBED_CALL(view_save_table.begin, ViewSaveCfg, .key = going->key, .err_msg = err_msg,
                                           .written = save_history_kept, .context = going);
    going->taken = state == VIEW_SAVE_GOES_ON;
    return state;
}

// The saves that go on looked at, and each that ended told. `waits` waits for the end of each
static void save_going_step(int waits)
{
    for (unsigned int at = 0u; at < SAVE_GOING_MAX; at += 1u)
    {
        SaveGoing *const going = &s_going[at];
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        ViewSaveState state =
            going->taken ? EMBED_CALL(view_save_table.state, ViewSaveCfg, .key = going->key, .err_msg = &err_msg)
                         : VIEW_SAVE_GOES_ON;
        while (waits && going->taken && (state == VIEW_SAVE_GOES_ON))
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
            state = EMBED_CALL(view_save_table.state, ViewSaveCfg, .key = going->key, .err_msg = &err_msg);
        }
        if (state == VIEW_SAVE_GOES_ON)
        {
            continue;
        }
        going->taken = 0;
        s_saved = 1;
        // Git Blame reads the saved file again at the next step
        cli_line_history_stale();
        if (state == VIEW_SAVE_DONE)
        {
            command_line_notices_break();
        }
        else if (state == VIEW_SAVE_REFUSED)
        {
            (void)save_refused(&err_msg, why, command_line_message("window-notice.cannot-save-file"));
        }
    }
}

void cli_save_commands_ended(void)
{
    save_going_step(1);
}

unsigned long long cli_save_commands_due_ms(unsigned long long now_ms)
{
    int goes_on = 0;
    for (unsigned int at = 0u; at < SAVE_GOING_MAX; at += 1u)
    {
        goes_on = goes_on || s_going[at].taken;
    }
    if (goes_on)
    {
        return now_ms + SAVE_GOING_MS;
    }
    return (s_settings.autosave && (s_settings.edited_ms != 0ULL)) ? (s_settings.edited_ms + s_settings.autosave_ms)
                                                                   : 0ULL;
}

// The view `at` written to its file, whose close then waits no more. Local History keeps the file as it is before the
// write and after it. A save is a break for the notices in the queue. Without `waits`, a paged text goes to a worker,
// and a later step tells its end. 1, or 0 with a notice where the write fails
static int save_view(unsigned int at, int rested, int waits)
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
    const ViewSaveState begun = waits ? VIEW_SAVE_NONE : save_begun(key, relative, root, &err_msg);
    if (begun != VIEW_SAVE_NONE)
    {
        return (begun != VIEW_SAVE_REFUSED) ||
               save_refused(&err_msg, why, command_line_message("window-notice.cannot-save-file"));
    }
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

// each view with changes not saved, saved as save_view does
static int save_changed(int rested, int waits)
{
    const unsigned int count = editor_view_count();
    char key[NAME_MAX_LEN];
    int done = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) && cli_tab_commands_changed(key) &&
            !save_view(at, rested, waits))
        {
            done = 0;
        }
    }
    return done;
}

int cli_save_commands_all(int rested)
{
    return save_changed(rested, 1);
}

void cli_save_commands_edited(unsigned long long now_ms)
{
    s_settings.edited_ms = now_ms;
}

void cli_save_commands_step(unsigned long long now_ms)
{
    save_going_step(0);
    if (s_settings.autosave && (s_settings.edited_ms != 0ULL) &&
        ((now_ms - s_settings.edited_ms) >= s_settings.autosave_ms))
    {
        s_settings.edited_ms = 0ULL;
        (void)save_changed(1, 0);
    }
}

void cli_save_commands_left(void)
{
    if (s_settings.autosave)
    {
        s_settings.edited_ms = 0ULL;
        (void)save_changed(0, 0);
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
        *args->ran_out = save_changed(0, 0);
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
    *args->ran_out = save_view((unsigned int)displayed, 0, 0);
    return 1;
}
