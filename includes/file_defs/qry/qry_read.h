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

#ifdef __cplusplus
}
#endif

#endif
