// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_view_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/view_commands.c
//
// A command that a person chose asks for the words that it needs, and one through the door refuses. A setting that a
// command saves is new once. A command that opens a view over the editor leaves that view once, and none where it
// refuses
#include "includes/base/system_calls/query_internal.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/saved_setting.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/code/merge_view.h"
#include "ui/cli/src/command_line/view_commands.h"
#include "ui/cli/src/command_line/view_layout.h"
#include "ui/cli/src/editor/quick.h"
#include "ui/cli/src/preview/preview.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_home[PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    // the catalog gives the label of a command and the words that it needs
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    // each setting goes in a folder of the suite
    cli_unity_folder("view_commands_home", s_home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    char key[NAME_MAX_LEN];
    char value[PATH_MAX_LEN];
    (void)EMBED_CALL(saved_setting.taken, SavedSettingCfg, .key_out = key, .value_out = value);
    (void)cli_view_commands_question_taken();
    (void)cli_view_commands_over_taken();
    EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
}

void tearDown(void)
{
}

// The command `name` run on the suite's folder with the word `word`, or with none where it is EMBED_NULL. 1 where the
// module has it. Whether it ran goes into `ran_out`
static int commanded(const char *name, const char *word, int *ran_out)
{
    const char *const words[1] = {word};
    *ran_out = -1;
    return EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = name, .words = words,
                      .count = (word != EMBED_NULL) ? 1u : 0u, .root = s_home, .now_ms = 1000ULL, .ran_out = ran_out);
}

void test_a_name_of_no_command_is_left_alone(void)
{
    int ran = 0;
    TEST_ASSERT_FALSE(commanded("no-such-command", EMBED_NULL, &ran));
    TEST_ASSERT_EQUAL_INT(-1, ran);
}

void test_a_command_that_a_person_chose_asks_for_its_words(void)
{
    int ran = 0;
    // the door gives no words, and the command refuses with no question
    TEST_ASSERT_TRUE(commanded("checkers", EMBED_NULL, &ran));
    TEST_ASSERT_EQUAL_INT(0, ran);
    TEST_ASSERT_NULL(cli_view_commands_question_taken());
    EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 1);
    TEST_ASSERT_TRUE(commanded("checkers", EMBED_NULL, &ran));
    TEST_ASSERT_EQUAL_INT(1, ran);
    const CliViewQuestion *const question = cli_view_commands_question_taken();
    TEST_ASSERT_NOT_NULL(question);
    TEST_ASSERT_EQUAL_STRING("checkers", question->command);
    TEST_ASSERT_EQUAL_STRING("", question->given);
    TEST_ASSERT_TRUE(question->label[0] != '\0');
    // a view shows the question once, and the command that asked stays for the words typed
    TEST_ASSERT_NULL(cli_view_commands_question_taken());
    TEST_ASSERT_EQUAL_STRING("checkers", cli_view_commands_question()->command);
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = "group-rename", .given = "first"));
    TEST_ASSERT_EQUAL_STRING("first", cli_view_commands_question()->given);
}

void test_a_switch_takes_its_word_or_turns(void)
{
    static const char *const s_on[1] = {"on"};
    static const char *const s_off[1] = {"off"};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = s_on, .count = 1u, .on = 1));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = s_off, .count = 1u, .on = 0));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .count = 0u, .on = 1));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .count = 0u, .on = 0));
}

void test_a_setting_that_a_command_saves_is_new_once(void)
{
    int ran = 0;
    char key[NAME_MAX_LEN];
    char value[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(commanded("fuzzy-files", "off", &ran));
    TEST_ASSERT_EQUAL_INT(1, ran);
    TEST_ASSERT_FALSE(cli_quick_fuzzy());
    TEST_ASSERT_TRUE(EMBED_CALL(saved_setting.taken, SavedSettingCfg, .key_out = key, .value_out = value));
    TEST_ASSERT_EQUAL_STRING("fuzzy-files", key);
    TEST_ASSERT_EQUAL_STRING("false", value);
    TEST_ASSERT_FALSE(EMBED_CALL(saved_setting.taken, SavedSettingCfg, .key_out = key, .value_out = value));
    TEST_ASSERT_TRUE(commanded("fuzzy-files", EMBED_NULL, &ran));
    TEST_ASSERT_TRUE(cli_quick_fuzzy());
}

void test_the_notices_and_the_preview_change_by_their_commands(void)
{
    int ran = 0;
    const int focused = notices_focused();
    TEST_ASSERT_TRUE(commanded("do-not-disturb", EMBED_NULL, &ran));
    TEST_ASSERT_EQUAL_INT(!focused, notices_focused());
    TEST_ASSERT_TRUE(commanded("do-not-disturb", EMBED_NULL, &ran));
    TEST_ASSERT_EQUAL_INT(focused, notices_focused());
    TEST_ASSERT_TRUE(commanded("open-preview", "alone", &ran));
    TEST_ASSERT_EQUAL_INT(1, ran);
}

void test_a_view_with_nothing_to_show_does_not_open(void)
{
    int ran = 0;
    // the suite's folder has no merge, thus no file is in conflict
    TEST_ASSERT_TRUE(commanded("conflicts", EMBED_NULL, &ran));
    TEST_ASSERT_EQUAL_INT(1, ran);
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    unsigned int which = 0u;
    int done = 1;
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    while (EMBED_CALL(cli_merge.working, CliMergeCfg, .at = 0u) && (clock_milliseconds() < until))
    {
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        (void)EMBED_CALL(cli_merge.ended, CliMergeCfg, .root = s_home, .path_out = path, .err_msg = &err_msg,
                         .ended_out = &which, .done_out = &done);
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    TEST_ASSERT_EQUAL_UINT(CLI_MERGE_ENDED_FIND, which);
    TEST_ASSERT_FALSE(done);
    TEST_ASSERT_EQUAL_STRING(command_line_message("merge-view.no-file-in-conflict"), why);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_NONE, cli_view_commands_over_taken());
}

void test_the_zoom_and_the_panes_go_to_the_view_as_a_wish_once(void)
{
    int ran = 0;
    (void)cli_view_commands_wish_taken();
    TEST_ASSERT_TRUE(commanded("zoom-in", EMBED_NULL, &ran));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_ZOOM_IN, cli_view_commands_wish_taken().zoom);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_ZOOM_NONE, cli_view_commands_wish_taken().zoom);
    TEST_ASSERT_TRUE(commanded("zoom-out", EMBED_NULL, &ran));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_ZOOM_OUT, cli_view_commands_wish_taken().zoom);
    TEST_ASSERT_TRUE(commanded("zoom-reset", EMBED_NULL, &ran));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_ZOOM_RESET, cli_view_commands_wish_taken().zoom);
    TEST_ASSERT_TRUE(commanded("commit-view", EMBED_NULL, &ran));
    const CliViewWish commit = cli_view_commands_wish_taken();
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_PANE_SHOWN, commit.pane);
    TEST_ASSERT_EQUAL_STRING("commit", cli_view_tools[commit.tool].name);
    TEST_ASSERT_TRUE(commanded("side-bar", EMBED_NULL, &ran));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_PANE_SIDE, cli_view_commands_wish_taken().pane);
}

void test_less_motion_turns_from_the_saved_setting_or_the_wish_of_the_system(void)
{
    int ran = 0;
    EMBED_CALL(cli_view_commands.motion_still, CliViewCommandsCfg, .on = 0);
    TEST_ASSERT_FALSE(EMBED_CALL(saved_setting.on, SavedSettingCfg, .key = "reduce-motion"));
    TEST_ASSERT_TRUE(commanded("reduce-motion", EMBED_NULL, &ran));
    TEST_ASSERT_TRUE(EMBED_CALL(saved_setting.on, SavedSettingCfg, .key = "reduce-motion"));
    TEST_ASSERT_TRUE(commanded("reduce-motion", EMBED_NULL, &ran));
    TEST_ASSERT_FALSE(EMBED_CALL(saved_setting.on, SavedSettingCfg, .key = "reduce-motion"));
    // where the system asks for less motion, the command with no word turns it off
    EMBED_CALL(cli_view_commands.motion_still, CliViewCommandsCfg, .on = 1);
    TEST_ASSERT_TRUE(commanded("reduce-motion", EMBED_NULL, &ran));
    TEST_ASSERT_FALSE(EMBED_CALL(saved_setting.on, SavedSettingCfg, .key = "reduce-motion"));
    TEST_ASSERT_TRUE(commanded("reduce-motion", "on", &ran));
    TEST_ASSERT_TRUE(EMBED_CALL(saved_setting.on, SavedSettingCfg, .key = "reduce-motion"));
    EMBED_CALL(cli_view_commands.motion_still, CliViewCommandsCfg, .on = 0);
}

void test_preferences_turns_with_no_words_and_takes_a_setting_that_another_program_saved(void)
{
    int ran = 0;
    (void)cli_view_commands_wish_taken();
    TEST_ASSERT_TRUE(commanded("preferences", EMBED_NULL, &ran));
    TEST_ASSERT_TRUE(cli_view_commands_wish_taken().preferences);
    const char *const words[2] = {"trim", "true"};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = "preferences", .words = words,
                                .count = 2u, .root = s_home, .now_ms = 1000ULL, .ran_out = &ran));
    const CliViewWish wish = cli_view_commands_wish_taken();
    TEST_ASSERT_FALSE(wish.preferences);
    TEST_ASSERT_TRUE(wish.layout);
    char key[NAME_MAX_LEN];
    char value[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(saved_setting.taken, SavedSettingCfg, .key_out = key, .value_out = value));
    TEST_ASSERT_EQUAL_STRING("trim", key);
    TEST_ASSERT_EQUAL_STRING("true", value);
    // the other program saved it, and this one does not
    TEST_ASSERT_FALSE(EMBED_CALL(saved_setting.on, SavedSettingCfg, .key = "trim"));
}
