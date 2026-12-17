// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_lsp_wire.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/lsp_wire.c
//
// Its cases come from the first suite test_lsp.
//
// test_lsp.c: a path and its URI name each other. The record of a server that ends holds what it had open and why. The
// client answers a request of the server later, and it reads the server's next messages meanwhile. A request's answer
// is its message, and the reader reads a message by its length into a cell of the owner named.
//
// A method outside the server's table does not reach its receiver, its request gets Method not found, and the log holds
// the drop. The server and its child run in the server's box, which refuses a write outside it and the network. The
// server writes a folder that the box lists beside its own. A machine with no Python passes over the cases on a live
// server
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/servers/lsp.h"
#include "ui/cli/src/servers/lsp_internal.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// A text a reader reads from, a piece at a time
typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned long long at;
} LspSource;

// the next piece of the text
static unsigned long long source_read(const CliSourcePieceCapacityCfg *args)
{
    LspSource *const from = args->source;
    const unsigned long long left = from->size - from->at;
    const unsigned long long copied = (left < args->capacity) ? left : args->capacity;
    memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = from->text + from->at, .bytes = copied});
    from->at += copied;
    return copied;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// The read of one framed message from `framed`: 0 and the reason that the read gives, into `why`
static int message_refused(const char *framed, unsigned long long capacity, char *why, unsigned long long why_size)
{
    static LspSource s_source;
    static CliLspReader s_reader;
    s_source = (LspSource){framed, cellul.len(&(CatenaFinitaCfg){.src = framed, .cap = CLI_POOL_BYTES}), 0ULL};
    s_reader = (CliLspReader){0};
    s_reader.read = source_read;
    s_reader.source = &s_source;
    char body[256];
    unsigned long long size = 0ULL;
    VerbaLinea refusal = {why, why_size, 0ULL};
    const int read = EMBED_CALL(cli_lsp_reader.read_message, CliLspReaderCfg, .reader = &s_reader, .body_out = body,
                                .capacity = capacity, .size = &size, .err_msg = &refusal);
    (void)mmgr_line_finish(&refusal);
    return !read && (refusal.at != 0ULL);
}

void test_a_path_is_written_as_a_file_uri_its_characters_escaped(void)
{
#if defined(_WIN32)
    static const char s_path[] = "D:\\a b\\c#.cu";
#else
    static const char s_path[] = "/a b/c#.cu";
#endif
    char uri[CLI_PATH_MAX_LEN * 3u];
    EMBED_CALL(cli_lsp_capacity_path.uri_get, CliLspCapacityPathCfg, .path = s_path, .uri_out = uri,
               .capacity = sizeof(uri));
    TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){.src = uri, .other = "file:///", .cap = CLI_POOL_BYTES}));
    CLI_TEST_ASSERT_CONTAINS("a%20b/c%23.cu", uri);
}

void test_a_uri_names_the_path_it_was_written_from(void)
{
#if defined(_WIN32)
    static const char s_path[] = "D:\\a b\\c#.cu";
    static const char s_requested[] = "D:/a b/c#.cu";
#else
    static const char s_path[] = "/a b/c#.cu";
    static const char s_requested[] = "/a b/c#.cu";
#endif
    char uri[CLI_PATH_MAX_LEN * 3u];
    char back[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_lsp_capacity_path.uri_get, CliLspCapacityPathCfg, .path = s_path, .uri_out = uri,
               .capacity = sizeof(uri));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_lsp_length_uri.path_get, CliLspLengthUriCfg, .uri = uri,
                                .length = CLI_UNITY_LENGTH(uri), .path_out = back));
    for (char *at = back; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    TEST_ASSERT_EQUAL_STRING(s_requested, back);
}

void test_a_message_is_read_by_its_length_and_the_next_after_it(void)
{
    static const char s_framed[] = "Content-Length: 41\r\nContent-Type: application/vscode-jsonrpc\r\n\r\n"
                                   "{\"jsonrpc\":\"2.0\",\"id\":3,\"result\":{\"x\":1}}Content-Length: 2\r\n\r\n{}";
    static LspSource s_source = {s_framed, sizeof(s_framed) - 1u, 0ULL};
    static CliLspReader s_reader;
    char body[256];
    unsigned long long size = 0ULL;
    char why[256];
    VerbaLinea refusal = {why, sizeof(why), 0ULL};
    s_reader.read = source_read;
    s_reader.source = &s_source;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_lsp_reader.read_message, CliLspReaderCfg, .reader = &s_reader, .body_out = body,
                                .capacity = sizeof(body), .size = &size, .err_msg = &refusal));
    unsigned int root = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(body, size, &root);
    const unsigned int number = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                                .json_read = json, .object = root, .name = "result"),
                                           .name = "x");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                .node = number, .type = CFG_JSON_NUMBER));
    TEST_ASSERT_EQUAL_CHAR('1', json->text[json->node[number].text]);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_lsp_reader.read_message, CliLspReaderCfg, .reader = &s_reader, .body_out = body,
                                .capacity = sizeof(body), .size = &size, .err_msg = &refusal));
    CLI_TEST_ASSERT_TEXT("{}", body, size);
    // the source's end is no refusal, and gives no reason
    TEST_ASSERT_FALSE(EMBED_CALL(cli_lsp_reader.read_message, CliLspReaderCfg, .reader = &s_reader, .body_out = body,
                                 .capacity = sizeof(body), .size = &size, .err_msg = &refusal));
    TEST_ASSERT_EQUAL_UINT64(0ULL, refusal.at);
}

void test_a_message_past_its_bound_is_refused_with_its_size_before_a_byte_of_it_is_read(void)
{
    char why[256];
    TEST_ASSERT_TRUE(message_refused("Content-Length: 300\r\n\r\n{}", 256ULL, why, sizeof(why)));
    CLI_TEST_ASSERT_CONTAINS("300 bytes", why);
    TEST_ASSERT_TRUE(message_refused("Content-Length: 99999999999\r\n\r\n{}", 256ULL, why, sizeof(why)));
    CLI_TEST_ASSERT_CONTAINS("99999999999 bytes", why);
}

void test_a_head_with_no_length_or_a_body_that_is_not_json_is_refused(void)
{
    char why[256];
    TEST_ASSERT_TRUE(message_refused("Content-Type: application/json\r\n\r\n{}", 256ULL, why, sizeof(why)));
    CLI_TEST_ASSERT_CONTAINS("no Content-Length", why);
    TEST_ASSERT_TRUE(message_refused("Content-Length: 3\r\n\r\n{x}", 256ULL, why, sizeof(why)));
    CLI_TEST_ASSERT_CONTAINS("not JSON whole", why);
}

void test_a_message_read_into_a_cell_counts_to_the_owner_named_and_no_other(void)
{
    static const char s_framed[] = "Content-Length: 2\r\n\r\n{}";
    static LspSource s_source = {s_framed, sizeof(s_framed) - 1u, 0ULL};
    static CliLspReader s_reader;
    s_reader.read = source_read;
    s_reader.source = &s_source;
    const unsigned long long debug_before = mmgr_owner_in_use(g_cli_debug_owner);
    const unsigned long long servers_before = mmgr_owner_in_use(g_cli_servers_owner);
    unsigned long long size = 0ULL;
    char why[256];
    VerbaLinea refusal = {why, sizeof(why), 0ULL};
    char *const message = EMBED_CALL(cli_lsp_reader_size.message_alloc, CliLspReaderSizeCfg, .reader = &s_reader,
                                     .size = &size, .owner = g_cli_debug_owner, .err_msg = &refusal);
    TEST_ASSERT_NOT_NULL(message);
    CLI_TEST_ASSERT_TEXT("{}", message, size);
    TEST_ASSERT_EQUAL_CHAR('\0', message[size]);
    TEST_ASSERT_GREATER_THAN_UINT64(debug_before, mmgr_owner_in_use(g_cli_debug_owner));
    TEST_ASSERT_EQUAL_UINT64(servers_before, mmgr_owner_in_use(g_cli_servers_owner));
    g_platform_guard->buf_release(message, g_cli_debug_owner);
    TEST_ASSERT_EQUAL_UINT64(debug_before, mmgr_owner_in_use(g_cli_debug_owner));
}
