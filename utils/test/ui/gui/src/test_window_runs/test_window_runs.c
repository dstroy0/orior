// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_window_runs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/gui/src/window_runs.c
//
// The machine's processes and the start of a debug session are the case's own. The start records the language that
// the window asked for, and then refuses, so that no debugger runs and the window opens no pane
#include "ui/cli/src/debug/debug.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/gui/src/window_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the machine's processes as the case lists them, in the JSON that cli_debug_processes writes
static const char *s_processes;

static void processes_given(const CliDebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out, s_processes);
}

// the language of the last session that the window asked to start
static char s_language[CLI_NAME_MAX_LEN];

static int start_given(const CliDebugRootCfg *args)
{
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                           .json_read = args->json, .object = args->start, .name = "language");
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = member, .length_pointer = &length);
    VerbaLinea line = {s_language, sizeof(s_language), 0ULL};
    mmgr_line_put_n(&line, (text != NULL) ? text : "", (text != NULL) ? length : 0ULL);
    (void)mmgr_line_finish(&line);
    mmgr_line_put(args->err_msg, "the case starts no session");
    return 0;
}

static const CliDebugRootNs s_test_debug_root = {.start = start_given};

// the source compiled here, with the case's processes and session start
#define cli_debug_processes processes_given
#define cli_debug_root s_test_debug_root
#include "ui/gui/src/window_runs.c"
#undef cli_debug_processes
#undef cli_debug_root

// ---- the fixture ----

static GuiWindow s_window;

void setUp(void)
{
    cli_unity_begun();
    s_language[0] = '\0';
}

void tearDown(void)
{
}

// an attach to the process `pid`, its language the word `language` where that is not NULL
static void attached(const char *pid, const char *language)
{
    const char *const words[2] = {pid, language};
    s_language[0] = '\0';
    (void)window_debug_run(&(GuiWindowCtx){
        .window = &s_window, .name = "attach-process", .words = words, .count = (language != NULL) ? 2u : 1u});
}

// ---- Attach to Process ----

void test_an_attach_by_number_starts_python_for_a_python_program_and_c_for_any_other(void)
{
    s_processes = "[{\"pid\":10,\"name\":\"python3.12\",\"command\":\"\"},"
                  "{\"pid\":20,\"name\":\"server\",\"command\":\"\"},"
                  "{\"pid\":30,\"name\":\"Python\",\"command\":\"\"},"
                  "{\"pid\":40,\"name\":\"py\",\"command\":\"\"}]";
    attached("10", NULL);
    TEST_ASSERT_EQUAL_STRING("python", s_language);
    // a program whose name does not hold python, and one whose name is shorter than python, is C
    attached("20", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_language);
    attached("40", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_language);
    // the name's case does not count
    attached("30", NULL);
    TEST_ASSERT_EQUAL_STRING("python", s_language);
    // a number that no process has is C, and a language among the words wins over the program's
    attached("50", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_language);
    attached("10", "rust");
    TEST_ASSERT_EQUAL_STRING("rust", s_language);
}
