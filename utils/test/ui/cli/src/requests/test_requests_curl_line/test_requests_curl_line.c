// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_requests_curl_line.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/requests/requests_curl_line.c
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

static CliRequestsSent s_sent;

static int s_home_set;

static int s_parsed_live;

// a APPEND of a header and a body set in s_sent and written as a curl line into `back`, which is sized for 4096
static void curl_write(char *back)
{
    char written[4096];
    memor.set(&(MemoriaCfg){.dst = &s_sent, .val = 0, .bytes = EMBED_SIZEOF(s_sent)});
    memor.cpy(&(MemoriaCfg){.dst = s_sent.method, .src = "PUT", .bytes = 4ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_sent.url, .src = "http://h/x", .bytes = 11ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_sent.header_name[0], .src = "A", .bytes = 2ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_sent.header_value[0], .src = "it's", .bytes = 5ULL});
    s_sent.headers = 1u;
    s_sent.body = "{}";
    s_sent.body_size = 2ULL;
    VerbaLinea out = {written, EMBED_SIZEOF(written), 0ULL};
    EMBED_CALL(cli_requests_out_internal.curl_write, CliRequestsOutCtx, .sent = &s_sent, .out = &out);
    unsigned int read = JSON_NONE;
    const Json *const json = cli_unity_parsed(written, out.at, &read);
    const char *const curl = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = read, .length_pointer = EMBED_NULL);
    const char *const copied = (curl != EMBED_NULL) ? curl : "";
    memor.cpy(&(MemoriaCfg){.dst = back, .src = copied, .bytes = CLI_UNITY_LENGTH(copied) + 1u});
}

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

void test_a_request_becomes_a_curl_line(void)
{
    char back[4096];
    curl_write(back);
    TEST_ASSERT_EQUAL_STRING("curl \\\n  -X PUT \\\n  'http://h/x' \\\n  -H 'A: it'\\''s' \\\n  --data-raw '{}'", back);
}
