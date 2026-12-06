// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_files_check.c: the files of a run that one record does not hold, checked against qry_member.h.
//
// A file larger than half a ring goes into the run whole. It reads back whole as the run stores it.
//
// Bytes added to a file go after the file on the disk, each in the order that the run took it.
//
// A whole write lets go of the additions before it. The additions after it go after it.
//
// Once the run ends, each file is in its place as the run read it.
//
//     qry_files_check <folder>            in a query run (qry_run.sh)
//     qry_files_check <folder> placed     after that run ended
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The pool holds the large file twice: the bytes that the check writes, and the file that it reads back with no run
const unsigned long long g_program_pool_bytes = 1ULL << 28u;

// the bytes of the large file: one record past what half a ring holds
#define QRY_FILES_LARGE_BYTES ((QRY_WRITER_RING_BYTES / 2ULL) + 4096ULL)

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

// `name` in `folder`, into `path`, which has room for `room`
static void folder_path(const char *folder, const char *name, char *path, size_t room)
{
    VerbaLinea buffer_line = mmgr_line_over(path, room);
    mmgr_line_put(&buffer_line, folder);
    mmgr_line_put(&buffer_line, "/");
    mmgr_line_put(&buffer_line, name);
    (void)mmgr_line_finish(&buffer_line);
}

// the bytes of the large file, each the low eight bits of its place times 31, into a cell of the temporary tier
static unsigned char *large_bytes(void)
{
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(
        QRY_FILES_LARGE_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    for (unsigned long long at = 0ULL; (bytes != NULL) && (at < QRY_FILES_LARGE_BYTES); at += 1ULL)
    {
        // each byte is a step of the pattern, its low eight bits
        bytes[at] = (unsigned char)((at * 31ULL) & 0xffULL);
    }
    return bytes;
}

// 1 where the `size` bytes at `bytes` are the text `text`
static int bytes_are(const unsigned char *bytes, unsigned long long size, const char *text)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (bytes != NULL) && (size == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = text, .bytes = length) == 0);
}

// 1 where the file at `path`, read as the run stores it, is the `size` bytes at `bytes`
static int file_is(const char *path, const unsigned char *bytes, unsigned long long size)
{
    const unsigned char *read = NULL;
    unsigned long long read_size = 0ULL;
    return qry_member_file_blob(path, &read, &read_size) && (read_size == size) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = read, .other = bytes, .bytes = (size_t)size) == 0);
}

// 1 where the file at `path`, read as the run stores it, is the text `text`
static int file_reads(const char *path, const char *text)
{
    const unsigned char *read = NULL;
    unsigned long long read_size = 0ULL;
    return qry_member_file_blob(path, &read, &read_size) && bytes_are(read, read_size, text);
}

int program_main(int count, char **words)
{
    const int placed =
        (count == 3) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "placed", .ci = EMBED_FALSE);
    if ((count != 2) && !placed)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "qry_files_check <folder> [placed]\n");
        platform_line_out_ended();
        return 2;
    }
    char large[1024];
    char added[1024];
    char replaced[1024];
    folder_path(words[1], "qry_files_large.bin", large, sizeof(large));
    folder_path(words[1], "qry_files_added.txt", added, sizeof(added));
    folder_path(words[1], "qry_files_replaced.txt", replaced, sizeof(replaced));
    unsigned char *const bytes = large_bytes();
    check_that(bytes != NULL, "the pool holds the bytes of the large file");
    if (placed)
    {
        check_that(qry_member_run() == NULL, "placed: the check runs after its run ended");
        check_that((bytes != NULL) && file_is(large, bytes, QRY_FILES_LARGE_BYTES),
                   "placed: the large file is whole in its place");
        check_that(file_reads(added, "base\none\ntwo\n"), "placed: the file with additions is the disk's, then each");
        check_that(file_reads(replaced, "whole\nafter\n"), "placed: the replaced file is the whole write and after");
    }
    else
    {
        check_that(qry_member_run() != NULL, "the check runs in a query run");
        check_that((bytes != NULL) && (qry_member_written(large, bytes, QRY_FILES_LARGE_BYTES) != 0ULL),
                   "large: a file larger than half a ring goes into the run");
        check_that((bytes != NULL) && file_is(large, bytes, QRY_FILES_LARGE_BYTES),
                   "large: and reads back whole as the run stores it");
        // the disk's file, which the additions go after
        check_that(platform_file_written(added, "base\n", 5ULL), "added: the disk holds the file the run adds to");
        check_that((qry_member_added(added, "one\n", 4ULL) != 0ULL) && (qry_member_added(added, "two\n", 4ULL) != 0ULL),
                   "added: two additions go into the run");
        check_that(file_reads(added, "base\none\ntwo\n"), "added: the file reads as the disk's, then each addition");
        check_that((qry_member_added(replaced, "lost\n", 5ULL) != 0ULL) &&
                       (qry_member_written(replaced, "whole\n", 6ULL) != 0ULL) &&
                       (qry_member_added(replaced, "after\n", 6ULL) != 0ULL),
                   "replaced: an addition, a whole write and an addition go into the run");
        check_that(file_reads(replaced, "whole\nafter\n"), "replaced: the file reads as the whole write and after");
    }
    platform_cell_released(bytes, platform_place_g_program_owner);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "qry_files_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
