// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_commands.c: the commands that change what a view of the tree shows, each a row of one table with its function.
// A command does its work here and leaves its result in the state below. The window reads the state after the command
// and draws it
#include "view_commands.h"

#include "view_layout.h"

#include "../code/diff_view.h"
#include "../code/git.h"
#include "../code/merge_view.h"
#include "../code/review.h"
#include "../editor/quick.h"
#include "../preview/preview.h"

#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/command_line/commands.h"
#include "../../../../includes/machine/state.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/servers/servers.h"
#include "../../../../includes/text/text.h"

// The state that the window reads. `asked` is 1 until a view shows the question, and `person` is 1 while a command that
// a person chose runs. The setting saved last is new while `saved` is 1. `over` is the view to open over the editor
static struct
{
    CliViewQuestion question;
    int asked;
    int person;
    char key[NAME_MAX_LEN];
    char value[PATH_MAX_LEN];
    int saved;
    unsigned int over;
} s_view;

// whether `one` reads `other` whole
static int view_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the text `from` into `to` of `capacity`, empty where `from` is NULL
static void view_text(const char *from, char *to, unsigned long long capacity)
{
    VerbaLinea line = {to, capacity, 0ULL};
    mmgr_line_put(&line, (from != NULL) ? from : "");
    if (mmgr_line_finish(&line) == 0ULL)
    {
        to[0] = '\0';
    }
}

// a notice of the failure in `err_msg`, or of the message `id` where that is empty. No notice where both are
static void view_failed(VerbaLinea *err_msg, const char *id)
{
    const int why = mmgr_line_finish(err_msg) != 0ULL;
    if (why || (id != NULL))
    {
        notice_post(&(NoticesCfg){.text = why ? err_msg->out : command_line_message(id), .failed = 1});
    }
}

void cli_view_commands_person(const CliViewCommandsCfg *args)
{
    s_view.person = args->on;
}

int cli_view_commands_ask(const CliViewCommandsCfg *args)
{
    CommandLineItem item;
    const int named = menus_named(&(MenusCfg){.name = args->name, .item = &item});
    const int has_input = named && (item.input != NULL) && (item.input[0] != '\0');
    const int has_hint = named && (item.hint != NULL) && (item.hint[0] != '\0');
    if (!s_view.person)
    {
        char said[ERR_MSG_MAX_LEN];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        const char *const wanted = has_input ? item.input : (named ? item.args : "");
        command_line_message_put(&(MessageCfg){.id = "window-preferences.needs-arguments",
                                               .out = &line,
                                               .names = (const char *const[]){"command", "arguments"},
                                               .values = (const char *const[]){args->name, wanted},
                                               .count = 2u});
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&line) != 0ULL) ? said : args->name, .failed = 1});
        return 0;
    }
    CliViewQuestion *const question = &s_view.question;
    view_text(args->name, question->command, sizeof(question->command));
    view_text(args->given, question->given, sizeof(question->given));
    view_text(has_input ? item.input : (named ? item.label : NULL), question->label, sizeof(question->label));
    view_text(has_hint ? item.hint : (named ? item.args : NULL), question->hint, sizeof(question->hint));
    s_view.asked = 1;
    return 1;
}

const CliViewQuestion *cli_view_commands_question_taken(void)
{
    const int asked = s_view.asked;
    s_view.asked = 0;
    return asked ? &s_view.question : NULL;
}

const CliViewQuestion *cli_view_commands_question(void)
{
    return &s_view.question;
}

void cli_view_commands_setting_save(const CliViewCommandsCfg *args)
{
    char folder[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return;
    }
    if (!state_value_save(
            &(StateValueCfg){.folder = folder, .key = args->key, .value = args->value, .err_msg = &err_msg}))
    {
        view_failed(&err_msg, "window-notice.cannot-save-setting");
        return;
    }
    view_text(args->key, s_view.key, sizeof(s_view.key));
    view_text(args->value, s_view.value, sizeof(s_view.value));
    s_view.saved = 1;
}

int cli_view_commands_setting_taken(const CliViewCommandsCfg *args)
{
    if (!s_view.saved)
    {
        return 0;
    }
    s_view.saved = 0;
    view_text(s_view.key, args->key_out, NAME_MAX_LEN);
    view_text(s_view.value, args->value_out, PATH_MAX_LEN);
    return 1;
}

unsigned int cli_view_commands_over_taken(void)
{
    const unsigned int over = s_view.over;
    s_view.over = CLI_VIEW_OVER_NONE;
    return over;
}

int cli_view_commands_switched(const CliViewCommandsCfg *args)
{
    const char *const word = (args->count != 0u) ? args->words[0] : "";
    return view_is(word, "on") || (!view_is(word, "off") && !args->on);
}

// The checkers that the reader names, one word each, saved as the setting `checkers` with commas between them. With no
// word, the command asks for them. A check of the tree then runs with them. A check that runs now keeps the checkers
// that it began with
static int view_checkers(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return cli_view_commands_ask(args);
    }
    char names[PATH_MAX_LEN];
    VerbaLinea line = {names, sizeof(names), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (at != 0u)
        {
            mmgr_line_ch(&line, ',');
        }
        mmgr_line_put(&line, args->words[at]);
    }
    if (mmgr_line_finish(&line) == 0ULL)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-notice.cannot-save-setting"), .failed = 1});
        return 0;
    }
    EMBED_CALL(cli_view_commands.setting_save, CliViewCommandsCfg, .key = args->name, .value = names);
    if (!servers_problems_checking())
    {
        servers_problems_check(&(ServersProblemsCfg){.root = args->root});
    }
    return 1;
}

// A file that a merge left in conflict, in three columns over the editor. A word names the file under the tree. With
// none, the view takes the first file that git holds in conflict
static int view_conflicts(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if ((args->root == NULL) ||
        !EMBED_CALL(cli_merge.open, CliMergeCfg, .root = args->root, .path = (args->count != 0u) ? args->words[0] : NULL,
                    .err_msg = &err_msg))
    {
        view_failed(&err_msg, "merge-view.no-file-in-conflict");
        return 0;
    }
    s_view.over = CLI_VIEW_OVER_CONFLICTS;
    return 1;
}

// the change of the tree against its last commit, reviewed by its structure over the editor. A word names a commit,
// and the review then shows its change against its first parent
static int view_review(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_review_opening.open, CliReviewOpenCfg, .root = args->root,
                    .commit = (args->count != 0u) ? args->words[0] : NULL, .err_msg = &err_msg))
    {
        view_failed(&err_msg, NULL);
        return 0;
    }
    s_view.over = CLI_VIEW_OVER_REVIEW;
    return 1;
}

// the file's changes against the last commit side by side over the editor, the file of the view on display with no word
static int view_changes(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = args->root,
                   .source = CLI_DIFF_VIEW_HEAD, .path = (args->count != 0u) ? args->words[0] : NULL,
                   .err_msg = &err_msg))
    {
        s_view.over = CLI_VIEW_OVER_CHANGES;
    }
    else
    {
        view_failed(&err_msg, NULL);
    }
    return 1;
}

// the match of the quick open's file names by letters that are not in a row, on or off, and saved
static int view_fuzzy(const CliViewCommandsCfg *args)
{
    const int on = EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words,
                              .count = args->count, .on = cli_quick_fuzzy());
    cli_quick_fuzzy_set(&(CliQuickCfg){.on = on});
    EMBED_CALL(cli_view_commands.setting_save, CliViewCommandsCfg, .key = args->name, .value = on ? "true" : "false");
    return 1;
}

// the authors of the commits in the Git pane, on or off
static int view_authors(const CliViewCommandsCfg *args)
{
    const int on = EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words,
                              .count = args->count, .on = EMBED_CALL(cli_git_log.authors, CliGitLogCfg, .at = 0u));
    EMBED_CALL(cli_git_log.authors_set, CliGitLogCfg, .on = on, .now_ms = args->now_ms);
    return 1;
}

// the notices hidden, or shown again
static int view_focus(const CliViewCommandsCfg *args)
{
    (void)args;
    notices_focus(&(NoticesCfg){.on = !notices_focused()});
    return 1;
}

// the notices of the type that the word names shown again
static int view_notice_again(const CliViewCommandsCfg *args)
{
    if (args->count != 0u)
    {
        notices_show_again(&(NoticesCfg){.type = args->words[0]});
    }
    return 1;
}

// the hover of the word at the cursor
static int view_hover(const CliViewCommandsCfg *args)
{
    (void)args;
    servers_panels_caret_hover();
    return 1;
}

// the completions at the cursor
static int view_suggest(const CliViewCommandsCfg *args)
{
    (void)args;
    servers_panels_completion_show();
    return 1;
}

// the signature of the call that the cursor is in
static int view_signature(const CliViewCommandsCfg *args)
{
    (void)args;
    servers_panels_signature_show();
    return 1;
}

// the preview in the mode that its word reads, or its own mode turned on or off with no word
static int view_preview(const CliViewCommandsCfg *args)
{
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg,
               .mode = view_is(args->name, "open-preview") ? CLI_PREVIEW_ALONE : CLI_PREVIEW_BESIDE,
               .mode_word = (args->count != 0u) ? args->words[0] : NULL);
    return 1;
}

int cli_view_commands_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"change-show", view_changes},
        {"checkers", view_checkers},
        {"conflicts", view_conflicts},
        {"do-not-disturb", view_focus},
        {"fuzzy-files", view_fuzzy},
        {"git-authors", view_authors},
        {"notice-show-again", view_notice_again},
        {"open-preview", view_preview},
        {"open-preview-to-the-side", view_preview},
        {"review-structure", view_review},
        {"show-changes", view_changes},
        {"show-or-focus-hover", view_hover},
        {"trigger-parameter-hints", view_signature},
        {"trigger-suggest", view_suggest},
    };
    for (unsigned int at = 0u; at < sizeof(s_commands) / sizeof(s_commands[0]); at += 1u)
    {
        if (view_is(args->name, s_commands[at].name))
        {
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return cli_view_layout_command(args);
}
