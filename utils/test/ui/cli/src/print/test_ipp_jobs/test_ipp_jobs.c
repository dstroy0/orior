// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_ipp_jobs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/print/ipp_jobs.c
//
// Its cases come from the first suite test_ipp.
//
// test_ipp.c: IPP: a message reads back as written, an address gives its host, port and path, and a CUPS server lists
// its printers, accepts a job and cancels one. The server tests run where ORIOR_CUPS names a server as host:port
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/text/text.h"
#include "ui/cli/src/print/ipp.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliIppMessage s_message;

static CliIppMessage s_back;

static char s_pdf[1u << 20u];

static unsigned long long s_pdf_size;

static char s_error[512];

static VerbaLinea s_err_msg;

static int s_message_allocated;

static char s_uri[PATH_MAX_LEN];

static char s_host[NAME_MAX_LEN];

static unsigned int s_port;

// the CUPS server ORIOR_CUPS names in s_host and s_port, the test ignored where it names none
static void server_required(void)
{
    char named[NAME_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_CUPS",
                    .value_out = named, .capacity = EMBED_SIZEOF(named)))
    {
        TEST_IGNORE_MESSAGE("ORIOR_CUPS names no server");
    }
    char *const colon =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = named, .length_value = CLI_UNITY_LENGTH(named), .byte = ':');
    s_port = 0u;
    // Explicit cast reads the byte as its code point
    for (const char *digit = (colon != EMBED_NULL) ? colon + 1 : "";
         ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)digit[0]}); digit += 1)
    {
        // a digit's value is below 10
        s_port = (s_port * 10u) + (unsigned int)(digit[0] - '0');
    }
    if ((colon == EMBED_NULL) || (s_port == 0u) || (s_port > 65535u))
    {
        TEST_IGNORE_MESSAGE("ORIOR_CUPS names no host:port");
    }
    colon[0] = '\0';
    memor.cpy(&(MemoriaCfg){.dst = s_host, .src = named, .bytes = CLI_UNITY_LENGTH(named) + 1ULL});
}

// the server's first printer's address, its `localhost` the server's host and its first `:631` the server's port, in
// s_uri
static void printer_found(void)
{
    static CliIppShared s_shared[16];
    server_required();
    TEST_ASSERT_GREATER_THAN_INT(0, EMBED_CALL(cli_ipp_err_msg_host.cups_printers, CliIppErrMsgHostCfg,
                                               .host_read = s_host, .port_value = s_port, .shared = s_shared,
                                               .capacity_u32 = 16u, .err_msg = &s_err_msg));
    const char *const with = s_shared[0].uri;
    VerbaLinea line = {s_uri, EMBED_SIZEOF(s_uri), 0ULL};
    const char *const local =
        cellul.find(&(CatenaFinitaCfg){.src = with, .cap = POOL_BYTES, .other = "localhost", .other_cap = POOL_BYTES});
    const char *const from = (local != EMBED_NULL) ? local + 9 : with;
    if (local != EMBED_NULL)
    {
        // `localhost` lies in the address, at or past its start
        mmgr_line_put_n(&line, with, (unsigned long long)(local - with));
        mmgr_line_put(&line, s_host);
    }
    const char *const default_port =
        cellul.find(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES, .other = ":631", .other_cap = POOL_BYTES});
    if (default_port != EMBED_NULL)
    {
        // `:631` lies in the address, at or past `from`
        mmgr_line_put_n(&line, from, (unsigned long long)(default_port - from));
        mmgr_line_ch(&line, ':');
        mmgr_line_decimal(&line, s_port, 1u);
        mmgr_line_put(&line, default_port + 4);
    }
    else
    {
        mmgr_line_put(&line, from);
    }
    (void)mmgr_line_finish(&line);
}

// a one-page PDF in s_pdf
static void document_created(void)
{
    static const char s_listing[] = "{\"title\":\"ipp test\",\"lines\":[{\"number\":1,\"runs\":[{\"text\":\"printed by "
                                    "orior\",\"color\":\"#000000\"}]}],\"tab\":4}";
    unsigned int read = JSON_NONE;
    const Json *const json = cli_unity_parsed(s_listing, EMBED_SIZEOF(s_listing) - 1u, &read);
    CliPrintListing *listing = EMBED_NULL;
    CliPrintLayout layout;
    memor.set(&(MemoriaCfg){.dst = &layout, .val = 0, .bytes = EMBED_SIZEOF(layout)});
    memor.cpy(&(MemoriaCfg){.dst = layout.paper, .src = "a4", .bytes = 3u});
    layout.copies = 1u;
    cli_print_alloc();
    (void)EMBED_CALL(cli_print_json.listing_read, CliPrintJsonCfg, .json = json, .node = read,
                     .listing_pointer = &listing, .err_msg = &s_err_msg);
    VerbaLinea document = {s_pdf, EMBED_SIZEOF(s_pdf), 0ULL};
    unsigned long long pages = 0ULL;
    EMBED_CALL(cli_print_layout_listing_out.pdf, CliPrintLayoutListingOutCfg, .listing = listing, .layout = &layout,
               .out = &document, .pages = &pages);
    cli_print_release();
    s_pdf_size = document.at;
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    s_message_allocated = 0;
}

void tearDown(void)
{
    if (s_message_allocated)
    {
        g_platform_guard->buf_release(s_message.group, g_ipp_owner);
        *(&s_message) = (CliIppMessage){0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0u,   0u, EMBED_NULL,
                                        0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
        g_platform_guard->buf_release(s_back.group, g_ipp_owner);
        *(&s_back) = (CliIppMessage){0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0u,   0u, EMBED_NULL,
                                     0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
    }
}

void test_a_job_is_accepted_and_its_state_reported(void)
{
    printer_found();
    document_created();
    CliIppJob job = {"impero ipp test", "application/pdf", 1u, 0, 1, "iso_a4_210x297mm"};
    int id = 0;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_ipp_size_err_msg.print, CliIppSizeErrMsgCfg, .uri = s_uri, .job = &job,
                                .document = (const unsigned char *)s_pdf, .size = s_pdf_size, .id_pointer = &id,
                                .err_msg = &s_err_msg));
    TEST_ASSERT_GREATER_THAN_INT(0, id);
    int state = 0;
    char reasons_text[512];
    VerbaLinea reasons = {reasons_text, EMBED_SIZEOF(reasons_text), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_ipp_err_msg_uri.job_state, CliIppErrMsgUriCfg, .uri = s_uri, .id = id,
                                .state = &state, .reasons = &reasons, .err_msg = &s_err_msg));
    TEST_ASSERT_GREATER_OR_EQUAL_INT(3, state);
    TEST_ASSERT_LESS_OR_EQUAL_INT(9, state);
}

void test_a_canceled_job_ended(void)
{
    printer_found();
    document_created();
    CliIppJob job = {"impero cancel test", "application/pdf", 1u, 0, 1, "iso_a4_210x297mm"};
    int id = 0;
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_ipp_size_err_msg.print, CliIppSizeErrMsgCfg, .uri = s_uri, .job = &job,
                                        .document = (const unsigned char *)s_pdf, .size = s_pdf_size, .id_pointer = &id,
                                        .err_msg = &s_err_msg),
                             s_error);
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(cli_ipp_err_msg_uri.cancel, CliIppErrMsgUriCfg, .uri = s_uri, .id = id, .err_msg = &s_err_msg),
        s_error);
    int state = 0;
    char reasons_text[512];
    VerbaLinea reasons = {reasons_text, EMBED_SIZEOF(reasons_text), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_ipp_err_msg_uri.job_state, CliIppErrMsgUriCfg, .uri = s_uri, .id = id,
                                .state = &state, .reasons = &reasons, .err_msg = &s_err_msg));
    TEST_ASSERT_GREATER_OR_EQUAL_INT(7, state);
}

void test_a_format_the_printer_does_not_accept_is_refused(void)
{
    printer_found();
    CliIppJob job = {"impero format test", "application/x-orior-none", 1u, 0, 1, "iso_a4_210x297mm"};
    int id = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_ipp_size_err_msg.print, CliIppSizeErrMsgCfg, .uri = s_uri, .job = &job,
                                 .document = (const unsigned char *)"x", .size = 1ULL, .id_pointer = &id,
                                 .err_msg = &s_err_msg));
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, mmgr_line_finish(&s_err_msg));
    CLI_TEST_ASSERT_CONTAINS("format", s_error);
}
