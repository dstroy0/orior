// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_member_latest.c: the latest record of a name in the run, and of many names in one walk. Also the blobs of
// a name gathered, and the blobs of many names in two walks. Also a file of the tree taken into the run as one record
#include "../../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "qry_writer_internal.h"

unsigned long long qry_member_gathered(const char *name, unsigned char *gathered, unsigned long long room)
{
    const embed_word named = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned long long at = 0ULL;
    unsigned long long size = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while (qry_member_read(&at, &record))
    {
        if ((record->name_length != named) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record), .other = name, .bytes = named) != 0))
        {
            continue;
        }
        if (record->blob_length > (room - size))
        {
            return QRY_MEMBER_UNREAD;
        }
        // a record fits half a ring, whose bytes an embed_word counts
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = gathered + size, .src = QRY_RECORD_BLOB(record),
                   .bytes = (embed_word)record->blob_length);
        size += record->blob_length;
    }
    return size;
}

int qry_member_latest(const char *name, const QryRecord **record, unsigned long long *place)
{
    // what this thread passed taken into the run first, so that the latest is what this thread last wrote
    qry_member_settled();
    QryShared *const run = qry_member_run();
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    for (unsigned long long at = qry_member_scheduled(run); at != 0ULL; at -= 1ULL)
    {
        const QryRecord *const latest =
            (const QryRecord *)(qry_shared_records(run) + qry_shared_schedule(run)[at - 1ULL]);
        if ((latest->name_length == length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = latest + 1, .other = name, .bytes = length) == 0))
        {
            *record = latest;
            if (place != EMBED_NULL)
            {
                *place = at - 1ULL;
            }
            return 1;
        }
    }
    return 0;
}

// the order of two names of qry_member_latest_named, their bytes with the zeros after each end
static int qry_member_named_order(const void *left, const void *right)
{
    const embed_iword order =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const QryNamed *)left)->name,
                   .other = ((const QryNamed *)right)->name, .bytes = EMBED_SIZEOF(((const QryNamed *)left)->name));
    return (order < 0) ? -1 : ((order > 0) ? 1 : 0);
}

unsigned int qry_member_latest_named(QryNamed *named, QryNamed *scratch, unsigned int count, unsigned long long from,
                                     const QryRecord **records, unsigned long long *places)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        records[named[at].at] = EMBED_NULL;
    }
    // what this thread passed taken into the run first, so that the latest is what this thread last wrote
    qry_member_settled();
    QryShared *const run = qry_member_run();
    if ((run == EMBED_NULL) || (count == 0u) ||
        !EMBED_CALL(memor.sort, MemoriaCfg, .dst = named, .scratch = scratch, .count = count,
                    .bytes = EMBED_SIZEOF(QryNamed), .order = qry_member_named_order))
    {
        return 0u;
    }
    unsigned int found = 0u;
    for (unsigned long long at = qry_member_scheduled(run); (at > from) && (found < count); at -= 1ULL)
    {
        const QryRecord *const record =
            (const QryRecord *)(qry_shared_records(run) + qry_shared_schedule(run)[at - 1ULL]);
        if (record->name_length > QRY_NAMED_MAX_LEN)
        {
            continue;
        }
        QryNamed key;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = key.name, .bytes = EMBED_SIZEOF(key.name), .val = 0);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.name, .src = QRY_RECORD_NAME(record),
                   .bytes = record->name_length);
        // the first name of the sorted names that does not come before the name of the record
        unsigned int low = 0u;
        unsigned int high = count;
        while (low < high)
        {
            const unsigned int middle = low + ((high - low) / 2u);
            if (qry_member_named_order(&named[middle], &key) < 0)
            {
                low = middle + 1u;
            }
            else
            {
                high = middle;
            }
        }
        // each entry of the name gets the record, the latest, where the walk did not find one for it before
        for (; (low < count) && (qry_member_named_order(&named[low], &key) == 0); low += 1u)
        {
            if (records[named[low].at] == EMBED_NULL)
            {
                records[named[low].at] = record;
                if (places != EMBED_NULL)
                {
                    places[named[low].at] = at - 1ULL;
                }
                found += 1u;
            }
        }
    }
    return found;
}

// the order of two names of qry_member_named_counted, their bytes with the zeros after each end
static int qry_member_gathered_order(const void *left, const void *right)
{
    const embed_iword order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const QryGathered *)left)->name,
                                         .other = ((const QryGathered *)right)->name,
                                         .bytes = EMBED_SIZEOF(((const QryGathered *)left)->name));
    return (order < 0) ? -1 : ((order > 0) ? 1 : 0);
}

// The first of the `count` sorted names of `named` that does not come before the name of `record`, and the key of that
// name in `key`. The result is `count` where the name of the record is longer than a name of the table
static unsigned int qry_member_gathered_first(const QryGathered *named, unsigned int count, const QryRecord *record,
                                              QryGathered *key)
{
    if (record->name_length > QRY_GATHERED_MAX_LEN)
    {
        return count;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key->name, .bytes = EMBED_SIZEOF(key->name), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->name, .src = QRY_RECORD_NAME(record), .bytes = record->name_length);
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (qry_member_gathered_order(&named[middle], key) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

unsigned long long qry_member_named_counted(QryGathered *named, QryGathered *scratch, unsigned int count,
                                            unsigned long long *to)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        named[at].size = 0ULL;
        named[at].filled = 0ULL;
    }
    // what this thread passed taken into the run first, so that the walk reads what this thread wrote
    qry_member_settled();
    QryShared *const run = qry_member_run();
    *to = qry_member_scheduled(run);
    if ((run == EMBED_NULL) || (count == 0u) ||
        !EMBED_CALL(memor.sort, MemoriaCfg, .dst = named, .scratch = scratch, .count = count,
                    .bytes = EMBED_SIZEOF(QryGathered), .order = qry_member_gathered_order))
    {
        *to = 0ULL;
        return 0ULL;
    }
    unsigned long long sum = 0ULL;
    for (unsigned long long at = 0ULL; at < *to; at += 1ULL)
    {
        const QryRecord *const record = (const QryRecord *)(qry_shared_records(run) + qry_shared_schedule(run)[at]);
        QryGathered key;
        // each entry of the name counts the bytes of the record
        for (unsigned int low = qry_member_gathered_first(named, count, record, &key);
             (low < count) && (qry_member_gathered_order(&named[low], &key) == 0); low += 1u)
        {
            named[low].size += record->blob_length;
            sum += record->blob_length;
        }
    }
    return sum;
}

void qry_member_named_filled(QryGathered *named, unsigned int count, unsigned long long to, unsigned char *gathered)
{
    QryShared *const run = qry_member_run();
    const unsigned long long scheduled = qry_member_scheduled(run);
    const unsigned long long end = (to < scheduled) ? to : scheduled;
    for (unsigned long long at = 0ULL; at < end; at += 1ULL)
    {
        const QryRecord *const record = (const QryRecord *)(qry_shared_records(run) + qry_shared_schedule(run)[at]);
        QryGathered key;
        for (unsigned int low = qry_member_gathered_first(named, count, record, &key);
             (low < count) && (qry_member_gathered_order(&named[low], &key) == 0); low += 1u)
        {
            // the count pass gave each name the room of its records. The call fills no record past that room
            if (record->blob_length <= (named[low].size - named[low].filled))
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = gathered + named[low].offset + named[low].filled,
                           .src = QRY_RECORD_BLOB(record), .bytes = (embed_word)record->blob_length);
                named[low].filled += record->blob_length;
            }
        }
    }
}

int qry_member_file(const char *path, const QryRecord **record)
{
    // a file that the run takes in fits half a ring, as each record does. The code appends it from its mapped bytes
    char name[QRY_NAME_MAX_LEN + 1u];
    if (!qry_member_file_name(path, name, EMBED_SIZEOF(name)))
    {
        return 0;
    }
    if (qry_member_latest(name, record, EMBED_NULL))
    {
        return 1;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    const int appended = (bytes != EMBED_NULL) && (size <= (QRY_WRITER_RING_BYTES / 2ULL)) &&
                         qry_member_append(name, bytes, size, QRY_ORDINARY);
    if (bytes != EMBED_NULL)
    {
        platform_file_unmapped(bytes, size);
    }
    if (!appended)
    {
        return 0;
    }
    qry_member_settled();
    return qry_member_latest(name, record, EMBED_NULL);
}

int qry_member_blob(const char *name, const unsigned char **blob, unsigned long long *size, unsigned long long *place)
{
    const QryRecord *record = EMBED_NULL;
    if (!qry_member_latest(name, &record, place))
    {
        return 0;
    }
    *blob = QRY_RECORD_BLOB(record);
    *size = record->blob_length;
    return 1;
}
