// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pg_sign.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/pg_sign.c
//
// Its cases come from the first suite test_pg.
//
// test_pg.c: PostgreSQL: SCRAM gives RFC 7677's proof and signature, a query's rows come a page at a time, a cancel
// stops a statement, and md5 and cleartext passwords sign in where the server requests them. The server tests run where
// PostgreSQL answers at ORIOR_PG_ADDRESS, else on 127.0.0.1:5432, with the password ORIOR_PG_PASSWORD names for the
// user postgres
#include "ui/cli/src/databases/pg.h"
#include "ui/cli/src/databases/pg_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliDbFailure s_failure;

static unsigned int s_rows;

static CliPg *s_pg;

static char s_client_final[CLI_PG_SIGN_TEXT];

static char s_signature[CLI_PG_SIGN_TEXT];

static int s_done;

// SCRAM's final message made from RFC 7677's values
static void scram_final_created(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(
        cli_pg_failure_internal.scram_final, CliPgFailureCtx, .password = "pencil",
        .first_bare = "n=user,r=rOprNGfwEbeRWgbNEkqO", .nonce = "rOprNGfwEbeRWgbNEkqO",
        .server_first = "r=rOprNGfwEbeRWgbNEkqO%hvYDpWUa2RaTCAfuxFIlj)hNlF$k0,s=W22ZaJ0SNY7soEsUEjb6gQ==,i=4096",
        .client_final = s_client_final, .signature = s_signature, .failure = &s_failure));
}

void setUp(void)
{
    cli_unity_begun();
    s_pg = NULL;
    s_rows = 0u;
    s_done = 0;
}

void tearDown(void)
{
    if (s_pg != NULL)
    {
        EMBED_CALL(cli_pg_failure_sql.close, CliPgFailureSqlCfg, .pg = s_pg);
    }
}

void test_scrams_final_message_has_rfc_7677s_proof(void)
{
    scram_final_created();
    TEST_ASSERT_EQUAL_STRING(
        "c=biws,r=rOprNGfwEbeRWgbNEkqO%hvYDpWUa2RaTCAfuxFIlj)hNlF$k0,p=dHzbZapWIk4jUhN+Ute9ytag9zjfMHgsqmmiz7AndVQ=",
        s_client_final);
}

void test_scrams_signature_is_rfc_7677s(void)
{
    scram_final_created();
    TEST_ASSERT_EQUAL_STRING("6rriTRBi23WpRR/wtup+mMhUZUn/dB5nLTJRsjl95G4=", s_signature);
}
