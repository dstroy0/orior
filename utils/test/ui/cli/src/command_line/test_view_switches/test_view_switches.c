// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_view_switches.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/view_switches.c
//
// Each switch takes its word, turns with no word, and saves its setting. A setting gives a switch its state, and a
// start gives each switch its first state
#include "includes/base/system_calls/query_internal.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/saved_setting.h"
#include "ui/cli/src/command_line/view_switches.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_home[PATH_MAX_LEN];

// each switch with its setting, and its state with no setting
static const struct
{
    const char *name;
    const char *key;
    int first;
} s_rows[] = {
    {"auto-collapse", "panes.auto", 1},
    {"auto-detect-color-scheme", "auto-detect-color-scheme", 0},
    {"auto-save", "autosave", 0},
    {"bracket-pairs", "bracket-pairs", 0},
    {"column-mode", "column-mode", 0},
    {"final-newline", "final-newline", 0},
    {"flick-scroll", "flick-scroll", 0},
    {"focus-follows", "focus-follows", 0},
    {"format-on-save", "format-on-save", 0},
    {"hide-comments", "hide-comments", 0},
    {"operator-next-line", "operator-next-line", 0},
    {"parameter-hints", "parameter-hints", 0},
    {"past-ends", "past-ends", 0},
    {"render-whitespace", "render-whitespace", 0},
    {"rulers", "margin", 0},
    {"side-tabs", "side-tabs", 0},
    {"smooth-scroll", "smooth-scroll", 1},
    {"sticky-scroll", "sticky", 1},
    {"strip-edge", "strip-edge", 0},
    {"system-title", "system-title", 0},
    {"toolbar", "toolbar", 1},
    {"trim", "trim", 0},
    {"type-hints", "type-hints", 0},
    {"word-wrap", "word-wrap", 0},
};
#define ROWS (EMBED_SIZEOF(s_rows) / EMBED_SIZEOF(s_rows[0]))

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("view_switches_home", s_home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    cli_view_switches_begin();
}

void tearDown(void)
{
}

// the command `name` run with the word `word`, or with none where it is EMBED_NULL. 1 where a command took the name and
// ran
static int commanded(const char *name, const char *word)
{
    const char *const words[1] = {word};
    int ran = 0;
    return EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = name, .words = words,
                      .count = (word != EMBED_NULL) ? 1u : 0u, .root = s_home, .now_ms = 1000ULL, .ran_out = &ran) &&
           ran;
}

// whether the switch `name` is on, -1 where the name is no switch
static int is_on(const char *name)
{
    int on = -1;
    (void)EMBED_CALL(cli_view_switches.checked, CliViewSwitchesCfg, .name = name, .on_out = &on);
    return on;
}

void test_each_switch_takes_its_word_and_turns_with_none(void)
{
    for (unsigned int at = 0u; at < ROWS; at += 1u)
    {
        const char *const name = s_rows[at].name;
        TEST_ASSERT_EQUAL_INT_MESSAGE(s_rows[at].first, is_on(name), name);
        TEST_ASSERT_TRUE_MESSAGE(commanded(name, "on"), name);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, is_on(name), name);
        TEST_ASSERT_TRUE_MESSAGE(commanded(name, "off"), name);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, is_on(name), name);
        TEST_ASSERT_TRUE_MESSAGE(commanded(name, EMBED_NULL), name);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, is_on(name), name);
        TEST_ASSERT_TRUE_MESSAGE(commanded(name, EMBED_NULL), name);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, is_on(name), name);
    }
}

void test_each_switch_saves_its_setting_and_the_view_takes_it_once(void)
{
    for (unsigned int at = 0u; at < ROWS; at += 1u)
    {
        char key[NAME_MAX_LEN];
        char value[PATH_MAX_LEN];
        TEST_ASSERT_TRUE(commanded(s_rows[at].name, "on"));
        TEST_ASSERT_TRUE(EMBED_CALL(saved_setting.taken, SavedSettingCfg, .key_out = key, .value_out = value));
        TEST_ASSERT_EQUAL_STRING(s_rows[at].key, key);
        TEST_ASSERT_EQUAL_STRING("true", value);
        TEST_ASSERT_FALSE(EMBED_CALL(saved_setting.taken, SavedSettingCfg, .key_out = key, .value_out = value));
        TEST_ASSERT_TRUE(EMBED_CALL(saved_setting.on, SavedSettingCfg, .key = s_rows[at].key));
        TEST_ASSERT_TRUE(commanded(s_rows[at].name, "off"));
        TEST_ASSERT_FALSE(EMBED_CALL(saved_setting.on, SavedSettingCfg, .key = s_rows[at].key));
    }
}

void test_a_setting_gives_a_switch_its_state_and_a_start_gives_the_first(void)
{
    for (unsigned int at = 0u; at < ROWS; at += 1u)
    {
        const char *const key = s_rows[at].key;
        TEST_ASSERT_TRUE(EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = key, .value = "true"));
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, is_on(s_rows[at].name), key);
        TEST_ASSERT_TRUE(EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = key, .value = "false"));
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, is_on(s_rows[at].name), key);
        TEST_ASSERT_TRUE(EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = key, .value = "on"));
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, is_on(s_rows[at].name), key);
        TEST_ASSERT_TRUE(EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = key, .value = EMBED_NULL));
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, is_on(s_rows[at].name), key);
    }
    cli_view_switches_begin();
    for (unsigned int at = 0u; at < ROWS; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(s_rows[at].first, is_on(s_rows[at].name), s_rows[at].name);
    }
}

// the words of `name`, `count` of them, as the command saves them, or EMBED_NULL where it saves nothing
static const char *worded(const char *name, const char *const *words, unsigned int count)
{
    static char s_value[PATH_MAX_LEN];
    char key[NAME_MAX_LEN];
    int ran = 0;
    const int known = EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = name, .words = words,
                                 .count = count, .root = s_home, .now_ms = 1000ULL, .ran_out = &ran);
    const int saved =
        known && ran && EMBED_CALL(saved_setting.taken, SavedSettingCfg, .key_out = key, .value_out = s_value);
    return (saved && cellul.eq(&(CatenaFinitaCfg){.src = key, .other = name, .cap = NAME_MAX_LEN})) ? s_value
                                                                                                    : EMBED_NULL;
}

void test_a_setting_with_words_saves_them_in_their_order(void)
{
    const char *const indents[4] = {"4", "8", "2", "16"};
    TEST_ASSERT_EQUAL_STRING("4 8 2", worded("continuation", indents, 3u));
    TEST_ASSERT_EQUAL_STRING("4 8 2", worded("continuation", indents, 4u));
    TEST_ASSERT_EQUAL_STRING("8", worded("doc-margin", indents + 1, 2u));
    TEST_ASSERT_NULL(worded("continuation", EMBED_NULL, 0u));
    TEST_ASSERT_NULL(worded("doc-margin", EMBED_NULL, 0u));
}

void test_a_name_or_a_setting_of_no_switch_is_left_alone(void)
{
    int ran = -1;
    TEST_ASSERT_FALSE(cli_view_switches_command(&(CliViewCommandsCfg){.name = "no-such-command", .ran_out = &ran}));
    TEST_ASSERT_EQUAL_INT(-1, ran);
    TEST_ASSERT_EQUAL_INT(-1, is_on("no-such-command"));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = "no-such-setting", .value = "true"));
}
