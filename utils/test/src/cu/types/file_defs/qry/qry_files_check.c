// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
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
// Bytes for a program that reads only a path go into a stream of the .qry, and no record of the run holds them. Bytes
// handed to the run under a name go into a stream too, and a record of the name names that stream. The caller can
// write a file from its pages into a stream of the .qry and then name it. The file then reads as that stream and goes
// in its place.
//
//     qry_files_check <folder>            in a query run (qry_run.sh)
//     qry_files_check <folder> placed     after that run ended
#include "../../../../../../../includes/develop/file_paging/file_paging.h"
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/owners.h"
#include "../../../../../../../includes/platform/platform.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The pool holds the large file twice: the bytes that the check writes, and the file that it reads back with no run
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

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

// check_that for a put of a file, read just after the put. A failed put gives the error of the system after `what`
static void check_that_put(int passed, const char *what)
{
    const int error = platform_error_last();
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  FAILED: ");
        mmgr_line_put(output_line, what);
        mmgr_line_put(output_line, ": ");
        mmgr_line_decimal(output_line, (unsigned long long)(unsigned int)error, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// `name` in `folder`, into `path`, which has room for `room`
static void folder_path(const char *folder, const char *name, char *path, embed_word room)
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
    for (unsigned long long at = 0ULL; (bytes != EMBED_NULL) && (at < QRY_FILES_LARGE_BYTES); at += 1ULL)
    {
        // each byte is a step of the pattern, its low eight bits
        bytes[at] = (unsigned char)((at * 31ULL) & 0xffULL);
    }
    return bytes;
}

// 1 where the `size` bytes at `bytes` are the text `text`
static int bytes_are(const unsigned char *bytes, unsigned long long size, const char *text)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (bytes != EMBED_NULL) && (size == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = text, .bytes = length) == 0);
}

// 1 where the file at `path`, read as the run stores it, is the `size` bytes at `bytes`
static int file_is(const char *path, const unsigned char *bytes, unsigned long long size)
{
    const unsigned char *read = EMBED_NULL;
    unsigned long long read_size = 0ULL;
    return qry_member_file_blob(path, &read, &read_size) && (read_size == size) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = read, .other = bytes, .bytes = (embed_word)size) == 0);
}

// 1 where the file at `path`, read as the run stores it, is the text `text`
static int file_reads(const char *path, const char *text)
{
    const unsigned char *read = EMBED_NULL;
    unsigned long long read_size = 0ULL;
    return qry_member_file_blob(path, &read, &read_size) && bytes_are(read, read_size, text);
}

// 1 where the disk's file at `path`, a stream of the .qry among them, is the text `text`
static int stream_reads(const char *path, const char *text)
{
    unsigned char read[64];
    const unsigned long long size = qry_member_file_read(path, read, EMBED_SIZEOF(read));
    return (size != QRY_MEMBER_UNREAD) && bytes_are(read, size, text);
}

// 1 where the run holds a record `@<name>`, and the stream of the .qry that its blob names is the text `text`
static int handed_reads(const char *name, const char *text)
{
    char marked[QRY_NAME_MAX_LEN + 1u];
    {
        VerbaLinea buffer_line = mmgr_line_over(marked, EMBED_SIZEOF(marked));
        mmgr_line_ch(&buffer_line, '@');
        mmgr_line_put(&buffer_line, name);
        (void)mmgr_line_finish(&buffer_line);
    }
    const QryRecord *record = EMBED_NULL;
    const char *const qry = qry_member_path();
    if ((qry == EMBED_NULL) || !qry_member_latest(marked, &record, EMBED_NULL))
    {
        return 0;
    }
    char stream[1400];
    VerbaLinea buffer_line = mmgr_line_over(stream, EMBED_SIZEOF(stream));
    mmgr_line_put(&buffer_line, qry);
    mmgr_line_ch(&buffer_line, ':');
    // a name of a stream is a few bytes, which an embed_word counts
    mmgr_line_put_n(&buffer_line, (const char *)QRY_RECORD_BLOB(record), (embed_word)record->blob_length);
    return (mmgr_line_finish(&buffer_line) != 0u) && mmgr_line_ok(&buffer_line) && stream_reads(stream, text);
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
    char paged[1024];
    char missing[1024];
    folder_path(words[1], "qry_files_paged.txt", paged, EMBED_SIZEOF(paged));
    folder_path(words[1], "qry_files_missing.txt", missing, EMBED_SIZEOF(missing));
    folder_path(words[1], "qry_files_large.bin", large, EMBED_SIZEOF(large));
    folder_path(words[1], "qry_files_added.txt", added, EMBED_SIZEOF(added));
    folder_path(words[1], "qry_files_replaced.txt", replaced, EMBED_SIZEOF(replaced));
    char gone[1024];
    char revived[1024];
    folder_path(words[1], "qry_files_gone.txt", gone, EMBED_SIZEOF(gone));
    folder_path(words[1], "qry_files_revived.txt", revived, EMBED_SIZEOF(revived));
    unsigned char *const bytes = large_bytes();
    check_that(bytes != EMBED_NULL, "the pool holds the bytes of the large file");
    if (placed)
    {
        check_that(qry_member_run() == EMBED_NULL, "placed: the check runs after its run ended");
        check_that((bytes != EMBED_NULL) && file_is(large, bytes, QRY_FILES_LARGE_BYTES),
                   "placed: the large file is whole in its place");
        check_that(file_reads(added, "base\none\ntwo\n"), "placed: the file with additions is the disk's, then each");
        check_that(file_reads(replaced, "whole\nafter\n"), "placed: the replaced file is the whole write and after");
        check_that(file_reads(paged, "first\nmiddle\n"), "placed: the file of the named stream is that stream");
        unsigned long long gone_size = 0ULL;
        check_that(!platform_file_size(gone, &gone_size), "placed: the writer places no file that the run let go");
        check_that(file_reads(revived, "disk\nafter\n"),
                   "placed: a file let go, then added to, is the disk's and after");
        check_that(!qry_member_file_held(added), "placed: with no run, the run holds no file");
        char whole[1400];
        check_that(qry_member_file_stream(added, whole, EMBED_SIZEOF(whole)) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = whole, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = added, .ci = EMBED_FALSE),
                   "placed: with no run, the file whole is the disk's file");
        char joined[1024];
        check_that(qry_member_top_path("build/qry_files_named.txt", joined, EMBED_SIZEOF(joined)) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = joined, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "build/qry_files_named.txt", .ci = EMBED_FALSE),
                   "placed: with no run, the path of a name from the top is the name");
    }
    else
    {
        check_that(qry_member_run() != EMBED_NULL, "the check runs in a query run");
        check_that_put((bytes != EMBED_NULL) && (qry_member_written(large, bytes, QRY_FILES_LARGE_BYTES) != 0ULL),
                       "large: a file larger than half a ring goes into the run");
        check_that((bytes != EMBED_NULL) && file_is(large, bytes, QRY_FILES_LARGE_BYTES),
                   "large: and reads back whole as the run stores it");
        // the disk's file, which the additions go after
        check_that(platform_file_written(added, "base\n", 5ULL), "added: the disk holds the file the run adds to");
        // the second addition waits until it is on disk, as a fault of the part does (cubin_run_faulted_stored)
        check_that((qry_member_added(added, "one\n", 4ULL, QRY_ORDINARY) != 0ULL) &&
                       (qry_member_added(added, "two\n", 4ULL, QRY_CRITICAL) != 0ULL),
                   "added: an ordinary addition and a critical one go into the run");
        check_that(file_reads(added, "base\none\ntwo\n"), "added: the file reads as the disk's, then each addition");
        char named[1024];
        char joined[1024];
        check_that(qry_member_file_name(added, named, EMBED_SIZEOF(named)) &&
                       qry_member_top_path(named, joined, EMBED_SIZEOF(joined)) &&
                       file_reads(joined, "base\none\ntwo\n"),
                   "top: the path of a name from the top of the tree reads the file of the run");
        check_that(!qry_member_top_path(named, joined, 4u), "top: a path past its room is refused");
        check_that((qry_member_added(replaced, "lost\n", 5ULL, QRY_ORDINARY) != 0ULL) &&
                       (qry_member_written(replaced, "whole\n", 6ULL) != 0ULL) &&
                       (qry_member_added(replaced, "after\n", 6ULL, QRY_ORDINARY) != 0ULL),
                   "replaced: an addition, a whole write and an addition go into the run");
        check_that(file_reads(replaced, "whole\nafter\n"), "replaced: the file reads as the whole write and after");
        // bytes for a program that reads only a path: the stream holds them, and no record of the run holds them
        char stream[1400];
        const QryRecord *record = EMBED_NULL;
        check_that(qry_member_streamed("qry_files_streamed", "stream\n", 7ULL, stream, EMBED_SIZEOF(stream)) != 0ULL,
                   "streamed: the bytes go into a stream of the .qry");
        check_that(stream_reads(stream, "stream\n"), "streamed: the stream holds the bytes as the call returns");
        check_that(!qry_member_latest(":qry_files_streamed", &record, EMBED_NULL),
                   "streamed: no record of the run holds the bytes");
        // bytes handed to the run under a name that is no path: a stream holds them, and a record names the stream
        check_that(qry_member_handed("qry_files_handed", "trace\n", 6ULL) != 0ULL,
                   "handed: the bytes go into a stream of the .qry");
        check_that(handed_reads("qry_files_handed", "trace\n"), "handed: the record of the name names their stream");
        check_that(!qry_member_latest("qry_files_handed", &record, EMBED_NULL),
                   "handed: no record of the name itself holds the bytes");
        // a file that the caller writes from its pages into a stream of the .qry, then names
        char shadow_stream[64];
        char shadow[1400];
        char written_stream[64];
        char written[1400];
        char paged_name[QRY_NAME_MAX_LEN + 1u];
        // the pages start as zeros. The check reads, edits, writes and closes only pages that opened
        FilePaged pages;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &pages, .bytes = EMBED_SIZEOF(pages), .val = 0);
        const int opened =
            platform_file_written(paged, "first\nsecond\n", 13ULL) &&
            qry_member_stream_named(shadow_stream, EMBED_SIZEOF(shadow_stream), shadow, EMBED_SIZEOF(shadow)) &&
            (file_paging_open(&(FilePagingOpenCfg){
                 .paged = &pages, .path = paged, .shadow = shadow, .owner = g_checks_owner}) == FILE_PAGE_DONE);
        check_that(opened, "paged: the disk's file opens as pages, its shadow a stream of the .qry");
        if (opened)
        {
            file_paging_index_read(&(FilePagingCfg){.paged = &pages});
        }
        check_that(
            opened &&
                (file_paging_put(&(FilePagingPutCfg){
                     .paged = &pages, .from = 1ULL, .to = 2ULL, .text = "middle\n", .size = 7ULL}) == FILE_PAGE_DONE) &&
                qry_member_stream_named(written_stream, EMBED_SIZEOF(written_stream), written, EMBED_SIZEOF(written)) &&
                (file_paging_write(&(FilePagingOpenCfg){.paged = &pages, .path = written}) == FILE_PAGE_DONE),
            "paged: an edit, then every piece written into a new stream of the .qry");
        if (opened)
        {
            file_paging_close(&(FilePagingCfg){.paged = &pages});
        }
        check_that(qry_member_file_name(paged, paged_name, EMBED_SIZEOF(paged_name)) &&
                       (qry_member_stream_handed(paged_name, written_stream) != 0ULL),
                   "paged: a record of the file names the stream");
        check_that(file_reads(paged, "first\nmiddle\n"), "paged: the file reads as the stream that the record names");
        // the file as the run stores it, whole in a file that pages open
        char whole[1400];
        check_that(qry_member_file_stream(paged, whole, EMBED_SIZEOF(whole)) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = whole, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = written, .ci = EMBED_FALSE),
                   "whole: a file that a record names in a stream is that stream");
        check_that(qry_member_file_stream(added, whole, EMBED_SIZEOF(whole)) && stream_reads(whole, "base\none\ntwo\n"),
                   "whole: a file of the disk and its additions goes whole into a new stream");
        check_that(qry_member_file_stream(replaced, whole, EMBED_SIZEOF(whole)) &&
                       stream_reads(whole, "whole\nafter\n"),
                   "whole: a file of whole writes in the records goes whole into a new stream");
        check_that(!qry_member_file_stream(missing, whole, EMBED_SIZEOF(whole)),
                   "whole: a file that neither the run nor the disk holds is refused");
        // A file that the run lets go is the disk's file again. The disk holds no file `gone`, and the run then holds
        // none. The disk holds the file `revived`, and an addition after the let-go goes after the disk's file
        (void)platform_file_removed(gone);
        check_that((qry_member_written(gone, "run\n", 4ULL) != 0ULL) && (qry_member_let_go(gone) != 0ULL),
                   "gone: a whole write, then the file let go, go into the run");
        const unsigned char *gone_blob = EMBED_NULL;
        unsigned long long gone_size = 0ULL;
        check_that(!qry_member_file_blob(gone, &gone_blob, &gone_size), "gone: the run holds no file after it lets go");
        check_that(!qry_member_file_stream(gone, whole, EMBED_SIZEOF(whole)), "gone: no stream holds a file let go");
        check_that(platform_file_written(revived, "disk\n", 5ULL) &&
                       (qry_member_written(revived, "run\n", 4ULL) != 0ULL) && (qry_member_let_go(revived) != 0ULL) &&
                       (qry_member_added(revived, "after\n", 6ULL, QRY_ORDINARY) != 0ULL),
                   "revived: a whole write, the file let go, then an addition, go into the run");
        check_that(file_reads(revived, "disk\nafter\n"), "revived: the file is the disk's, then the addition");
        // each kind of record holds a file of the run
        check_that(qry_member_file_held(replaced), "held: the run holds a file of a whole write");
        check_that(qry_member_file_held(paged), "held: the run holds a file of a stream");
        check_that(qry_member_file_held(added), "held: the run holds a file of additions alone");
        check_that(qry_member_file_held(gone), "held: the run holds a file that it lets go");
        check_that(!qry_member_file_held(missing), "held: the run holds no file that it never took");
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
