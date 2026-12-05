// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_ipp_exchange.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/print/ipp_exchange.c
//
// Its cases come from the first suite test_ipp.
//
// test_ipp.c: IPP: a message reads back as written, an address gives its host, port and path, and a CUPS server lists
// its printers, accepts a job and cancels one. The server tests run where ORIOR_CUPS names a server as host:port
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "ui/cli/src/print/ipp.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliIppMessage s_message;

static CliIppMessage s_back;

static char s_error[512];

static VerbaLinea s_err_msg;

static int s_message_allocated;

// `uri` reaches `host`, `port` and `path`
static void assert_reaches(const char *uri, const char *host, unsigned int port, const char *path)
{
    char read_host[CLI_PATH_MAX_LEN];
    char read_path[CLI_PATH_MAX_LEN];
    unsigned int read_port = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_ipp_err_msg.address, CliIppErrMsgCfg, .uri = uri, .host = read_host,
                                .port = &read_port, .path = read_path, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_STRING(host, read_host);
    TEST_ASSERT_EQUAL_UINT(port, read_port);
    TEST_ASSERT_EQUAL_STRING(path, read_path);
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
    s_message_allocated = 0;
}

void tearDown(void)
{
    if (s_message_allocated)
    {
        g_platform_guard->buf_release(s_message.group, g_cli_ipp_owner);
        *(&s_message) = (CliIppMessage){0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0ULL, 0};
        g_platform_guard->buf_release(s_back.group, g_cli_ipp_owner);
        *(&s_back) = (CliIppMessage){0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0ULL, 0};
    }
}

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
    char host[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    unsigned int port = 0u;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_ipp_err_msg.address, CliIppErrMsgCfg, .uri = "ipps://printer.local/ipp/print",
                                 .host = host, .port = &port, .path = path, .err_msg = &s_err_msg));
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, mmgr_line_finish(&s_err_msg));
    CLI_TEST_ASSERT_CONTAINS("encrypted", s_error);
}
