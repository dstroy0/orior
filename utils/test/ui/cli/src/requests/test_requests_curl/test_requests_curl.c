// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_requests_curl.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/requests/requests_curl.c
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

static char s_out[16u << 20u];

static int s_home_set;

static int s_parsed_live;

// the request `line` sends, written as a request of a file, into s_out: 1, or 0 where it is no curl line
static int curl_read(const char *line)
{
    char written[4096];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea out = {written, EMBED_SIZEOF(written), 0ULL};
    if (!EMBED_CALL(cli_requests_table.from_curl, CliRequestsCfg, .line_text = line, .size = CLI_UNITY_LENGTH(line),
                    .out = &out, .err_msg = &err_msg))
    {
        return 0;
    }
    unsigned int read = JSON_NONE;
    const Json *const json = cli_unity_parsed(written, out.at, &read);
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = read, .length_pointer = EMBED_NULL);
    const char *const copied = (text != EMBED_NULL) ? text : "";
    memor.cpy(&(MemoriaCfg){.dst = s_out, .src = copied, .bytes = CLI_UNITY_LENGTH(copied) + 1u});
    return text != EMBED_NULL;
}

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

void test_a_curl_line_becomes_a_request(void)
{
    TEST_ASSERT_TRUE(curl_read("curl 'https://api.example.com/v1/items?x=1' \\\n  -H 'Accept: application/json' "
                               "\\\n  -H \"Authorization: Bearer abc\" \\\n  --data-raw $'{\"a\":\"it\\'s\"}' \\\n "
                               " --compressed"));
    TEST_ASSERT_EQUAL_STRING("POST https://api.example.com/v1/items?x=1\nAccept: application/json\nAuthorization: "
                             "Bearer abc\nContent-Type: application/x-www-form-urlencoded\n\n{\"a\":\"it's\"}\n",
                             s_out);
}

void test_curl_g_appends_the_data_in_the_address(void)
{
    TEST_ASSERT_TRUE(curl_read("curl -G https://h/s -d q=a -d n=2"));
    TEST_ASSERT_EQUAL_STRING("GET https://h/s?q=a&n=2\n", s_out);
}

void test_curl_u_is_basic_authorization(void)
{
    TEST_ASSERT_TRUE(curl_read("curl -u me:pw -X DELETE http://h/x"));
    TEST_ASSERT_EQUAL_STRING("DELETE http://h/x\nAuthorization: Basic bWU6cHc=\n", s_out);
}

void test_curl_f_is_a_form_a_file_read_from_adjacent_it(void)
{
    TEST_ASSERT_TRUE(curl_read("curl -F name=me -F file=@a.png http://h/up"));
    CLI_TEST_ASSERT_CONTAINS("Content-Disposition: form-data; name=\"file\"; filename=\"a.png\"\n\n< a.png\n", s_out);
}

void test_a_curl_line_copied_for_cmd_is_read(void)
{
    TEST_ASSERT_TRUE(curl_read("curl ^\n  \"http://h/x\" ^\n  -H ^\"A: b^\""));
    TEST_ASSERT_EQUAL_STRING("GET http://h/x\nA: b\n", s_out);
}

void test_curl_json_agent_referer_cookie_and_urlencoded_data_are_read(void)
{
    TEST_ASSERT_TRUE(
        curl_read("curl --json {} -A ua -e ref -b c=1 --data-urlencode 'q=a b' -H nocolon -F plain --url=http://h/x"));
    TEST_ASSERT_EQUAL_STRING(
        "POST http://h/x\nContent-Type: application/json\nAccept: application/json\nUser-Agent: ua\nReferer: ref\n"
        "Cookie: c=1\n\n{}&q=a%20b\n",
        s_out);
}

void test_curl_i_is_a_head_and_a_flag_with_no_value_is_refused(void)
{
    TEST_ASSERT_TRUE(curl_read("curl -I http://h/x"));
    TEST_ASSERT_EQUAL_STRING("HEAD http://h/x\n", s_out);
    TEST_ASSERT_FALSE(curl_read("curl http://h/x -H"));
}

void test_another_programs_line_is_not_read(void)
{
    TEST_ASSERT_FALSE(curl_read("wget http://h"));
}

void test_a_curl_line_written_reads_back_as_the_request(void)
{
    char back[4096];
    curl_write(back);
    TEST_ASSERT_TRUE(curl_read(back));
    TEST_ASSERT_EQUAL_STRING("PUT http://h/x\nA: it's\nContent-Type: application/x-www-form-urlencoded\n\n{}\n", s_out);
}
