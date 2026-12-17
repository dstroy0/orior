// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_requests_history.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/requests/requests_history.c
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

static CliRequestsAnswer s_answer;

static char s_out[16u << 20u];

static char s_big[CLI_REQUESTS_HISTORY_BODY_MAX + 10u];

static char s_root[CLI_PATH_MAX_LEN];

static int s_home_set;

static int s_parsed_live;

static const CliJson *s_json;

// the answers stored for the request at `line` of the history's file, read into the shared tree: the array of them
static unsigned int answers_read(unsigned long long line)
{
    static const char s_calls[] = "### make\nGET http://h/a\n\n### other\nGET http://h/b\n\n### none\nGET "
                                  "http://h/c\n\n### big\nGET http://h/d\n";
    char why[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    (void)EMBED_CALL(cli_requests_text_table.answers, CliRequestsTextCfg, .root = s_root, .path = "calls.http",
                     .text = s_calls, .size = sizeof(s_calls) - 1u, .line = line, .out = &out, .err_msg = &err_msg);
    unsigned int read = CLI_JSON_NONE;
    s_json = cli_unity_parsed(s_out, out.at, &read);
    return EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json, .object = read,
                      .name = "answers");
}

// an answer at `at` with `size` bytes of `body` stored under `key`: 1, or 0
static int answer_stored(const char *key, unsigned long long at, const char *body, unsigned long long size)
{
    char why[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    s_answer.at = at;
    s_answer.status = 200u;
    s_answer.body = (const unsigned char *)body;
    s_answer.size = size;
    return EMBED_CALL(cli_requests_err_msg_internal.history_save, CliRequestsErrMsgCtx, .root = s_root,
                      .path = "calls.http", .key_text = key, .key_size = CLI_UNITY_LENGTH(key), .answer = &s_answer,
                      .sent = &s_sent, .err_msg = &err_msg);
}

// the history's folder made, a GET set in s_sent
static void history_begun(void)
{
    cli_unity_folder("requests_stored", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_sent, .val = 0, .bytes = sizeof(s_sent)});
    memor.cpy(&(MemoriaCfg){.dst = s_sent.method, .src = "GET", .bytes = 4ULL});
    s_sent.body = "";
}

// more answers stored under `make` than a request stores, the first of them large, and one under `other`, once for the
// process, since the answers are stored under the home the process's tests share
static void answers_stored(void)
{
    static int s_stored = 0;
    if (s_stored)
    {
        return;
    }
    s_stored = 1;
    history_begun();
    memor.set(&(MemoriaCfg){.dst = s_big, .val = 'x', .bytes = sizeof(s_big)});
    for (unsigned int at = 0u; at < (CLI_REQUESTS_HISTORY_MAX + 2u); at += 1u)
    {
        TEST_ASSERT_TRUE(answer_stored("make", at, s_big, (at == 0u) ? sizeof(s_big) : 0ULL));
    }
    TEST_ASSERT_TRUE(answer_stored("other", 99ULL, "", 0ULL));
}

void setUp(void)
{
    char home[CLI_PATH_MAX_LEN];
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
        g_platform_guard->buf_release(s_parsed.requests, g_cli_requests_owner);
        g_platform_guard->buf_release(s_parsed.text, g_cli_requests_owner);
        s_parsed.requests = NULL;
        s_parsed.requests_capacity = 0u;
        s_parsed.text = NULL;
        s_parsed.text_capacity = 0ULL;
        s_parsed.count = 0u;
        s_parsed.variables = 0u;
        s_parsed.used = 0ULL;
        s_parsed.full = 0;
    }
}

void test_a_request_stores_its_last_answers_the_last_first(void)
{
    answers_stored();
    const unsigned int make = answers_read(1ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = s_json,
                                .node = make, .type = CFG_JSON_ARRAY));
    TEST_ASSERT_EQUAL_UINT(CLI_REQUESTS_HISTORY_MAX, s_json->node[make].count);
    for (unsigned int at = 0u; at < CLI_REQUESTS_HISTORY_MAX; at += 1u)
    {
        char required[16];
        VerbaLinea line = {required, sizeof(required), 0ULL};
        const unsigned int when =
            EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                       .object = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = s_json, .array = make, .index = at),
                       .name = "at");
        mmgr_line_decimal(&line, CLI_REQUESTS_HISTORY_MAX + 1u - at, 1u);
        TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, when);
        CLI_TEST_ASSERT_TEXT(required, s_json->text + s_json->node[when].text, s_json->node[when].length);
    }
}

void test_each_request_stores_its_own_answers(void)
{
    answers_stored();
    const unsigned int other = answers_read(4ULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_json->node[other].count);
}

void test_a_request_with_no_answers_stored_lists_none(void)
{
    answers_stored();
    const unsigned int none = answers_read(7ULL);
    TEST_ASSERT_EQUAL_UINT(0u, s_json->node[none].count);
}

void test_a_large_answers_body_is_stored_cut(void)
{
    history_begun();
    memor.set(&(MemoriaCfg){.dst = s_big, .val = 'y', .bytes = sizeof(s_big)});
    TEST_ASSERT_TRUE(answer_stored("big", 0ULL, s_big, sizeof(s_big)));
    const unsigned int answers = answers_read(10ULL);
    const unsigned int big = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                        .json_read = s_json, .array = answers, .index = 0u);
    const unsigned int body = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                         .object = big, .name = "body");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = s_json,
                                .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                   .json_read = s_json, .object = big, .name = "cut"),
                                .type = CFG_JSON_TRUE));
    TEST_ASSERT_EQUAL_UINT64(CLI_REQUESTS_HISTORY_BODY_MAX, s_json->node[body].length);
}
