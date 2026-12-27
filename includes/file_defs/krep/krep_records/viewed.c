// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// viewed.c: the file as a view. It puts the rows of a table of a run together. It finds the record of the base in the
// run or in a finished .qry. It also gathers the rows of a finished .qry, gives a text's number and compares two whos
#include "../../../platform/platform.h"
#include "../../../text/parsers/who.h"
#include "../../qry/qry_read.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "krep_records_internal.h"
#include "memoria_operor/memoria_operor.h"

// The file that the rows of the key `key` among `bytes`, `size` of them, put together into `view`. The view is open
// and empty of its type, or holds what the rows before put together. The call joins the rows, each whole words: its
// opening, the numbers that its change gives, then its bytes or its words. A row of the base takes the bytes of the
// record of its sequence, which `found` finds, as the view's base. It comes before any text or record of the view.
//
// The return is 1, or 0 where a row does not fit the file that it puts together or the bytes are not whole rows
int krep_rows_viewed(const unsigned char *bytes, unsigned long long size, unsigned long long key, KrepFile *view,
                     KrepBaseFound found, const void *context)
{
    const unsigned long long words = size / EMBED_SIZEOF(unsigned long long);
    unsigned long long at = 0ULL;
    int ok = ((size % EMBED_SIZEOF(unsigned long long)) == 0ULL);
    while (ok && ((at + KREP_ROW_OPENING) <= words))
    {
        unsigned long long opening[KREP_ROW_OPENING];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = opening, .src = bytes + (at * EMBED_SIZEOF(unsigned long long)),
                   .bytes = EMBED_SIZEOF(opening));
        at += KREP_ROW_OPENING;
        const unsigned long long change = opening[3];
        const unsigned int given = ((change == KREP_ROW_HEAD) || (change == KREP_ROW_PUT))    ? 3u
                                   : ((change == KREP_ROW_TEXT) || (change == KREP_ROW_SET))  ? 2u
                                   : ((change == KREP_ROW_DROP) || (change == KREP_ROW_BASE)) ? 1u
                                                                                              : 0u;
        if ((given == 0u) || ((at + given) > words))
        {
            ok = 0;
            continue;
        }
        unsigned long long number[3] = {0ULL, 0ULL, 0ULL};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = number, .src = bytes + (at * EMBED_SIZEOF(unsigned long long)),
                   .bytes = given * EMBED_SIZEOF(unsigned long long));
        at += given;
        // a head's and a text's bytes, filled out to whole words, and a put's and a set's words
        const unsigned long long following = ((change == KREP_ROW_HEAD) || (change == KREP_ROW_TEXT))
                                                 ? ((number[given - 1u] + 7ULL) / 8ULL)
                                             : (change == KREP_ROW_PUT) ? number[2]
                                             : (change == KREP_ROW_SET) ? number[1]
                                                                        : 0ULL;
        if (following > (words - at))
        {
            ok = 0;
            continue;
        }
        const unsigned char *const after = bytes + (at * EMBED_SIZEOF(unsigned long long));
        at += following;
        // the key of a head is 0 and belongs to no file. The call skips a row with the key of another file
        if (opening[0] != key)
        {
            continue;
        }
        // a place, a code and a count read here are each at max what an unsigned int represents, as bounded to it
        const int counted =
            (number[0] <= 0xffffffffULL) && (number[1] <= 0xffffffffULL) && (number[2] <= 0xffffffffULL);
        switch (change)
        {
        case KREP_ROW_BASE: {
            const QryRecord *const base = ((view->texts == 0u) && (view->records == 0u) && (view->base == EMBED_NULL))
                                              ? found(context, number[0])
                                              : EMBED_NULL;
            const char *stopped = EMBED_NULL;
            ok = (base != EMBED_NULL) &&
                 (krep_based(view, QRY_RECORD_BLOB(base), base->blob_length, number[0], &stopped) == 1);
            break;
        }
        case KREP_ROW_TEXT:
            ok = (number[0] == (view->texts + 1ULL)) &&
                 (krep_text_taken(view, (const char *)after, number[1]) == number[0]);
            break;
        case KREP_ROW_PUT:
            ok = counted && (number[0] <= view->records) &&
                 krep_record_put(view, (unsigned int)number[0], (unsigned int)number[1],
                                 (const unsigned long long *)(const void *)after, (unsigned int)number[2]);
            break;
        case KREP_ROW_SET:
            ok = counted && (number[0] < view->records) &&
                 krep_record_set(view, (unsigned int)number[0], (const unsigned long long *)(const void *)after,
                                 (unsigned int)number[1]);
            break;
        case KREP_ROW_DROP:
            ok = (number[0] < view->records);
            if (ok)
            {
                krep_record_drop(view, (unsigned int)number[0]);
            }
            break;
        default:
            break;
        }
    }
    return ok && (at == words);
}

// the record of the run that this process is a member of, of the sequence `time`: the schedule read from its start.
// EMBED_NULL where the run holds none
static const QryRecord *krep_run_found(const void *context, unsigned long long time)
{
    (void)context;
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while (qry_member_read(&at, &record))
    {
        if (record->time == time)
        {
            return record;
        }
    }
    return EMBED_NULL;
}

int krep_viewed(const KrepFile *file, KrepFile *view)
{
    krep_open(view, file->type);
    const embed_word named =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = file->table, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    int ok = (file->key != 0ULL);
    while (ok && qry_member_read(&at, &record))
    {
        if ((record->name_length == named) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record),
                                                          .other = file->table, .bytes = named) == 0))
        {
            ok = krep_rows_viewed(QRY_RECORD_BLOB(record), record->blob_length, file->key, view, krep_run_found,
                                  EMBED_NULL);
        }
    }
    if (!ok)
    {
        krep_open(view, file->type);
    }
    return ok;
}

// the mapped bytes of a finished .qry, which krep_mapped_found reads
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
} KrepMappedRun;

// the record of the finished .qry that `context` maps, of the sequence `time`. EMBED_NULL where it holds none
static const QryRecord *krep_mapped_found(const void *context, unsigned long long time)
{
    const KrepMappedRun *const run = (const KrepMappedRun *)context;
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while (qry_record_read(run->bytes, run->size, &at, &record))
    {
        if (record->time == time)
        {
            return record;
        }
    }
    return EMBED_NULL;
}

// 1 where `record` is a row of `table`
static int krep_row_of(const QryRecord *record, const char *table)
{
    const embed_word named = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = table, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (record->name_length == named) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record), .other = table, .bytes = named) == 0);
}

// The head row `record` of `table` read: 1 where it heads the file `name`, or any file where `name` is EMBED_NULL, its
// type into `type`, which has room for five
static int krep_head_of(const QryRecord *record, const char *table, const char *name, char *type)
{
    const unsigned char *const bytes = QRY_RECORD_BLOB(record);
    const unsigned long long size = record->blob_length;
    unsigned long long opening[KREP_HEAD_WORDS];
    if (!krep_row_of(record, table) || ((size / EMBED_SIZEOF(unsigned long long)) < KREP_HEAD_WORDS))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = opening, .src = bytes, .bytes = EMBED_SIZEOF(opening));
    const unsigned long long length = opening[KREP_HEAD_WORDS - 1u];
    const unsigned long long named_at = KREP_HEAD_WORDS * EMBED_SIZEOF(unsigned long long);
    const int sought =
        (opening[3] == KREP_ROW_HEAD) &&
        ((name == EMBED_NULL) ||
         ((length == EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR)) &&
          (length <= (size - named_at)) &&
          (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes + named_at, .other = name, .bytes = (embed_word)length) ==
           0)));
    if (sought)
    {
        // the type's four bytes are the low first in its word
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = (embed_u8 *)type, .val = opening[KREP_ROW_OPENING],
                         .width = MMGR_ENDIAN_32);
    }
    type[4] = '\0';
    return sought;
}

// `first`, `table` and `last` written into `error`, which has room for `room`
static void krep_viewed_error(char *error, embed_word room, const char *first, const char *table, const char *last)
{
    embed_word at = verba_textus.put(&(VerbaTextusCfg){.out = error, .cap = room, .at = 0u, .text = first});
    at = verba_textus.put(&(VerbaTextusCfg){.out = error, .cap = room, .at = at, .text = table});
    at = verba_textus.put(&(VerbaTextusCfg){.out = error, .cap = room, .at = at, .text = last});
    verba_finis.finish(&(VerbaFinisCfg){.out = error, .cap = room, .at = at});
}

int krep_viewed_at(const char *path, const char *table, const char *name, KrepFile *view, char *error, embed_word room)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    char type[5] = "";
    unsigned long long key = 0ULL;
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while ((bytes != EMBED_NULL) && (key == 0ULL) && qry_record_read(bytes, size, &at, &record))
    {
        key = krep_head_of(record, table, name, type) ? record->time : 0ULL;
    }
    if (key == 0ULL)
    {
        krep_viewed_error(error, room, path, (bytes == EMBED_NULL) ? "" : ": the table ",
                          (bytes == EMBED_NULL) ? ": the run could not be read" : table);
        krep_open(view, "\0\0\0\0");
        platform_file_unmapped(bytes, size);
        return 0;
    }
    // the view holds the map of the .qry, where the bytes of its base lie, and lets it go as it frees
    krep_open(view, type);
    view->mapped = bytes;
    view->mapped_size = size;
    const KrepMappedRun run = {bytes, size};
    int ok = 1;
    at = 0ULL;
    while (ok && qry_record_read(bytes, size, &at, &record))
    {
        ok = !krep_row_of(record, table) ||
             krep_rows_viewed(QRY_RECORD_BLOB(record), record->blob_length, key, view, krep_mapped_found, &run);
    }
    if (!ok)
    {
        krep_viewed_error(error, room, path, ": a row of ", table);
        krep_open(view, type);
    }
    return ok;
}

unsigned long long krep_text_number(KrepFile *file, const char *bytes, unsigned long long length)
{
    const unsigned int found = krep_text_found(file, bytes, length);
    return (found != 0u) ? found : krep_text_taken(file, bytes, length);
}

int krep_who_same(Who one, Who other)
{
    return (one.source == other.source) && (one.line == other.line) && (one.program == other.program);
}
