// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_requests_head.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/requests/requests_head.c
//
// Each case writes a request's head, stores an answer's head a line at a time, or reads an answer's body. The packed
// bodies are `hello, packed world` as gzip, as zlib's deflate and as raw deflate, which Python's gzip and zlib made
#include "includes/base/callback_cfg/callback_cfg.h"
#include "ui/cli/src/requests/requests_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the fixture ----

static const unsigned char s_gzip[39] = {0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0xff, 0xcb, 0x48, 0xcd,
                                         0xc9, 0xc9, 0xd7, 0x51, 0x28, 0x48, 0x4c, 0xce, 0x4e, 0x4d, 0x51, 0x28, 0xcf,
                                         0x2f, 0xca, 0x49, 0x01, 0x00, 0x48, 0xef, 0x2e, 0xcc, 0x13, 0x00, 0x00, 0x00};
static const unsigned char s_zlib[27] = {0x78, 0x9c, 0xcb, 0x48, 0xcd, 0xc9, 0xc9, 0xd7, 0x51,
                                         0x28, 0x48, 0x4c, 0xce, 0x4e, 0x4d, 0x51, 0x28, 0xcf,
                                         0x2f, 0xca, 0x49, 0x01, 0x00, 0x45, 0xab, 0x07, 0x11};
static const unsigned char s_deflate[21] = {0xcb, 0x48, 0xcd, 0xc9, 0xc9, 0xd7, 0x51, 0x28, 0x48, 0x4c, 0xce,
                                            0x4e, 0x4d, 0x51, 0x28, 0xcf, 0x2f, 0xca, 0x49, 0x01, 0x00};
static const char s_unpacked[] = "hello, packed world";

static CliRequestsWorkState s_work;
static char s_raw[256];
static unsigned char s_unpacked_buf[256];
static char s_out_buf[4096];
static VerbaLinea s_out;
static char s_why_buf[1024];
static VerbaLinea s_why;
static CliRequestsSent s_hop;
static CliRequestsAddress s_address;

// the answer's header line `line` stored: what the call answers
static int header_line(const char *line)
{
    return cli_requests_head_line(
        &(CliRequestsSizeAnswerCtx){.size = CLI_UNITY_LENGTH(line), .answer_out = &s_work.answer, .line = line});
}

// a header of the request
static void header_put(const char *name, const char *value)
{
    memor.cpy(
        &(MemoriaCfg){.dst = s_hop.header_name[s_hop.headers], .src = name, .bytes = CLI_UNITY_LENGTH(name) + 1u});
    memor.cpy(
        &(MemoriaCfg){.dst = s_hop.header_value[s_hop.headers], .src = value, .bytes = CLI_UNITY_LENGTH(value) + 1u});
    s_hop.headers += 1u;
}

// the request's head written, a text with a 0 after it
static const char *head_written(void)
{
    s_out = (VerbaLinea){s_out_buf, EMBED_SIZEOF(s_out_buf), 0ULL};
    cli_requests_head_write(&(CliRequestsOutHopCtx){.out = &s_out, .hop = &s_hop, .address_read = &s_address});
    (void)mmgr_line_finish(&s_out);
    return s_out_buf;
}

// the answer's body of `size` raw bytes undone where it came packed: what the call answers
static int decoded(const void *raw, unsigned long long size)
{
    memor.cpy(&(MemoriaCfg){.dst = s_raw, .src = raw, .bytes = size});
    s_why = (VerbaLinea){s_why_buf, EMBED_SIZEOF(s_why_buf), 0ULL};
    const int done =
        cli_requests_decode(&(CliRequestsSizeErrMsgCtx){.size = size, .err_msg = &s_why, .work_state = &s_work});
    (void)mmgr_line_finish(&s_why);
    return done;
}

// whether a body of `size` bytes, with the Content-Type `type` or none where it is EMBED_NULL, is text
static int texted(const char *type, const char *body, unsigned long long size)
{
    memor.set(&(MemoriaCfg){.dst = &s_work.answer, .val = 0, .bytes = EMBED_SIZEOF(s_work.answer)});
    if (type != EMBED_NULL)
    {
        char line[256];
        VerbaLinea typed = {line, EMBED_SIZEOF(line), 0ULL};
        mmgr_line_put(&typed, "Content-Type: ");
        mmgr_line_put(&typed, type);
        (void)mmgr_line_finish(&typed);
        TEST_ASSERT_TRUE(header_line(line));
    }
    s_work.answer.body = (const unsigned char *)body;
    s_work.answer.size = size;
    return cli_requests_is_text(&(CliRequestsNameAnswerCtx){.answer = &s_work.answer});
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_work, .val = 0, .bytes = EMBED_SIZEOF(s_work)});
    s_work.raw = (VerbaLinea){s_raw, EMBED_SIZEOF(s_raw), 0ULL};
    s_work.unpacked = s_unpacked_buf;
    s_work.unpacked_capacity = EMBED_SIZEOF(s_unpacked_buf);
    memor.set(&(MemoriaCfg){.dst = &s_hop, .val = 0, .bytes = EMBED_SIZEOF(s_hop)});
    memor.cpy(&(MemoriaCfg){.dst = s_hop.method, .src = "GET", .bytes = 4u});
    memor.set(&(MemoriaCfg){.dst = &s_address, .val = 0, .bytes = EMBED_SIZEOF(s_address)});
    memor.cpy(&(MemoriaCfg){.dst = s_address.host, .src = "example.org", .bytes = 12u});
    memor.cpy(&(MemoriaCfg){.dst = s_address.target, .src = "/a?b=1", .bytes = 7u});
    s_address.port = 80u;
}

void tearDown(void)
{
}

// ---- cli_requests_head_store and cli_requests_head_line ----

void test_an_answers_header_line_is_stored_trimmed_as_its_name_and_value(void)
{
    TEST_ASSERT_TRUE(header_line("  Content-Type :  text/html; charset=utf-8  "));
    TEST_ASSERT_EQUAL_UINT(1u, s_work.answer.headers);
    TEST_ASSERT_EQUAL_STRING("Content-Type", s_work.answer.head + s_work.answer.header_name[0].at);
    TEST_ASSERT_EQUAL_UINT64(12ULL, s_work.answer.header_name[0].size);
    TEST_ASSERT_EQUAL_STRING("text/html; charset=utf-8", s_work.answer.head + s_work.answer.header_value[0].at);
    TEST_ASSERT_EQUAL_UINT64(24ULL, s_work.answer.header_value[0].size);
    // the head keeps each text with a 0 after it
    TEST_ASSERT_EQUAL_UINT64(12ULL + 1ULL + 24ULL + 1ULL, s_work.answer.head_used);
}

void test_a_line_with_no_colon_is_passed_over(void)
{
    TEST_ASSERT_TRUE(header_line("HTTP/1.1 200 OK"));
    TEST_ASSERT_EQUAL_UINT(0u, s_work.answer.headers);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_work.answer.head_used);
}

void test_a_header_past_the_count_or_the_room_of_the_head_is_refused(void)
{
    s_work.answer.headers = CLI_REQUESTS_ANSWER_HEADERS;
    TEST_ASSERT_FALSE(header_line("A: b"));
    // the name fits, and its value does not
    s_work.answer.headers = 0u;
    s_work.answer.head_used = CLI_REQUESTS_HEAD - 4u;
    TEST_ASSERT_FALSE(header_line("A: bcdef"));
    // the name does not fit
    s_work.answer.head_used = CLI_REQUESTS_HEAD - 2u;
    TEST_ASSERT_FALSE(header_line("Name: b"));
    TEST_ASSERT_EQUAL_UINT(0u, s_work.answer.headers);
}

// ---- cli_requests_head_write ----

void test_a_request_head_names_its_host_and_orior_and_closes(void)
{
    TEST_ASSERT_EQUAL_STRING("GET /a?b=1 HTTP/1.1\r\nHost: example.org\r\nUser-Agent: orior/" VERSION
                             "\r\nAccept: */*\r\nAccept-Encoding: gzip, deflate\r\nConnection: close\r\n\r\n",
                             head_written());
}

void test_a_host_on_another_port_or_of_ipv6_is_written_as_the_request_names_it(void)
{
    s_address.port = 8080u;
    CLI_TEST_ASSERT_CONTAINS("\r\nHost: example.org:8080\r\n", head_written());
    memor.cpy(&(MemoriaCfg){.dst = s_address.host, .src = "::1", .bytes = 4u});
    s_address.secure = 1;
    s_address.port = 443u;
    CLI_TEST_ASSERT_CONTAINS("\r\nHost: [::1]\r\n", head_written());
    s_address.port = 80u;
    CLI_TEST_ASSERT_CONTAINS("\r\nHost: [::1]:80\r\n", head_written());
}

void test_the_requests_own_headers_go_in_place_of_those_orior_writes(void)
{
    header_put("HOST", "other.org");
    header_put("user-agent", "curl/8");
    header_put("X-Hostname", "x");
    header_put("Hosts", "y");
    TEST_ASSERT_EQUAL_STRING("GET /a?b=1 HTTP/1.1\r\nHOST: other.org\r\nuser-agent: curl/8\r\nX-Hostname: x\r\n"
                             "Hosts: y\r\nAccept: */*\r\nAccept-Encoding: gzip, deflate\r\nConnection: close\r\n\r\n",
                             head_written());
}

void test_a_request_that_sends_a_body_says_its_length(void)
{
    static const char *const s_methods[3] = {"POST", "PUT", "PATCH"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = s_hop.method, .src = s_methods[at], .bytes = CLI_UNITY_LENGTH(s_methods[at]) + 1u});
        CLI_TEST_ASSERT_CONTAINS("\r\nContent-Length: 0\r\n", head_written());
    }
    memor.cpy(&(MemoriaCfg){.dst = s_hop.method, .src = "DELETE", .bytes = 7u});
    CLI_TEST_ASSERT_NOT_CONTAINS("Content-Length", head_written());
    s_hop.body = "abc";
    s_hop.body_size = 3u;
    CLI_TEST_ASSERT_CONTAINS("\r\nContent-Length: 3\r\n", head_written());
}

void test_a_body_sent_in_chunks_or_with_its_own_length_gets_no_length_of_orior(void)
{
    memor.cpy(&(MemoriaCfg){.dst = s_hop.method, .src = "POST", .bytes = 5u});
    header_put("Transfer-Encoding", "chunked");
    CLI_TEST_ASSERT_NOT_CONTAINS("Content-Length", head_written());
    s_hop.headers = 0u;
    header_put("content-length", "9");
    const char *const head = head_written();
    CLI_TEST_ASSERT_CONTAINS("\r\ncontent-length: 9\r\n", head);
    CLI_TEST_ASSERT_NOT_CONTAINS("Content-Length", head);
}

// ---- cli_requests_decode ----

void test_a_body_with_no_encoding_or_one_orior_does_not_undo_stays_as_it_came(void)
{
    TEST_ASSERT_TRUE(decoded("plain", 5ULL));
    TEST_ASSERT_EQUAL_PTR(s_raw, s_work.answer.body);
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_work.answer.size);
    TEST_ASSERT_TRUE(header_line("Content-Encoding: br"));
    TEST_ASSERT_TRUE(decoded("plain", 5ULL));
    TEST_ASSERT_EQUAL_PTR(s_raw, s_work.answer.body);
}

void test_a_gzip_body_is_undone_with_either_name(void)
{
    TEST_ASSERT_TRUE(header_line("Content-Encoding: GZIP"));
    TEST_ASSERT_TRUE(decoded(s_gzip, EMBED_SIZEOF(s_gzip)));
    TEST_ASSERT_EQUAL_PTR(s_unpacked_buf, s_work.answer.body);
    CLI_TEST_ASSERT_TEXT(s_unpacked, (const char *)s_work.answer.body, s_work.answer.size);
    memor.set(&(MemoriaCfg){.dst = &s_work.answer, .val = 0, .bytes = EMBED_SIZEOF(s_work.answer)});
    TEST_ASSERT_TRUE(header_line("Content-Encoding: x-gzip"));
    TEST_ASSERT_TRUE(decoded(s_gzip, EMBED_SIZEOF(s_gzip)));
    CLI_TEST_ASSERT_TEXT(s_unpacked, (const char *)s_work.answer.body, s_work.answer.size);
}

void test_a_deflate_body_is_undone_with_or_without_zlibs_wrapping(void)
{
    TEST_ASSERT_TRUE(header_line("Content-Encoding: deflate"));
    TEST_ASSERT_TRUE(decoded(s_zlib, EMBED_SIZEOF(s_zlib)));
    CLI_TEST_ASSERT_TEXT(s_unpacked, (const char *)s_work.answer.body, s_work.answer.size);
    TEST_ASSERT_TRUE(decoded(s_deflate, EMBED_SIZEOF(s_deflate)));
    CLI_TEST_ASSERT_TEXT(s_unpacked, (const char *)s_work.answer.body, s_work.answer.size);
}

void test_a_packed_body_that_does_not_undo_fails_with_why(void)
{
    TEST_ASSERT_TRUE(header_line("Content-Encoding: gzip"));
    TEST_ASSERT_FALSE(decoded("not gzip", 8ULL));
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, CLI_UNITY_LENGTH(s_why_buf));
    memor.set(&(MemoriaCfg){.dst = &s_work.answer, .val = 0, .bytes = EMBED_SIZEOF(s_work.answer)});
    TEST_ASSERT_TRUE(header_line("Content-Encoding: deflate"));
    // bytes that zlib's wrapping does not start, a short body, and a first byte of zlib's method whose check fails
    static const unsigned char s_bad[4] = {0xff, 0xff, 0xff, 0xff};
    TEST_ASSERT_FALSE(decoded(s_bad, EMBED_SIZEOF(s_bad)));
    TEST_ASSERT_FALSE(decoded(s_bad, 2ULL));
    static const unsigned char s_unchecked[4] = {0x78, 0x00, 0xff, 0xff};
    TEST_ASSERT_FALSE(decoded(s_unchecked, EMBED_SIZEOF(s_unchecked)));
}

// ---- cli_requests_is_text ----

void test_a_text_or_a_text_like_type_is_text(void)
{
    TEST_ASSERT_TRUE(texted("text/plain", "\x01", 1ULL));
    TEST_ASSERT_TRUE(texted("application/json", "\x01", 1ULL));
    TEST_ASSERT_TRUE(texted("application/graphql", "\x01", 1ULL));
}

void test_media_and_packed_types_are_not_text(void)
{
    static const char *const s_types[6] = {"image/png",       "audio/ogg",      "video/mp4", "application/octet-stream",
                                           "application/pdf", "application/zip"};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        TEST_ASSERT_FALSE(texted(s_types[at], "plain", 5ULL));
    }
}

void test_a_body_of_no_type_or_another_is_text_where_it_is_utf8_with_no_zero_byte(void)
{
    TEST_ASSERT_TRUE(texted(EMBED_NULL, "plain", 5ULL));
    TEST_ASSERT_TRUE(texted("x", "plain", 5ULL));
    TEST_ASSERT_TRUE(texted("font/ttf", "plain", 5ULL));
    TEST_ASSERT_FALSE(texted(EMBED_NULL, "pl\0in", 5ULL));
    TEST_ASSERT_FALSE(texted(EMBED_NULL, "\xff\xfe", 2ULL));
}
