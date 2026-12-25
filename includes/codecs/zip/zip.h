// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef ZIP_H
#define ZIP_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define ZIP_ERROR (-1LL)

    typedef struct
    {
        const unsigned char *name;
        unsigned long long name_length;
        unsigned long long flags;
        unsigned long long method;
        unsigned long long crc;
        unsigned long long compressed;
        unsigned long long uncompressed;
        unsigned long long local_offset;
    } ZipEntry;

    typedef struct
    {
        unsigned char *directory;
        unsigned long long directory_bytes;
        unsigned long long entries;
        unsigned long long file_bytes;
        unsigned long long *entry_at;
    } ZipArchive;

    int zip_archive_open(const EngineIngestTools *tools, const char *path, ZipArchive *archive, EngineError *error);

    void zip_archive_release(ZipArchive *archive);

    int zip_entry_next(const ZipArchive *archive, unsigned long long *at, ZipEntry *entry, EngineError *error);

    int zip_archive_index(ZipArchive *archive, EngineError *error);

    int zip_folder_find(const ZipArchive *archive, const char *folder, unsigned long long *first,
                        unsigned long long *count);

    int zip_entry_at(const ZipArchive *archive, unsigned long long index, ZipEntry *entry, EngineError *error);

    const ZipArchive *zip_archive_cached(const EngineIngestTools *tools, const char *path, EngineError *error);

    void zip_resident_release(void);

    int zip_member_data(const EngineIngestTools *tools, const char *path, const ZipArchive *archive,
                        const ZipEntry *entry, unsigned long long *data_start, EngineError *error);

    long long zip_member_read(const EngineIngestTools *tools, const char *path, const ZipArchive *archive,
                              const ZipEntry *entry, unsigned char *out, unsigned long long capacity,
                              EngineError *error);

    unsigned long long zip_crc32(const unsigned char *bytes, unsigned long long length);

    // the CRC-32 of `bytes` after bytes whose CRC-32 is `crc_before` (0 for none): a file read in parts
    unsigned long long zip_crc32_continue(unsigned long long crc_before, const unsigned char *bytes,
                                          unsigned long long length);

    // The CRC-32 of two runs of bytes one after the other, from the CRC-32 of each and the bytes of the second. A
    // writer that puts the pieces of a file in an order of its own thus takes the CRC of the whole file
    unsigned long long zip_crc32_combined(unsigned long long crc_before, unsigned long long crc_after,
                                          unsigned long long length_after);

    // the Adler-32 of `bytes`, the sum that ends a zlib stream (RFC 1950)
    unsigned long long zip_adler32(const unsigned char *bytes, unsigned long long length);

    // the Adler-32 of two runs of bytes one after the other, from that of each and the bytes of the second
    unsigned long long zip_adler32_combined(unsigned long long adler_before, unsigned long long adler_after,
                                            unsigned long long length_after);

    // a run of member bytes in memory, from the local header of the first member to the end of the data of the last.
    // `first` is the offset in the archive where it starts
    typedef struct
    {
        unsigned char *bytes;
        unsigned long long first;
        unsigned long long length;
    } ZipSpan;

    // the span of `count` members, given in any order, read in one fetch
    int zip_span_read(const EngineIngestTools *tools, const char *path, const ZipArchive *archive,
                      const ZipEntry *entries, unsigned long long count, ZipSpan *span, EngineError *error);

    // one member of a span unpacked into `out` and checked against its CRC. It reads the span alone. Thus several
    // workers can unpack members of one span at once
    long long zip_span_member(const EngineIngestTools *tools, const ZipSpan *span, const ZipEntry *entry,
                              unsigned char *out, unsigned long long capacity, EngineError *error);

    void zip_span_release(ZipSpan *span);

#ifdef __cplusplus
}
#endif

#endif
