// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_plugins_program.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_plugins_program.c
//
// Its cases come from the first suite test_servers_plugins.
//
// test_servers_plugins.c: a plugin's language server is started as its plugin.json names it, sent a file of its
// language as the editor opens it, its diagnostics join the file's, a request it sends goes to the window and the
// answer returns, and it stops
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static unsigned int s_event_count;

static char s_error[1024];

static VerbaLinea s_err_msg;

static char s_file[CLI_PATH_MAX_LEN];

static int s_started;

static int s_opened;

void setUp(void)
{
    cli_unity_begun();
    s_event_count = 0u;
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
    s_started = 0;
    s_opened = 0;
}

void tearDown(void)
{
    if (s_opened)
    {
        char closed[64];
        VerbaLinea closing = {closed, sizeof(closed), 0ULL};
        (void)EMBED_CALL(cli_servers_path_out_err_msg_from_to.close, CliServersPathOutErrMsgFromToCfg, .path = s_file,
                         .err_msg = &closing);
    }
    if (s_started)
    {
        EMBED_CALL(cli_servers_root_sink.plugin_stop, CliServersRootSinkCfg, .id = "standin");
    }
}

void test_the_folder_mark_in_options_is_the_folder_escaped_for_json(void)
{
    static const char s_text[] = "{\"at\":\"{folder}/x\"}";
    char out[256];
    VerbaLinea escaped = {out, sizeof(out), 0ULL};
    EMBED_CALL(cli_servers_text_internal.plugin_folder_append, CliServersTextCtx, .written = &escaped, .text = s_text,
               .length = sizeof(s_text) - 1u, .folder = "C:\\a \"b\"", .escaped = 1);
    (void)mmgr_line_finish(&escaped);
    TEST_ASSERT_EQUAL_STRING("{\"at\":\"C:\\\\a \\\"b\\\"/x\"}", out);
}

void test_the_folder_mark_in_an_argument_is_the_folder_unchanged(void)
{
    char word[256];
    VerbaLinea plain = {word, sizeof(word), 0ULL};
    EMBED_CALL(cli_servers_text_internal.plugin_folder_append, CliServersTextCtx, .written = &plain,
               .text = "{folder}/x", .length = 10ULL, .folder = "C:\\a", .escaped = 0);
    (void)mmgr_line_finish(&plain);
    TEST_ASSERT_EQUAL_STRING("C:\\a/x", word);
}
