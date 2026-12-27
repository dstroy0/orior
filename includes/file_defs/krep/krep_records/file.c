// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file.c: the file. The code opens it, walks and notes its bytes, reads it and files it in the run. It writes the file
// by a who, frees it, and puts it in a table by a who
#include "../../../compute/transpiler/transpiler_table_text/transpiler_table_text_calls.h"
#include "../../../platform/platform.h"
#include "../../../text/parsers/who.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "krep_records_internal.h"
#include "memoria_operor/memoria_operor.h"

void krep_open(KrepFile *file, const char *type)
{
    krep_free(file);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file->type, .src = type, .bytes = 4u);
}

// The records and the texts of the `size` bytes at `bytes`, from the end of the head on. The call counts them, and
// where `noted` it also puts the place of each into the cells of `file`, which hold the counts. The result is
// EMBED_NULL, or the reason that the walk stopped
static const char *krep_walked(KrepFile *file, const unsigned char *bytes, unsigned long long size, int noted)
{
    unsigned long long at = KREP_HEAD_BYTES;
    unsigned int records = 0u;
    unsigned int texts = 0u;
    unsigned int most = 0u;
    while (at < size)
    {
        unsigned long long code = 0ULL;
        unsigned long long count = 0ULL;
        // a record's count is at max its numbers, each at least one of the file's bytes, and a text's count its bytes
        if (!krep_number_read(bytes, size, &at, &code) || !krep_number_read(bytes, size, &at, &count) ||
            (code > 0xffffffffULL) || (count > (size - at)) || (count > 0xffffffffULL))
        {
            return (code == KREP_RECORD_TEXT) ? "contains a text that runs past its end"
                                              : "contains a record that runs past its end";
        }
        if (code == KREP_RECORD_TEXT)
        {
            if (texts == 0xffffffffu)
            {
                return "has a text there was no memory for";
            }
            if (noted)
            {
                // a text is at max the bytes read, which an embed_word counts
                file->base_text[texts] = // NOSONAR
                    (KrepTextSpan){at, count, krep_hash((const char *)(bytes + at), count)};
                file->text_order[texts] = (KrepTextPlace){file->base_text[texts].hash, texts + 1u};
            }
            texts += 1u;
            at += count;
            continue;
        }
        if (records == KREP_RECORD_NONE)
        {
            return "has a record there was no memory for";
        }
        // a code and a count read past those above are at max what an unsigned int represents
        if (noted)
        {
            file->base_place[records] = (KrepPlace){at, (unsigned int)code, (unsigned int)count}; // NOSONAR
        }
        most = ((unsigned int)count > most) ? (unsigned int)count : most;
        records += 1u;
        // each number of the record ends at its byte with the top bit clear
        unsigned long long word = 0ULL;
        for (unsigned long long place = 0ULL; place < count; place += 1ULL)
        {
            if (!krep_number_read(bytes, size, &at, &word))
            {
                return "contains a record that runs past its end";
            }
        }
    }
    file->base_records = records;
    file->base_texts = texts;
    file->word_most = most;
    return EMBED_NULL;
}

// the order of two places of texts, by the hash of the bytes: below 0, 0 or above 0
static int krep_place_order(const void *left, const void *right)
{
    const KrepTextPlace *const one = (const KrepTextPlace *)left;
    const KrepTextPlace *const other = (const KrepTextPlace *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

// The `size` bytes at `bytes`, the record of the run of the sequence `time`, taken as the base of `file`, which is
// open and empty. One walk counts the records and the texts. Then one cell for each takes its count, and a second walk
// notes the places into them, as monolith_emit.cpp counts, then takes, then fills. One sort puts the texts in the
// order of their hashes. The merge sort keeps two of one hash in the order of their numbers. The bytes stay where
// the caller holds them, as long as the file.
//
// The cells are on the persistent tier, because the file holds them past the call that reads it, until krep_free. The
// result is 1, or 2 where the bytes do not open with the k-file head. It is 0 with the reason in `*stopped` where the
// type is not the file's, the version is another, or a record runs past the end
int krep_based(KrepFile *file, const unsigned char *bytes, unsigned long long size, unsigned long long time,
               const char **stopped)
{
    *stopped = EMBED_NULL;
    if ((size < KREP_HEAD_BYTES) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = KREP_MAGIC, .bytes = 8u) != 0))
    {
        return 2;
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes + 8u, .other = file->type, .bytes = 4u) != 0)
    {
        *stopped = "is not of the type read";
        return 0;
    }
    if (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + 12u, .width = MMGR_ENDIAN_32) != KREP_VERSION)
    {
        *stopped = "is of another version";
        return 0;
    }
    *stopped = krep_walked(file, bytes, size, 0);
    if (*stopped != EMBED_NULL)
    {
        return 0;
    }
    const unsigned int records = file->base_records;
    const unsigned int texts = file->base_texts;
    file->base_place = (records == 0u)
                           ? EMBED_NULL
                           : (KrepPlace *)platform_cell_taken((unsigned long long)records * EMBED_SIZEOF(KrepPlace),
                                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    file->base_text =
        (texts == 0u) ? EMBED_NULL
                      : (KrepTextSpan *)platform_cell_taken((unsigned long long)texts * EMBED_SIZEOF(KrepTextSpan),
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    file->text_order =
        (texts == 0u) ? EMBED_NULL
                      : (KrepTextPlace *)platform_cell_taken((unsigned long long)texts * EMBED_SIZEOF(KrepTextPlace),
                                                             platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    KrepTextPlace *const scratch =
        (texts == 0u) ? EMBED_NULL
                      : (KrepTextPlace *)platform_cell_taken((unsigned long long)texts * EMBED_SIZEOF(KrepTextPlace),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const KrepPiece whole = {0u, records};
    file->piece =
        (records == 0u) ? EMBED_NULL : platform_movable_taken(EMBED_SIZEOF(whole), platform_place_g_program_owner);
    if (((records != 0u) && ((file->base_place == EMBED_NULL) || (file->piece == EMBED_NULL))) ||
        ((texts != 0u) &&
         ((file->base_text == EMBED_NULL) || (file->text_order == EMBED_NULL) || (scratch == EMBED_NULL))))
    {
        platform_cell_released(scratch, platform_place_g_program_owner);
        *stopped = "has a record there was no memory for";
        return 0;
    }
    (void)krep_walked(file, bytes, size, 1);
    if (texts != 0u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = file->text_order, .bytes = EMBED_SIZEOF(KrepTextPlace),
                         .scratch = scratch, .count = texts, .order = krep_place_order);
    }
    platform_cell_released(scratch, platform_place_g_program_owner);
    if (records != 0u)
    {
        (void)platform_movable_written(file->piece, 0ULL, &whole, EMBED_SIZEOF(whole));
    }
    file->pieces = (records == 0u) ? 0u : 1u;
    file->records = records;
    file->texts = texts;
    file->base = bytes;
    file->base_size = size;
    file->base_time = time;
    return 1;
}

int krep_read(KrepFile *file, const char *path, const char *type, char *error, embed_word room)
{
    krep_open(file, type);
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    unsigned long long time = 0ULL;
    // with no run, the call maps the file where the disk holds it, and the file lets the map go as it frees
    if (qry_member_run() == EMBED_NULL)
    {
        bytes = platform_file_mapped(path, &size);
        file->mapped = bytes;
        file->mapped_size = size;
    }
    else if (!qry_member_file_blob_at(path, &bytes, &size, &time))
    {
        bytes = EMBED_NULL;
    }
    if (bytes == EMBED_NULL)
    {
        return 1;
    }
    const char *stopped = EMBED_NULL;
    const int based = krep_based(file, bytes, size, time, &stopped);
    if (based == 0)
    {
        VerbaLinea buffer_line = mmgr_line_over(error, room);
        mmgr_line_put(&buffer_line, path);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_put(&buffer_line, stopped);
        (void)mmgr_line_finish(&buffer_line);
        krep_open(file, type);
    }
    return based;
}

// The bytes of `file` as the k-file writes them: the head, each text, then each record in the order of its pieces.
// The call measures them first, then writes them into `out` where it is not EMBED_NULL, which has room for `room`. A
// text of the bytes read goes from where it lies, and a written text from the written text. The words of each record
// pass through `words`, which holds `word_most` of them. The result is the count of bytes, or 0 where a read fails
static unsigned long long krep_bytes_put(const KrepFile *file, unsigned long long *words, char *out,
                                         unsigned long long room)
{
    unsigned char head[KREP_HEAD_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head, .src = KREP_MAGIC, .bytes = 8u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head + 8u, .src = file->type, .bytes = 4u);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = head + 12u, .val = KREP_VERSION, .width = MMGR_ENDIAN_32);
    // the bytes of the file, at max what one cell of the pool holds, which an embed_word counts
    const embed_word cap = (embed_word)room;
    unsigned long long at = EMBED_SIZEOF(head);
    if (out != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = head, .bytes = EMBED_SIZEOF(head));
    }
    for (unsigned int number = 1u; number <= file->texts; number += 1u)
    {
        KrepTextSpan span;
        int written = 0;
        if (!krep_text_span(file, number, &span, &written))
        {
            return 0ULL;
        }
        const unsigned long long numbers_at = at;
        at += krep_number_bytes(KREP_RECORD_TEXT) + krep_number_bytes(span.length);
        if (out != EMBED_NULL)
        {
            embed_word put = krep_number_added(out, cap, (embed_word)numbers_at, KREP_RECORD_TEXT);
            put = krep_number_added(out, cap, put, span.length);
            int copied = 1;
            if (written && (span.length != 0ULL))
            {
                copied = platform_text_read(&file->written, span.at, out + at, span.length);
            }
            else if (span.length != 0ULL)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + at, .src = file->base + span.at,
                           .bytes = (embed_word)span.length);
            }
            if ((put != (embed_word)at) || !copied)
            {
                return 0ULL;
            }
        }
        at += span.length;
    }
    KrepWalk walk;
    KrepRecord record;
    krep_walk_begun(file, 0u, &walk);
    for (unsigned int each = 0u; each < file->records; each += 1u)
    {
        if (!krep_walk_read(file, &walk, &record, words, file->word_most))
        {
            return 0ULL;
        }
        unsigned long long numbered = krep_number_bytes(record.code) + krep_number_bytes(record.count);
        for (unsigned int place = 0u; place < record.count; place += 1u)
        {
            numbered += krep_number_bytes(words[place]);
        }
        if (out != EMBED_NULL)
        {
            embed_word put = krep_number_added(out, cap, (embed_word)at, record.code);
            put = krep_number_added(out, cap, put, record.count);
            for (unsigned int place = 0u; place < record.count; place += 1u)
            {
                put = krep_number_added(out, cap, put, words[place]);
            }
            if (put != (embed_word)(at + numbered))
            {
                return 0ULL;
            }
        }
        at += numbered;
    }
    return at;
}

// `file` put together in one cell of the temporary tier at its exact count of bytes. The call passes it whole to the
// writer of the run as the file at `path`, written by `who`. The writer writes it in the place of the file. The
// return is the sequence of the blob of its bytes. It is 0 where the writer could not write it or the pool could not
// meet a cell
static unsigned long long krep_filed(const KrepFile *file, const char *path, Who who)
{
    unsigned long long *const words = (unsigned long long *)platform_cell_taken(
        ((unsigned long long)file->word_most + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    const unsigned long long size = (words == EMBED_NULL) ? 0ULL : krep_bytes_put(file, words, EMBED_NULL, 0ULL);
    char *const bytes = (size == 0ULL) ? EMBED_NULL
                                       : (char *)platform_cell_taken(size + 1u, platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    const int put = (bytes != EMBED_NULL) && (krep_bytes_put(file, words, bytes, size + 1u) == size);
    const unsigned long long time = put ? qry_member_filed(path, bytes, size) : 0ULL;
    platform_cell_released(bytes, platform_place_g_program_owner);
    platform_cell_released(words, platform_place_g_program_owner);
    char name[QRY_NAME_MAX_LEN + 1u];
    if ((time != 0ULL) && qry_member_file_name(path, name, EMBED_SIZEOF(name)))
    {
        // the file's row of the table files (files.oracle.tsv): the who that wrote it, its record and its name
        unsigned long long row[4] = {
            0ULL, 0ULL, time,
            table_text(name, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR))};
        who_words(who, row);
        qry_member_append(TABLE_FILES, row, EMBED_SIZEOF(row), QRY_CRITICAL);
    }
    return time;
}

int krep_write_by(const KrepFile *file, const char *path, Who who)
{
    if (file->key == 0ULL)
    {
        return krep_filed(file, path, who) != 0ULL;
    }
    // the call writes the file that its rows put together, the view of its table, and not the stored one. The blob of
    // its bytes links to the head row of the rows that the file came from
    KrepFile view;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &view, .bytes = EMBED_SIZEOF(view), .val = 0);
    const unsigned long long written = krep_viewed(file, &view) ? krep_filed(&view, path, who) : 0ULL;
    krep_free(&view);
    if (written != 0ULL)
    {
        unsigned long long link[2u + 3] = {0ULL, 0ULL, written, file->key, TABLE_LINK_WRITTEN_FROM};
        who_words(who, link);
        qry_member_append(TABLE_LINKS, link, EMBED_SIZEOF(link), QRY_ORDINARY);
    }
    return written != 0ULL;
}

void krep_free(KrepFile *file)
{
    if (file->mapped != EMBED_NULL)
    {
        platform_file_unmapped(file->mapped, file->mapped_size);
    }
    platform_cell_released(file->base_place, platform_place_g_program_owner);
    platform_cell_released(file->base_text, platform_place_g_program_owner);
    platform_cell_released(file->text_order, platform_place_g_program_owner);
    platform_movable_released(file->piece, platform_place_g_program_owner);
    if (file->written_begun)
    {
        platform_text_ended(&file->written);
        platform_text_ended(&file->written_place);
        platform_text_ended(&file->written_text);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
}

int krep_tabled_by(KrepFile *file, QryShared *buffer, const char *table, const char *path, Who who)
{
    file->key = 0ULL;
    char name[QRY_NAME_MAX_LEN + 1u];
    if ((buffer == EMBED_NULL) || !qry_member_file_name(path, name, EMBED_SIZEOF(name)))
    {
        return 0;
    }
    file->run = buffer;
    file->table = table;
    unsigned long long words[2];
    who_words(who, words);
    const unsigned long long length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const unsigned long long head[3] = {
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = (const embed_u8 *)file->type, .width = MMGR_ENDIAN_32),
        KREP_VERSION, length};
    file->key = krep_row_passed(file, 0ULL, words, KREP_ROW_HEAD, head, 3u, name, length, QRY_CRITICAL);
    // a file as the code read it, of bytes that a record of the run holds whole, takes the row of the base alone
    if ((file->key != 0ULL) && !file->edited && (file->base_time != 0ULL))
    {
        static const unsigned long long s_none[2] = {0ULL, 0ULL};
        const unsigned long long base[1] = {file->base_time};
        krep_row_passed(file, file->key, s_none, KREP_ROW_BASE, base, 1u, EMBED_NULL, 0ULL, QRY_ORDINARY);
        return file->key != 0ULL;
    }
    for (unsigned int number = 1u; (file->key != 0ULL) && (number <= file->texts); number += 1u)
    {
        (void)krep_text_row(file, number);
    }
    // each record's who the who in force over it, carried down the records from each who record. The words of each
    // record pass through one cell of the temporary tier, which holds the longest
    unsigned long long *const record_words = (unsigned long long *)platform_cell_taken(
        ((unsigned long long)file->word_most + 1u) * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    file->key = (record_words == EMBED_NULL) ? 0ULL : file->key;
    words[0] = 0ULL;
    words[1] = 0ULL;
    KrepWalk walk;
    KrepRecord record;
    krep_walk_begun(file, 0u, &walk);
    for (unsigned int at = 0u; (file->key != 0ULL) && (at < file->records); at += 1u)
    {
        if (!krep_walk_read(file, &walk, &record, record_words, file->word_most))
        {
            file->key = 0ULL;
            break;
        }
        if (record.code == KREP_RECORD_WHO)
        {
            words[0] = (record.count == 2u) ? record_words[0] : 0ULL;
            words[1] = (record.count == 2u) ? record_words[1] : 0ULL;
        }
        krep_record_row(file, at, record.code, record_words, record.count, words);
    }
    platform_cell_released(record_words, platform_place_g_program_owner);
    return file->key != 0ULL;
}
