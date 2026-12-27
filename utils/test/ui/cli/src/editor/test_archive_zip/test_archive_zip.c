// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_archive_zip.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/archive_zip.c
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

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_dos_page_has_a_character_for_each_high_byte(void)
{
    unsigned char high[128];
    char out[512];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    for (unsigned int at = 0u; at < 128u; at += 1u)
    {
        // a high byte fits a byte
        high[at] = (unsigned char)(0x80u + at);
    }
    EMBED_CALL(cli_archive_bytes_size.dos, CliArchiveBytesSizeCfg, .bytes = high, .size = EMBED_SIZEOF(high),
               .out_verba_linea_pointer = &line);
    unsigned int characters = 0u;
    for (unsigned long long at = 0ULL; at < line.at; at += 1ULL)
    {
        // a character's bits, as a byte
        characters += ((((unsigned char)out[at]) & 0xc0u) != 0x80u) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(128u, characters);
}

void test_the_dos_page_reads_as_the_page_defines_it(void)
{
    static const unsigned char s_some[4] = {'a', 0x81u, 0x9cu, 0xe1u};
    char out[512];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    EMBED_CALL(cli_archive_bytes_size.dos, CliArchiveBytesSizeCfg, .bytes = s_some, .size = EMBED_SIZEOF(s_some),
               .out_verba_linea_pointer = &line);
    CLI_TEST_ASSERT_TEXT("a\xC3\xBC\xC2\xA3\xC3\x9F", out, line.at);
}
