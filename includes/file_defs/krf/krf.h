// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krf.h: the removals of a part, its .krf (krf.oracle.tsv), a k-file that people read and write (kfile_lines.h). It
// has a row for each row that a k-file of the part let go and did not put back: `removed <type> <query> <reason>
// <row>`. That is the type of the k-file that the row left, the run that let it go, why, and the whole text of the row.
//
// A k-file grows, and what leaves one comes here. A row of another text under its question or its register replaces
// it, and a form that the part refuses moves here. Each program that stores a removal puts its rows after a who line of
// the code that put them.
#ifndef KRF_H
#define KRF_H

#include "../kfile_lines/kfile_lines.h"

#include "../../text/parsers/who.h"
#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the max characters of a type, of a run's name, of a reason and of a row
#define KRF_TYPE 16u
#define KRF_QUERY 64u
#define KRF_REASON 32u
#define KRF_ROW 1024u

    // A .krf's lines (kfile_lines.h). A file starts as zeros
    typedef KfileLines KrfFile;

    // one removal: the k-file's type the row left, the run that let it go, why, and the row as the k-file contained it
    typedef struct
    {
        char type[KRF_TYPE];
        char query[KRF_QUERY];
        char reason[KRF_REASON];
        char row[KRF_ROW];
    } KrfRow;

    // the .krf at `path` read into `file` as the run stores it (kfile_lines_read). The return is 1, with no lines where
    // there is no such file, or 0 where the pages did not open or read
    int krf_read(KrfFile *file, const char *path);

    // `file` passed to the writer of the run as the file at `path`, written by `who` (kfile_lines_write_by): 1, or 0
    // where the writer could not write it
    int krf_write_by(KrfFile *file, const char *path, Who who);

    // every line `file` contains let go, and the file zeros again
    void krf_free(KrfFile *file);

    // `text`, a line without its end, added after every line `file` contains: 1, or 0 where the put did not go in
    int krf_line_add(KrfFile *file, const char *text);

    // 1 with the removal `line` is in `row` where it is one, `removed <type> <query> <reason> <row>`; 0 otherwise
    int krf_row_read(const char *line, KrfRow *row);

    // the run's name, query<n>-<datetime> as the writer names its .qry, into `name` of `room` bytes: 1, or 0 with `-`
    // there where no run's writer runs
    int krf_query_named(char *name, embed_word room);

    // the .krf beside the k-file at `path`, the same path with its last extension .krf, into `krf` of `room` bytes
    void krf_path_beside(const char *path, char *krf, embed_word room);

    // `rows`, `count` of them, each let go from a k-file of type `type` for `reason` by this run. The call stores them
    // in the .krf at `path` as the run stores it. It starts the file with `krf <part>` where there is none, with the
    // own name of the path as the part. It puts the rows after its last line under a who line of `who`
    // (kfile_lines_put_by). Then it passes the file to the writer of the run (kfile_lines_write_by). The return is 1,
    // or 0 where the writer could not write it
    int krf_removed_by(const char *path, const char *type, const char *reason, const char *const *rows,
                       unsigned int count, Who who);

// each, the who the code that calls it
#define krf_write(file_, path_) krf_write_by((file_), (path_), WHO_HERE)
#define krf_removed(path_, type_, reason_, rows_, count_)                                                              \
    krf_removed_by((path_), (type_), (reason_), (rows_), (count_), WHO_HERE)

#ifdef __cplusplus
}
#endif

#endif
