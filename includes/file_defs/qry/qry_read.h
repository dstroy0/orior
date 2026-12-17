// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_read.h: a .qry's records read where they lie (qry.h, qry.oracle.tsv)
#ifndef QRY_READ_H
#define QRY_READ_H

#include "qry.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // The record at `*at` of the `size` bytes at `bytes`, checked whole and against its CRC. The record where it lies
    // goes in `*record`, with its name after its head and its blob after its name, and `*at` moves past it. The return
    // is 1, or 0 where no record is at `*at` or its bytes do not match their CRC. `bytes` begins on a whole word, as
    // each record does in the container. The reader takes the record's head where it lies
    int qry_record_read(const unsigned char *bytes, unsigned long long size, unsigned long long *at,
                        const QryRecord **record);

    // the CRC-64/XZ of the `size` bytes at `bytes`, as a record's last word stores it of every byte before it
    unsigned long long qry_record_crc(const unsigned char *bytes, unsigned long long size);

    // 1 where the `length` bytes at `name` are the path of a file under the top of the tree. That is a path with a `/`
    // that starts with no `/` and no mark of a record (QRY_ADDED, QRY_HANDED, QRY_LET_GO), with no `:` and no `..`. The
    // writer puts each file of such a name in its place as the run ends
    int qry_name_file(const char *name, unsigned int length);

    // The file that `record` writes as the run ends, its name at `*file` and the bytes of that name in `*length`. A
    // record of the file's name writes it whole. A record that marks the name with QRY_HANDED writes it whole from a
    // stream, and one that marks it with QRY_ADDED adds to it. A record that marks it with QRY_LET_GO writes no file.
    // The result is 1, or 0 where the record writes no file
    int qry_record_file(const QryRecord *record, const char **file, unsigned int *length);

#ifdef __cplusplus
}
#endif

#endif
