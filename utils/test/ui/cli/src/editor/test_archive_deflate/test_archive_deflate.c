// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_archive_deflate.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/archive_deflate.c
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

void test_a_crc_is_what_zip_and_gzip_compute(void)
{
    TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, EMBED_CALL(cli_archive_bytes_size.crc32, CliArchiveBytesSizeCfg,
                                                    .bytes = (const unsigned char *)"123456789", .size = 9ULL));
    TEST_ASSERT_EQUAL_HEX32(0u, EMBED_CALL(cli_archive_bytes_size.crc32, CliArchiveBytesSizeCfg,
                                           .bytes = (const unsigned char *)"", .size = 0ULL));
}
