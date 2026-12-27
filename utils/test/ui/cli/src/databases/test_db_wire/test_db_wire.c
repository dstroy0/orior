// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_db_wire.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/db_wire.c
//
// Its cases come from the first suite test_db.
//
// test_db.c: databases.json stores each connection by its name, the keychain stores a password and forgets it, a SQLite
// database runs, pages, guards and reads its schema, a slow SQLite statement is stopped, a password is wiped from every
// cell it passes through, and every connection closed is released to the cellblock. The cases on a SQLite database are
// ignored on a machine with no Python
#include "ui/cli/src/databases/db_internal.h"
#include "ui/cli/src/databases/db_pane.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliDbFailure s_failure;

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_failure_of_a_message_alone_writes_its_empty_code_detail_and_hint_and_the_pane_head_has_two_rows(void)
{
    char text[512];
    VerbaLinea out = {text, EMBED_SIZEOF(text), 0ULL};
    EMBED_CALL(cli_db_wire.db_failure_set, CliDbWireCfg, .failure = &s_failure, .message = "the table is not there");
    TEST_ASSERT_EQUAL_STRING("the table is not there", s_failure.message);
    TEST_ASSERT_EQUAL_STRING("", s_failure.code);
    TEST_ASSERT_EQUAL_STRING("", s_failure.detail);
    TEST_ASSERT_EQUAL_STRING("", s_failure.hint);
    EMBED_CALL(cli_db_wire_out.db_failure_write, CliDbWireOutCfg, .failure_read = &s_failure, .out = &out);
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("the table is not there", text);
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_db_pane_head.head_rows, CliDbPaneHeadCfg, .which = 0u));
}
