// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_questions.c: the questions of the program in the dialog of the window (gui_questions.h)
#include "gui_questions.h"
#include "../../../includes/program/command_line/command_line.h"
#include "../../../includes/text/messages/messages.h"
#include "../../cli/src/machine/trust.h"
#include "../../cli/src/scripts/scripts.h"
#include "dialog_window.h"
#include "gui_preferences.h"
#include "gui_redraw.h"
#include "window_internal.h"
#include "window_texts.h"

static GuiQuestions s_questions;

const GuiQuestions *gui_questions_state(void)
{
    return &s_questions;
}

void gui_questions_clear(void)
{
    s_questions = (GuiQuestions){0, 0};
}

// the window that a question shows over: Preferences where they have the keys, else the main window
static unsigned int questions_owner(void)
{
    const WindowPreferences *const preferences = &gui_preferences_record.state()->preferences;
    return (preferences->displayed && preferences->focused) ? VIEW_PREFERENCES : VIEW_MAIN;
}

// the trust question asked in the dialog: Trust or Do not trust, the answer taken at the next tick
int gui_questions_trust_ask(void)
{
    const char *const s_labels[2] = {command_line_message("window-runs.trust"),
                                     command_line_message("window-runs.do-not-trust")};
    int trusted = 0;
    const int answered = cli_trust_answer(&(CliTrustTreeCfg){.tree = command_line_root(), .trusted = &trusted});
    const char *const body = !answered
                                 ? command_line_message("window-runs.trust-ask")
                                 : command_line_message(trusted ? "window-runs.trust-on" : "window-runs.trust-off");
    if (!EMBED_CALL(gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .owner = questions_owner(),
                    .title = command_line_message("window-runs.trust-project"), .body = body, .labels = s_labels,
                    .count = 2u, .preferred = (answered && !trusted) ? 1u : 0u, .held = 0, .error = 0))
    {
        return 0;
    }
    s_questions.trust = 1;
    return 1;
}

// The trust question's answer, taken once the dialog ends. Trust or Do not trust goes into the store for the tree, and
// a close stores nothing
void gui_questions_trust_answered(void)
{
    if (!s_questions.trust || (EMBED_CALL(gui_dialog_window.read, DialogWindowCfg)->answer.type == DIALOG_NOTHING))
    {
        return;
    }
    const DialogChange answer = EMBED_CALL(gui_dialog_window.answer_take, DialogWindowCfg);
    s_questions.trust = 0;
    if (answer.type != DIALOG_ANSWERED)
    {
        return;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_trust_folder.answer_set, CliTrustFolderCfg, .folder = command_line_root(),
                    .trusted_value = answer.button == 0u, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.answer-could-not-retained", .name = why);
        return;
    }
    notice_post(&(NoticesCfg){.text = (answer.button == 0u) ? command_line_message("window-notice.trusted")
                                                            : command_line_message("window-notice.not-trusted"),
                              .failed = 0});
    gui_redraw.owe();
}

// A script plugin's question of a right asked in the dialog: Allow or Do not allow. The call asks only while no
// dialog shows and no trust question waits. A dialog that does not open refuses the calls of that right
void gui_questions_rights_ask(void)
{
    if (s_questions.right || s_questions.trust || EMBED_CALL(gui_dialog_window.read, DialogWindowCfg)->dialog.displayed)
    {
        return;
    }
    char title[NAME_MAX_LEN + 64u];
    char body[512];
    VerbaLinea titled = {title, EMBED_SIZEOF(title), 0ULL};
    VerbaLinea bodied = {body, EMBED_SIZEOF(body), 0ULL};
    if (!EMBED_CALL(cli_scripts_question_table.question, CliScriptsQuestionCfg, .title = &titled, .body = &bodied))
    {
        return;
    }
    (void)mmgr_line_finish(&titled);
    (void)mmgr_line_finish(&bodied);
    const char *const s_labels[2] = {command_line_message("window-runs.allow"),
                                     command_line_message("window-runs.do-not-allow")};
    s_questions.right =
        EMBED_CALL(gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .owner = questions_owner(), .title = title,
                   .body = body, .labels = s_labels, .count = 2u, .preferred = 1u, .held = 0, .error = 0);
    if (!s_questions.right)
    {
        EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = CLI_SCRIPTS_UNASKED);
    }
}

// The question's answer, taken once the dialog ends. Allow or Do not allow goes into the plugin's store, and a close
// stores nothing. Each call that waits on the right gets its answer
void gui_questions_rights_answered(void)
{
    if (!s_questions.right || (EMBED_CALL(gui_dialog_window.read, DialogWindowCfg)->answer.type == DIALOG_NOTHING))
    {
        return;
    }
    const DialogChange answer = EMBED_CALL(gui_dialog_window.answer_take, DialogWindowCfg);
    s_questions.right = 0;
    const unsigned int given = (answer.type != DIALOG_ANSWERED) ? CLI_SCRIPTS_UNASKED
                               : (answer.button == 0u)          ? CLI_SCRIPTS_ALLOWED
                                                                : CLI_SCRIPTS_REFUSED;
    EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = given);
    EMBED_CALL(gui_preferences.rights_read, WindowPreferencesViewCfg);
    gui_redraw.owe();
}
