// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry.h: the .qry container, its records end to end (qry.oracle.tsv). Each is a head, the name, the
// blob, zeros to a whole word, and the CRC-64/XZ of each byte of the record before it
#ifndef QRY_H
#define QRY_H

#include "embed_types.h"

// the longest name a record takes
#define QRY_NAME_MAX_LEN 255u

// a record's priority, the lowest number first: a panic, a critical record, and an ordinary one
#define QRY_PANIC 0u
#define QRY_CRITICAL 1u
#define QRY_ORDINARY 2u

// The first byte of a name that tells what the record is to the file that the rest of the name names. QRY_ADDED marks
// bytes added at the end of the file. QRY_HANDED marks the file whole, its bytes in the stream of the .qry that the
// blob names. A record larger than half a ring goes in that way. QRY_LET_GO marks the end of what the run holds of the
// file. The file is then the disk's file again, and the blob is empty
#define QRY_ADDED '+'
#define QRY_HANDED '@'
#define QRY_LET_GO '-'

// a record head: the time on the one clock when the writer added it, and the bytes of the blob and the name. Then the
// priority
typedef struct
{
    unsigned long long time;
    unsigned long long blob_length;
    unsigned int name_length;
    unsigned int priority;
} QryRecord;

#ifdef __cplusplus
static_assert(EMBED_SIZEOF(QryRecord) == 24u, "QryRecord must be the 24 bytes a record opens with");
#else
_Static_assert(EMBED_SIZEOF(QryRecord) == 24u, "QryRecord must be the 24 bytes a record opens with");
#endif

// a record's name and its blob, where the record is
#define QRY_RECORD_NAME(record_) ((const char *)((record_) + 1))
#define QRY_RECORD_BLOB(record_) ((const unsigned char *)((record_) + 1) + (record_)->name_length)

// the bytes that a record takes with a name of `name_length_` bytes and a blob of `blob_length_`. That is its head,
// the name and the blob to a whole word, and the CRC
#define QRY_RECORD_BYTES(name_length_, blob_length_)                                                                   \
    ((((unsigned long long)EMBED_SIZEOF(QryRecord) + (unsigned long long)(name_length_) +                              \
       (unsigned long long)(blob_length_) + 7ULL) &                                                                    \
      ~7ULL) +                                                                                                         \
     8ULL)

#endif
