// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_records.h: a k-file of records (krep_records.oracle.tsv), each record of numbers. The file holds the k-file head
// (krep_head.h), its four-byte type, then its records. Each record is a code, a count and that many numbers.
//
// Each number takes as few bytes as it needs, seven bits a byte, the low bits first. Each byte but the last has its
// top bit on. In memory each number is a 64-bit word, and the code compares it as one.
//
// A format's own records take the codes that its oracle gives from KREP_RECORD_FORMAT up. Below them are the codes of
// the stream:
//
//   - KREP_RECORD_TEXT  a text, which a record names by its number. The texts have numbers from 1 in the order of the
//                       file, and the file stores each once. A text holds its count of bytes, then the bytes.
//   - KREP_RECORD_WHO   the who of the records after it, up to the next who (who.h, Who), its two words. A who of no
//                       words states that the records after it have no who.
//
// Each text of the file comes before its first record. The code reads a file where the run stores it
// (qry_member_file_blob_at), or where the disk holds it, mapped. It copies no record. One walk over the bytes counts
// the records and the texts, then notes the place of each in one cell sized to the count. A record's words stay in
// the bytes until a caller reads them. The code passes the file back whole to the writer of the run, which writes it
// in the place of the file (qry_member_filed).
//
// A record has an id. The records of the bytes take the ids 0 on, in their order. Each record that the code puts
// later takes the next id. Its words go into a written text, and the texts that the file takes later go there too.
//
// The order of the file is a list of pieces, each a run of ids. A put cuts a piece and puts a piece of its id between.
// Or it grows the piece that ends just before it. A drop cuts the record out of its piece.
//
// A set writes the new words and moves the place of the record to them. The record keeps its id. This is the shape of
// the pages of the command line, which edit a file of any size with no copy of it.
//
// Records compare as numbers, and the code finds them as numbers. No search reads a text. A text holds only what no
// number gives, and a person reads it through the decoder of the format.
//
// A file that a run writes is a view of a table of the run (krep_tabled_by). Its head is a row of the table, with a
// blob of the name of the table.
//
// The run can hold the bytes that the code read as one record. Where it does, and the
// file is as the code read it, a row of the base comes next. It names the sequence of that record, and no row of a
// text or a record follows. Else each text and each record of the file is a row. Each later change to it gets a row of
// its own.
//
// A row is 64-bit words:
//   - the key of the file: the sequence of the row of its head, and 0 in the row of the head itself.
//   - the who of the record, its two words, of no who in the row of a text.
//   - the change, one of KREP_ROW_HEAD to KREP_ROW_DROP.
//   - the own numbers of the change. The bytes of a text or a name come after them, filled out to a whole word with
//     zeros.
//
// The changes:
//   - KREP_ROW_HEAD  the type of the file as a number, its four bytes low first, and the version. Then the length and
//                    bytes of the name of the file in the run (qry_member_file_name).
//   - KREP_ROW_TEXT  the number of the text, its length and its bytes.
//   - KREP_ROW_PUT   the place of the new record, its code, its count and its words. Each record from that place on
//                    moves one later.
//   - KREP_ROW_SET   the place of a record that gets other words, their count and the words.
//   - KREP_ROW_DROP  the place of a record that goes. Each record past it moves one sooner.
//   - KREP_ROW_BASE  the sequence of the record of the run that holds the file's bytes, as the code read them. The
//                    file starts as those bytes, and the rows after it change them.
//
// The code writes the file that its rows put together, in the order that the run stores them.
#ifndef KREP_RECORDS_H
#define KREP_RECORDS_H

#include "../qry/writer/qry_member.h"

#include "../../compute/transpiler/transpiler_table_text/transpiler_table_text_calls.h"
#include "../../platform/platform.h"
#include "../../text/parsers/who.h"
#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define KREP_RECORD_TEXT 0x1u
#define KREP_RECORD_WHO 0x2u
#define KREP_RECORD_FORMAT 0x10u

// the changes a row of a file's table is, its fourth word
#define KREP_ROW_HEAD 0x0u
#define KREP_ROW_TEXT 0x1u
#define KREP_ROW_PUT 0x2u
#define KREP_ROW_SET 0x3u
#define KREP_ROW_DROP 0x4u
#define KREP_ROW_BASE 0x5u

// the length that krep_text_copied gives for a number that the file gives no text, and the id of no record
#define KREP_TEXT_NONE (~0ULL)
#define KREP_RECORD_NONE 0xffffffffu

    // One record as a read gives it: its id, its code and the count of its words. `word` holds its first words, as many
    // as the room of the caller holds, in that room [BORROWS]
    typedef struct
    {
        unsigned int id;
        unsigned int code;
        unsigned int count;
        const unsigned long long *word;
    } KrepRecord;

    // Where a record lies: the offset of its first word in the bytes read, its code and its count. Where `at` has
    // KREP_PLACE_WRITTEN, the rest of `at` is the offset of its words in the written text, each a 64-bit word
    typedef struct
    {
        unsigned long long at;
        unsigned int code;
        unsigned int count;
    } KrepPlace;

#define KREP_PLACE_WRITTEN (1ULL << 63u)

    // where a text lies: the offset of its bytes, in the bytes read or in the written text, their count and their hash
    typedef struct
    {
        unsigned long long at;
        unsigned long long length;
        unsigned long long hash;
    } KrepTextSpan;

    // the place of a text of the bytes read in the order of their hashes: the hash and the number
    typedef struct
    {
        unsigned long long hash;
        unsigned int number;
    } KrepTextPlace;

    // a piece of the order of the file: the records of the ids from `from` to before `to`
    typedef struct
    {
        unsigned int from;
        unsigned int to;
    } KrepPiece;

    // A walk over the records in their order: the piece it is in, the next id and the ids left in that piece
    typedef struct
    {
        unsigned int piece;
        unsigned int id;
        unsigned int left;
    } KrepWalk;

    // A k-file of records over its bytes. It holds its type, and the bytes that the code read, `base_size` of them. The
    // run holds these bytes as the record of the sequence `base_time`, 0 where no record of the run holds them whole.
    // Where the code mapped the bytes, `mapped` is the map that the file lets go as it frees. The file holds:
    //   - the place of each record of the bytes, by its id, in one cell sized to the count.
    //   - the span of each text of the bytes, by its number less one, in one cell sized to the count. Their places in
    //     the order of their hashes are in one more cell of that count, sorted once.
    //   - `word_most`, the count of words of the longest record that the file has had. A caller that reads each
    //     record whole gives a room of that count.
    //   - the written text, with the words of each record that the file puts or sets and the bytes of each text that it
    //     takes. Then the places of the written records by id and the spans of the written texts by number. Each is a
    //     text of the movable tier (identity_internal.h, identity_movable_begun), begun at the first write.
    //   - the pieces, `pieces` of them, in a movable cell, and the count of records and of texts.
    //   - `edited` where the file is no longer as the code read it.
    //
    // Where it is a view of a table of a run, it holds the run and the name of the table. It also holds the key of the
    // file. These are 0 where it is no view. A file starts as zeros.
    typedef struct
    {
        char type[4];
        const unsigned char *base;
        unsigned long long base_size;
        unsigned long long base_time;
        const unsigned char *mapped;
        unsigned long long mapped_size;
        KrepPlace *base_place;
        unsigned int base_records;
        KrepTextSpan *base_text;
        KrepTextPlace *text_order;
        unsigned int base_texts;
        unsigned int word_most;
        PlatformText written;
        PlatformText written_place;
        PlatformText written_text;
        unsigned int written_records;
        unsigned int written_texts;
        int written_begun;
        const void *piece;
        unsigned int pieces;
        unsigned int records;
        unsigned int texts;
        int edited;
        QryShared *run;
        const char *table;
        unsigned long long key;
    } KrepFile;

    // `file` emptied and given the type `type`, four bytes, whatever it contained let go
    void krep_open(KrepFile *file, const char *type);

    // The k-file at `path`, read into `file` as the run stores it (qry_member_file_blob_at). That is its latest blob,
    // or the file where the run stores none. With no run, the call maps the disk's file. The call lets go of the old
    // contents of `file`. It notes the place of each record and text, and copies none.
    //
    // The result is 1, with an empty file of `type` where there is neither. It is 2 where the file is there and does
    // not open with the k-file head. The bytes then stay for the format, which reads them as it reads its text form.
    //
    // It is 0, with the reason in `error`, which has room for `room`, in three cases. They are a type that is not
    // `type`, a version that is not KREP_VERSION, and a record that runs past its end
    int krep_read(KrepFile *file, const char *path, const char *type, char *error, embed_word room);

    // `file` passed to the writer of the run as the file at `path` (qry_member_filed), written by `who`. Where it is a
    // view of a table of the run, the call passes the file that its rows put together (krep_viewed).
    //
    // The blob of its bytes then gets a link to the key of the file in the table of links of the run
    // (TABLE_LINK_WRITTEN_FROM). The result is 1, or 0 where the call cannot write it
    int krep_write_by(const KrepFile *file, const char *path, Who who);

// krep_write_by, the who the code that calls it
#define krep_write(file_, path_) krep_write_by((file_), (path_), WHO_HERE)

    // `file`, made a view of the table `table` of the run `buffer`, as the file at `path`, by `who`. The call passes
    // its head as a critical row of the table, and its sequence is the key of the file. Where the run holds the bytes
    // that the code read, and the file is as it read them, a row of the base follows. Else a row of each text and
    // each record of the file follows, in their order.
    //
    // From then on, each text that the file takes gets a row. Each record that it puts, gives other words, or lets go
    // gets a row too.
    //
    // The result is 1, or 0 where the caller gives no run or the path is outside the top of the tree. It is also 0
    // where the call cannot pass a row, and the file is then no view.
    //
    // Where a later row does not pass, the file is no longer a view, and the run writes it as it stores it. `table`
    // must live as long as the file
    int krep_tabled_by(KrepFile *file, QryShared *buffer, const char *table, const char *path, Who who);

// krep_tabled_by, the who the code that calls it
#define krep_tabled(file_, buffer_, table_, path_) krep_tabled_by((file_), (buffer_), (table_), (path_), WHO_HERE)

    // the file that the rows of the key of `file` put together, in the order that the run stores them, into `view`.
    // `view` starts as an empty file of its type, or as the bytes of the record that the row of the base names. The
    // result is 1, or 0 where `file` is no view, or where the call cannot read its rows. It is also 0 where a row does
    // not fit the file that it puts together
    int krep_viewed(const KrepFile *file, KrepFile *view);

    // the file named `name` in the run, its path from the top of the tree (qry_member_file_name). The call puts it
    // together from the rows of the table `table` of the finished .qry at `path`, in the order of their sequences.
    //
    // It goes into `view`, which starts as an empty file of its type, or as the bytes that the row of the base names.
    // The view then holds the map of the .qry until it frees. Where `name` is EMBED_NULL, it is the first file of the
    // table.
    //
    // The result is 1, or 0 with the reason in `error`, which has room for `room`. It is 0 where the call cannot read
    // the .qry, or the table holds no head of the file. It is also 0 where a row does not fit the file that it puts
    // together
    int krep_viewed_at(const char *path, const char *table, const char *name, KrepFile *view, char *error,
                       embed_word room);

    // everything `file` contains let go, and the file zeros again
    void krep_free(KrepFile *file);

    // a record of `code` with `count` words from `words` put at `at` in `file`'s records, every record from `at` on
    // one later. It takes the next id. 1, or 0 where there was no memory for it
    int krep_record_put(KrepFile *file, unsigned int at, unsigned int code, const unsigned long long *words,
                        unsigned int count);

    // a record of `code` with `count` words from `words` added after every record: 1, or 0 where there was no memory
    int krep_record_add(KrepFile *file, unsigned int code, const unsigned long long *words, unsigned int count);

    // the record at `at` let go, every record past it one sooner
    void krep_record_drop(KrepFile *file, unsigned int at);

    // The record at `at` given `count` words from `words` in place of its own. Its id stays the same. 1, or 0 where
    // `at` is past the last or there was no memory for them
    int krep_record_set(KrepFile *file, unsigned int at, const unsigned long long *words, unsigned int count);

    // The record at `at` of the order of `file`, into `record`. Its first words, as many as `room` holds, go into
    // `words`. A room of 0 reads the code and the count alone, and `words` can then be EMBED_NULL. The result is 1, or
    // 0 past the last record or where the call cannot read the words
    int krep_record_read(const KrepFile *file, unsigned int at, KrepRecord *record, unsigned long long *words,
                         unsigned int room);

    // the record of the id `id`, as krep_record_read gives it. The result is 0 for an id that the file never gave
    int krep_record_of(const KrepFile *file, unsigned int id, KrepRecord *record, unsigned long long *words,
                       unsigned int room);

    // the id of the record at `at` of the order of `file`, KREP_RECORD_NONE past the last
    unsigned int krep_record_id(const KrepFile *file, unsigned int at);

    // the place of the record of the id `id` in the order of `file`, KREP_RECORD_NONE where no piece holds it
    unsigned int krep_record_at(const KrepFile *file, unsigned int id);

    // a walk over the records of `file` begun at the record `at`. The walk holds while the file does not change
    void krep_walk_begun(const KrepFile *file, unsigned int at, KrepWalk *walk);

    // The next record of the walk, as krep_record_read gives it, and the walk one on. 1, or 0 past the last record or
    // where the call cannot read the words
    int krep_walk_read(const KrepFile *file, KrepWalk *walk, KrepRecord *record, unsigned long long *words,
                       unsigned int room);

    // the number of the text of `length` bytes at `bytes`, stored once: the one `file` gives it, or the next where it
    // gives it none. 0 where there was no memory for it
    unsigned long long krep_text_number(KrepFile *file, const char *bytes, unsigned long long length);

    // The bytes of the text of the number `number` from `offset`, as many as fit, copied into `into`, which has room
    // for `room`. The result is the length of the whole text, or KREP_TEXT_NONE where `file` gives no such text
    unsigned long long krep_text_copied(const KrepFile *file, unsigned long long number, unsigned long long offset,
                                        char *into, unsigned long long room);

    // the who in force at the record `at`. The result is 1 with it in `who`, or 0 where no who record comes before it.
    // It is also 0 where the nearest one is of no words
    int krep_who_at(const KrepFile *file, unsigned int at, Who *who);

    // 1 where the two whos are one code's, the same source, line and program, whatever their times
    int krep_who_same(Who one, Who other);

#ifdef __cplusplus
}
#endif

#endif
