// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_writer.c: the writer of a run. It makes the shared memory of the run and the rings of the members. Until the run
// stops, it takes each ring in turn and checks each record in it against its CRC.
//
// A record that matches goes at the end of the records of the run, at the next place of the schedule. Each reader
// reads it in the order that the writer took it. The writer also writes it at the end of the .qry.
//
// The writer takes the rings in the order that their records arrived, the earliest time first. A panic comes before a
// critical record, and a critical record comes before an ordinary record. The .qry is the records end to end (qry.h).
//
// Where the name of a record opens with `:`, the writer also writes it into a named stream of the .qry. The rest of
// its name names the stream, and the write comes as the writer takes it.
// As the run ends, the writer takes each record whose name is a path under the top of the tree. It writes the latest
// whole write of each file in the place of that file, then the additions after it (qry.h, QRY_ADDED). A whole write
// whose record names a stream of the .qry is the bytes of that stream (QRY_HANDED). A run that dropped a record,
// because the run or the schedule had no room for it, places no file.
//
//   - orior_qry_writer <qry> <top of the tree>      the writer of the run, until a stop request.
//   - orior_qry_writer --stop <qry>                 a request, as a member, that the writer of the run of <qry> stops.
//   - orior_qry_writer --filed <qry> <path>         the standard input, appended as a member as the file at <path>.
//
// The two member words are for a script, which is no member itself. The exit is 0 where each record and file went
// whole, or where the member did its task. It is 1 where not, and 2 where the words are not those
#include "../../platform/platform.h"
#include "../ksg/ksg_writing.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"
#include "qry_read.h"
#include "writer/qry_writer_internal.h"

// the path of the .qry the writer writes
static const char *s_qry;

// The account of the writer of its run, its last record, QRY_WRITER_ACCOUNT. It holds the records that it put, their
// bytes, and the records that did not match their CRC. It holds the records that did not fit the run, and the panics.
// It holds the nanoseconds from its start to its account on the one clock of the run. Each is eight bytes
#define QRY_WRITER_ACCOUNT "writer"
static unsigned long long s_account[6];

// The most files that the run writes in their places, and the hashes of the names that it wrote. The hashes are a
// sorted order, `s_written_ordered` of them, and a run of the newest, `s_written_run_count` of them. Then the room
// that the sort of a full run writes
#define QRY_WRITER_FILES (1u << 16u)
#define QRY_WRITER_FILE_RUN 256u

static unsigned long long s_written_order[QRY_WRITER_FILES];
static unsigned int s_written_ordered;
static unsigned long long s_written_run[QRY_WRITER_FILE_RUN];
static unsigned int s_written_run_count;
static unsigned long long s_written_room[QRY_WRITER_FILE_RUN];

// the order of two hashes: below 0, 0 or above 0
static int qry_writer_hash_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// 1 where the run wrote a name of the hash `hash`: the run first, then the order by a binary search
static int qry_writer_written(unsigned long long hash)
{
    for (unsigned int each = 0u; each < s_written_run_count; each += 1u)
    {
        if (s_written_run[each] == hash)
        {
            return 1;
        }
    }
    unsigned int low = 0u;
    unsigned int high = s_written_ordered;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (s_written_order[middle] < hash)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return (low < s_written_ordered) && (s_written_order[low] == hash);
}

// the hash `hash` noted: into the run, the run sorted once and merged into the order from its end first where it is
// full
static void qry_writer_noted(unsigned long long hash)
{
    if (s_written_run_count == QRY_WRITER_FILE_RUN)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_written_run, .bytes = sizeof(unsigned long long),
                         .scratch = s_written_room, .count = s_written_run_count, .order = qry_writer_hash_order);
        unsigned int from_order = s_written_ordered;
        unsigned int from_run = s_written_run_count;
        unsigned int to = s_written_ordered + s_written_run_count;
        while (from_run != 0u)
        {
            const int order_first =
                (from_order != 0u) && (s_written_order[from_order - 1u] > s_written_run[from_run - 1u]);
            to -= 1u;
            if (order_first)
            {
                from_order -= 1u;
                s_written_order[to] = s_written_order[from_order];
            }
            else
            {
                from_run -= 1u;
                s_written_order[to] = s_written_run[from_run];
            }
        }
        s_written_ordered += s_written_run_count;
        s_written_run_count = 0u;
    }
    s_written_run[s_written_run_count] = hash;
    s_written_run_count += 1u;
}

// The `bytes` bytes of the record at `record`, put at the end of the records of the run, at the next place of the
// schedule. The call also writes them at the end of the .qry. The result is 1, or 0 where the write was not whole.
// The call counts a record that does not fit the run or the schedule, and it goes nowhere. The run then places no
// file as it ends (program_main)
static int qry_writer_record_put(QryShared *shared, const unsigned char *record, unsigned long long bytes,
                                 long long file)
{
    const unsigned long long tail = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->tail);
    const unsigned long long scheduled = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->scheduled);
    if ((bytes > (shared->run_bytes - tail)) || (scheduled == shared->places))
    {
        EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, &shared->unplaced, 1ULL);
        return 1;
    }
    // a record fits half a ring, whose bytes a size_t counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = qry_shared_records(shared) + tail, .src = record, .bytes = (size_t)bytes);
    s_account[0] += 1ULL;
    s_account[1] += bytes;
    qry_shared_schedule(shared)[scheduled] = tail;
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->tail, tail + bytes);
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->scheduled, scheduled + 1ULL);
    QryRecord head;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &head, .src = record, .bytes = sizeof(head));
    // the line that the first panic opens, and the first panic after a decision shut it
    const unsigned long long panicked = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->panicked);
    s_account[4] += (head.priority == QRY_PANIC) ? 1ULL : 0ULL;
    if ((head.priority == QRY_PANIC) &&
        ((panicked == 0ULL) || (panicked == EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->closed))))
    {
        EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->panicked, scheduled + 1ULL);
    }
    // a panic or a critical record is on the disk before its member's ring moves past it, and so is its stream
    const int put = qry_writer_file_put(file, record, bytes);
    const char *const name = (const char *)(record + sizeof(head));
    const int streamed = (head.name_length < 2u) || (name[0] != ':') ||
                         qry_writer_stream_put(s_qry, name + 1, head.name_length - 1u,
                                               record + sizeof(head) + head.name_length, head.blob_length);
    return put && streamed && ((head.priority == QRY_ORDINARY) || qry_writer_file_durable(file));
}

// the record at the head of `ring`, past a wrap mark, its head into `head`: where it is, or NULL where the ring
// contains none
static const unsigned char *qry_writer_ring_head(QryRing *ring, QryRecord *head)
{
    const unsigned long long tail = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->tail);
    unsigned long long at = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->head);
    if (at >= tail)
    {
        return NULL;
    }
    unsigned long long place = at & (QRY_WRITER_RING_BYTES - 1ULL);
    unsigned long long time = 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &time, .src = ring->bytes + place, .bytes = sizeof(time));
    if (time == QRY_WRITER_WRAP)
    {
        at += QRY_WRITER_RING_BYTES - place;
        EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &ring->head, at);
        place = 0ULL;
        if (at >= tail)
        {
            return NULL;
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head, .src = ring->bytes + place, .bytes = sizeof(*head));
    return ring->bytes + place;
}

// the nanoseconds between the writer's looks over the rings for a member whose process ended
#define QRY_WRITER_RECLAIM_NANOSECONDS 1000000000ULL

// Each ring whose member process ended goes back, after the writer takes all that it holds, for another member to
// take. A member that ended without a goodbye, by a fault or a kill, keeps no ring.
// The code reads the process as ended before it reads the ring as empty. An ended process appends nothing after
static void qry_writer_rings_reclaimed(QryShared *shared)
{
    for (unsigned long long place = 0ULL; place < shared->members; place += 1ULL)
    {
        QryRing *const ring = qry_shared_ring(shared, place);
        unsigned long long owner = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->owner);
        const int ended = (owner != 0ULL) && qry_writer_process_ended(owner);
        if (ended && (EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->head) ==
                      EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->tail)))
        {
            EMBED_CALL(embed_atomic_u64_swap_if, EmbedAtomicU64SwapIfCfg, &ring->owner, (embed_u64 *)(&owner), 0ULL);
        }
    }
}

// The next record to take. Of the heads of the rings, it is the head of the highest priority, and of those the earliest
// time. The call checks it against its CRC, puts it (qry_writer_record_put), and moves the head of its ring past it.
// `*taken` is 0 where no ring holds one. The result is 1, or 0 where the write was not whole
static int qry_writer_next_taken(QryShared *shared, long long file, int *taken)
{
    QryRing *chosen = NULL;
    const unsigned char *at = NULL;
    QryRecord first;
    for (unsigned long long place = 0ULL; place < shared->members; place += 1ULL)
    {
        QryRing *const ring = qry_shared_ring(shared, place);
        QryRecord head;
        const unsigned char *const record_at =
            (EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->owner) != 0ULL)
                ? qry_writer_ring_head(ring, &head)
                : NULL;
        if ((record_at != NULL) && ((chosen == NULL) || (head.priority < first.priority) ||
                                    ((head.priority == first.priority) && (head.time < first.time))))
        {
            chosen = ring;
            at = record_at;
            first = head;
        }
    }
    *taken = (chosen != NULL);
    if (chosen == NULL)
    {
        return 1;
    }
    const unsigned long long head = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &chosen->head);
    const unsigned long long bytes = QRY_RECORD_BYTES(first.name_length, first.blob_length);
    if ((first.name_length > QRY_NAME_MAX_LEN) || (bytes > (QRY_WRITER_RING_BYTES / 2ULL)))
    {
        // a head that contains no record's length: the ring is past reading, and what it contains goes nowhere
        EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, &shared->corrupt, 1ULL);
        EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &chosen->head,
                   EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &chosen->tail));
        return 1;
    }
    unsigned long long crc = 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &crc, .src = at + bytes - 8ULL, .bytes = sizeof(crc));
    int whole = 1;
    if (qry_record_crc(at, bytes - 8ULL) == crc)
    {
        whole = qry_writer_record_put(shared, at, bytes, file);
    }
    else
    {
        EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, &shared->corrupt, 1ULL);
    }
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &chosen->head, head + bytes);
    return whole;
}

// The hash of the `length` bytes of the name at `name`, never 0. It is the 64-bit FNV-1a hash, and each byte is a step
// of it
static unsigned long long qry_writer_name_hash(const char *name, unsigned int length)
{
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (unsigned int character = 0u; character < length; character += 1u)
    {
        hash = (hash ^ (unsigned char)name[character]) * 0x100000001b3ULL;
    }
    return (hash == 0ULL) ? 1ULL : hash;
}

// An addition to a file (QRY_ADDED): the hash of the name of the file, and the place of the addition in the schedule.
// The additions of a run are a sorted order, `s_addition_count` of them, which a binary search reads. Then the room
// that the sort writes
typedef struct
{
    unsigned long long hash;
    unsigned long long at;
} QryWriterAddition;

static QryWriterAddition s_additions[QRY_WRITER_FILES];
static unsigned int s_addition_count;
static QryWriterAddition s_addition_room[QRY_WRITER_FILES];

// the order of two additions, by hash and then by place: below 0, 0 or above 0
static int qry_writer_addition_order(const void *left, const void *right)
{
    const QryWriterAddition *const one = (const QryWriterAddition *)left;
    const QryWriterAddition *const other = (const QryWriterAddition *)right;
    if (one->hash != other->hash)
    {
        return (one->hash < other->hash) ? -1 : 1;
    }
    return (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
}

// the first addition in the order at `hash` and at a place of `from` or past it: its index, s_addition_count where none
static unsigned int qry_writer_additions_from(unsigned long long hash, unsigned long long from)
{
    unsigned int low = 0u;
    unsigned int high = s_addition_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = (s_additions[middle].hash < hash) ||
                           ((s_additions[middle].hash == hash) && (s_additions[middle].at < from));
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

// the record at place `at` of the schedule
static const QryRecord *qry_writer_scheduled(QryShared *shared, unsigned long long at)
{
    return (const QryRecord *)(qry_shared_records(shared) + qry_shared_schedule(shared)[at]);
}

// Each addition at `hash` from the place `from` on, put after what `writing` holds. The result is 1, or 0 where one did
// not go
static int qry_writer_additions_put(QryShared *shared, KsgWriting *writing, unsigned long long hash,
                                    unsigned long long from)
{
    int put = 1;
    for (unsigned int each = qry_writer_additions_from(hash, from);
         put && (each < s_addition_count) && (s_additions[each].hash == hash); each += 1u)
    {
        const QryRecord *const record = qry_writer_scheduled(shared, s_additions[each].at);
        put = ksg_writing_put(writing, (const char *)QRY_RECORD_BLOB(record), record->blob_length);
    }
    return put;
}

// The file whose name is the `length` bytes at `name`, put in its place under the top of the tree. `base` and
// `base_size` are what it holds first. The additions at `hash` from the place `from` on follow. Where `mapped` is 1,
// the call lets the mapped base go after its write, before the file goes in its place. A file of a type that ksg seals
// gets its seal beside it (ksg_writing.h). The result is 1, or 0 where it did not go
static int qry_writer_file_in_place(QryShared *shared, const char *name, unsigned int length, const unsigned char *base,
                                    unsigned long long base_size, int mapped, unsigned long long hash,
                                    unsigned long long from)
{
    static char s_placed[QRY_WRITER_TOP_MAX_LEN + QRY_NAME_MAX_LEN + 2u];
    static KsgWriting s_writing;
    _Static_assert(sizeof(s_placed) <= KSG_PATH_MAX_LEN, "a placed file's path fits a sealed writer's");
    const size_t top = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = shared->top, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_placed, .src = shared->top, .bytes = top);
    s_placed[top] = '/';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_placed + top + 1u, .src = name, .bytes = length);
    s_placed[top + 1u + length] = '\0';
    const int begun = ksg_writing_begun(&s_writing, s_placed, ".part");
    const int put = begun && ((base_size == 0ULL) || ksg_writing_put(&s_writing, (const char *)base, base_size)) &&
                    qry_writer_additions_put(shared, &s_writing, hash, from);
    if (mapped)
    {
        qry_member_file_unmapped(base, base_size);
    }
    return ksg_writing_ended(&s_writing, put) && put;
}

// The bytes of the stream of the .qry that the blob of `record` names (QRY_HANDED), mapped, their size into `size`.
// The result is NULL where the stream does not map
static const unsigned char *qry_writer_stream_mapped(const QryRecord *record, unsigned long long *size)
{
    static char s_stream[QRY_WRITER_TOP_MAX_LEN + QRY_NAME_MAX_LEN + 2u];
    const size_t qry = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_qry, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((record->blob_length == 0ULL) || ((qry + 1ULL + record->blob_length) >= sizeof(s_stream)))
    {
        return NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_stream, .src = s_qry, .bytes = qry);
    s_stream[qry] = ':';
    // a name of a stream fits the path, whose bytes a size_t counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_stream + qry + 1u, .src = QRY_RECORD_BLOB(record),
               .bytes = (size_t)record->blob_length);
    s_stream[qry + 1u + (size_t)record->blob_length] = '\0';
    return qry_member_file_mapped(s_stream, size);
}

// The file whose name is the `length` bytes at `name`, as the disk holds it, then the additions at `hash` from the
// place `from` on. A file that the disk does not hold is empty. Where no addition follows, the call places nothing, and
// the disk's file stays as it is. The result is 1, or 0 where the file did not go
static int qry_writer_disk_placed(QryShared *shared, size_t top, const char *name, unsigned int length,
                                  unsigned long long hash, unsigned long long from)
{
    static char s_disk[QRY_WRITER_TOP_MAX_LEN + QRY_NAME_MAX_LEN + 2u];
    const unsigned int first = qry_writer_additions_from(hash, from);
    if ((first == s_addition_count) || (s_additions[first].hash != hash))
    {
        return 1;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_disk, .src = shared->top, .bytes = top);
    s_disk[top] = '/';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_disk + top + 1u, .src = name, .bytes = length);
    s_disk[top + 1u + length] = '\0';
    unsigned long long size = 0ULL;
    const unsigned char *const base = qry_member_file_mapped(s_disk, &size);
    return qry_writer_file_in_place(shared, name, length, base, (base != NULL) ? size : 0ULL, base != NULL, hash, from);
}

// Each file that the run holds, in its place under the top of the tree. A file is its latest whole write, and the call
// reads the schedule from its end back to find it. That write is a record of the name, or one that names a stream
// (QRY_HANDED). The additions after that write follow it (QRY_ADDED). A file with additions alone is the disk's file,
// and then its additions. The result is 1, or 0 where one did not go.
//
// A let-go in place of the latest whole write (QRY_LET_GO) ends what the run holds before it. The file is then the
// disk's file and the additions after the let-go
static int qry_writer_files_placed(QryShared *shared)
{
    const size_t top = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = shared->top, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const unsigned long long scheduled = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->scheduled);
    int whole = 1;
    // the additions of the run, sorted once
    s_addition_count = 0u;
    for (unsigned long long at = 0ULL; (top != 0u) && (at < scheduled); at += 1ULL)
    {
        const QryRecord *const record = qry_writer_scheduled(shared, at);
        const char *const name = QRY_RECORD_NAME(record);
        if ((record->name_length < 2u) || (name[0] != QRY_ADDED) || !qry_name_file(name + 1, record->name_length - 1u))
        {
            continue;
        }
        if (s_addition_count == QRY_WRITER_FILES)
        {
            whole = 0;
            continue;
        }
        s_additions[s_addition_count] =
            (QryWriterAddition){qry_writer_name_hash(name + 1, record->name_length - 1u), at};
        s_addition_count += 1u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_additions, .bytes = sizeof(s_additions[0]),
                     .scratch = s_addition_room, .count = s_addition_count, .order = qry_writer_addition_order);
    // the latest whole write of each file, and the additions after it
    for (unsigned long long at = scheduled; (top != 0u) && (at != 0ULL); at -= 1ULL)
    {
        const QryRecord *const record = qry_writer_scheduled(shared, at - 1ULL);
        const char *const name = QRY_RECORD_NAME(record);
        const int handed = (record->name_length >= 2u) && (name[0] == QRY_HANDED);
        const int let_go = (record->name_length >= 2u) && (name[0] == QRY_LET_GO);
        const char *const file = (handed || let_go) ? (name + 1) : name;
        const unsigned int length = (handed || let_go) ? (record->name_length - 1u) : record->name_length;
        if (!qry_name_file(file, length))
        {
            continue;
        }
        // a name that the order holds came later in the run
        const unsigned long long hash = qry_writer_name_hash(file, length);
        if (qry_writer_written(hash))
        {
            continue;
        }
        if ((s_written_ordered + s_written_run_count) >= QRY_WRITER_FILES)
        {
            whole = 0;
            continue;
        }
        qry_writer_noted(hash);
        if (let_go)
        {
            whole &= qry_writer_disk_placed(shared, top, file, length, hash, at);
            continue;
        }
        unsigned long long size = record->blob_length;
        const unsigned char *const base = handed ? qry_writer_stream_mapped(record, &size) : QRY_RECORD_BLOB(record);
        whole &= (base != NULL) && qry_writer_file_in_place(shared, file, length, base, size, handed, hash, at);
    }
    // each file with additions alone: the disk's file, then its additions
    for (unsigned int each = 0u; (top != 0u) && (each < s_addition_count); each += 1u)
    {
        const unsigned long long hash = s_additions[each].hash;
        if (((each != 0u) && (s_additions[each - 1u].hash == hash)) || qry_writer_written(hash))
        {
            continue;
        }
        if ((s_written_ordered + s_written_run_count) >= QRY_WRITER_FILES)
        {
            whole = 0;
            continue;
        }
        qry_writer_noted(hash);
        const QryRecord *const record = qry_writer_scheduled(shared, s_additions[each].at);
        whole &= qry_writer_disk_placed(shared, top, QRY_RECORD_NAME(record) + 1, record->name_length - 1u, hash, 0ULL);
    }
    return whole;
}

// the standard input, which the --filed word appends as a file: at max what a record contains
static unsigned char s_input[QRY_WRITER_RING_BYTES / 2ULL];

// the member words. They ask the writer of the run of `qry` to stop. Where `path` is not NULL, they append the standard
// input as the file at `path`. The result is 0 where the task succeeded, 1 where not
static int qry_writer_member(const char *qry, const char *path)
{
    if (qry_member_joined(qry) == NULL)
    {
        return 1;
    }
    int done = 1;
    if (path == NULL)
    {
        qry_member_stopped();
    }
    else
    {
        const unsigned long long size = qry_writer_input_read(s_input, sizeof(s_input));
        done = (size != QRY_MEMBER_UNREAD) && (qry_member_filed(path, s_input, size) != 0ULL);
    }
    qry_member_parted();
    return done ? 0 : 1;
}

int program_main(int count, char **words)
{
    if ((count == 3) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "--stop", .ci = EMBED_FALSE)))
    {
        return qry_writer_member(words[2], NULL);
    }
    if ((count == 4) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "--filed", .ci = EMBED_FALSE)))
    {
        return qry_writer_member(words[2], words[3]);
    }
    if (((count != 3) && (count != 4)) || (words[1][0] == '-') ||
        (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR) >=
         QRY_WRITER_TOP_MAX_LEN))
    {
        return 2;
    }
    // the region positioned from the request, the fourth word, and made whole
    const unsigned long long requested_bytes =
        (count == 4) ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[3], .end = NULL, .base = 10)
                     : QRY_WRITER_RUN_DEFAULT;
    unsigned long long members = 0ULL;
    unsigned long long places = 0ULL;
    unsigned long long run_bytes = 0ULL;
    const unsigned long long region_bytes = qry_shared_positioned(
        (requested_bytes != 0ULL) ? requested_bytes : QRY_WRITER_RUN_DEFAULT, &members, &places, &run_bytes);
    QryShared *const shared = qry_writer_shared_made(words[1], region_bytes);
    const long long file = qry_writer_file_made(words[1]);
    if ((shared == NULL) || (file < 0))
    {
        return 1;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shared->top, .src = words[2],
               .bytes =
                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u);
    shared->members = members;
    shared->places = places;
    shared->run_bytes = run_bytes;
    shared->rings_at = (sizeof(QryShared) + 63ULL) & ~63ULL;
    shared->schedule_at = shared->rings_at + (members * sizeof(QryRing));
    shared->records_at = shared->schedule_at + ((places * 8ULL + 63ULL) & ~63ULL);
    // the whole last, which a member reads to know that the run is in place
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->whole, region_bytes);
    qry_writer_raised();
    s_qry = words[1];
    const unsigned long long started = qry_member_clock();
    int whole = 1;
    int stopping = 0;
    int taken = 1;
    unsigned long long reclaimed = started;
    // once the run stops, the writer takes each record in the rings before it ends
    while (!stopping || taken)
    {
        stopping = stopping || (EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &shared->stop) != 0u);
        whole &= qry_writer_next_taken(shared, file, &taken);
        if (!taken && !stopping)
        {
            const unsigned long long now = qry_member_clock();
            if ((now - reclaimed) >= QRY_WRITER_RECLAIM_NANOSECONDS)
            {
                qry_writer_rings_reclaimed(shared);
                reclaimed = now;
            }
            qry_writer_paused();
        }
    }
    // the account, put as the run's last record
    static unsigned char s_record[QRY_RECORD_BYTES(sizeof(QRY_WRITER_ACCOUNT) - 1u, sizeof(s_account))];
    const unsigned long long now = qry_member_clock();
    const QryRecord head = {now, sizeof(s_account), sizeof(QRY_WRITER_ACCOUNT) - 1u, QRY_ORDINARY};
    s_account[2] = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->corrupt);
    s_account[3] = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->unplaced);
    s_account[5] = now - started;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_record, .src = &head, .bytes = sizeof(head));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_record + sizeof(head), .src = QRY_WRITER_ACCOUNT,
               .bytes = sizeof(QRY_WRITER_ACCOUNT) - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_record + sizeof(head) + sizeof(QRY_WRITER_ACCOUNT) - 1u,
               .src = s_account, .bytes = sizeof(s_account));
    const unsigned long long crc = qry_record_crc(s_record, sizeof(s_record) - 8u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_record + sizeof(s_record) - 8u, .src = &crc, .bytes = sizeof(crc));
    whole &= qry_writer_record_put(shared, s_record, sizeof(s_record), file);
    whole &= qry_writer_file_closed(file);
    // A run that dropped a record places no file. The latest write of a file can be the record that it dropped
    whole &= (EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->unplaced) == 0ULL) &&
             qry_writer_files_placed(shared);
    // the run written whole: a member reading the stop sees the writer ended
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &shared->stop, 2u);
    qry_writer_shared_released(shared);
    return whole ? 0 : 1;
}
