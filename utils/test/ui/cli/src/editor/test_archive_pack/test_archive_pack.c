// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_archive_pack.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/archive_pack.c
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

// `size` bytes deflated and inflated again: 1 where every byte comes back
static int deflated_and_back(const unsigned char *data, unsigned long long size)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned long long back = 0ULL;
    unsigned long long used = 0ULL;
    const unsigned long long packed = EMBED_CALL(cli_archive_size.deflate, CliArchiveSizeCfg, .data = data,
                                                 .size = size, .out = s_packed, .capacity = EMBED_SIZEOF(s_packed));
    return EMBED_CALL(cli_archive_size.inflate, CliArchiveSizeCfg, .data = s_packed, .size = packed, .out = s_back,
                      .capacity = EMBED_SIZEOF(s_back), .out_size = &back, .used = &used, .err_msg = &err_msg) &&
           (back == size) &&
           ((size == 0ULL) || (memor.cmp(&(MemoriaCfg){.src = s_back, .other = data, .bytes = size}) == 0));
}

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

void test_deflate_and_inflate_restore_every_byte(void)
{
    static const char s_runs[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    text_of_words();
    TEST_ASSERT_TRUE(deflated_and_back((const unsigned char *)"", 0ULL));
    TEST_ASSERT_TRUE(deflated_and_back((const unsigned char *)"a", 1ULL));
    TEST_ASSERT_TRUE(deflated_and_back((const unsigned char *)s_runs, EMBED_SIZEOF(s_runs) - 1u));
    TEST_ASSERT_TRUE(deflated_and_back(s_text, EMBED_SIZEOF(s_text)));
}

void test_deflate_compresses_runs_to_lengths_and_distances(void)
{
    text_of_words();
    TEST_ASSERT_LESS_THAN_UINT64(EMBED_SIZEOF(s_text) / 3u,
                                 EMBED_CALL(cli_archive_size.deflate, CliArchiveSizeCfg, .data = s_text,
                                            .size = EMBED_SIZEOF(s_text), .out = s_packed,
                                            .capacity = EMBED_SIZEOF(s_packed)));
}
