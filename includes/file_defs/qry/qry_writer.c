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
    // a record fits half a ring, whose bytes an embed_word counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = qry_shared_records(shared) + tail, .src = record,
               .bytes = (embed_word)bytes);
    s_account[0] += 1ULL;
    s_account[1] += bytes;
    qry_shared_schedule(shared)[scheduled] = tail;
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->tail, tail + bytes);
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->scheduled, scheduled + 1ULL);
    QryRecord head;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &head, .src = record, .bytes = EMBED_SIZEOF(head));
    // the line that the first panic opens, and the first panic after a decision shut it
    const unsigned long long panicked = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->panicked);
    s_account[4] += (head.priority == QRY_PANIC) ? 1ULL : 0ULL;
    if ((head.priority == QRY_PANIC) &&
        ((panicked == 0ULL) || (panicked == EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->closed))))
    {
        EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->panicked, scheduled + 1ULL);
    }
    // a panic or a critical record is on the disk before its member's ring moves past it, and so is its stream
    const int put = platform_file_put(file, record, bytes);
    const char *const name = (const char *)(record + EMBED_SIZEOF(head));
    const int streamed = (head.name_length < 2u) || (name[0] != ':') ||
                         qry_writer_stream_put(s_qry, name + 1, head.name_length - 1u,
                                               record + EMBED_SIZEOF(head) + head.name_length, head.blob_length);
    return put && streamed && ((head.priority == QRY_ORDINARY) || platform_file_durable(file));
}

// the record at the head of `ring`, past a wrap mark, its head into `head`: where it is, or EMBED_NULL where the ring
// contains none
static const unsigned char *qry_writer_ring_head(QryRing *ring, QryRecord *head)
{
    const unsigned long long tail = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->tail);
    unsigned long long at = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->head);
    if (at >= tail)
    {
        return EMBED_NULL;
    }
    unsigned long long place = at & (QRY_WRITER_RING_BYTES - 1ULL);
    unsigned long long time = 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &time, .src = ring->bytes + place, .bytes = EMBED_SIZEOF(time));
    if (time == QRY_WRITER_WRAP)
    {
        at += QRY_WRITER_RING_BYTES - place;
        EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &ring->head, at);
        place = 0ULL;
        if (at >= tail)
        {
            return EMBED_NULL;
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head, .src = ring->bytes + place, .bytes = EMBED_SIZEOF(*head));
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
    QryRing *chosen = EMBED_NULL;
    const unsigned char *at = EMBED_NULL;
    QryRecord first;
    for (unsigned long long place = 0ULL; place < shared->members; place += 1ULL)
    {
        QryRing *const ring = qry_shared_ring(shared, place);
        QryRecord head;
        const unsigned char *const record_at =
            (EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->owner) != 0ULL)
                ? qry_writer_ring_head(ring, &head)
                : EMBED_NULL;
        if ((record_at != EMBED_NULL) && ((chosen == EMBED_NULL) || (head.priority < first.priority) ||
                                          ((head.priority == first.priority) && (head.time < first.time))))
        {
            chosen = ring;
            at = record_at;
            first = head;
        }
    }
    *taken = (chosen != EMBED_NULL);
    if (chosen == EMBED_NULL)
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
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &crc, .src = at + bytes - 8ULL, .bytes = EMBED_SIZEOF(crc));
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

// the standard input, which the --filed word appends as a file: at max what a record contains
static unsigned char s_input[QRY_WRITER_RING_BYTES / 2ULL];

// the member words. They ask the writer of the run of `qry` to stop. Where `path` is not EMBED_NULL, they append the
// standard input as the file at `path`. The result is 0 where the task succeeded, 1 where not
static int qry_writer_member(const char *qry, const char *path)
{
    if (qry_member_joined(qry) == EMBED_NULL)
    {
        return 1;
    }
    int done = 1;
    if (path == EMBED_NULL)
    {
        qry_member_stopped();
    }
    else
    {
        const unsigned long long size = qry_writer_input_read(s_input, EMBED_SIZEOF(s_input));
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
        return qry_writer_member(words[2], EMBED_NULL);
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
        (count == 4) ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[3], .end = EMBED_NULL, .base = 10)
                     : QRY_WRITER_RUN_DEFAULT;
    unsigned long long members = 0ULL;
    unsigned long long places = 0ULL;
    unsigned long long run_bytes = 0ULL;
    const unsigned long long region_bytes = qry_shared_positioned(
        (requested_bytes != 0ULL) ? requested_bytes : QRY_WRITER_RUN_DEFAULT, &members, &places, &run_bytes);
    QryShared *const shared = qry_writer_shared_made(words[1], region_bytes);
    const long long file = platform_file_made(words[1]);
    if ((shared == EMBED_NULL) || (file < 0))
    {
        return 1;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shared->top, .src = words[2],
               .bytes =
                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u);
    shared->members = members;
    shared->places = places;
    shared->run_bytes = run_bytes;
    shared->rings_at = (EMBED_SIZEOF(QryShared) + 63ULL) & ~63ULL;
    shared->schedule_at = shared->rings_at + (members * EMBED_SIZEOF(QryRing));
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
    static unsigned char s_record[QRY_RECORD_BYTES(EMBED_SIZEOF(QRY_WRITER_ACCOUNT) - 1u, EMBED_SIZEOF(s_account))];
    const unsigned long long now = qry_member_clock();
    const QryRecord head = {now, EMBED_SIZEOF(s_account), EMBED_SIZEOF(QRY_WRITER_ACCOUNT) - 1u, QRY_ORDINARY};
    s_account[2] = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->corrupt);
    s_account[3] = EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->unplaced);
    s_account[5] = now - started;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_record, .src = &head, .bytes = EMBED_SIZEOF(head));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_record + EMBED_SIZEOF(head), .src = QRY_WRITER_ACCOUNT,
               .bytes = EMBED_SIZEOF(QRY_WRITER_ACCOUNT) - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_record + EMBED_SIZEOF(head) + EMBED_SIZEOF(QRY_WRITER_ACCOUNT) - 1u,
               .src = s_account, .bytes = EMBED_SIZEOF(s_account));
    const unsigned long long crc = qry_record_crc(s_record, EMBED_SIZEOF(s_record) - 8u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_record + EMBED_SIZEOF(s_record) - 8u, .src = &crc,
               .bytes = EMBED_SIZEOF(crc));
    whole &= qry_writer_record_put(shared, s_record, EMBED_SIZEOF(s_record), file);
    whole &= platform_file_closed(file);
    // A run that dropped a record places no file. The latest write of a file can be the record that it dropped
    whole &= (EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->unplaced) == 0ULL) &&
             qry_writer_files_placed(shared, s_qry);
    // the run written whole: a member reading the stop sees the writer ended
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &shared->stop, 2u);
    qry_writer_shared_released(shared);
    return whole ? 0 : 1;
}
