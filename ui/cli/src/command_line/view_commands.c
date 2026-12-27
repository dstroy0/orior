// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_commands.c: the commands that change what a view of the tree shows, each a row of one table with its function.
// A command does its work here and leaves its result in the state below. The window reads the state after the command
// and draws it
#include "view_commands.h"

#include "../../../../includes/program/command_line/saved_setting.h"
#include "view_layout.h"

#include "../code/diff_view.h"
#include "../code/git.h"
#include "../code/line_history.h"
#include "../code/merge_view.h"
#include "../code/review.h"
#include "../editor/files.h"
#include "../editor/quick.h"
#include "../preview/preview.h"

#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/program/machine/state.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// The state that the window reads. `asked` is 1 until a view shows the question, and `person` is 1 while a command that
// a person chose runs. `over` is the view to open over the editor, and `wish` is what a command asks of the zoom and
// the panes. `motion_still` is 1 where the system asks for less motion
static struct
{
    CliViewQuestion question;
    int asked;
    int person;
    unsigned int over;
    CliViewWish wish;
    int motion_still;
} s_view;

// whether `one` reads `other` whole
static int view_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the text `from` into `to` of `capacity`, empty where `from` is EMBED_NULL
static void view_text(const char *from, char *to, unsigned long long capacity)
{
    VerbaLinea line = {to, capacity, 0ULL};
    mmgr_line_put(&line, (from != EMBED_NULL) ? from : "");
    if (mmgr_line_finish(&line) == 0ULL)
    {
        to[0] = '\0';
    }
}

// a notice of the failure in `err_msg`, or of the message `id` where that is empty. No notice where both are
static void view_failed(VerbaLinea *err_msg, const char *id)
{
    const int why = mmgr_line_finish(err_msg) != 0ULL;
    if (why || (id != EMBED_NULL))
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
    const int has_input = named && (item.input != EMBED_NULL) && (item.input[0] != '\0');
    const int has_hint = named && (item.hint != EMBED_NULL) && (item.hint[0] != '\0');
    if (!s_view.person)
    {
        char said[ERR_MSG_MAX_LEN];
        VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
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
    view_text(args->name, question->command, EMBED_SIZEOF(question->command));
    view_text(args->given, question->given, EMBED_SIZEOF(question->given));
    view_text(has_input ? item.input : (named ? item.label : EMBED_NULL), question->label,
              EMBED_SIZEOF(question->label));
    view_text(has_hint ? item.hint : (named ? item.args : EMBED_NULL), question->hint, EMBED_SIZEOF(question->hint));
    s_view.asked = 1;
    return 1;
}

const CliViewQuestion *cli_view_commands_question_taken(void)
{
    const int asked = s_view.asked;
    s_view.asked = 0;
    return asked ? &s_view.question : EMBED_NULL;
}

const CliViewQuestion *cli_view_commands_question(void)
{
    return &s_view.question;
}

void cli_view_commands_over_set(unsigned int over)
{
    s_view.over = over;
}

unsigned int cli_view_commands_over_taken(void)
{
    const unsigned int over = s_view.over;
    s_view.over = CLI_VIEW_OVER_NONE;
    return over;
}

CliViewWish cli_view_commands_wish_taken(void)
{
    const CliViewWish wish = s_view.wish;
    s_view.wish = (CliViewWish){0};
    return wish;
}

void cli_view_commands_motion_still(const CliViewCommandsCfg *args)
{
    s_view.motion_still = args->on;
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
    VerbaLinea line = {names, EMBED_SIZEOF(names), 0ULL};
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
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = args->name, .value = names);
    if (!servers_problems_checking())
    {
        servers_problems_check(&(ServersProblemsCfg){.root = args->root});
    }
    return 1;
}

// A file that a merge left in conflict, in three columns over the editor. A word names the file under the tree. With
// none, a worker finds the first file that git holds in conflict, and cli_compare_commands_step shows it
static int view_conflicts(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int open = 0;
    if ((args->root == EMBED_NULL) ||
        !EMBED_CALL(cli_merge.begin, CliMergeCfg, .root = args->root,
                    .path = (args->count != 0u) ? args->words[0] : EMBED_NULL, .err_msg = &err_msg, .open_out = &open))
    {
        view_failed(&err_msg, "merge-view.no-file-in-conflict");
        return 0;
    }
    s_view.over = open ? CLI_VIEW_OVER_CONFLICTS : s_view.over;
    return 1;
}

// The change of the tree against its last commit, reviewed by its structure over the editor. A word names a commit,
// and the review then shows its change against its first parent. A worker reads the change, and cli_view_commands_step
// opens the review
static int view_review(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (args->root == EMBED_NULL)
    {
        view_failed(&err_msg, "root.no-folder-open");
        return 0;
    }
    if (!EMBED_CALL(cli_review_opening.begin, CliReviewOpenCfg, .root = args->root,
                    .commit = (args->count != 0u) ? args->words[0] : EMBED_NULL, .err_msg = &err_msg))
    {
        view_failed(&err_msg, EMBED_NULL);
        return 0;
    }
    return 1;
}

// the review that a worker read, over the editor. 1 as it ended, with a notice where no review opened
static int view_review_ended(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int open = 0;
    if (!EMBED_CALL(cli_review_opening.ended, CliReviewOpenCfg, .root = args->root, .err_msg = &err_msg,
                    .open_out = &open))
    {
        return 0;
    }
    if (open)
    {
        s_view.over = CLI_VIEW_OVER_REVIEW;
    }
    else
    {
        view_failed(&err_msg, EMBED_NULL);
    }
    return 1;
}

// the comparison that waited for git, over the editor. 1 as it ended, with a notice where no comparison opened
static int view_changes_ended(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int open = 0;
    if (!EMBED_CALL(cli_diff_view_source_err_msg.ended, CliDiffViewSourceErrMsgCfg, .root = args->root,
                    .err_msg = &err_msg, .open_out = &open))
    {
        return 0;
    }
    if (open)
    {
        s_view.over = CLI_VIEW_OVER_CHANGES;
    }
    else
    {
        view_failed(&err_msg, "window-notice.compare-failed");
    }
    return 1;
}

int cli_view_commands_step(const CliViewCommandsCfg *args)
{
    const int reviewed = view_review_ended(args);
    return view_changes_ended(args) || reviewed;
}

// The file's changes against the last commit side by side over the editor, the file of the view on display with no
// word. A worker reads the last commit, and cli_view_commands_step opens the comparison
static int view_changes(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int open = 0;
    if (!EMBED_CALL(cli_diff_view_source_err_msg.begin, CliDiffViewSourceErrMsgCfg, .root = args->root,
                    .source = CLI_DIFF_VIEW_HEAD, .path = (args->count != 0u) ? args->words[0] : EMBED_NULL,
                    .err_msg = &err_msg, .open_out = &open))
    {
        view_failed(&err_msg, EMBED_NULL);
    }
    s_view.over = open ? CLI_VIEW_OVER_CHANGES : s_view.over;
    return 1;
}

// the match of the quick open's file names by letters that are not in a row, on or off, and saved
static int view_fuzzy(const CliViewCommandsCfg *args)
{
    const int on = EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words,
                              .count = args->count, .on = cli_quick_fuzzy());
    cli_quick_fuzzy_set(&(CliQuickCfg){.on = on});
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = args->name, .value = on ? "true" : "false");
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
               .mode_word = (args->count != 0u) ? args->words[0] : EMBED_NULL);
    return 1;
}

// the zoom moved a step in, a step out, or back to its default
static int view_zoom(const CliViewCommandsCfg *args)
{
    const unsigned int out = view_is(args->name, "zoom-out") ? CLI_VIEW_ZOOM_OUT : CLI_VIEW_ZOOM_RESET;
    s_view.wish.zoom = view_is(args->name, "zoom-in") ? CLI_VIEW_ZOOM_IN : out;
    return 1;
}

// Less motion on or off by its word. With no word it turns from what shows, the saved setting or the system's wish
static int view_motion(const CliViewCommandsCfg *args)
{
    const int still = s_view.motion_still || EMBED_CALL(saved_setting.on, SavedSettingCfg, .key = args->name);
    const int on = EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words,
                              .count = args->count, .on = still);
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = args->name, .value = on ? "true" : "false");
    return 1;
}

// the pane of the tool named `tool` asked for as `pane` says
static int view_pane(const char *tool, unsigned int pane)
{
    s_view.wish.pane = pane;
    s_view.wish.tool = EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = tool);
    return 1;
}

// the side pane away where it shows, else shown with the tool that it had, the explorer where it had none
static int view_side_bar(const CliViewCommandsCfg *args)
{
    (void)args;
    return view_pane("explorer", CLI_VIEW_PANE_SIDE);
}

// the Commit tool's pane shown, its rows read again where it shows already
static int view_commit(const CliViewCommandsCfg *args)
{
    (void)args;
    return view_pane("commit", CLI_VIEW_PANE_SHOWN);
}

// the Search pane shown with the choice of a pattern of code on, and its field takes the keys
static int view_shape_search(const CliViewCommandsCfg *args)
{
    if (!EMBED_CALL(cli_search_pane.on, CliSearchPaneCfg, .which = CLI_SEARCH_SHAPE))
    {
        EMBED_CALL(cli_search_pane.option, CliSearchPaneCfg, .which = CLI_SEARCH_SHAPE, .now_ms = args->now_ms);
    }
    return view_pane("search", CLI_VIEW_PANE_KEYS);
}

// Git Blame on or off by its word, or turned with no word
static int view_line_history(const CliViewCommandsCfg *args)
{
    const int on = EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words,
                              .count = args->count, .on = cli_line_history_on());
    if (!cli_line_history_set(on))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("git.line-history-no-memory"), .failed = 1});
        return 0;
    }
    return 1;
}

// Preferences opens or closes. With two words, they are a setting and its text, which another program saved, and the
// view takes it
static int view_preferences(const CliViewCommandsCfg *args)
{
    if (args->count >= 2u)
    {
        EMBED_CALL(saved_setting.given, SavedSettingCfg, .key = args->words[0], .value = args->words[1]);
        s_view.wish.layout = 1;
        return 1;
    }
    s_view.wish.preferences = 1;
    return 1;
}

int cli_view_commands_command(const CliViewCommandsCfg *args)
{
    // after this command, only a setting that the command saves is new
    saved_setting_passed();
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"change-show", view_changes},
        {"checkers", view_checkers},
        {"commit-view", view_commit},
        {"conflicts", view_conflicts},
        {"do-not-disturb", view_focus},
        {"fuzzy-files", view_fuzzy},
        {"git-authors", view_authors},
        {"git-blame", view_line_history},
        {"notice-show-again", view_notice_again},
        {"open-preview", view_preview},
        {"open-preview-to-the-side", view_preview},
        {"preferences", view_preferences},
        {"reduce-motion", view_motion},
        {"review-structure", view_review},
        {"shape-search", view_shape_search},
        {"show-changes", view_changes},
        {"show-or-focus-hover", view_hover},
        {"side-bar", view_side_bar},
        {"trigger-parameter-hints", view_signature},
        {"trigger-suggest", view_suggest},
        {"zoom-in", view_zoom},
        {"zoom-out", view_zoom},
        {"zoom-reset", view_zoom},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (view_is(args->name, s_commands[at].name))
        {
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return cli_view_layout_command(args);
}
