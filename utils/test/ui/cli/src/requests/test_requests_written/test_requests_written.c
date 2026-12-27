// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_requests_written.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/requests/requests_written.c
//
// Its cases come from the first suite test_requests.
//
// test_requests.c: a file's requests are read with their names, lines, headers and bodies; variables come from the file
// and the environment chosen, the private values over the shared; the private file is made beside the file and named in
// the .gitignore; a curl line becomes a request and a request a curl line; and each request stores its last answers,
// the last first
#include "ui/cli/src/requests/requests_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliRequestsParsed s_parsed;

static char s_out[16u << 20u];

static int s_home_set;

static int s_parsed_live;

void setUp(void)
{
    char home[PATH_MAX_LEN];
    cli_unity_begun();
    if (!s_home_set)
    {
        s_home_set = 1;
        cli_unity_folder("requests_home", home);
        (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    }
}

void tearDown(void)
{
    if (s_parsed_live)
    {
        s_parsed_live = 0;
        g_platform_guard->buf_release(s_parsed.requests, g_requests_owner);
        g_platform_guard->buf_release(s_parsed.text, g_requests_owner);
        s_parsed.requests = EMBED_NULL;
        s_parsed.requests_capacity = 0u;
        s_parsed.text = EMBED_NULL;
        s_parsed.text_capacity = 0ULL;
        s_parsed.count = 0u;
        s_parsed.variables = 0u;
        s_parsed.used = 0ULL;
        s_parsed.full = 0;
    }
}

void test_a_requests_key_is_its_name_or_its_method_and_address(void)
{
    static const char s_calls[] = "### make\nGET http://h/a\n\n### other\nGET http://h/b\n\n###\nPOST http://h/c\n";
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_text_table.key_at, CliRequestsTextCfg, .text = s_calls,
                                .size = EMBED_SIZEOF(s_calls) - 1u, .line = 1ULL, .out = &out, .err_msg = &err_msg));
    CLI_TEST_ASSERT_TEXT("make", s_out, out.at);
    out.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_text_table.key_at, CliRequestsTextCfg, .text = s_calls,
                                .size = EMBED_SIZEOF(s_calls) - 1u, .line = 4ULL, .out = &out, .err_msg = &err_msg));
    CLI_TEST_ASSERT_TEXT("other", s_out, out.at);
    out.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_text_table.key_at, CliRequestsTextCfg, .text = s_calls,
                                .size = EMBED_SIZEOF(s_calls) - 1u, .line = 7ULL, .out = &out, .err_msg = &err_msg));
    CLI_TEST_ASSERT_TEXT("POST http://h/c", s_out, out.at);
}
