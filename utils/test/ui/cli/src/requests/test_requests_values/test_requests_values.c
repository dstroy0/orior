// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_requests_values.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/requests/requests_values.c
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

static CliRequestsValues s_values;

static char s_body[1u << 16u];

static char s_out[16u << 20u];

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

// the value `name` of s_values, empty where it has none
static const char *value_of(const char *name)
{
    const CliRequestsText *const value =
        EMBED_CALL(cli_requests_size_name_internal.value, CliRequestsSizeNameCtx, .values_read = &s_values,
                   .name = name, .size = CLI_UNITY_LENGTH(name));
    return (value != EMBED_NULL) ? EMBED_CALL(cli_requests_pool_internal.text, CliRequestsPoolCtx,
                                              .pool = s_values.text, .text_requests_text = *value)
                                 : "";
}

// the values' cell given back and the values emptied
static void values_released(void)
{
    g_platform_guard->buf_release(s_values.text, g_requests_owner);
    s_values.text = EMBED_NULL;
    s_values.capacity = 0ULL;
    s_values.used = 0ULL;
    s_values.count = 0u;
}

// a tree with a shared environment file and a .gitignore, and the private file made
static void private_created(VerbaLinea *out)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    root_created("requests_private");
    cli_unity_file(s_root, "api/" CLI_REQUESTS_PUBLIC, "{\"local\": {}, \"stage\": {}}");
    cli_unity_file(s_root, ".gitignore", "target");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_text_table.private_init, CliRequestsTextCfg, .root = s_root,
                                .path = "api/calls.http", .out = out, .err_msg = &err_msg));
}

// the file `name` under s_root read into s_body: its size
static unsigned long long body_read(const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_body, EMBED_SIZEOF(s_body));
    return (size != QRY_MEMBER_UNREAD) ? size : 0ULL;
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

void test_the_environments_names_and_files_are_read(void)
{
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    environments_written();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_text_table.environments, CliRequestsTextCfg, .root = s_root,
                                .path = "api/v1/calls.http", .out = &out, .err_msg = &err_msg));
    CLI_TEST_ASSERT_TEXT("{\"names\":[\"dev\",\"prod\"],\"shared\":\"api/" CLI_REQUESTS_PUBLIC
                         "\",\"private\":\"" CLI_REQUESTS_PRIVATE "\"}",
                         s_out, out.at);
}

void test_the_private_values_are_over_the_shared_and_shared_reaches_every_environment(void)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    environments_written();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_err_msg_root_internal.values, CliRequestsErrMsgRootCtx, .root = s_root,
                                .path = "api/v1/calls.http", .env = "dev", .values = &s_values, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("localhost:1", value_of("host"));
    TEST_ASSERT_EQUAL_STRING("secret", value_of("token"));
    TEST_ASSERT_EQUAL_STRING("all", value_of("who"));
    values_released();
}

void test_the_environments_and_their_values_are_read_in_cells_each_released(void)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    environments_written();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_err_msg_root_internal.values, CliRequestsErrMsgRootCtx, .root = s_root,
                                .path = "api/v1/calls.http", .env = "dev", .values = &s_values, .err_msg = &err_msg));
    values_released();
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_requests_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_requests_owner));
}

void test_a_certificate_is_checked_unless_the_environment_specifies_not_to(void)
{
    environments_written();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_err_msg_root_internal.verifies, CliRequestsErrMsgRootCtx, .root = s_root,
                                .path = "api/v1/calls.http", .env = "dev"));
    cli_unity_file(s_root, CLI_REQUESTS_PRIVATE,
                   "{\"dev\": {\"token\": \"secret\", \"SSLConfiguration\": {\"verifyHostCertificate\": false}}}");
    TEST_ASSERT_FALSE(EMBED_CALL(cli_requests_err_msg_root_internal.verifies, CliRequestsErrMsgRootCtx, .root = s_root,
                                 .path = "api/v1/calls.http", .env = "dev"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_err_msg_root_internal.verifies, CliRequestsErrMsgRootCtx, .root = s_root,
                                .path = "api/v1/calls.http", .env = "prod"));
}

void test_the_private_file_is_created_adjacent_the_file(void)
{
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    private_created(&out);
    CLI_TEST_ASSERT_TEXT("\"api/" CLI_REQUESTS_PRIVATE "\"", s_out, out.at);
}

void test_the_private_file_has_the_shared_files_environments(void)
{
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    unsigned int read = JSON_NONE;
    private_created(&out);
    const unsigned long long size = body_read("api/" CLI_REQUESTS_PRIVATE);
    const Json *const json = cli_unity_parsed(s_body, size, &read);
    out.at = 0ULL;
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = read, .out = &out,
               .indent = 0u, .sorted = 0);
    CLI_TEST_ASSERT_TEXT("{\"local\":{},\"stage\":{}}", s_out, out.at);
}

void test_the_private_file_is_named_in_the_gitignore(void)
{
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    private_created(&out);
    const unsigned long long size = body_read(".gitignore");
    CLI_TEST_ASSERT_TEXT("target\n" CLI_REQUESTS_PRIVATE "\n", s_body, size);
}

void test_the_private_file_created_again_stores_the_one_there_and_is_named_once(void)
{
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    private_created(&out);
    out.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_requests_text_table.private_init, CliRequestsTextCfg, .root = s_root,
                                .path = "api/calls.http", .out = &out, .err_msg = &err_msg));
    CLI_TEST_ASSERT_TEXT("\"api/" CLI_REQUESTS_PRIVATE "\"", s_out, out.at);
    const unsigned long long size = body_read(".gitignore");
    CLI_TEST_ASSERT_TEXT("target\n" CLI_REQUESTS_PRIVATE "\n", s_body, size);
}
