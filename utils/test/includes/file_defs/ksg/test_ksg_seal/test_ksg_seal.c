// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_ksg_seal.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/file_defs/ksg/ksg_seal.c
//
// Its cases come from the first suite test_file_writing.
//
// test_file_writing.c: files written whole and sealed: a .gsm written in pieces has its bytes and a seal beside it
// holding the root of those bytes, a file of an unsealed type has no seal, and writing again replaces both
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[CLI_PATH_MAX_LEN];

static char s_gsm[CLI_PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("file_writing", s_root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "rel.gsm", .joined = s_gsm);
    const CliFilePiece first[2] = {{"1,1->2\n", 7ULL}, {"3,5->8\n", 7ULL}};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_path_count_internal.file_pieces_write, CliPathCountCtx, .path = s_gsm,
                                .pieces = first, .count = 2u));
}

void tearDown(void)
{
}

void test_sealed_types_are_g_gsm_and_the_k_files(void)
{
    TEST_ASSERT_TRUE(ksg_type_sealed("a/b.g"));
    TEST_ASSERT_TRUE(ksg_type_sealed("sm_86.krs"));
    TEST_ASSERT_TRUE(ksg_type_sealed("x.kqr"));
}

void test_a_seal_and_key_files_are_not_sealed(void)
{
    TEST_ASSERT_FALSE(ksg_type_sealed("x.ksg"));
    TEST_ASSERT_FALSE(ksg_type_sealed("x.ksa"));
    TEST_ASSERT_FALSE(ksg_type_sealed("x.ksk"));
    TEST_ASSERT_FALSE(ksg_type_sealed("x.kpk"));
}

void test_other_names_are_not_sealed(void)
{
    TEST_ASSERT_FALSE(ksg_type_sealed("x.c"));
    TEST_ASSERT_FALSE(ksg_type_sealed("a.krs/b"));
    TEST_ASSERT_FALSE(ksg_type_sealed("x.k"));
    TEST_ASSERT_FALSE(ksg_type_sealed("x.KRS"));
}
