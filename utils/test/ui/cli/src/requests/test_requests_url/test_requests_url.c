// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_requests_url.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/requests/requests_url.c
//
// Its cases come from the first suite test_requests_send.
//
// test_requests_send.c: a request is sent and its answer read whole, chunked and gzipped; a redirect is followed, a 303
// as a GET and not where the request specifies; an answer without a length is read to its end and one that is not text
// stored as its bytes; and https goes through the system's TLS, a certificate no root signs refused
#include "includes/develop/toolchains/toolchains.h"
#include "includes/network/tls/tls.h"
#include "includes/text/text.h"
#include "ui/cli/src/editor/archive.h"
#include "ui/cli/src/requests/requests_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_location_is_read_from_where_it_was_sent(void)
{
    char joined[256];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
    EMBED_CALL(cli_requests_out_base_internal.join, CliRequestsOutBaseCtx, .base_text = "http://h:1/a/b?c",
               .location = "d", .out = &line);
    CLI_TEST_ASSERT_TEXT("http://h:1/a/d", joined, line.at);
}

void test_a_location_with_its_own_host_is_read_as_it_exists(void)
{
    char joined[256];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
    EMBED_CALL(cli_requests_out_base_internal.join, CliRequestsOutBaseCtx, .base_text = "https://h/a/b",
               .location = "//o/p", .out = &line);
    CLI_TEST_ASSERT_TEXT("https://o/p", joined, line.at);
}
