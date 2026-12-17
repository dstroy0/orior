// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_member.c: a module's run found and its ring taken. A record written once into the ring with its time and CRC.
// The run's records read where the writer puts them, and the panic line
#include "../../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "embed_turnstile.h"
#include "memoria_operor/memoria_operor.h"
#include "qry_writer_internal.h"

#include "../../ksg/ksg_writing.h"
#include "../qry_read.h"

// The bytes at which a path parts. On Windows a path parts at `\` as it does at `/`. On POSIX, `\` is a byte of a name
#if defined(_WIN32)
#define QRY_MEMBER_SEPARATORS "/\\"
#else
#define QRY_MEMBER_SEPARATORS "/"
#endif

// the run this process is a member of, the path of its .qry, and how many runs it joined
static QryShared *s_run = NULL;
static int s_found = 0;
static char s_path[QRY_WRITER_TOP_MAX_LEN];
static unsigned long long s_joins = 0ULL;

// the ring that a thread of this process took, a module of the run each, one producer each ring. Then the join of the
// run of that take
static _Thread_local QryRing *s_ring = NULL;
static _Thread_local unsigned long long s_ring_join = 0ULL;

// 1 once the exit of this process gives its ring back (qry_member_exited)
static embed_atomic_u32 s_exit_set;

// At the exit of this process, the ring that its last thread took goes back once the writer takes all that it holds.
// It goes back at once where the writer ended. The memory of the run then goes.
// A ring outlives none of its members, because the run has a fixed count of rings for them
static void qry_member_exited(void)
{
    if ((s_run != NULL) && (s_ring != NULL) && (s_ring_join == s_joins))
    {
        while ((EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &s_ring->head) <
                EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &s_ring->tail)) &&
               (EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_run->stop) != 2u))
        {
            // the ring waits for the writer to take what it holds, or to end
        }
        EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &s_ring->owner, 0ULL);
        s_ring = NULL;
    }
    qry_member_parted();
}

QryShared *qry_member_run(void)
{
    if (!s_found)
    {
        static char s_named[QRY_WRITER_TOP_MAX_LEN];
        qry_member_joined(qry_member_named(s_named, sizeof(s_named)) ? s_named : NULL);
    }
    return s_run;
}

QryShared *qry_member_joined(const char *path)
{
    qry_member_parted();
    s_found = 1;
    const size_t length =
        (path != NULL) ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR) : 0u;
    if ((length == 0u) || (length >= sizeof(s_path)))
    {
        return NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_path, .src = path, .bytes = length + 1u);
    s_run = qry_member_shared(s_path);
    s_joins += (s_run != NULL) ? 1ULL : 0ULL;
    return s_run;
}

void qry_member_parted(void)
{
    if ((s_run != NULL) && (s_ring != NULL) && (s_ring_join == s_joins))
    {
        qry_member_settled();
        EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &s_ring->owner, 0ULL);
    }
    if (s_run != NULL)
    {
        qry_member_unshared(s_run);
    }
    s_run = NULL;
    s_ring = NULL;
    s_path[0] = '\0';
}

unsigned long long qry_member_gathered(const char *name, unsigned char *gathered, unsigned long long room)
{
    const size_t named = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned long long at = 0ULL;
    unsigned long long size = 0ULL;
    const QryRecord *record = NULL;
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
        // a record fits half a ring, whose bytes a size_t counts
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = gathered + size, .src = QRY_RECORD_BLOB(record),
                   .bytes = (size_t)record->blob_length);
        size += record->blob_length;
    }
    return size;
}

int qry_member_writer_runs(const char *path)
{
    QryShared *const run = qry_member_shared(path);
    const int runs = qry_member_viewed_writing(run);
    if (run != NULL)
    {
        qry_member_unshared(run);
    }
    return runs;
}

const char *qry_member_path(void)
{
    return (qry_member_run() != NULL) ? s_path : NULL;
}

const char *qry_member_top(void)
{
    const QryShared *const run = qry_member_run();
    return (run != NULL) ? run->top : NULL;
}

int qry_member_top_path(const char *name, char *path, size_t room)
{
    const char *const top = qry_member_top();
    VerbaLinea line = mmgr_line_over(path, room);
    if (top != NULL)
    {
        mmgr_line_put(&line, top);
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_put(&line, name);
    return (mmgr_line_finish(&line) != 0u) && (mmgr_line_ok(&line) != 0);
}

QryRing *qry_member_ring(void)
{
    QryShared *const run = qry_member_run();
    if (run == NULL)
    {
        return NULL;
    }
    if (s_ring_join == s_joins)
    {
        return s_ring;
    }
    // the first append of this thread in this run takes it a ring
    s_ring_join = s_joins;
    s_ring = NULL;
    const unsigned long long self = qry_member_process();
    for (unsigned long long place = 0ULL; place < run->members; place += 1ULL)
    {
        unsigned long long none = 0ULL;
        QryRing *const ring = qry_shared_ring(run, place);
        if (EMBED_CALL(embed_atomic_u64_swap_if, EmbedAtomicU64SwapIfCfg, &ring->owner, (embed_u64 *)(&none), self))
        {
            s_ring = ring;
            break;
        }
    }
    // the exit set once a process, by the first of its threads to take a ring
    const int set =
        (s_ring != NULL) ? EMBED_CALL(embed_atomic_u32_exchange, EmbedAtomicU32ExchangeCfg, &s_exit_set, 1) : 1;
    if (set == 0)
    {
        platform_at_close(qry_member_exited);
    }
    return s_ring;
}

unsigned long long qry_member_append(const char *name, const void *blob, unsigned long long blob_length,
                                     unsigned int priority)
{
    QryRing *const ring = qry_member_ring();
    const size_t name_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const unsigned long long bytes = QRY_RECORD_BYTES(name_length, blob_length);
    if ((ring == NULL) || (name_length == 0u) || (name_length > QRY_NAME_MAX_LEN) || (priority > QRY_ORDINARY) ||
        (bytes > (QRY_WRITER_RING_BYTES / 2ULL)))
    {
        return 0ULL;
    }
    const unsigned long long tail = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->tail);
    const unsigned long long place = tail & (QRY_WRITER_RING_BYTES - 1ULL);
    const unsigned long long left = ((QRY_WRITER_RING_BYTES - place) < bytes) ? (QRY_WRITER_RING_BYTES - place) : 0ULL;
    while ((tail + left + bytes - EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->head)) >
           QRY_WRITER_RING_BYTES)
    {
        // the record waits for the writer to take enough of the ring to fit it
    }
    if (left != 0ULL)
    {
        const unsigned long long wrap = QRY_WRITER_WRAP;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ring->bytes + place, .src = &wrap, .bytes = sizeof(wrap));
    }
    unsigned char *const at = ring->bytes + ((tail + left) & (QRY_WRITER_RING_BYTES - 1ULL));
    // a name is at max QRY_NAME_MAX_LEN bytes, which an unsigned int counts
    const QryRecord record = {qry_member_clock(), blob_length, (unsigned int)name_length, priority};
    const unsigned long long filled = sizeof(record) + name_length + blob_length;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = at, .src = &record, .bytes = sizeof(record));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = at + sizeof(record), .src = name, .bytes = name_length);
    // a record fits half a ring, whose bytes a size_t counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = at + sizeof(record) + name_length, .src = blob,
               .bytes = (size_t)blob_length);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = at + filled, .bytes = (size_t)(bytes - 8ULL - filled), .val = 0);
    const unsigned long long crc = qry_record_crc(at, bytes - 8ULL);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = at + bytes - 8ULL, .src = &crc, .bytes = sizeof(crc));
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &ring->tail, tail + left + bytes);
    if (priority != QRY_ORDINARY)
    {
        qry_member_settled();
    }
    return record.time;
}

unsigned long long qry_member_settled(void)
{
    const QryRing *const ring = qry_member_ring();
    while ((ring != NULL) && (EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->head) <
                              EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->tail)))
    {
        // this thread waits for the writer to take what it passed
    }
    const QryShared *const run = qry_member_run();
    return (run != NULL) ? EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &run->scheduled) : 0ULL;
}

unsigned long long qry_member_rings_settled(void)
{
    unsigned long long tails[QRY_WRITER_MEMBERS_MAX];
    QryShared *const run = qry_member_run();
    if (run == NULL)
    {
        return 0ULL;
    }
    for (unsigned long long place = 0ULL; place < run->members; place += 1ULL)
    {
        tails[place] = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &qry_shared_ring(run, place)->tail);
    }
    for (unsigned long long place = 0ULL; place < run->members; place += 1ULL)
    {
        while (EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &qry_shared_ring(run, place)->head) <
               tails[place])
        {
            // each ring waits for the writer to take it as far as its tail was
        }
    }
    return EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &run->scheduled);
}

// the places of `run`'s schedule its writer filled, no more than the schedule holds: 0 where there is no run
static unsigned long long qry_member_scheduled(const QryShared *run)
{
    if (run == NULL)
    {
        return 0ULL;
    }
    const unsigned long long scheduled = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &run->scheduled);
    return (scheduled < run->places) ? scheduled : run->places;
}

int qry_member_viewed_read(QryShared *run, unsigned long long *at, const QryRecord **record)
{
    if ((run == NULL) || (*at >= qry_member_scheduled(run)))
    {
        return 0;
    }
    *record = (const QryRecord *)(qry_shared_records(run) + qry_shared_schedule(run)[*at]);
    *at += 1ULL;
    return 1;
}

int qry_member_read(unsigned long long *at, const QryRecord **record)
{
    // a walk begins once the run takes in what this thread passed. The walk then reads what this thread wrote
    if (*at == 0ULL)
    {
        qry_member_settled();
    }
    return qry_member_viewed_read(qry_member_run(), at, record);
}

int qry_member_viewed_writing(const QryShared *run)
{
    return (run != NULL) && (EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &run->stop) == 0u);
}

unsigned long long qry_member_viewed_panicked(const QryShared *run)
{
    if (run == NULL)
    {
        return 0ULL;
    }
    const unsigned long long panic = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &run->panicked);
    return (panic != EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &run->closed)) ? panic : 0ULL;
}

int qry_member_latest(const char *name, const QryRecord **record, unsigned long long *place)
{
    // what this thread passed taken into the run first, so that the latest is what this thread last wrote
    qry_member_settled();
    QryShared *const run = qry_member_run();
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    for (unsigned long long at = qry_member_scheduled(run); at != 0ULL; at -= 1ULL)
    {
        const QryRecord *const latest =
            (const QryRecord *)(qry_shared_records(run) + qry_shared_schedule(run)[at - 1ULL]);
        if ((latest->name_length == length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = latest + 1, .other = name, .bytes = length) == 0))
        {
            *record = latest;
            if (place != NULL)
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
                   .other = ((const QryNamed *)right)->name, .bytes = sizeof(((const QryNamed *)left)->name));
    return (order < 0) ? -1 : ((order > 0) ? 1 : 0);
}

unsigned int qry_member_latest_named(QryNamed *named, QryNamed *scratch, unsigned int count, unsigned long long from,
                                     const QryRecord **records, unsigned long long *places)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        records[named[at].at] = NULL;
    }
    // what this thread passed taken into the run first, so that the latest is what this thread last wrote
    qry_member_settled();
    QryShared *const run = qry_member_run();
    if ((run == NULL) || (count == 0u) ||
        !EMBED_CALL(memor.sort, MemoriaCfg, .dst = named, .scratch = scratch, .count = count, .bytes = sizeof(QryNamed),
                    .order = qry_member_named_order))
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
        EMBED_CALL(memor.set, MemoriaCfg, .dst = key.name, .bytes = sizeof(key.name), .val = 0);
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
            if (records[named[low].at] == NULL)
            {
                records[named[low].at] = record;
                if (places != NULL)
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
    const embed_iword order =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const QryGathered *)left)->name,
                   .other = ((const QryGathered *)right)->name, .bytes = sizeof(((const QryGathered *)left)->name));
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key->name, .bytes = sizeof(key->name), .val = 0);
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
    if ((run == NULL) || (count == 0u) ||
        !EMBED_CALL(memor.sort, MemoriaCfg, .dst = named, .scratch = scratch, .count = count,
                    .bytes = sizeof(QryGathered), .order = qry_member_gathered_order))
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
                           .src = QRY_RECORD_BLOB(record), .bytes = (size_t)record->blob_length);
                named[low].filled += record->blob_length;
            }
        }
    }
}

int qry_member_file(const char *path, const QryRecord **record)
{
    // a file that the run takes in fits half a ring, as each record does. The code appends it from its mapped bytes
    char name[QRY_NAME_MAX_LEN + 1u];
    if (!qry_member_file_name(path, name, sizeof(name)))
    {
        return 0;
    }
    if (qry_member_latest(name, record, NULL))
    {
        return 1;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = qry_member_file_mapped(path, &size);
    const int appended = (bytes != NULL) && (size <= (QRY_WRITER_RING_BYTES / 2ULL)) &&
                         qry_member_append(name, bytes, size, QRY_ORDINARY);
    if (bytes != NULL)
    {
        qry_member_file_unmapped(bytes, size);
    }
    if (!appended)
    {
        return 0;
    }
    qry_member_settled();
    return qry_member_latest(name, record, NULL);
}

unsigned long long qry_member_panicked(void)
{
    return qry_member_viewed_panicked(qry_member_run());
}

void qry_member_line_closed(unsigned long long panic)
{
    QryShared *const run = qry_member_run();
    if (run != NULL)
    {
        EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &run->closed, panic);
    }
}

void qry_member_stopped(void)
{
    QryShared *const run = qry_member_run();
    if (run != NULL)
    {
        EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &run->stop, 1u);
    }
}

int qry_member_blob(const char *name, const unsigned char **blob, unsigned long long *size, unsigned long long *place)
{
    const QryRecord *record = NULL;
    if (!qry_member_latest(name, &record, place))
    {
        return 0;
    }
    *blob = QRY_RECORD_BLOB(record);
    *size = record->blob_length;
    return 1;
}

// `path` copied into `normal`, which has room for `room`, with `/` in place of each separator (QRY_MEMBER_SEPARATORS).
// The result is the length of the copy, or `room` where the copy does not fit
static size_t qry_member_path_normal(const char *path, char *normal, size_t room)
{
    size_t at = 0u;
    for (const char *walk = path;;)
    {
        const size_t part = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = walk,
                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = QRY_MEMBER_SEPARATORS);
        if ((at + part) >= room)
        {
            return room;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = normal + at, .src = walk, .bytes = part);
        at += part;
        walk += part;
        if (*walk == '\0')
        {
            normal[at] = '\0';
            return at;
        }
        normal[at] = '/';
        at += 1u;
        walk += 1;
    }
}

int qry_member_file_name(const char *path, char *name, size_t room)
{
    const QryShared *const run = qry_member_run();
    char top[QRY_WRITER_TOP_MAX_LEN];
    char whole[QRY_WRITER_TOP_MAX_LEN + QRY_NAME_MAX_LEN + 2u];
    const size_t top_length = (run != NULL) ? qry_member_path_normal(run->top, top, sizeof(top)) : 0u;
    const size_t length = ((top_length != 0u) && (top_length < sizeof(top)))
                              ? qry_member_path_normal(path, whole, sizeof(whole))
                              : sizeof(whole);
    if ((length >= sizeof(whole)) || (length <= (top_length + 1u)) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = whole, .other = top, .bytes = top_length) != 0) ||
        (whole[top_length] != '/') || ((length - top_length - 1u) >= room))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = whole + top_length + 1u, .bytes = length - top_length);
    return 1;
}

// What a record is to a file: of another name, the file whole, the file whole in a stream, or bytes added to it. Else
// it is the end of what the run holds of the file (QRY_LET_GO)
#define QRY_MEMBER_OTHER 0u
#define QRY_MEMBER_WHOLE 1u
#define QRY_MEMBER_IN_STREAM 2u
#define QRY_MEMBER_ADDITION 3u
#define QRY_MEMBER_LET_GO 4u

// the streams that this process handed to the run, a count that names each
static embed_atomic_u64 s_handed;

// what the record at `record` is to the file whose name is the `length` bytes at `name` (QRY_MEMBER_OTHER and on)
static unsigned int qry_member_file_kind(const QryRecord *record, const char *name, size_t length)
{
    const char *const named = QRY_RECORD_NAME(record);
    if ((record->name_length == length) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = named, .other = name, .bytes = length) == 0))
    {
        return QRY_MEMBER_WHOLE;
    }
    if ((record->name_length != (length + 1u)) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = named + 1, .other = name, .bytes = length) != 0))
    {
        return QRY_MEMBER_OTHER;
    }
    switch (named[0])
    {
    case QRY_HANDED:
        return QRY_MEMBER_IN_STREAM;
    case QRY_ADDED:
        return QRY_MEMBER_ADDITION;
    case QRY_LET_GO:
        return QRY_MEMBER_LET_GO;
    default:
        return QRY_MEMBER_OTHER;
    }
}

// `mark` and then the `length` bytes at `name`, into `marked`. The result is 1, or 0 where the marked name is longer
// than a name of a record
static int qry_member_marked(char mark, const char *name, size_t length, char marked[QRY_NAME_MAX_LEN + 1u])
{
    if ((length + 1u) > QRY_NAME_MAX_LEN)
    {
        return 0;
    }
    marked[0] = mark;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = marked + 1, .src = name, .bytes = length);
    marked[length + 1u] = '\0';
    return 1;
}

// The path of a stream of the .qry of the run, into `path`, which has room for `room`. The `length` bytes at `stream`
// name the stream. The result is 1, or 0 where there is no run or the path does not fit
static int qry_member_stream_path(const char *stream, size_t length, char *path, size_t room)
{
    const char *const qry = qry_member_path();
    const size_t qry_length =
        (qry != NULL) ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = qry, .cap = PLATFORM_TEXT_TO_TERMINATOR) : 0u;
    if ((qry == NULL) || ((qry_length + 1u + length) >= room))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = qry, .bytes = qry_length);
    path[qry_length] = ':';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + qry_length + 1u, .src = stream, .bytes = length);
    path[qry_length + 1u + length] = '\0';
    return 1;
}

int qry_member_stream_named(char *stream, size_t room, char *path, size_t path_room)
{
    if (qry_member_path() == NULL)
    {
        return 0;
    }
    // each stream of this process takes the next number. Thus no two streams have one name
    const unsigned long long number =
        EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, &s_handed, 1ULL);
    VerbaLinea buffer_line = mmgr_line_over(stream, room);
    mmgr_line_put(&buffer_line, "file-");
    mmgr_line_hex(&buffer_line, qry_member_process(), 0u);
    mmgr_line_put(&buffer_line, "-");
    mmgr_line_hex(&buffer_line, number, 0u);
    (void)mmgr_line_finish(&buffer_line);
    return mmgr_line_ok(&buffer_line) &&
           qry_member_stream_path(stream, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stream, .cap = room), path,
                                  path_room);
}

unsigned long long qry_member_stream_handed(const char *name, const char *stream)
{
    char marked[QRY_NAME_MAX_LEN + 1u];
    if ((qry_member_path() == NULL) ||
        !qry_member_marked(QRY_HANDED, name,
                           EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                           marked))
    {
        return 0ULL;
    }
    return qry_member_append(marked, stream,
                             EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stream, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                             QRY_ORDINARY);
}

unsigned long long qry_member_handed(const char *name, const void *bytes, unsigned long long size)
{
    char stream[64];
    char path[QRY_WRITER_TOP_MAX_LEN + QRY_NAME_MAX_LEN + 2u];
    const char *const qry = qry_member_path();
    if (!qry_member_stream_named(stream, sizeof(stream), path, sizeof(path)))
    {
        return 0ULL;
    }
    // a stream's name is a few bytes, which an unsigned int counts
    const size_t stream_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stream, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (!qry_writer_stream_put(qry, stream, (unsigned int)stream_length, (const unsigned char *)bytes, size))
    {
        return 0ULL;
    }
    return qry_member_stream_handed(name, stream);
}

// The latest whole write of a file and the additions after it, joined into a cell of the persistent tier. The `length`
// bytes at `name` name the file. `whole` is that write, or NULL where the run holds none or lets the file go. The
// disk's file then comes first. `whole_at` is the place past that write or let-go.
//
// The blob lives as long as the process runs, and no other owner holds that life. The result is 1, or 0 where the pool
// or a stream does not give the bytes
static int qry_member_file_joined(const char *path, const char *name, size_t length, const QryRecord *whole,
                                  unsigned long long whole_at, unsigned long long end, unsigned long long added,
                                  const unsigned char **blob, unsigned long long *size)
{
    QryShared *const run = qry_member_run();
    const unsigned char *base = NULL;
    unsigned long long base_size = 0ULL;
    int mapped = 0;
    char stream[QRY_WRITER_TOP_MAX_LEN + QRY_NAME_MAX_LEN + 2u];
    if ((whole != NULL) && (qry_member_file_kind(whole, name, length) == QRY_MEMBER_WHOLE))
    {
        base = QRY_RECORD_BLOB(whole);
        base_size = whole->blob_length;
    }
    else if (whole != NULL)
    {
        mapped = qry_member_stream_path((const char *)QRY_RECORD_BLOB(whole), (size_t)whole->blob_length, stream,
                                        sizeof(stream));
        base = mapped ? qry_member_file_mapped(stream, &base_size) : NULL;
        if (base == NULL)
        {
            return 0;
        }
    }
    else
    {
        // the disk's file, which the additions go after. A file that the disk does not hold is empty
        base = qry_member_file_mapped(path, &base_size);
        mapped = (base != NULL);
        base_size = mapped ? base_size : 0ULL;
    }
    unsigned char *const cell = (unsigned char *)platform_cell_taken(
        base_size + added + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (cell != NULL)
    {
        // a blob that this process maps is at max the whole of its memory, which a size_t counts
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cell, .src = base, .bytes = (size_t)base_size);
    }
    if (mapped)
    {
        qry_member_file_unmapped(base, base_size);
    }
    if (cell == NULL)
    {
        return 0;
    }
    unsigned long long put = base_size;
    for (unsigned long long at = whole_at; at < end; at += 1ULL)
    {
        const QryRecord *const record = (const QryRecord *)(qry_shared_records(run) + qry_shared_schedule(run)[at]);
        if (qry_member_file_kind(record, name, length) == QRY_MEMBER_ADDITION)
        {
            // a record fits half a ring, whose bytes a size_t counts
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cell + put, .src = QRY_RECORD_BLOB(record),
                       .bytes = (size_t)record->blob_length);
            put += record->blob_length;
        }
    }
    *blob = cell;
    *size = put;
    return 1;
}

unsigned long long qry_member_added(const char *path, const void *bytes, unsigned long long size, unsigned int priority)
{
    if (qry_member_run() == NULL)
    {
        // with no run, the bytes go at the end of the disk's file
        return platform_file_appended(path, bytes, size) ? qry_member_clock() : 0ULL;
    }
    char name[QRY_NAME_MAX_LEN + 1u];
    char marked[QRY_NAME_MAX_LEN + 1u];
    return (qry_member_file_name(path, name, sizeof(name)) &&
            qry_member_marked(QRY_ADDED, name,
                              EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                              marked))
               ? qry_member_append(marked, bytes, size, priority)
               : 0ULL;
}

// What the run holds of a file: its latest whole write, the place past it and the bytes added after it. Also whether an
// addition follows it, whether a let-go comes in place of that write, and the end of the records that the search read.
// After a let-go, `whole` is NULL and `whole_at` is the place past the let-go
typedef struct
{
    const QryRecord *whole;
    unsigned long long whole_at;
    unsigned long long added;
    int additions;
    int let_go;
    unsigned long long settled_end;
} QryMemberLatest;

// The latest whole write or let-go of the file that the `length` bytes at `name` name, into `latest`. The call reads
// the schedule from its end back, and counts the bytes added after that record
static void qry_member_file_latest(const char *name, size_t length, QryMemberLatest *latest)
{
    QryShared *const run = qry_member_run();
    (void)qry_member_settled();
    EMBED_CALL(memor.set, MemoriaCfg, .dst = latest, .bytes = sizeof(*latest), .val = 0);
    latest->settled_end = qry_member_scheduled(run);
    for (unsigned long long at = latest->settled_end; (latest->whole == NULL) && !latest->let_go && (at != 0ULL);
         at -= 1ULL)
    {
        const QryRecord *const record =
            (const QryRecord *)(qry_shared_records(run) + qry_shared_schedule(run)[at - 1ULL]);
        const unsigned int kind = qry_member_file_kind(record, name, length);
        latest->additions = latest->additions || (kind == QRY_MEMBER_ADDITION);
        latest->added += (kind == QRY_MEMBER_ADDITION) ? record->blob_length : 0ULL;
        latest->whole = ((kind == QRY_MEMBER_WHOLE) || (kind == QRY_MEMBER_IN_STREAM)) ? record : NULL;
        latest->let_go = (kind == QRY_MEMBER_LET_GO);
        latest->whole_at = ((latest->whole != NULL) || latest->let_go) ? at : 0ULL;
    }
}

unsigned long long qry_member_let_go(const char *path)
{
    if (qry_member_run() == NULL)
    {
        // with no run, the file is the disk's already
        return qry_member_clock();
    }
    char name[QRY_NAME_MAX_LEN + 1u];
    char marked[QRY_NAME_MAX_LEN + 1u];
    return (qry_member_file_name(path, name, sizeof(name)) &&
            qry_member_marked(QRY_LET_GO, name,
                              EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                              marked))
               ? qry_member_append(marked, "", 0ULL, QRY_ORDINARY)
               : 0ULL;
}

int qry_member_file_held(const char *path)
{
    char name[QRY_NAME_MAX_LEN + 1u];
    if ((qry_member_run() == NULL) || !qry_member_file_name(path, name, sizeof(name)))
    {
        return 0;
    }
    QryMemberLatest latest;
    qry_member_file_latest(
        name, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR), &latest);
    return (latest.whole != NULL) || latest.additions || latest.let_go;
}

int qry_member_file_stream(const char *path, char *whole, size_t room)
{
    if (qry_member_run() == NULL)
    {
        // with no run, the file is the disk's
        unsigned long long size = 0ULL;
        VerbaLinea buffer_line = mmgr_line_over(whole, room);
        mmgr_line_put(&buffer_line, path);
        (void)mmgr_line_finish(&buffer_line);
        return mmgr_line_ok(&buffer_line) && platform_file_size(path, &size);
    }
    char name[QRY_NAME_MAX_LEN + 1u];
    if (!qry_member_file_name(path, name, sizeof(name)))
    {
        return 0;
    }
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    QryMemberLatest latest;
    qry_member_file_latest(name, length, &latest);
    if ((latest.whole != NULL) && !latest.additions &&
        (qry_member_file_kind(latest.whole, name, length) == QRY_MEMBER_IN_STREAM))
    {
        // a name of a stream is a few bytes, which a size_t counts
        return qry_member_stream_path((const char *)QRY_RECORD_BLOB(latest.whole), (size_t)latest.whole->blob_length,
                                      whole, room);
    }
    // the file as the run stores it, written into a stream that no record names
    const unsigned char *blob = NULL;
    unsigned long long size = 0ULL;
    char stream[64];
    if (!qry_member_file_blob(path, &blob, &size) || !qry_member_stream_named(stream, sizeof(stream), whole, room))
    {
        return 0;
    }
    // a stream's name is a few bytes, which an unsigned int counts
    return qry_writer_stream_put(
        qry_member_path(), stream,
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stream, .cap = PLATFORM_TEXT_TO_TERMINATOR), blob,
        size);
}

int qry_member_file_blob(const char *path, const unsigned char **blob, unsigned long long *size)
{
    unsigned long long time = 0ULL;
    return qry_member_file_blob_at(path, blob, size, &time);
}

int qry_member_file_blob_at(const char *path, const unsigned char **blob, unsigned long long *size,
                            unsigned long long *time)
{
    *time = 0ULL;
    if (qry_member_run() == NULL)
    {
        // With no run, the file is the disk's. The call reads it into a cell of the persistent tier. The blob lives as
        // long as the process runs, and no other owner holds that life. The call maps nothing. Thus the process can
        // write the file again
        unsigned long long bytes = 0ULL;
        unsigned char *const cell = (platform_file_size(path, &bytes) != 0)
                                        ? (unsigned char *)platform_cell_taken(
                                              bytes + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                                        : NULL;
        unsigned long long read = 0ULL;
        if ((cell == NULL) || !platform_file_read(path, cell, bytes, &read))
        {
            platform_cell_released(cell, platform_place_g_program_owner);
            return 0;
        }
        *blob = cell;
        *size = read;
        return 1;
    }
    char name[QRY_NAME_MAX_LEN + 1u];
    if (!qry_member_file_name(path, name, sizeof(name)))
    {
        return 0;
    }
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    QryMemberLatest latest;
    qry_member_file_latest(name, length, &latest);
    if ((latest.whole != NULL) && !latest.additions &&
        (qry_member_file_kind(latest.whole, name, length) == QRY_MEMBER_WHOLE))
    {
        *blob = QRY_RECORD_BLOB(latest.whole);
        *size = latest.whole->blob_length;
        *time = latest.whole->time;
        return 1;
    }
    if ((latest.whole != NULL) || latest.additions)
    {
        return qry_member_file_joined(path, name, length, latest.whole, latest.whole_at, latest.settled_end,
                                      latest.added, blob, size);
    }
    // The run holds nothing of the file. The call takes the disk's file into the run. A file larger than a record of
    // half a ring holds goes in through a stream
    unsigned long long disk_size = 0ULL;
    const unsigned char *const disk = qry_member_file_mapped(path, &disk_size);
    if (disk == NULL)
    {
        return 0;
    }
    const unsigned long long taken = (QRY_RECORD_BYTES(length, disk_size) <= (QRY_WRITER_RING_BYTES / 2ULL))
                                         ? qry_member_append(name, disk, disk_size, QRY_ORDINARY)
                                         : qry_member_handed(name, disk, disk_size);
    qry_member_file_unmapped(disk, disk_size);
    return (taken != 0ULL) && qry_member_file_blob_at(path, blob, size, time);
}

unsigned long long qry_member_filed(const char *path, const void *bytes, unsigned long long size)
{
    char name[QRY_NAME_MAX_LEN + 1u];
    if (!qry_member_file_name(path, name, sizeof(name)))
    {
        return 0ULL;
    }
    // a file larger than one record of half a ring holds goes into a stream of the .qry (qry_member_handed)
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (QRY_RECORD_BYTES(length, size) <= (QRY_WRITER_RING_BYTES / 2ULL))
               ? qry_member_append(name, bytes, size, QRY_ORDINARY)
               : qry_member_handed(name, bytes, size);
}

// the most bytes of the name that a file has beside its place as the call writes it: a dot, this process's id and
// `.writing`
#define QRY_MEMBER_WRITING_MAX_LEN 48u

// A file of a type that ksg seals, written with its seal beside it, as a run's writer puts each file of the tree
// (qry_writer_file_in_place). Both go beside their places under a name of this process's own, then into their
// places. Two writes of one path at once in one process are the caller's fault. The result is 1, or 0 where it did
// not go
static int qry_member_sealed(const char *path, const void *bytes, unsigned long long size)
{
    char beside[QRY_MEMBER_WRITING_MAX_LEN];
    VerbaLinea named = {beside, sizeof(beside), 0u, NULL, NULL, 0u};
    mmgr_line_ch(&named, '.');
    mmgr_line_decimal(&named, platform_process_id(), 1u);
    mmgr_line_put(&named, ".writing");
    // The writer holds four paths and a leaf's line, too large for a thread's stack, and so it takes a cell
    KsgWriting *const writing =
        (KsgWriting *)platform_cell_taken(sizeof(KsgWriting), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int begun = (writing != NULL) && (mmgr_line_finish(&named) != 0u) && ksg_writing_begun(writing, path, beside);
    const int put = begun && ksg_writing_put(writing, (const char *)bytes, size);
    const int ok = begun && ksg_writing_ended(writing, put) && put;
    platform_cell_released(writing, platform_place_g_program_owner);
    return ok;
}

unsigned long long qry_member_written(const char *path, const void *bytes, unsigned long long size)
{
    if (qry_member_run() != NULL)
    {
        return qry_member_filed(path, bytes, size);
    }
    // with no run, the file is the disk's, written whole where it lies. One of a type that ksg seals takes its seal
    const int written =
        ksg_type_sealed(path) ? qry_member_sealed(path, bytes, size) : platform_file_written(path, bytes, size);
    return written ? qry_member_clock() : 0ULL;
}

unsigned long long qry_member_streamed(const char *name, const void *bytes, unsigned long long size, char *path,
                                       size_t room)
{
    const char *const qry = qry_member_path();
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const size_t qry_length =
        (qry != NULL) ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = qry, .cap = PLATFORM_TEXT_TO_TERMINATOR) : 0u;
    if ((qry == NULL) || (length == 0u) || (length >= QRY_NAME_MAX_LEN) ||
        (name[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "/\\:")] != '\0') ||
        ((qry_length + 1u + length) >= room))
    {
        return 0ULL;
    }
    // This process writes the stream itself, as qry_member_handed does. Thus no record of the run holds the bytes. A
    // name is shorter than QRY_NAME_MAX_LEN, which an unsigned int counts
    if (!qry_writer_stream_put(qry, name, (unsigned int)length, (const unsigned char *)bytes, size))
    {
        return 0ULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = qry, .bytes = qry_length);
    path[qry_length] = ':';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + qry_length + 1u, .src = name, .bytes = length + 1u);
    return qry_member_clock();
}

// the last part of `path`, past its last `/` or `\`
static const char *qry_member_last_part(const char *path)
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const last = ((slash != NULL) && ((back == NULL) || (slash > back))) ? slash : back;
    return (last != NULL) ? (last + 1) : path;
}

// `path` copied into `read`, which has room for `room`: 1, or 0 where it does not fit
static int qry_member_path_copied(const char *path, char *read, size_t room)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (length >= room)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read, .src = path, .bytes = length + 1u);
    return 1;
}

unsigned long long qry_member_tool_written(const char *path, const void *bytes, unsigned long long size, char *read,
                                           size_t room)
{
    if (qry_member_run() != NULL)
    {
        return qry_member_streamed(qry_member_last_part(path), bytes, size, read, room);
    }
    return qry_member_path_copied(path, read, room) ? qry_member_written(path, bytes, size) : 0ULL;
}

int qry_member_tool_path(const char *path, char *read, size_t room)
{
    const char *const qry = qry_member_path();
    const char *const name = qry_member_last_part(path);
    const size_t name_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const size_t qry_length =
        (qry != NULL) ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = qry, .cap = PLATFORM_TEXT_TO_TERMINATOR) : 0u;
    if ((qry != NULL) && ((qry_length + 1u + name_length) < room))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read, .src = qry, .bytes = qry_length);
        read[qry_length] = ':';
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read + qry_length + 1u, .src = name, .bytes = name_length + 1u);
        // the stream is there only where the run took a file of that name for a program
        unsigned long long size = 0ULL;
        if (platform_file_size(read, &size) != 0)
        {
            return 1;
        }
    }
    return qry_member_path_copied(path, read, room);
}

unsigned long long qry_member_clock(void)
{
    return (unsigned long long)embed_clock_ns();
}

unsigned long long qry_member_process(void)
{
    return platform_process_id();
}

int qry_member_named(char *path, size_t room)
{
    return platform_environment(QRY_ENVIRONMENT, path, room) != 0ULL;
}

unsigned long long qry_member_file_read(const char *path, unsigned char *bytes, unsigned long long room)
{
    unsigned long long size = 0ULL;
    return platform_file_read(path, bytes, room, &size) ? size : QRY_MEMBER_UNREAD;
}

int qry_writer_file_removed(const char *path)
{
    return platform_file_removed(path);
}
