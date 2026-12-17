// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kfile_lines.h: a k-file that people read and write, stored as its lines (kfile_lines.oracle.tsv). The code opens it
// as pages over the file as the run stores it (file_paging.h, qry_member_file_stream), and never holds it whole. A
// newline ends each line.
//
// A read copies one line into the room of a walk that the caller holds (krep_records.h, krep_record_read). The walk
// holds a window of the file's lines on the temporary tier, and the caller ends the walk before its function returns
// (pages_edit.c, cli_pages_edit_run). The read refuses a line longer than the room, and gives NULL.
//
// An edit is one put of the lines that it writes (file_paging_put). Its lines go into the shadow, a stream of the .qry
// of the run. With no run the file opens from the disk for reads alone, and each edit gives 0.
//
// The code passes the file back whole to the writer of the run. The pages write every piece into a new stream of the
// .qry, and a record of the file names that stream (qry_member_stream_handed). The writer places it as the run ends.
// Its reader turns what it reads into numbers once, as it reads it. The file stays the text that a person writes.
//
// What a run puts in it goes after a who line, `who <code>` (who.h, Who), where the who in force there is another. That
// who is the who of the lines after it, up to the next who line.
// Where lines of the file follow, the code writes again the who that was in force over them after the new lines. It
// writes `who -` where none was. The code drops a who line that is over no line. Each other line stays as it was in the
// file.
//
// A list of lines that is no file is a KfileLineTable: records of a fixed bound, in one cell sized once at its count.
#ifndef KFILE_LINES_H
#define KFILE_LINES_H

#include "../qry/writer/qry_member.h"

#include "../../file_paging/file_paging.h"
#include "../../parsers/who.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the bytes of the room of a walk, its terminator among them. A read refuses a longer line
#define KFILE_LINE_BYTES 16384u

// the max lines of the window of a walk
#define KFILE_LINES_WINDOW 1024ULL

    // A k-file open as pages. Also whether it is open, how many lines it has, and how many edits it took. A file starts
    // as zeros, and a file with no lines need not be open
    typedef struct
    {
        FilePaged paged;
        int opened;
        unsigned int lines;
        unsigned long long edits;
    } KfileLines;

    // A walk over the lines of a k-file. It holds the window of the lines from `from` to before `to`, as they were
    // after `edits` edits, and the room of the line that a read gives. A walk starts as zeros
    typedef struct
    {
        FilePageLines window;
        unsigned long long from;
        unsigned long long to;
        unsigned long long edits;
        int filled;
        char line[KFILE_LINE_BYTES];
    } KfileLinesWalk;

    // A list of lines that is no file. One cell holds a pointer to each record, then the records, `room` of them, each
    // `bytes` long. `lines` of them hold a line. A table starts as zeros
    typedef struct
    {
        const char **line;
        unsigned int lines;
        unsigned int room;
        size_t bytes;
        void *cell;
    } KfileLineTable;

    // The file at `path`, open in `file` as the run stores it (qry_member_file_stream). That is its latest whole write,
    // or the file where the run stores none. The call lets go of the old contents of `file`. A file that does not end
    // in a newline gets one after its last line, where the run gives a shadow.
    //
    // The result is 1, with no lines where neither the run nor the disk holds the file. It is 0 where the pages did not
    // open or read
    int kfile_lines_read(KfileLines *file, const char *path);

    // `file`, written into a new stream of the .qry, then a record that names the stream as the file at `path`
    // (qry_member_stream_handed), written by `who`. The result is 1, or 0 where no writer of a run runs, the path is
    // outside the tree, or the write failed
    int kfile_lines_write_by(KfileLines *file, const char *path, Who who);

    // everything `file` contains let go, its shadow removed, and the file zeros again
    void kfile_lines_free(KfileLines *file);

    // The line at `at` of `file`, copied into the room of `walk`. The walk fills its window again where `at` is outside
    // it, or where the file took an edit after the fill. The result is the room, which holds the line until the next
    // read of the walk. It is NULL past the last line, where the line is longer than the room, or where the pages do
    // not read
    const char *kfile_lines_line(KfileLines *file, KfileLinesWalk *walk, unsigned int at);

    // the window of `walk` given back, and the walk empty again
    void kfile_lines_walk_end(KfileLinesWalk *walk);

    // `text`, a line without its end, added after every line `file` contains: 1, or 0 where the put did not go in
    int kfile_lines_line_add(KfileLines *file, const char *text);

    // The lines of `file` from `from` to before `to`, replaced by `lines`, `count` of them, each without its end. The
    // result is 1, or 0 where the put did not go in, and the file stays as it was. The call refuses a line that holds a
    // newline or is longer than KFILE_LINE_BYTES
    int kfile_lines_replaced(KfileLines *file, unsigned int from, unsigned int to, const char *const *lines,
                             unsigned int count);

    // the line at `at` replaced by `text`: 1, or 0 where the put did not go in, the line as it was
    int kfile_lines_line_replaced(KfileLines *file, unsigned int at, const char *text);

    // the line at `at` let go, every line past it one sooner: 1, or 0 where the put did not go in
    int kfile_lines_line_drop(KfileLines *file, unsigned int at);

    // 1 where `line` is a who line, with its who in `who` and 1 in `has_who`, or 0 in `has_who` where it is `who -`
    int kfile_lines_who_line(const char *line, Who *who, int *has_who);

    // the who in force at the line `at`: 1 with it in `who`, or 0 where no who line is before it or the nearest
    // one is `who -`
    int kfile_lines_who_at(KfileLines *file, unsigned int at, Who *who);

    // `count` lines from `lines`, put at `at` by `who`. They come after a who line of `who` where the who in force
    // there is another. Where lines follow, the call writes again the who that was in force there after them. The
    // result is the count of lines put, with the who lines. It is 0 where the put did not go in, and the file stays as
    // it was
    unsigned int kfile_lines_put_by(KfileLines *file, unsigned int at, const char *const *lines, unsigned int count,
                                    Who who);

    // every who line that is over no line let go: one a who line or the file's end follows. A who line that names the
    // who in force goes too. 1, or 0 where a read or a put did not go in
    int kfile_lines_who_tidied(KfileLines *file);

    // Each line of `file`, replaced by `lines`, `count` of them, written by `who`:
    //   - the first `first` of them are before any who line.
    //   - each line after them that was in the file, the same text, keeps the who that was in force over it there. The
    //     call takes each line once, in the order of the file.
    //   - each other line goes under `who`.
    //
    // The call writes a who line wherever the who in force changes. A file written again as it was is the same lines.
    // The result is 1, or 0 where a read or the put did not go in, and the file stays as it was
    int kfile_lines_written_by(KfileLines *file, unsigned int first, const char *const *lines, unsigned int count,
                               Who who);

    // the lines of the `size` bytes of `text`, each ended by a newline, cut in place into `*lines`, `*count` of them.
    // The call takes that array on the temporary tier, and the caller frees it before its function returns. The lines
    // are in `text`. The result is 1, or 0 where there was no memory for it
    int kfile_lines_cut(char *text, unsigned long long size, const char ***lines, unsigned int *count);

    // The lines of the first block of `lang` (klang.h) from the line `from` on. Its opener `__<lang>__(` and its closer
    // `)__<lang>__` are each a line of their own. The call counts the depth of the block as klang_block_find counts it,
    // a line at a time.
    // The result is 1, with the line after the opener in `*first` and the line of the closer in `*past`. It is 0 where
    // none opens, the one that opens never closes, or a line does not read
    int kfile_lines_block_lines(KfileLines *file, const char *lang, unsigned int from, unsigned int *first,
                                unsigned int *past);

    // `table` given one cell of `room` records of `bytes` each, their terminators among them, its old cell let go. The
    // cell is on the temporary tier, and the caller frees it before its function returns. 1, or 0 where the pool gives
    // no cell
    int kfile_line_table_taken(KfileLineTable *table, unsigned int room, size_t bytes);

    // Every line of `file` copied into `table`. The call takes the cell of the table on the temporary tier. Its size
    // comes from the count of the lines and the length of the longest. The caller frees it before its function returns.
    // 1, or 0 where a line does not read or the pool gives no cell, and then the table is empty
    int kfile_lines_table(KfileLines *file, KfileLineTable *table);

    // `text` copied into the next record of `table`: 1, or 0 where the table is full or the text is longer than a
    // record
    int kfile_line_table_add(KfileLineTable *table, const char *text);

    // the cell of `table` given back, and the table zeros again
    void kfile_line_table_free(KfileLineTable *table);

// each, the who the code that calls it
#define kfile_lines_write(file_, path_) kfile_lines_write_by((file_), (path_), WHO_HERE)
#define kfile_lines_put(file_, at_, lines_, count_) kfile_lines_put_by((file_), (at_), (lines_), (count_), WHO_HERE)
#define kfile_lines_written(file_, first_, lines_, count_)                                                             \
    kfile_lines_written_by((file_), (first_), (lines_), (count_), WHO_HERE)

#ifdef __cplusplus
}
#endif

#endif
