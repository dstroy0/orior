// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_requests_ready.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/requests/requests_ready.c
//
// Its cases come from the first suite test_requests.
//
// test_requests.c: a file's requests are read with their names, lines, headers and bodies; variables come from the file
// and the environment chosen, the private values over the shared; the private file is made beside the file and named in
// the .gitignore; a curl line becomes a request and a request a curl line; and each request stores its last answers,
// the last first
#include "ui/cli/src/requests/requests_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_file[] =
    "@base = http://{{host}}/v1\n\n### List them\nGET {{base}}/items\n    ?page=2\nAccept: application/json\n# a "
    "comment\n\n###\n# @name make\n# @no-redirect\nPOST {{base}}/items\nContent-Type: application/json\n\n{\"name\": "
    "\"{{who}}\"}\n\n> {% client.test(); %}\n\n### From a file\nhttp://example.com/upload\n\n< ./body.json\n";

static CliRequestsParsed s_parsed;

static CliRequestsSent s_sent;

static char s_root[PATH_MAX_LEN];

static char s_error[1024];

static int s_home_set;

static int s_parsed_live;

// the folder `name` of the run's, its api/v1 made, in s_root
static void root_created(const char *name)
{
    char folder[PATH_MAX_LEN];
    cli_unity_folder(name, s_root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "api", .joined = folder);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "api/v1", .joined = folder);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
}

// the shared and the private environment files written
static void environments_written(void)
{
    root_created("requests_values");
    cli_unity_file(s_root, "api/" CLI_REQUESTS_PUBLIC,
                   "{\"$shared\": {\"who\": \"all\"}, \"dev\": {\"host\": \"localhost:1\", \"token\": \"none\"}, "
                   "\"prod\": {\"host\": \"example.com\"}}");
    cli_unity_file(s_root, CLI_REQUESTS_PRIVATE, "{\"dev\": {\"token\": \"secret\"}}");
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

void test_a_request_created_ready_has_its_key_address_and_body_filled_in(void)
{
    char key[256];
    VerbaLinea key_line = {key, EMBED_SIZEOF(key), 0ULL};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    environments_written();
    char *const body_cell = g_platform_guard->temporary_buf_alloc(4096ULL, g_checks_owner);
    VerbaLinea body = {body_cell, 4096ULL, 0ULL};
    const int ready =
        EMBED_CALL(cli_requests_text_internal.ready, CliRequestsTextCtx, .root = s_root, .path = "api/v1/calls.http",
                   .text = s_file, .size = EMBED_SIZEOF(s_file) - 1u, .line_u64 = 14ULL, .env = "dev",
                   .sent_out = &s_sent, .body = &body, .key = &key_line, .err_msg = &err_msg);
    TEST_ASSERT_TRUE(ready);
    CLI_TEST_ASSERT_TEXT("make", key, key_line.at);
    TEST_ASSERT_EQUAL_STRING("http://localhost:1/v1/items", s_sent.url);
    CLI_TEST_ASSERT_TEXT("{\"name\": \"all\"}", s_sent.body, s_sent.body_size);
    g_platform_guard->buf_release(body.out, g_checks_owner);
}

void test_no_environment_leaves_no_host_and_the_request_is_refused(void)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    environments_written();
    char *const body_cell = g_platform_guard->temporary_buf_alloc(4096ULL, g_checks_owner);
    VerbaLinea body = {body_cell, 4096ULL, 0ULL};
    const int ready =
        EMBED_CALL(cli_requests_text_internal.ready, CliRequestsTextCtx, .root = s_root, .path = "api/v1/calls.http",
                   .text = s_file, .size = EMBED_SIZEOF(s_file) - 1u, .line_u64 = 14ULL, .env = EMBED_NULL,
                   .sent_out = &s_sent, .body = &body, .key = EMBED_NULL, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    g_platform_guard->buf_release(body.out, g_checks_owner);
    TEST_ASSERT_FALSE(ready);
    CLI_TEST_ASSERT_CONTAINS("{{host}}", s_error);
}
