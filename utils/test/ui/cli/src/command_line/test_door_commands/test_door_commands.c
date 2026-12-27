// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_door_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/door_commands.c
//
// The sessions, the door macros, the door's answer and the notices are stand-ins that write down what they get
#include "includes/develop/editor/document.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/machine/reach.h"
#include "includes/text/messages/messages.h"
#include "includes/window/input_event.h"
#include "ui/cli/src/command_line/door_commands.h"
#include "ui/cli/src/comms/macro.h"
#include "ui/cli/src/comms/sessions.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_notice[ERR_MSG_MAX_LEN];
static int s_notice_failed;
static char s_answer[ERR_MSG_MAX_LEN];
static int s_answer_done;
static char s_text[ERR_MSG_MAX_LEN];
static int s_text_ok;
static int s_whole;
static int s_takes;
static int s_records;
static char s_step[LABEL_MAX_LEN];
static unsigned int s_step_words;
static unsigned long long s_times;
static char s_sender[LABEL_MAX_LEN];

static void kept(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, capacity, 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

static void notice_given(const NoticesCfg *args)
{
    kept(s_notice, EMBED_SIZEOF(s_notice), args->text);
    s_notice_failed = args->failed;
}

static void answer_given(const ReachCfg *args)
{
    kept(s_answer, EMBED_SIZEOF(s_answer), args->text);
    s_answer_done = args->done;
}

static int why_given(VerbaLinea *err_msg)
{
    mmgr_line_put(err_msg, s_takes ? "" : "why");
    return s_takes;
}

static int record_given(const CliDoorMacroCfg *args)
{
    return why_given(args->err_msg);
}

static int stop_given(const CliDoorMacroCfg *args)
{
    mmgr_line_put(args->out, "walk: 2 steps");
    return 1;
}

static int recorded_given(const CliDoorMacroCfg *args)
{
    kept(s_step, EMBED_SIZEOF(s_step), args->command);
    s_step_words = args->count;
    return 1;
}

static void list_given(const CliDoorMacroCfg *args)
{
    (void)args;
    kept(s_text, EMBED_SIZEOF(s_text), "no macros");
    s_text_ok = 1;
}

static int send_given(const CliDoorMacroCfg *args)
{
    s_times = args->times;
    kept(s_sender, EMBED_SIZEOF(s_sender), (args->sender != EMBED_NULL) ? args->sender : "");
    kept(s_text, EMBED_SIZEOF(s_text), "sent");
    s_text_ok = 1;
    return why_given(args->err_msg);
}

static void answered_given(const CliDoorMacroCfg *args)
{
    (void)mmgr_line_finish(args->out);
    kept(s_text, EMBED_SIZEOF(s_text), args->out->out);
    s_text_ok = args->ok;
}

static int macro_step_given(const CliDoorMacroCfg *args)
{
    mmgr_line_put(args->out, s_whole ? s_text : "");
    *args->done = s_text_ok;
    return s_whole;
}

static int none_given(void)
{
    return 0;
}

static int records_given(void)
{
    return s_records;
}

static int join_given(const CliSessionsCfg *args)
{
    kept(s_text, EMBED_SIZEOF(s_text), args->address);
    s_text_ok = 1;
    return why_given(args->err_msg);
}

static int session_send_given(const CliSessionsCfg *args)
{
    kept(s_text, EMBED_SIZEOF(s_text), args->command);
    s_step_words = args->count;
    s_text_ok = 1;
    return why_given(args->err_msg);
}

static void session_list_given(const CliSessionsCfg *args)
{
    (void)args;
    kept(s_text, EMBED_SIZEOF(s_text), "no sessions");
    s_text_ok = 1;
}

static void refused_given(const CliSessionsCfg *args)
{
    (void)mmgr_line_finish(args->err_msg);
    kept(s_text, EMBED_SIZEOF(s_text), args->err_msg->out);
    s_text_ok = 0;
}

static int session_step_given(const CliSessionsCfg *args)
{
    mmgr_line_put(args->out, s_whole ? s_text : "");
    *args->done = s_text_ok;
    return s_whole;
}

// the question for the words of a command, which the door gets as a notice
static int words_asked(const CliViewCommandsCfg *args)
{
    kept(s_notice, EMBED_SIZEOF(s_notice), args->name);
    return 0;
}

static const struct
{
    int (*ask)(const CliViewCommandsCfg *args);
} s_test_view = {words_asked};

static const struct
{
    int (*record)(const CliDoorMacroCfg *args);
    int (*stop)(const CliDoorMacroCfg *args);
    int (*recorded)(const CliDoorMacroCfg *args);
    void (*list)(const CliDoorMacroCfg *args);
    int (*forget)(const CliDoorMacroCfg *args);
    int (*send)(const CliDoorMacroCfg *args);
    int (*step)(const CliDoorMacroCfg *args);
    void (*answered)(const CliDoorMacroCfg *args);
} s_test_macro = {record_given, stop_given, recorded_given,   list_given,
                  record_given, send_given, macro_step_given, answered_given};

static const struct
{
    int (*join)(const CliSessionsCfg *args);
    int (*leave)(const CliSessionsCfg *args);
    void (*list)(const CliSessionsCfg *args);
    int (*send)(const CliSessionsCfg *args);
    int (*step)(const CliSessionsCfg *args);
    void (*refused)(const CliSessionsCfg *args);
} s_test_sessions = {join_given, join_given, session_list_given, session_send_given, session_step_given, refused_given};

#define cli_view_commands s_test_view
#define notice_post notice_given
#define reach_held_answer answer_given
#define cli_door_macro s_test_macro
#define cli_door_macro_pending none_given
#define cli_door_macro_recording records_given
#define cli_sessions s_test_sessions
#define cli_sessions_pending none_given
#include "ui/cli/src/command_line/door_commands.c"
#undef cli_view_commands
#undef notice_post
#undef reach_held_answer
#undef cli_door_macro
#undef cli_door_macro_pending
#undef cli_door_macro_recording
#undef cli_sessions
#undef cli_sessions_pending

// ---- the fixture ----

static const char *const s_none[1] = {EMBED_NULL};

void setUp(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_begun();
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    cli_door_commands_begin();
    s_notice[0] = '\0';
    s_answer[0] = '\0';
    s_step[0] = '\0';
    s_notice_failed = 0;
    s_answer_done = -1;
    s_whole = 1;
    s_takes = 1;
    s_records = 0;
}

void tearDown(void)
{
    document_telemetry_off();
}

static int ran(const char *name, const char *const *words, unsigned int count)
{
    int answer = -1;
    (void)cli_door_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = "tree", .ran_out = &answer});
    return answer;
}

// the same through the door
static int door_ran(const char *name, const char *const *words, unsigned int count)
{
    cli_door_commands_came(&(CliViewCommandsCfg){.name = name, .words = words, .count = count});
    const int answer = ran(name, words, count);
    cli_door_commands_went();
    return answer;
}

#define WORDS(...)                                                                                                     \
    (const char *const[]){__VA_ARGS__}, (EMBED_SIZEOF(((const char *const[]){__VA_ARGS__})) / EMBED_SIZEOF(char *))

// ---- the cases ----

void test_a_name_of_no_command_here_is_left_alone(void)
{
    TEST_ASSERT_EQUAL_INT(-1, ran("nowhere", s_none, 0u));
    TEST_ASSERT_NULL(cli_door_commands_pointer_taken());
    TEST_ASSERT_NULL(cli_door_commands_ask_taken());
    TEST_ASSERT_FALSE(cli_door_commands_step());
}

void test_a_command_with_too_few_words_names_the_words(void)
{
    static const char *const s_names[7] = {"ask",          "door-record", "door-send", "pointer",
                                           "session-join", "raw",         "telemetry"};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        s_notice[0] = '\0';
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, door_ran(s_names[at], s_none, 0u), s_names[at]);
        TEST_ASSERT_EQUAL_STRING(s_names[at], s_notice);
    }
    TEST_ASSERT_EQUAL_INT(0, door_ran("session-send", WORDS("help")));
    TEST_ASSERT_FALSE(cli_door_commands_step());
}

void test_an_answer_goes_through_the_door_where_its_command_came(void)
{
    s_whole = 0;
    TEST_ASSERT_EQUAL_INT(REACH_HOLD, door_ran("door-record", WORDS("walk")));
    TEST_ASSERT_TRUE(cli_door_commands_step());
    TEST_ASSERT_EQUAL_STRING("", s_answer);
    // the second command does not join the wait of the first
    TEST_ASSERT_EQUAL_INT(0, door_ran("door-macros", s_none, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("macro.macro-sent-already"), s_notice);
    s_whole = 1;
    TEST_ASSERT_TRUE(cli_door_commands_step());
    TEST_ASSERT_EQUAL_STRING("recording walk", s_answer);
    TEST_ASSERT_EQUAL_INT(1, s_answer_done);
    TEST_ASSERT_FALSE(cli_door_commands_step());
    TEST_ASSERT_EQUAL_INT(REACH_HOLD, door_ran("door-forget", WORDS("walk")));
    (void)cli_door_commands_step();
    TEST_ASSERT_EQUAL_STRING("forgot walk", s_answer);
    TEST_ASSERT_EQUAL_INT(REACH_HOLD, door_ran("door-stop", s_none, 0u));
    (void)cli_door_commands_step();
    TEST_ASSERT_EQUAL_STRING("walk: 2 steps", s_answer);
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(REACH_HOLD, door_ran("door-record", WORDS("walk")));
    (void)cli_door_commands_step();
    TEST_ASSERT_EQUAL_STRING("why", s_answer);
    TEST_ASSERT_EQUAL_INT(0, s_answer_done);
}

void test_an_answer_for_a_person_is_a_notice(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("sessions", s_none, 0u));
    TEST_ASSERT_TRUE(cli_door_commands_step());
    TEST_ASSERT_EQUAL_STRING("no sessions", s_notice);
    TEST_ASSERT_FALSE(s_notice_failed);
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(1, ran("session-leave", WORDS("nobody")));
    (void)cli_door_commands_step();
    TEST_ASSERT_EQUAL_STRING("why", s_notice);
    TEST_ASSERT_TRUE(s_notice_failed);
    TEST_ASSERT_EQUAL_STRING("", s_answer);
}

void test_the_sessions_take_their_words(void)
{
    TEST_ASSERT_EQUAL_INT(REACH_HOLD, door_ran("session-join", WORDS("host:tree", "--git")));
    TEST_ASSERT_EQUAL_INT(0, door_ran("sessions", s_none, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("sessions.answer-still-gathered"), s_notice);
    (void)cli_door_commands_step();
    TEST_ASSERT_EQUAL_STRING("host:tree", s_answer);
    TEST_ASSERT_EQUAL_INT(REACH_HOLD, door_ran("session-send", WORDS("help", "telemetry", "on")));
    TEST_ASSERT_EQUAL_UINT(1u, s_step_words);
    (void)cli_door_commands_step();
    TEST_ASSERT_EQUAL_STRING("telemetry", s_answer);
}

void test_a_macro_goes_as_often_as_the_words_say(void)
{
    TEST_ASSERT_EQUAL_INT(REACH_HOLD, door_ran("door-send", WORDS("walk", "2", "--as", "robot")));
    TEST_ASSERT_TRUE(s_times == 2ULL);
    TEST_ASSERT_EQUAL_STRING("robot", s_sender);
    (void)cli_door_commands_step();
    TEST_ASSERT_EQUAL_STRING("sent", s_answer);
    TEST_ASSERT_EQUAL_INT(REACH_HOLD, door_ran("door-send", WORDS("walk")));
    TEST_ASSERT_TRUE(s_times == 1ULL);
    TEST_ASSERT_EQUAL_STRING("", s_sender);
    (void)cli_door_commands_step();
    TEST_ASSERT_EQUAL_INT(0, door_ran("door-send", WORDS("walk", "often")));
    TEST_ASSERT_FALSE(cli_door_commands_step());
}

void test_a_macro_that_records_takes_each_command_of_the_door_but_its_own(void)
{
    s_records = 1;
    (void)door_ran("door-stop", s_none, 0u);
    TEST_ASSERT_EQUAL_STRING("", s_step);
    (void)door_ran("raw", WORDS("on"));
    TEST_ASSERT_EQUAL_STRING("raw", s_step);
    (void)door_ran("save", WORDS("a", "b"));
    TEST_ASSERT_EQUAL_STRING("save", s_step);
    TEST_ASSERT_EQUAL_UINT(2u, s_step_words);
    s_step[0] = '\0';
    (void)ran("raw", WORDS("off"));
    TEST_ASSERT_EQUAL_STRING("", s_step);
}

void test_the_raw_input_and_the_lock_turn_and_the_motion_counts(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("raw", WORDS("on")));
    TEST_ASSERT_EQUAL_INT(1, ran("raw", WORDS("lock")));
    TEST_ASSERT_TRUE(cli_door_commands_input()->raw && cli_door_commands_input()->lock);
    TEST_ASSERT_EQUAL_INT(1, ran("raw", WORDS("off")));
    TEST_ASSERT_TRUE(!cli_door_commands_input()->raw && cli_door_commands_input()->lock);
    TEST_ASSERT_EQUAL_INT(1, ran("raw", WORDS("free")));
    TEST_ASSERT_FALSE(cli_door_commands_input()->lock);
    TEST_ASSERT_EQUAL_INT(0, ran("raw", WORDS("sideways")));
    cli_door_commands_moved(5, -3);
    cli_door_commands_moved(5, -3);
    TEST_ASSERT_EQUAL_INT(REACH_HOLD, door_ran("raw", WORDS("read")));
    (void)cli_door_commands_step();
    TEST_ASSERT_EQUAL_STRING("10 -6", s_answer);
    TEST_ASSERT_EQUAL_INT(REACH_HOLD, door_ran("raw", WORDS("read")));
    (void)cli_door_commands_step();
    TEST_ASSERT_EQUAL_STRING("0 0", s_answer);
}

void test_the_telemetry_turns(void)
{
    TEST_ASSERT_FALSE(cli_door_commands_telemetry());
    TEST_ASSERT_EQUAL_INT(1, ran("telemetry", WORDS("on")));
    TEST_ASSERT_TRUE(cli_door_commands_telemetry());
    TEST_ASSERT_EQUAL_INT(0, ran("telemetry", WORDS("maybe")));
    TEST_ASSERT_TRUE(cli_door_commands_telemetry());
    TEST_ASSERT_EQUAL_INT(1, ran("telemetry", WORDS("off")));
    TEST_ASSERT_FALSE(cli_door_commands_telemetry());
}

void test_the_question_of_the_dialog_is_read_off_the_words(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("ask", WORDS("title", "body", "yes", "no")));
    const CliDoorAsk *ask = cli_door_commands_ask_taken();
    TEST_ASSERT_NOT_NULL(ask);
    TEST_ASSERT_EQUAL_STRING("title", ask->title);
    TEST_ASSERT_EQUAL_STRING("no", ask->labels[1]);
    TEST_ASSERT_EQUAL_UINT(2u, ask->count);
    TEST_ASSERT_FALSE(ask->error);
    TEST_ASSERT_NULL(cli_door_commands_ask_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("ask", WORDS("--error", "title", "body", "yes")));
    ask = cli_door_commands_ask_taken();
    TEST_ASSERT_TRUE((ask != EMBED_NULL) && ask->error && (ask->count == 1u));
    TEST_ASSERT_EQUAL_INT(0, ran("ask", WORDS("--error", "title", "body")));
    TEST_ASSERT_NULL(cli_door_commands_ask_taken());
}

void test_the_pointer_reads_its_verbs(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("pointer", WORDS("300", "260")));
    const PointerDrive *pointer = cli_door_commands_pointer_taken();
    TEST_ASSERT_NOT_NULL(pointer);
    TEST_ASSERT_TRUE((pointer->verb == POINTER_DRIVE_MOVE) && (pointer->hand == EMBED_NULL));
    TEST_ASSERT_TRUE((pointer->x[0] == 300) && (pointer->y[0] == 260));
    TEST_ASSERT_NULL(cli_door_commands_pointer_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("pointer", WORDS("--as", "robot", "click", "right")));
    pointer = cli_door_commands_pointer_taken();
    TEST_ASSERT_TRUE((pointer->verb == POINTER_DRIVE_CLICK) && (pointer->button == BUTTON_RIGHT));
    TEST_ASSERT_EQUAL_STRING("robot", pointer->hand);
    TEST_ASSERT_EQUAL_INT(1, ran("pointer", WORDS("drag", "1", "2", "3", "4")));
    pointer = cli_door_commands_pointer_taken();
    TEST_ASSERT_TRUE((pointer->places == 2u) && (pointer->x[1] == 3) && (pointer->y[1] == 4));
    TEST_ASSERT_EQUAL_INT(1, ran("pointer", WORDS("wheel", "up", "2")));
    TEST_ASSERT_EQUAL_INT(-2, cli_door_commands_pointer_taken()->rows);
    TEST_ASSERT_EQUAL_INT(1, ran("pointer", WORDS("wheel", "down")));
    TEST_ASSERT_EQUAL_INT(1, cli_door_commands_pointer_taken()->rows);
    TEST_ASSERT_EQUAL_INT(1, ran("pointer", WORDS("to", "menu", "Go", "To", "--speed", "400")));
    pointer = cli_door_commands_pointer_taken();
    TEST_ASSERT_EQUAL_STRING("menu", pointer->type);
    TEST_ASSERT_EQUAL_STRING("Go To", pointer->name);
    TEST_ASSERT_EQUAL_UINT(400u, pointer->speed);
    TEST_ASSERT_EQUAL_INT(1, ran("pointer", WORDS("to", "grip")));
    TEST_ASSERT_EQUAL_UINT(GLIDE_SPEED, cli_door_commands_pointer_taken()->speed);
    TEST_ASSERT_EQUAL_INT(1, ran("pointer", WORDS("off")));
    TEST_ASSERT_EQUAL_UINT(POINTER_DRIVE_OFF, cli_door_commands_pointer_taken()->verb);
}

void test_the_pointer_refuses_words_that_it_does_not_know(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("300")));
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("300", "far")));
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("1", "2", "3", "4")));
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("99999999999", "2")));
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("--as", "robot")));
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("drag", "1")));
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("drag")));
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("wheel", "sideways")));
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("to")));
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("to", "tool")));
    TEST_ASSERT_EQUAL_INT(0, ran("pointer", WORDS("to", "tool", "run", "--speed")));
    TEST_ASSERT_NULL(cli_door_commands_pointer_taken());
}
