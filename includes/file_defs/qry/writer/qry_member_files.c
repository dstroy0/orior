// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_member_files.c: a file of the tree as the run holds it. That is its name under the top, its whole writes, its
// streams, its additions and its let-go, and its bytes joined from them
#include "../../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"
#include "qry_writer_internal.h"

#include "../../ksg/ksg_writing.h"

// The bytes at which a path parts. On Windows a path parts at `\` as it does at `/`. On POSIX, `\` is a byte of a name
#if defined(_WIN32)
#define QRY_MEMBER_SEPARATORS "/\\"
#else
#define QRY_MEMBER_SEPARATORS "/"
#endif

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
