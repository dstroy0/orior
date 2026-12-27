// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_writer_files.c: each file that the run holds, in its place under the top of the tree. As the run ends, the
// writer takes each record whose name is a path under the top of the tree. It writes the latest whole write of each
// file in the place of that file, then the additions after it (qry.h, QRY_ADDED). A whole write whose record names a
// stream of the .qry is the bytes of that stream (QRY_HANDED)
#include "../../platform/platform.h"
#include "../ksg/ksg_writing.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"
#include "qry_read.h"
#include "writer/qry_writer_internal.h"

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
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_written_run, .bytes = EMBED_SIZEOF(unsigned long long),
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
    _Static_assert(EMBED_SIZEOF(s_placed) <= KSG_PATH_MAX_LEN, "a placed file's path fits a sealed writer's");
    const embed_word top =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = shared->top, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_placed, .src = shared->top, .bytes = top);
    s_placed[top] = '/';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_placed + top + 1u, .src = name, .bytes = length);
    s_placed[top + 1u + length] = '\0';
    const int begun = ksg_writing_begun(&s_writing, s_placed, ".part");
    const int put = begun && ((base_size == 0ULL) || ksg_writing_put(&s_writing, (const char *)base, base_size)) &&
                    qry_writer_additions_put(shared, &s_writing, hash, from);
    if (mapped)
    {
        platform_file_unmapped(base, base_size);
    }
    return ksg_writing_ended(&s_writing, put) && put;
}

// The bytes of the stream of the .qry at `qry_path` that the blob of `record` names (QRY_HANDED), mapped, their size
// into `size`. The result is EMBED_NULL where the stream does not map
static const unsigned char *qry_writer_stream_mapped(const char *qry_path, const QryRecord *record,
                                                     unsigned long long *size)
{
    static char s_stream[QRY_WRITER_TOP_MAX_LEN + QRY_NAME_MAX_LEN + 2u];
    const embed_word qry = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = qry_path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((record->blob_length == 0ULL) || ((qry + 1ULL + record->blob_length) >= EMBED_SIZEOF(s_stream)))
    {
        return EMBED_NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_stream, .src = qry_path, .bytes = qry);
    s_stream[qry] = ':';
    // a name of a stream fits the path, whose bytes an embed_word counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_stream + qry + 1u, .src = QRY_RECORD_BLOB(record),
               .bytes = (embed_word)record->blob_length);
    s_stream[qry + 1u + (embed_word)record->blob_length] = '\0';
    return platform_file_mapped(s_stream, size);
}

// The file whose name is the `length` bytes at `name`, as the disk holds it, then the additions at `hash` from the
// place `from` on. A file that the disk does not hold is empty. Where no addition follows, the call places nothing, and
// the disk's file stays as it is. The result is 1, or 0 where the file did not go
static int qry_writer_disk_placed(QryShared *shared, embed_word top, const char *name, unsigned int length,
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
    const unsigned char *const base = platform_file_mapped(s_disk, &size);
    return qry_writer_file_in_place(shared, name, length, base, (base != EMBED_NULL) ? size : 0ULL, base != EMBED_NULL,
                                    hash, from);
}

int qry_writer_files_placed(QryShared *shared, const char *qry_path)
{
    const embed_word top =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = shared->top, .cap = PLATFORM_TEXT_TO_TERMINATOR);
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
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_additions, .bytes = EMBED_SIZEOF(s_additions[0]),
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
        const unsigned char *const base =
            handed ? qry_writer_stream_mapped(qry_path, record, &size) : QRY_RECORD_BLOB(record);
        whole &= (base != EMBED_NULL) && qry_writer_file_in_place(shared, file, length, base, size, handed, hash, at);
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
