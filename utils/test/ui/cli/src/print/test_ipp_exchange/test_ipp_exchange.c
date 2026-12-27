// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_ipp_exchange.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/print/ipp_exchange.c
//
// Its first cases come from the first suite test_ipp: an address gives its host, port and path.
//
// The printer of the rest is the case's. The case gives what each read of the socket gets, piece by piece, and keeps
// what the exchange writes. The encoding and the decoding of each IPP message are the tree's own
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/print/ipp.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// whether the connection refuses, and how many times a socket closed
static int s_connect_refused;
static unsigned int s_closed;

static int connect_given(const ErrMsgCtx *args)
{
    if (s_connect_refused)
    {
        mmgr_line_put(args->err_msg, "no route");
        return 0;
    }
    args->sock_out->handle = 9ULL;
    return 1;
}

static void close_given(const ErrMsgCtx *args)
{
    (void)args;
    s_closed += 1u;
}

static void wait_given(const SockCtx *args)
{
    (void)args;
}

// what the exchange wrote, the writes counted, and the write that refuses, from 1, or 0 where none does
static char s_sent[1u << 21u];
static unsigned long long s_sent_size;
static unsigned int s_writes;
static unsigned int s_write_refused;

static int write_given(const BytesSizeCtx *args)
{
    s_writes += 1u;
    if (s_writes == s_write_refused)
    {
        return 0;
    }
    if (s_sent_size + args->size < EMBED_SIZEOF(s_sent))
    {
        memor.cpy(&(MemoriaCfg){.dst = s_sent + s_sent_size, .src = args->bytes, .bytes = args->size});
        s_sent_size += args->size;
        s_sent[s_sent_size] = '\0';
    }
    return 1;
}

// The answer of the printer, and the most bytes that one read gets of it. Where the case floods, each read fills its
// capacity
static char s_reply[1u << 16u];
static unsigned long long s_reply_size;
static unsigned long long s_reply_at;
static unsigned long long s_piece;
static int s_flood;

static long long some_given(const CapacityCtx *args)
{
    if (s_flood)
    {
        memor.set(&(MemoriaCfg){.dst = args->bytes_out, .val = 'x', .bytes = args->capacity});
        return (long long)args->capacity;
    }
    unsigned long long size = s_reply_size - s_reply_at;
    size = (size < s_piece) ? size : s_piece;
    size = (size < args->capacity) ? size : args->capacity;
    memor.cpy(&(MemoriaCfg){.dst = args->bytes_out, .src = s_reply + s_reply_at, .bytes = size});
    s_reply_at += size;
    return (long long)size;
}

// The text cell of a request: refused where the case says, or of the room that the case gives
static int s_text_refused;
static unsigned long long s_text_max;

static void text_begun_given(PlatformText *text, unsigned long long max, unsigned int place, int tier)
{
    if (s_text_refused)
    {
        text->cell = EMBED_NULL;
        return;
    }
    platform_text_begun(text, (s_text_max != 0ULL) ? s_text_max : max, place, tier);
}

// the guard of the source, which refuses a temporary cell of the size that the case names
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

static ErrMsgNs s_test_connect;
static SockNs s_test_wait;
static const BytesSizeNs s_test_write = {.socket_write = write_given};
static const CapacityNs s_test_some = {.socket_some = some_given};

// the source compiled here, with the case's printer, text cell and guard
#define err_msg_internal s_test_connect
#define sock_internal s_test_wait
#define bytes_size_internal s_test_write
#define capacity_internal s_test_some
#define platform_text_begun text_begun_given
#define g_platform_guard s_test_guard
#include "ui/cli/src/print/ipp_exchange.c"
#undef err_msg_internal
#undef sock_internal
#undef bytes_size_internal
#undef capacity_internal
#undef platform_text_begun
#undef g_platform_guard

// ---- the fixture ----

static char s_error[PATH_MAX_LEN * 4u];
static VerbaLinea s_err_msg;

static CliIppMessage s_request;
static CliIppMessage s_answer;

// the encoded answer of a printer that says it succeeded, and its size
static unsigned char s_body[256];
static unsigned long long s_body_size;

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    s_error[0] = '\0';
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_test_connect = err_msg_internal;
    s_test_connect.socket_connect = connect_given;
    s_test_connect.socket_close = close_given;
    s_test_wait = sock_internal;
    s_test_wait.socket_wait = wait_given;
    s_connect_refused = 0;
    s_closed = 0u;
    s_sent_size = 0ULL;
    s_sent[0] = '\0';
    s_writes = 0u;
    s_write_refused = 0u;
    s_reply_size = 0ULL;
    s_reply_at = 0ULL;
    s_piece = EMBED_SIZEOF(s_reply);
    s_flood = 0;
    s_text_refused = 0;
    s_text_max = 0ULL;
    memor.set(&(MemoriaCfg){.dst = &s_answer, .val = 0, .bytes = EMBED_SIZEOF(s_answer)});
    EMBED_CALL(cli_ipp_message_code.begin, CliIppMessageCodeCfg, .message = &s_request, .code = 0x000bu,
               .request_id = 3u);
    EMBED_CALL(cli_ipp_message_tag.group, CliIppMessageTagCfg, .message = &s_request, .tag = CLI_IPP_OPERATION);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &s_request, .name = "attributes-charset");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &s_request, .tag = CLI_IPP_CHARSET,
               .text = "utf-8");
    // begin gives back the cell that a message holds. Thus each message starts empty
    CliIppMessage answer;
    memor.set(&(MemoriaCfg){.dst = &answer, .val = 0, .bytes = EMBED_SIZEOF(answer)});
    EMBED_CALL(cli_ipp_message_code.begin, CliIppMessageCodeCfg, .message = &answer, .code = 0x0000u, .request_id = 3u);
    EMBED_CALL(cli_ipp_message_tag.group, CliIppMessageTagCfg, .message = &answer, .tag = CLI_IPP_OPERATION);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &answer, .name = "attributes-charset");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &answer, .tag = CLI_IPP_CHARSET,
               .text = "utf-8");
    VerbaLinea body = {(char *)s_body, EMBED_SIZEOF(s_body), 0ULL};
    EMBED_CALL(cli_ipp_message_out_verba_linea.encode, CliIppMessageOutVerbaLineaCfg, .message_read = &answer,
               .out_verba_linea_pointer = &body);
    s_body_size = body.at;
    g_platform_guard->buf_release(answer.group, g_ipp_owner);
}

void tearDown(void)
{
    g_platform_guard->buf_release(s_request.group, g_ipp_owner);
    memor.set(&(MemoriaCfg){.dst = &s_request, .val = 0, .bytes = EMBED_SIZEOF(s_request)});
    if (s_answer.group != EMBED_NULL)
    {
        g_platform_guard->buf_release(s_answer.group, g_ipp_owner);
    }
    memor.set(&(MemoriaCfg){.dst = &s_answer, .val = 0, .bytes = EMBED_SIZEOF(s_answer)});
}

// `uri` reaches `host`, `port` and `path`
static void assert_reaches(const char *uri, const char *host, unsigned int port, const char *path)
{
    char read_host[PATH_MAX_LEN];
    char read_path[PATH_MAX_LEN];
    unsigned int read_port = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_ipp_err_msg.address, CliIppErrMsgCfg, .uri = uri, .host = read_host,
                                .port = &read_port, .path = read_path, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_STRING(host, read_host);
    TEST_ASSERT_EQUAL_UINT(port, read_port);
    TEST_ASSERT_EQUAL_STRING(path, read_path);
}

// `uri` refused with the message `id`
static void assert_refused(const char *uri, const char *id)
{
    char read_host[PATH_MAX_LEN];
    char read_path[PATH_MAX_LEN];
    unsigned int read_port = 0u;
    s_err_msg.at = 0ULL;
    TEST_ASSERT_FALSE_MESSAGE(EMBED_CALL(cli_ipp_err_msg.address, CliIppErrMsgCfg, .uri = uri, .host = read_host,
                                         .port = &read_port, .path = read_path, .err_msg = &s_err_msg),
                              uri);
    (void)mmgr_line_finish(&s_err_msg);
    char expected[PATH_MAX_LEN * 2u];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = &line,
                                           .names = (const char *const[]){"uri"},
                                           .values = (const char *const[]){uri},
                                           .count = 1u});
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(expected, s_error, uri);
}

// the printer's answer: `head`, then `size` bytes of `body`
static void replies(const char *head, const void *body, unsigned long long size)
{
    VerbaLinea line = {s_reply, EMBED_SIZEOF(s_reply), 0ULL};
    mmgr_line_put(&line, head);
    mmgr_line_put_n(&line, (const char *)body, size);
    s_reply_size = line.at;
}

// the printer's answer: `head`, then the encoded answer
static void replies_ok(const char *head)
{
    replies(head, s_body, s_body_size);
}

// the request exchanged with `uri`, `size` bytes of a document after it: what the exchange returns, why into s_error
static int exchanged(const char *uri, const char *document, unsigned long long size)
{
    const int done = cli_ipp_exchange(&(CliIppSizeCfg){.uri = uri,
                                                       .request = &s_request,
                                                       .document = (const unsigned char *)document,
                                                       .size = size,
                                                       .answer = &s_answer,
                                                       .err_msg = &s_err_msg});
    (void)mmgr_line_finish(&s_err_msg);
    return done;
}

// the default address of the cases
#define PRINTER "ipp://printer.local/ipp/print"

// whether `text` holds `needle`
static int holds(const char *text, const char *needle)
{
    return cellul.find(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES, .other = needle, .other_cap = POOL_BYTES}) !=
           EMBED_NULL;
}

// ---- an address ----

void test_an_address_with_no_port_uses_ipps(void)
{
    assert_reaches("ipp://printer.local/ipp/print", "printer.local", 631u, "/ipp/print");
}

void test_an_address_releases_its_port(void)
{
    assert_reaches("ipp://10.0.0.5:8631/printers/office", "10.0.0.5", 8631u, "/printers/office");
}

void test_an_ipv6_host_is_read_from_its_brackets(void)
{
    assert_reaches("ipp://[fe80::1]:631/x", "fe80::1", 631u, "/x");
}

void test_an_encrypted_address_is_refused(void)
{
    char host[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned int port = 0u;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_ipp_err_msg.address, CliIppErrMsgCfg, .uri = "ipps://printer.local/ipp/print",
                                 .host = host, .port = &port, .path = path, .err_msg = &s_err_msg));
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, mmgr_line_finish(&s_err_msg));
    CLI_TEST_ASSERT_CONTAINS("encrypted", s_error);
}

void test_an_address_reads_http_no_path_and_a_bracketed_port_it_cannot_read_as_631(void)
{
    assert_reaches("http://printer.local:8080", "printer.local", 8080u, "/");
    assert_reaches("ipp://[fe80::1]/x", "fe80::1", 631u, "/x");
    assert_reaches("ipp://[fe80::1]:x9/x", "fe80::1", 631u, "/x");
    assert_reaches("ipp://[fe80::1]", "fe80::1", 631u, "/");
    assert_reaches("ipp://[fe80::1]x/y", "fe80::1", 631u, "/y");
}

void test_an_address_of_no_ipp_no_close_or_no_port_is_refused(void)
{
    assert_refused("ftp://printer.local/", "ipp-exchange.not-ipp-address");
    assert_refused("ipp://[fe80::1/x", "ipp-exchange.address-does-not-close");
    assert_refused("ipp://printer.local:/x", "ipp-exchange.no-port");
    assert_refused("ipp://printer.local:65536/x", "ipp-exchange.no-port");
    assert_refused("ipp://printer.local:6a1/x", "ipp-exchange.no-port");
    assert_reaches("ipp://printer.local:65535/x", "printer.local", 65535u, "/x");
}

void test_an_address_with_a_host_or_a_path_past_its_room_is_refused(void)
{
    static char s_uri[PATH_MAX_LEN * 2u];
    // a path of PATH_MAX_LEN bytes has no room for its end
    VerbaLinea line = {s_uri, EMBED_SIZEOF(s_uri), 0ULL};
    mmgr_line_put(&line, "ipp://p/");
    for (unsigned int at = 1u; at < PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'a');
    }
    (void)mmgr_line_finish(&line);
    assert_refused(s_uri, "ipp-exchange.address-too-long");
    // one byte less fits
    s_uri[line.at - 1u] = '\0';
    char host[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned int port = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_ipp_err_msg.address, CliIppErrMsgCfg, .uri = s_uri, .host = host, .port = &port,
                                .path = path, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_UINT64(PATH_MAX_LEN - 1u, cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}));
    // a host name that fills PATH_MAX_LEN bytes, plain and in brackets
    line.at = 0ULL;
    mmgr_line_put(&line, "ipp://");
    for (unsigned int at = 0u; at < PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'h');
    }
    mmgr_line_put(&line, "/x");
    (void)mmgr_line_finish(&line);
    assert_refused(s_uri, "ipp-exchange.address-too-long");
    line.at = 0ULL;
    mmgr_line_put(&line, "ipp://[");
    for (unsigned int at = 0u; at < PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'f');
    }
    mmgr_line_put(&line, "]/x");
    (void)mmgr_line_finish(&line);
    assert_refused(s_uri, "ipp-exchange.address-too-long");
}

// ---- an exchange ----

void test_an_exchange_posts_the_request_and_its_document_and_reads_the_answer_by_its_length(void)
{
    char head[256];
    VerbaLinea line = {head, EMBED_SIZEOF(head), 0ULL};
    mmgr_line_put(&line, "HTTP/1.1 200 OK\r\nServer: cups\r\nContent-Length: ");
    mmgr_line_decimal(&line, s_body_size, 1u);
    mmgr_line_put(&line, "\r\n\r\n");
    (void)mmgr_line_finish(&line);
    replies_ok(head);
    s_piece = 5ULL;
    TEST_ASSERT_TRUE_MESSAGE(exchanged(PRINTER, "%PDF", 4ULL), s_error);
    TEST_ASSERT_EQUAL_UINT(0x0000u, s_answer.code);
    TEST_ASSERT_EQUAL_UINT(3u, s_answer.request_id);
    TEST_ASSERT_NULL(s_answer.data);
    TEST_ASSERT_EQUAL_UINT(1u, s_closed);
    CLI_TEST_ASSERT_CONTAINS("POST /ipp/print HTTP/1.1\r\nHost: printer.local:631\r\nContent-Type: application/ipp\r\n",
                             s_sent);
    TEST_ASSERT_EQUAL_UINT(3u, s_writes);
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = s_sent + s_sent_size - 4u, .other = "%PDF", .bytes = 4u}));
    // with no document the exchange writes the head and the message alone, and an IPv6 host goes in brackets
    tearDown();
    setUp();
    replies_ok("HTTP/1.1 200\r\n\r\n");
    TEST_ASSERT_TRUE_MESSAGE(exchanged("ipp://[fe80::1]:8631/p", EMBED_NULL, 0ULL), s_error);
    TEST_ASSERT_EQUAL_UINT(2u, s_writes);
    CLI_TEST_ASSERT_CONTAINS("Host: [fe80::1]:8631\r\n", s_sent);
}

void test_an_answer_with_no_length_reads_to_its_end_and_a_header_it_cannot_read_counts_for_none(void)
{
    static const char *const s_heads[7] = {
        "HTTP/1.1 200 OK\r\n\r\n",
        "HTTP/1.1 200 OK\r\nContent-Length: x1\r\n\r\n",
        "HTTP/1.1 200 OK\r\nContent-Length: 1x\r\n\r\n",
        "HTTP/1.1 200 OK\r\nContent-Length:\r\n\r\n",
        "HTTP/1.1 200 OK\r\nno colon here\r\nTransfer-Encoding: gzip\r\nX-Other: 1\r\n\n",
        "HTTP/1.1 200 OK\r\ncontent-length : 999\r\nContent-Length: \r\n\r\n",
        "HTTP/1.1 200 OK\r\nTransfer-Encoding: identity\r\n\r\n",
    };
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        tearDown();
        setUp();
        replies_ok(s_heads[at]);
        TEST_ASSERT_TRUE_MESSAGE(exchanged(PRINTER, EMBED_NULL, 0ULL), s_heads[at]);
        TEST_ASSERT_EQUAL_UINT(3u, s_answer.request_id);
    }
}

void test_a_chunked_answer_is_put_together_from_its_chunks(void)
{
    // the answer cut in three: lower and upper hex, a space ahead of a size, and an extension after one
    char reply[1024];
    VerbaLinea line = {reply, EMBED_SIZEOF(reply), 0ULL};
    mmgr_line_put(&line, "HTTP/1.1 200 OK\r\nTRANSFER-ENCODING: Chunked\r\n\r\n");
    const unsigned long long parts[3] = {10ULL, 11ULL, s_body_size - 21ULL};
    const char *const sizes[3] = {"a\r\n", " B;name=x\r\n", EMBED_NULL};
    unsigned long long put = 0ULL;
    for (unsigned int part = 0u; part < 3u; part += 1u)
    {
        if (sizes[part] != EMBED_NULL)
        {
            mmgr_line_put(&line, sizes[part]);
        }
        else
        {
            static const char s_hex[] = "0123456789abcdef";
            mmgr_line_ch(&line, s_hex[(parts[part] >> 4u) & 0xfu]);
            mmgr_line_ch(&line, s_hex[parts[part] & 0xfu]);
            mmgr_line_put(&line, "\r\n");
        }
        mmgr_line_put_n(&line, (const char *)s_body + put, parts[part]);
        mmgr_line_put(&line, "\r\n");
        put += parts[part];
    }
    mmgr_line_put(&line, "0\r\n\r\n");
    replies("", reply, line.at);
    TEST_ASSERT_TRUE_MESSAGE(exchanged(PRINTER, EMBED_NULL, 0ULL), s_error);
    TEST_ASSERT_EQUAL_UINT(3u, s_answer.request_id);
}

void test_a_chunk_it_cannot_read_or_one_past_the_answer_ends_the_exchange(void)
{
    static const struct
    {
        const char *reply;
        const char *id;
    } s_kinds[6] = {
        {"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nzz\r\n", "ipp-exchange.sent-chunk-impero-cannot"},
        {"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n\r\n", "ipp-exchange.sent-chunk-impero-cannot"},
        {"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nGg\r\n", "ipp-exchange.sent-chunk-impero-cannot"},
        {"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n!\r\n", "ipp-exchange.sent-chunk-impero-cannot"},
        {"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nfffffffff\r\n", "ipp-exchange.sent-chunk-impero-cannot"},
        {"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n10\r\nshort", "ipp.printer-response-ends-too"},
    };
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        tearDown();
        setUp();
        replies(s_kinds[at].reply, "", 0ULL);
        TEST_ASSERT_FALSE_MESSAGE(exchanged(PRINTER, EMBED_NULL, 0ULL), s_kinds[at].reply);
        char expected[256];
        VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
        command_line_message_put(&(MessageCfg){.id = s_kinds[at].id,
                                               .out = &line,
                                               .names = (const char *const[]){"host"},
                                               .values = (const char *const[]){"printer.local"},
                                               .count = 1u});
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(expected, s_error, s_kinds[at].reply);
    }
    // a length past what the printer sent
    tearDown();
    setUp();
    replies_ok("HTTP/1.1 200 OK\r\nContent-Length: 9999\r\n\r\n");
    TEST_ASSERT_FALSE(exchanged(PRINTER, EMBED_NULL, 0ULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("ipp.printer-response-ends-too"), s_error);
}

void test_a_status_that_is_no_http_a_401_and_another_code_each_say_why(void)
{
    static const char *const s_heads[4] = {"HTTP/1.1 OK\r\n\r\n", "HTTP/1.1 2000000 OK\r\n\r\n",
                                           "HTTP/1.1 200x\r\n\r\n", "\r\n"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        tearDown();
        setUp();
        replies_ok(s_heads[at]);
        TEST_ASSERT_FALSE_MESSAGE(exchanged(PRINTER, EMBED_NULL, 0ULL), s_heads[at]);
        TEST_ASSERT_TRUE_MESSAGE(holds(s_error, "printer.local"), s_error);
    }
    tearDown();
    setUp();
    replies_ok("HTTP/1.1 401 Unauthorized\r\n\r\n");
    TEST_ASSERT_FALSE(exchanged(PRINTER, EMBED_NULL, 0ULL));
    CLI_TEST_ASSERT_CONTAINS("user name", s_error);
    tearDown();
    setUp();
    replies_ok("HTTP/1.1 404 Not Found\r\n\r\n");
    TEST_ASSERT_FALSE(exchanged(PRINTER, EMBED_NULL, 0ULL));
    CLI_TEST_ASSERT_CONTAINS("HTTP 404", s_error);
    // an answer that is no IPP message
    tearDown();
    setUp();
    replies("HTTP/1.1 200 OK\r\n\r\n", "\x01", 1ULL);
    TEST_ASSERT_FALSE(exchanged(PRINTER, EMBED_NULL, 0ULL));
    TEST_ASSERT_TRUE(s_err_msg.at > 0ULL);
}

void test_an_exchange_that_cannot_connect_send_or_hold_its_answer_says_why(void)
{
    s_connect_refused = 1;
    TEST_ASSERT_FALSE(exchanged(PRINTER, "%PDF", 4ULL));
    TEST_ASSERT_EQUAL_STRING("no route", s_error);
    TEST_ASSERT_FALSE(exchanged("ftp://printer.local/", EMBED_NULL, 0ULL));
    // each write that refuses, and a request with no cell or no room
    for (unsigned int refused = 1u; refused <= 3u; refused += 1u)
    {
        tearDown();
        setUp();
        s_write_refused = refused;
        TEST_ASSERT_FALSE(exchanged(PRINTER, "%PDF", 4ULL));
        CLI_TEST_ASSERT_CONTAINS("the job did not go", s_error);
        TEST_ASSERT_EQUAL_UINT(1u, s_closed);
    }
    tearDown();
    setUp();
    s_text_refused = 1;
    TEST_ASSERT_FALSE(exchanged(PRINTER, EMBED_NULL, 0ULL));
    CLI_TEST_ASSERT_CONTAINS("the job did not go", s_error);
    tearDown();
    setUp();
    s_text_max = 8ULL;
    TEST_ASSERT_FALSE(exchanged(PRINTER, EMBED_NULL, 0ULL));
    CLI_TEST_ASSERT_CONTAINS("the job did not go", s_error);
    TEST_ASSERT_EQUAL_UINT(0u, s_writes);
    // an answer that the pool has no room for
    tearDown();
    setUp();
    replies_ok("HTTP/1.1 200 OK\r\n\r\n");
    s_refused_size = CLI_IPP_ANSWER;
    TEST_ASSERT_FALSE(exchanged(PRINTER, EMBED_NULL, 0ULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("ipp-exchange.not-enough-memory-response"), s_error);
    // an answer past the most that the exchange reads stops at it
    tearDown();
    setUp();
    s_flood = 1;
    TEST_ASSERT_FALSE(exchanged(PRINTER, EMBED_NULL, 0ULL));
    TEST_ASSERT_TRUE(holds(s_error, "printer.local"));
}
