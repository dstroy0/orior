// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_notices.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/command_line/notices.c
//
// Its cases come from the first suite test_notices.
//
// The notice of a command shows at once for five seconds, and a failure shows for fifteen with its first line. Each
// other notice waits until the keys rest or until a break. Do Not Disturb stops all notices until it ends. Silence puts
// a type away until a call shows it again
#include "includes/program/command_line/command_line.h"
#include "includes/program/machine/state.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the clock let run `milliseconds`
static void clock_passes(unsigned long long milliseconds)
{
    const unsigned long long until = clock_milliseconds() + milliseconds;
    while (clock_milliseconds() < until)
    {
    }
}

// the key `name` pressed in the editor, where a key with a modifier gives a command
static void key_pressed(const char *name)
{
    notices_key(&(NoticesCfg){.name = name, .editing = 1});
}

// the notices at rest: Do Not Disturb off, the timers whose time came taken, and the notice displayed taken away
static void notices_rested(void)
{
    notices_focus(&(NoticesCfg){.on = 0});
    (void)notices_step();
    if (notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}))
    {
        notices_press(&(NoticesCfg){.part = NOTICES_PRESS_NOTICE});
    }
}

// whether the status bar shows `text`
static int showing(const char *text)
{
    char notice[PATH_MAX_LEN] = "";
    const int noticed = notice_displayed(&(NoticesCfg){.text_out = notice});
    return noticed &&
           cellul.eq(&(CatenaFinitaCfg){.src = notice, .cap = POOL_BYTES, .other = text, .other_cap = POOL_BYTES});
}

void test_a_notice_answering_a_command_shows_at_once_and_is_five_seconds(void)
{
    notices_rested();
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Formatted 3 places.", .failed = 0});
    TEST_ASSERT_TRUE(showing("Formatted 3 places."));
    TEST_ASSERT_FALSE(command_line_notice_failed());
    const unsigned long long deadline = notices_due_ms();
    const unsigned long long now = clock_milliseconds();
    TEST_ASSERT_TRUE_MESSAGE((deadline > now + NOTICES_DISPLAYED_MS - 500ULL) &&
                                 (deadline <= now + NOTICES_DISPLAYED_MS),
                             "the word is five seconds");
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_NOTICE});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "a press on the word takes it away");
}

void test_a_failure_is_fifteen_seconds_and_shows_its_first_line(void)
{
    notices_rested();
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "saved.txt: it could not be written\nAccess is denied.", .failed = 1});
    TEST_ASSERT_TRUE(showing("saved.txt: it could not be written"));
    TEST_ASSERT_TRUE(command_line_notice_failed());
    TEST_ASSERT_TRUE(notices_due_ms() > clock_milliseconds() + NOTICES_DISPLAYED_MS);
    notices_rested();
}

void test_a_notice_of_a_long_command_shows_at_once(void)
{
    notices_rested();
    key_pressed("Ctrl+S");
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notice_post(&(NoticesCfg){.text = "The save ended.", .failed = 1});
    TEST_ASSERT_TRUE_MESSAGE(showing("The save ended."), "the command still runs, and its notice answers it");
    notices_commanded();
    notices_rested();
}

void test_a_notice_after_a_long_command_shows_at_once(void)
{
    notices_rested();
    key_pressed("Ctrl+S");
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_commanded();
    notice_post(&(NoticesCfg){.text = "The job ended.", .failed = 0});
    TEST_ASSERT_TRUE_MESSAGE(showing("The job ended."), "the time of an answer starts as the command ends");
    notices_rested();
}

void test_a_notice_of_a_command_of_the_command_line_shows_at_once(void)
{
    notices_rested();
    notices_commanded();
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_command();
    notice_post(&(NoticesCfg){.text = "No comment has it.", .failed = 1});
    TEST_ASSERT_TRUE(showing("No comment has it."));
    notices_commanded();
    notices_rested();
}

void test_a_notice_answering_nothing_waits_for_the_keys_to_rest(void)
{
    notices_rested();
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_input();
    notice_post(&(NoticesCfg){.text = "The run ended.", .failed = 0});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "typing goes on, and the notice waits");
    clock_passes(NOTICES_REST_MS + 100ULL);
    (void)notices_step();
    TEST_ASSERT_TRUE_MESSAGE(showing("The run ended."), "the keys at rest, it shows");
    notices_rested();
}

void test_a_break_shows_the_last_notice_waiting(void)
{
    notices_rested();
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_input();
    notice_post(&(NoticesCfg){.text = "First.", .failed = 0});
    notice_post(&(NoticesCfg){.text = "Second.", .failed = 0});
    TEST_ASSERT_FALSE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}));
    command_line_notices_break();
    TEST_ASSERT_TRUE(showing("Second."));
    notices_rested();
}

void test_focus_stops_every_notice_until_it_ends(void)
{
    notices_rested();
    notices_focus(&(NoticesCfg){.on = 1});
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Stopped by Do Not Disturb.", .failed = 0});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "Do Not Disturb stops a notice that answers a command");
    TEST_ASSERT_TRUE(notices_focused());
    TEST_ASSERT_EQUAL_UINT(1u, notices_waiting());
    command_line_notices_break();
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "a break does not end Do Not Disturb");
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_FOCUS});
    TEST_ASSERT_FALSE_MESSAGE(notices_focused(), "a press on Do Not Disturb ends it");
    TEST_ASSERT_TRUE(showing("Stopped by Do Not Disturb."));
    TEST_ASSERT_EQUAL_UINT(0u, notices_waiting());
    notices_rested();
}

void test_silence_puts_a_type_away_for_good_and_show_again_brings_it_back(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME",
                                .value = "build/harness/notices_home"));
    notices_rested();
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Formatted 3 places.", .failed = 0});
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_SILENCE});
    TEST_ASSERT_FALSE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}));
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Formatted 12 places.", .failed = 0});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "the type, its counts any, is put away");
    notice_post(&(NoticesCfg){.text = "Already formatted.", .failed = 0});
    TEST_ASSERT_TRUE_MESSAGE(showing("Already formatted."), "another type still shows");
    notices_show_again(&(NoticesCfg){.type = "Formatted # places."});
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Formatted 4 places.", .failed = 0});
    TEST_ASSERT_TRUE(showing("Formatted 4 places."));
    notices_rested();
}

void test_the_types_put_away_are_listed_one_a_line_and_none_where_none_is(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME",
                                .value = "build/harness/notices_home"));
    notices_rested();
    notices_show_again(&(NoticesCfg){.type = "Formatted # places."});
    notices_show_again(&(NoticesCfg){.type = "Saved # files."});
    char *away = notices_away_alloc();
    if (away != EMBED_NULL)
    {
        notices_away_end(&(NoticesCfg){.away = away});
    }
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Saved 2 files.", .failed = 0});
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_SILENCE});
    away = notices_away_alloc();
    TEST_ASSERT_NOT_NULL(away);
    CLI_TEST_ASSERT_CONTAINS("Saved # files.", away);
    notices_away_end(&(NoticesCfg){.away = away});
    notices_show_again(&(NoticesCfg){.type = "Saved # files."});
    notices_rested();
}

void test_the_types_put_away_are_restored_from_the_folders_entries(void)
{
    static const char s_changes[] = "{\"notices-away\":\"Restored # times.\\n\"}";
    char folder[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME",
                                .value = "build/harness/notices_home"));
    notices_rested();
    cli_unity_folder("notices_state", folder);
    TEST_ASSERT_TRUE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = folder, .changes = s_changes,
                                .length = EMBED_SIZEOF(s_changes) - 1u, .err_msg = &err_msg));
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_text_owner});
    TEST_ASSERT_NOT_NULL(entries.cell);
    notices_restore(&(NoticesCfg){.entries = &entries});
    state_entries_release(&(StateEntriesCfg){.entries = &entries, .owner = g_text_owner});
    char *const away = notices_away_alloc();
    TEST_ASSERT_NOT_NULL(away);
    CLI_TEST_ASSERT_CONTAINS("Restored # times.", away);
    notices_away_end(&(NoticesCfg){.away = away});
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Restored 3 times.", .failed = 0});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "a type restored as put away stays away");
    notices_show_again(&(NoticesCfg){.type = "Restored # times."});
    notices_rested();
}

void test_a_pointer_press_is_answered_at_once_and_the_notices_end_takes_every_notice_away(void)
{
    notices_rested();
    notices_pointer();
    notice_post(&(NoticesCfg){.text = "Pressed.", .failed = 0});
    TEST_ASSERT_TRUE_MESSAGE(showing("Pressed."), "a notice answering a pointer press shows at once");
    notices_rested();
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_input();
    notice_post(&(NoticesCfg){.text = "Nothing answered.", .failed = 0});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "a notice answering no command waits after input");
    notices_end();
    TEST_ASSERT_FALSE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}));
    TEST_ASSERT_EQUAL_UINT(0u, notices_waiting());
}
