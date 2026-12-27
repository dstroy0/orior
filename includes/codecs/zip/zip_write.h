// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zip_write.h: the parts of a ZIP archive, each put into a room of the caller, who writes them to the file. The caller
// holds one member at a time, and a ZipMember of each.
//
// The order of a write:
// - For each member: zip_write_made packs its bytes, then its head and the packed bytes go to the file.
// - Then the record of each member, in the same order.
// - The end follows the last record.
//
// A member and the archive are below 4 GiB, and the members are fewer than 65535. The names are UTF-8 with a `/`
// between two folders (zip_write.c)
#ifndef ZIP_WRITE_H
#define ZIP_WRITE_H
#include "embed_dispatch_layout.h"

typedef struct ZipWriteCfg ZipWriteCfg;

// the most members of an archive, the most bytes of a name, and the most bytes of a member and of the archive
#define ZIP_WRITE_MEMBERS 65534u
#define ZIP_WRITE_NAME 65535u
#define ZIP_WRITE_BYTES 0xfffffffeULL
// the bytes of a head and of a record with no name, and those of the end
#define ZIP_WRITE_HEAD 30u
#define ZIP_WRITE_RECORD 46u
#define ZIP_WRITE_END 22u
// the methods of a member: its bytes with no code, and one deflate stream
#define ZIP_WRITE_STORED 0u
#define ZIP_WRITE_DEFLATED 8u

// A member: the place of its head in the archive, its packed bytes and its bytes. Then come the CRC-32 of its bytes and
// its method. Last are its date and its time in the words of the format
typedef struct
{
    unsigned long long at;
    unsigned long long packed;
    unsigned long long bytes;
    unsigned int crc;
    unsigned int method;
    unsigned int date;
    unsigned int clock;
} ZipMember;

// The date `year`, `month` and `day` and the time `hour` and `minute` put into `member`. The format has the years 1980
// to 2107, and another year gives the first day of 1980
void zip_write_dated(const ZipWriteCfg *args);
// The `length` bytes at `bytes` packed into `out` of `room` bytes, deflate_raw_bound of them (deflate.h). The sizes,
// the CRC and the method go into `member`. The answer is the packed bytes, `member->packed` of them. That is `bytes`
// where the deflate makes them no fewer. It is EMBED_NULL where the member is too large
const unsigned char *zip_write_made(const ZipWriteCfg *args);
// The head of `member_read` with the `length` bytes of its name `name`, put into `out`. The packed bytes follow it. The
// answer is the bytes of the head. It is 0 for a value outside its range or a `room` that is too small
unsigned int zip_write_head(const ZipWriteCfg *args);
// the same for the record of `member_read` after the last member
unsigned int zip_write_record(const ZipWriteCfg *args);
// The end of an archive of `count` members, put into `out`. Its records start at `at` and have `length` bytes. The
// answer is as for the head
unsigned int zip_write_end(const ZipWriteCfg *args);

struct ZipWriteCfg
{
    ZipMember *member;
    const ZipMember *member_read;
    unsigned int year;
    unsigned int month;
    unsigned int day;
    unsigned int hour;
    unsigned int minute;
    const char *name;
    const unsigned char *bytes;
    unsigned long long length;
    unsigned char *out;
    unsigned long long room;
    unsigned int count;
    unsigned long long at;
};

typedef struct
{
    void (*dated)(const ZipWriteCfg *args);
    const unsigned char *(*made)(const ZipWriteCfg *args);
    unsigned int (*head)(const ZipWriteCfg *args);
    unsigned int (*record)(const ZipWriteCfg *args);
    unsigned int (*end)(const ZipWriteCfg *args);
} ZipWriteNs;
EMBED_TABLE_LAYOUT(ZipWriteNs, dated, made, head, record, end);
EMBED_TABLE_STORAGE ZipWriteNs zip_write EMBED_UNUSED = {
    .dated = zip_write_dated,
    .made = zip_write_made,
    .head = zip_write_head,
    .record = zip_write_record,
    .end = zip_write_end,
};

#endif
