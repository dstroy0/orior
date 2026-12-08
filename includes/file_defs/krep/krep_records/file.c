// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// file.c: the file, opened, read, filed in the run, written by a who and freed. A record put, added, dropped and set.
// Also the file tabled by a who
#include "../../../../src/cu/transpiler/lstar/protocol/table_text.h"
#include "../../../parsers/who.h"
#include "../../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "krep_records_internal.h"
#include "memoria_operor/memoria_operor.h"

void krep_open(KrepFile *file, const char *type)
{
    krep_free(file);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file->type, .src = type, .bytes = 4u);
}

int krep_read(KrepFile *file, const char *path, const char *type, char *error, size_t room)
{
    krep_open(file, type);
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_file_blob(path, &bytes, &size))
    {
        return 1;
    }
    if ((size < KREP_HEAD_BYTES) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = KREP_MAGIC, .bytes = 8u) != 0))
    {
        return 2;
    }
    const char *stopped = NULL;
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes + 8u, .other = type, .bytes = 4u) != 0)
    {
        stopped = "is not of the type read";
    }
    else if (krep_half_of(bytes + 12u) != KREP_VERSION)
    {
        stopped = "is of another version";
    }
    unsigned long long at = KREP_HEAD_BYTES;
    static unsigned long long s_words[1u << 16u];
    while ((stopped == NULL) && (at < size))
    {
        unsigned long long code = 0ULL;
        unsigned long long count = 0ULL;
        if (!krep_number_read(bytes, size, &at, &code) || !krep_number_read(bytes, size, &at, &count) ||
            (code > 0xffffffffULL))
        {
            stopped = "contains a record that runs past its end";
            continue;
        }
        if (code == KREP_RECORD_TEXT)
        {
            // the count of a text is its bytes, each one of the file's
            if (count > (size - at))
            {
                stopped = "contains a text that runs past its end";
                continue;
            }
            if (krep_text_taken(file, (const char *)(bytes + at), count) == 0ULL)
            {
                stopped = "has a text there was no memory for";
            }
            at += count;
            continue;
        }
        // a record's count is at max its numbers, each at least one of the file's bytes
        if (count > (size - at))
        {
            stopped = "contains a record that runs past its end";
            continue;
        }
        unsigned long long *const owned =
            (count > (sizeof(s_words) / sizeof(s_words[0])))
                ? (unsigned long long *)platform_cell_taken((size_t)count * sizeof(unsigned long long),
                                                            platform_place_g_program_owner, 0)
                : NULL;
        unsigned long long *const words = (owned != NULL) ? owned : s_words;
        if ((count > (sizeof(s_words) / sizeof(s_words[0]))) && (owned == NULL))
        {
            stopped = "has a record there was no memory for";
            continue;
        }
        for (unsigned long long word = 0ULL; (stopped == NULL) && (word < count); word += 1ULL)
        {
            stopped =
                krep_number_read(bytes, size, &at, &words[word]) ? NULL : "contains a record that runs past its end";
        }
        // a code and a count read past those above are at max what an unsigned int represents
        if ((stopped == NULL) && !krep_record_add(file, (unsigned int)code, words, (unsigned int)count))
        {
            stopped = "has a record there was no memory for";
        }
        platform_cell_released(owned, platform_place_g_program_owner);
    }
    if (stopped != NULL)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(error, room);
            mmgr_line_put(&buffer_line, path);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_put(&buffer_line, stopped);
            (void)mmgr_line_finish(&buffer_line);
        }
        krep_open(file, type);
        return 0;
    }
    return 1;
}

// `file` put together in memory and passed whole to the writer of the run as the file at `path`, written by `who`.
// The writer writes it in the place of the file. The return is the sequence of the blob of its bytes, or 0 where the
// writer could not write it
static unsigned long long krep_filed(const KrepFile *file, const char *path, Who who)
{
    static char s_text_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    const size_t room = sizeof(s_text_bytes);
    unsigned char head[KREP_HEAD_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head, .src = KREP_MAGIC, .bytes = 8u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head + 8u, .src = file->type, .bytes = 4u);
    krep_half_put(head + 12u, KREP_VERSION);
    size_t text = verba_textus.put_n(&(VerbaTextusCfg){
        .out = s_text_bytes, .cap = room, .at = 0u, .text = (const char *)head, .text_len = sizeof(head)});
    for (unsigned int number = 0u; number < file->texts; number += 1u)
    {
        text = krep_number_added(s_text_bytes, room, text, KREP_RECORD_TEXT);
        text = krep_number_added(s_text_bytes, room, text, file->text_length[number]);
        text = verba_textus.put_n(&(VerbaTextusCfg){.out = s_text_bytes,
                                                    .cap = room,
                                                    .at = text,
                                                    .text = file->text[number],
                                                    .text_len = file->text_length[number]});
    }
    for (unsigned int at = 0u; at < file->records; at += 1u)
    {
        const KrepRecord *const entry = &file->record[at];
        text = krep_number_added(s_text_bytes, room, text, entry->code);
        text = krep_number_added(s_text_bytes, room, text, entry->count);
        for (unsigned int place = 0u; place < entry->count; place += 1u)
        {
            text = krep_number_added(s_text_bytes, room, text, entry->word[place]);
        }
    }
    const unsigned long long time =
        verba_finis.ok(&(VerbaFinisCfg){.cap = room, .at = text}) ? qry_member_filed(path, s_text_bytes, text) : 0ULL;
    char name[QRY_NAME_MAX_LEN + 1u];
    if ((time != 0ULL) && qry_member_file_name(path, name, sizeof(name)))
    {
        // the file's row of the table files (files.oracle.tsv): the who that wrote it, its record and its name
        unsigned long long row[4] = {
            0ULL, 0ULL, time,
            table_text(name, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR))};
        who_words(who, row);
        qry_member_append(TABLE_FILES, row, sizeof(row), QRY_CRITICAL);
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &view, .bytes = sizeof(view), .val = 0);
    const unsigned long long written = krep_viewed(file, &view) ? krep_filed(&view, path, who) : 0ULL;
    krep_free(&view);
    if (written != 0ULL)
    {
        unsigned long long link[2u + 3] = {0ULL, 0ULL, written, file->key, TABLE_LINK_WRITTEN_FROM};
        who_words(who, link);
        qry_member_append(TABLE_LINKS, link, sizeof(link), QRY_ORDINARY);
    }
    return written != 0ULL;
}

void krep_free(KrepFile *file)
{
    for (unsigned int at = 0u; at < file->records; at += 1u)
    {
        platform_cell_released(file->record[at].word, platform_place_g_program_owner);
    }
    for (unsigned int number = 0u; number < file->texts; number += 1u)
    {
        platform_cell_released(file->text[number], platform_place_g_program_owner);
    }
    platform_cell_released(file->record, platform_place_g_program_owner);
    platform_cell_released(file->text, platform_place_g_program_owner);
    platform_cell_released(file->text_length, platform_place_g_program_owner);
    platform_cell_released(file->text_order, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = sizeof(*file), .val = 0);
}

int krep_record_put(KrepFile *file, unsigned int at, unsigned int code, const unsigned long long *words,
                    unsigned int count)
{
    if (at > file->records)
    {
        return 0;
    }
    if (file->records == file->room)
    {
        const unsigned int grown = (file->room == 0u) ? 1024u : (2u * file->room);
        KrepRecord *const larger =
            (KrepRecord *)platform_cell_grown(file->record, (size_t)file->room * sizeof(KrepRecord),
                                              (size_t)grown * sizeof(KrepRecord), platform_place_g_program_owner, 0);
        if (larger == NULL)
        {
            return 0;
        }
        file->record = larger;
        file->room = grown;
    }
    unsigned long long *const copy = (unsigned long long *)platform_cell_taken(
        ((size_t)count + 1u) * sizeof(unsigned long long), platform_place_g_program_owner, 0);
    if (copy == NULL)
    {
        return 0;
    }
    if (count != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = words,
                   .bytes = (size_t)count * sizeof(unsigned long long));
    }
    (((const unsigned char *)(&file->record[at + 1u]) <= (const unsigned char *)(&file->record[at]))
         ? EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &file->record[at + 1u], .src = &file->record[at],
                      .bytes = (size_t)(file->records - at) * sizeof(KrepRecord))
         : EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &file->record[at + 1u], .src = &file->record[at],
                      .bytes = (size_t)(file->records - at) * sizeof(KrepRecord)));
    file->record[at].code = code;
    file->record[at].count = count;
    file->record[at].word = copy;
    file->records += 1u;
    if (file->key != 0ULL)
    {
        unsigned long long who[2];
        krep_who_words_at(file, at, who);
        krep_record_row(file, at, who);
    }
    return 1;
}

int krep_record_add(KrepFile *file, unsigned int code, const unsigned long long *words, unsigned int count)
{
    return krep_record_put(file, file->records, code, words, count);
}

void krep_record_drop(KrepFile *file, unsigned int at)
{
    if (at >= file->records)
    {
        return;
    }
    if (file->key != 0ULL)
    {
        unsigned long long who[2];
        krep_who_words_at(file, at, who);
        const unsigned long long numbers[1] = {at};
        krep_row_passed(file, file->key, who, KREP_ROW_DROP, numbers, 1u, NULL, 0ULL, QRY_ORDINARY);
    }
    platform_cell_released(file->record[at].word, platform_place_g_program_owner);
    (((const unsigned char *)(&file->record[at]) <= (const unsigned char *)(&file->record[at + 1u]))
         ? EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &file->record[at], .src = &file->record[at + 1u],
                      .bytes = (size_t)(file->records - at - 1u) * sizeof(KrepRecord))
         : EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &file->record[at], .src = &file->record[at + 1u],
                      .bytes = (size_t)(file->records - at - 1u) * sizeof(KrepRecord)));
    file->records -= 1u;
}

int krep_record_set(KrepFile *file, unsigned int at, const unsigned long long *words, unsigned int count)
{
    if (at >= file->records)
    {
        return 0;
    }
    unsigned long long *const copy = (unsigned long long *)platform_cell_taken(
        ((size_t)count + 1u) * sizeof(unsigned long long), platform_place_g_program_owner, 0);
    if (copy == NULL)
    {
        return 0;
    }
    if (count != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = words,
                   .bytes = (size_t)count * sizeof(unsigned long long));
    }
    platform_cell_released(file->record[at].word, platform_place_g_program_owner);
    file->record[at].word = copy;
    file->record[at].count = count;
    if (file->key != 0ULL)
    {
        unsigned long long who[2];
        krep_who_words_at(file, at, who);
        const unsigned long long numbers[2] = {at, count};
        krep_row_passed(file, file->key, who, KREP_ROW_SET, numbers, 2u, copy,
                        (unsigned long long)count * sizeof(unsigned long long), QRY_ORDINARY);
    }
    return 1;
}

int krep_tabled_by(KrepFile *file, QryShared *buffer, const char *table, const char *path, Who who)
{
    file->key = 0ULL;
    char name[QRY_NAME_MAX_LEN + 1u];
    if ((buffer == NULL) || !qry_member_file_name(path, name, sizeof(name)))
    {
        return 0;
    }
    file->run = buffer;
    file->table = table;
    unsigned long long words[2];
    who_words(who, words);
    const unsigned long long length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const unsigned long long head[3] = {krep_half_of((const unsigned char *)file->type), KREP_VERSION, length};
    file->key = krep_row_passed(file, 0ULL, words, KREP_ROW_HEAD, head, 3u, name, length, QRY_CRITICAL);
    for (unsigned int number = 1u; (file->key != 0ULL) && (number <= file->texts); number += 1u)
    {
        krep_text_row(file, number);
    }
    // each record's who the who in force over it, carried down the records from each who record
    words[0] = 0ULL;
    words[1] = 0ULL;
    for (unsigned int at = 0u; (file->key != 0ULL) && (at < file->records); at += 1u)
    {
        const KrepRecord *const entry = &file->record[at];
        if (entry->code == KREP_RECORD_WHO)
        {
            words[0] = (entry->count == 2u) ? entry->word[0] : 0ULL;
            words[1] = (entry->count == 2u) ? entry->word[1] : 0ULL;
        }
        krep_record_row(file, at, words);
    }
    return file->key != 0ULL;
}
