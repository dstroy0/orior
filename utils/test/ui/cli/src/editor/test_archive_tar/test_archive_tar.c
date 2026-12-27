// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_archive_tar.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/archive_tar.c
//
// Its cases come from the first suite test_archive.
//
// test_archive.c: deflate and inflate restore every byte; a CRC is what zip and gzip compute; the DOS page has a
// character for each high byte; a zip opens as a folder, its files read and one saved back; a run's .qry opens as a
// folder of its blobs and is never written back; an archive inside an archive opens and saves too; a gzipped tar and a
// gzipped file open and save back; archives Python writes are read here and those orior writes are read by Python; and
// a path of the tree runs into an archive only past an archive's file
#include "includes/develop/editor/document.h"
#include "includes/develop/runner/runner.h"
#include "includes/file_defs/qry/qry.h"
#include "includes/file_defs/qry/qry_read.h"
#include "ui/cli/src/editor/archive.h"
#include "ui/cli/src/editor/files.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static unsigned char s_text[200000];

static unsigned char s_packed[1u << 20u];

static unsigned char s_back[1u << 20u];

// the long text of words that repeat, written in s_text
static void text_of_words(void)
{
    static const char s_words[] = "impero reads archives ";
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_text); at += 1u)
    {
        // a character of the words, its low bit turned at every 251st
        s_text[at] = (unsigned char)(s_words[(at * 7u) % 21u] ^ (((at % 251u) == 0u) ? 1 : 0));
    }
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_gzip_and_gunzip_restore_every_byte(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned long long back = 0ULL;
    text_of_words();
    const unsigned long long zipped =
        EMBED_CALL(cli_archive_size.gzip, CliArchiveSizeCfg, .data = s_text, .size = EMBED_SIZEOF(s_text),
                   .out = s_packed, .capacity = EMBED_SIZEOF(s_packed));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_archive_bytes.gunzip, CliArchiveBytesCfg, .bytes = s_packed, .size = zipped,
                                .out = s_back, .capacity = EMBED_SIZEOF(s_back), .out_size = &back,
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT64(EMBED_SIZEOF(s_text), back);
    TEST_ASSERT_EQUAL_MEMORY(s_text, s_back, EMBED_SIZEOF(s_text));
}
