// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_requests_parse.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/requests/requests_parse.c
//
// The cases read a file of requests, with the names, the lines, the headers and the bodies of its requests. The last
// case reads the file on two threads at the same time
#include "ui/cli/src/requests/requests_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_file[] =
    "@base = http://{{host}}/v1\n\n### List them\nGET {{base}}/items\n    ?page=2\nAccept: application/json\n# a "
    "comment\n\n###\n# @name make\n# @no-redirect\nPOST {{base}}/items\nContent-Type: application/json\n\n{\"name\": "
    "\"{{who}}\"}\n\n> {% client.test(); %}\n\n### From a file\nhttp://example.com/upload\n\n< ./body.json\n";

static CliRequestsParsed s_parsed;

static int s_home_set;

static int s_parsed_live;

// a text of the parsed file's pool
static const char *parsed_text(CliRequestsText text)
{
    return EMBED_CALL(cli_requests_pool_internal.text, CliRequestsPoolCtx, .pool = s_parsed.text,
                      .text_requests_text = text);
}

// the key of a request of the parsed file, in a static text
static const char *request_key(const CliRequest *request)
{
    static char s_key[256];
    VerbaLinea line = {s_key, EMBED_SIZEOF(s_key), 0ULL};
    EMBED_CALL(cli_requests_parsed_internal.key, CliRequestsParsedCtx, .parsed_read = &s_parsed, .request = request,
               .out = &line);
    (void)mmgr_line_finish(&line);
    return s_key;
}

// `text` parsed into s_parsed
static void text_parsed(const char *text, unsigned long long size)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_text_size_parsed_internal.parse, CliRequestsTextSizeParsedCtx,
                                .text = text, .size = size, .parsed = &s_parsed));
    s_parsed_live = 1;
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

void test_a_files_three_requests_and_its_variable_are_read(void)
{
    text_parsed(s_file, EMBED_SIZEOF(s_file) - 1u);
    TEST_ASSERT_EQUAL_UINT(3u, s_parsed.count);
    TEST_ASSERT_EQUAL_UINT(1u, s_parsed.variables);
    TEST_ASSERT_EQUAL_STRING("base", parsed_text(s_parsed.variable_name[0]));
    TEST_ASSERT_EQUAL_STRING("http://{{host}}/v1", parsed_text(s_parsed.variable_value[0]));
}

void test_a_requests_name_method_continued_address_and_line_are_read(void)
{
    text_parsed(s_file, EMBED_SIZEOF(s_file) - 1u);
    const CliRequest *const list = &s_parsed.requests[0];
    TEST_ASSERT_EQUAL_STRING("List them", parsed_text(list->name));
    TEST_ASSERT_EQUAL_STRING("GET", parsed_text(list->method));
    TEST_ASSERT_EQUAL_STRING("{{base}}/items?page=2", parsed_text(list->url));
    TEST_ASSERT_EQUAL_UINT64(3ULL, list->line);
}

void test_a_requests_headers_are_read_and_it_has_no_body(void)
{
    text_parsed(s_file, EMBED_SIZEOF(s_file) - 1u);
    const CliRequest *const list = &s_parsed.requests[0];
    TEST_ASSERT_EQUAL_UINT(1u, list->headers);
    TEST_ASSERT_EQUAL_STRING("Accept", parsed_text(list->header_name[0]));
    TEST_ASSERT_EQUAL_STRING("application/json", parsed_text(list->header_value[0]));
    TEST_ASSERT_FALSE(list->has_body);
}

void test_a_request_named_with_no_redirect_and_its_body_is_read(void)
{
    text_parsed(s_file, EMBED_SIZEOF(s_file) - 1u);
    const CliRequest *const make = &s_parsed.requests[1];
    TEST_ASSERT_EQUAL_STRING("make", parsed_text(make->name));
    TEST_ASSERT_FALSE(make->redirect);
    TEST_ASSERT_TRUE(make->has_body);
    TEST_ASSERT_EQUAL_STRING("{\"name\": \"{{who}}\"}", parsed_text(make->body));
}

void test_a_body_read_from_a_file_names_it(void)
{
    text_parsed(s_file, EMBED_SIZEOF(s_file) - 1u);
    const CliRequest *const upload = &s_parsed.requests[2];
    TEST_ASSERT_EQUAL_STRING("GET", parsed_text(upload->method));
    TEST_ASSERT_TRUE(upload->has_body_file);
    TEST_ASSERT_EQUAL_STRING("./body.json", parsed_text(upload->body_file));
}

void test_a_line_names_the_request_it_is_in(void)
{
    text_parsed(s_file, EMBED_SIZEOF(s_file) - 1u);
    TEST_ASSERT_EQUAL_PTR(&s_parsed.requests[1], EMBED_CALL(cli_requests_internal.at, CliRequestsCtx,
                                                            .parsed_read = &s_parsed, .line_u64 = 14ULL));
}

void test_a_line_above_the_first_names_the_first(void)
{
    text_parsed(s_file, EMBED_SIZEOF(s_file) - 1u);
    TEST_ASSERT_EQUAL_PTR(&s_parsed.requests[0], EMBED_CALL(cli_requests_internal.at, CliRequestsCtx,
                                                            .parsed_read = &s_parsed, .line_u64 = 0ULL));
}

void test_a_requests_key_is_its_name_from_its_at_name_or_its_hash_line(void)
{
    text_parsed(s_file, EMBED_SIZEOF(s_file) - 1u);
    TEST_ASSERT_EQUAL_STRING("make", request_key(&s_parsed.requests[1]));
    TEST_ASSERT_EQUAL_STRING("From a file", request_key(&s_parsed.requests[2]));
}

void test_a_request_with_no_name_is_keyed_by_its_method_and_address(void)
{
    static const char s_bare[] = "http://example.com/upload";
    text_parsed(s_bare, EMBED_SIZEOF(s_bare) - 1u);
    TEST_ASSERT_EQUAL_STRING("GET http://example.com/upload", request_key(&s_parsed.requests[0]));
}

void test_a_files_read_is_sized_to_its_parts_and_twice_its_bytes(void)
{
    static const char s_bare[] = "http://example.com/upload";
    text_parsed(s_bare, EMBED_SIZEOF(s_bare) - 1u);
    TEST_ASSERT_EQUAL_UINT(1u, s_parsed.requests_capacity);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64((2u * EMBED_SIZEOF(s_bare)) + 64u, s_parsed.text_capacity);
}

// the parses of a thread beside the test: how many it does, and how many gave other requests than the file has
#define PARSES_BESIDE 4000u
static unsigned int s_beside_wrong;

// how many of PARSES_BESIDE parses of the file into `parsed` gave other requests than the file has
static unsigned int parses_wrong(CliRequestsParsed *parsed)
{
    unsigned int wrong = 0u;
    for (unsigned int at = 0u; at < PARSES_BESIDE; at += 1u)
    {
        const int read = EMBED_CALL(cli_requests_text_size_parsed_internal.parse, CliRequestsTextSizeParsedCtx,
                                    .text = s_file, .size = EMBED_SIZEOF(s_file) - 1ULL, .parsed = parsed);
        wrong += (read && (parsed->count == 3u)) ? 0u : 1u;
    }
    g_platform_guard->buf_release(parsed->requests, g_requests_owner);
    g_platform_guard->buf_release(parsed->text, g_requests_owner);
    *parsed = (CliRequestsParsed){0};
    return wrong;
}

static void parses_beside(void *context)
{
    PlatformPoolPass pass;
    s_beside_wrong = PARSES_BESIDE;
    if (platform_pool_pass_entered(&pass))
    {
        s_beside_wrong = parses_wrong(context);
        platform_pool_pass_left(&pass);
    }
}

void test_two_threads_parse_at_the_same_time(void)
{
    static CliRequestsParsed s_here;
    static CliRequestsParsed s_beside;
    static Thread s_thread;
    s_thread = (Thread){parses_beside, &s_beside, PLATFORM_PRIORITY_WORK, {0}, 0u};
    TEST_ASSERT_TRUE(EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &s_thread));
    const unsigned int wrong = parses_wrong(&s_here);
    EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_thread);
    TEST_ASSERT_EQUAL_UINT(0u, wrong);
    TEST_ASSERT_EQUAL_UINT(0u, s_beside_wrong);
}
