// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// funnel.h: the vendor's tables read off a capture of its disassembler. They are the records, and the instruction set
// unpacked from its archive. Also the latencies gathered from the copies out of their buffer.
#ifndef TABLES_FUNNEL_H
#define TABLES_FUNNEL_H

#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // Bytes the funnel owns, taken once at their count before the first write. `bytes` is EMBED_NULL and the counts 0
    // before the take and after tables_text_freed
    typedef struct
    {
        unsigned char *bytes;
        embed_word length;
        embed_word room;
    } TablesText;

    // one record of a capture: the copy's destination and source, 0 for the source of a block, and the bytes
    typedef struct
    {
        unsigned long long to;
        unsigned long long from;
        const unsigned char *bytes;
        embed_word size;
    } TablesRecord;

    // `text`, which holds no bytes, taken at `room` bytes: 1, or 0 where it already holds bytes or there was no memory
    int tables_text_taken(TablesText *text, embed_word room);

    // `count` bytes at `bytes` added to the end of `text`: 1, or 0 where they pass its room, the text as it was
    int tables_text_added(TablesText *text, const void *bytes, embed_word count);

    void tables_text_freed(TablesText *text);

    // The record at `*at` of the capture `bytes`, `size` long, read into `record`, with `*at` moved past it. It is a
    // line `<dst src size>`, with the addresses in hex and the count in decimal, then the bytes of the count. The
    // return is 1, or 0 at the end of the capture or where no record is at `*at`
    int tables_record_read(const unsigned char *bytes, embed_word size, embed_word *at, TablesRecord *record);

    // 1 where `bytes`, `size` long, is an archive. Its first word is its own byte count, and its second 0. Then come
    // blocks, each with its unpacked and packed byte counts at its head, with the first block unpacked to
    // TABLES_BLOCK bytes
    int tables_archive(const unsigned char *bytes, embed_word size);

    // The archive `bytes`, `size` long, unpacked into `text`. Each block is an LZ4 block whose matches reach back into
    // every block before it. The return is 1, or 0 where a block does not unpack to the count that its header gives.
    // Then the text holds what unpacked before it
    int tables_unpacked(const unsigned char *bytes, embed_word size, TablesText *text);

    // The capture `bytes`, `size` long, read for the two tables of the vendor. `instructions` is the first archive
    // among its records, unpacked. `latencies` is the copies out of the buffer that holds `OPERATION SETS` at its
    // start, in their order. The return is the count of tables found, 0 to 2. It counts the instruction set where its
    // archive unpacked whole
    unsigned int tables_funnelled(const unsigned char *bytes, embed_word size, TablesText *instructions,
                                  TablesText *latencies);

#ifdef __cplusplus
}
#endif

#define TABLES_BLOCK 0x4000u

#endif
