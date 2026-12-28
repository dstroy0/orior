// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// writer_records.c: the run's records read. That is the latest of a name in the run while this process is a member, and
// from the .qry after. Also every record of a name joined, and the file at a path as the run stores it. Last, the
// latest record of names carried from a finished .qry into this run
#include "base/system_calls/query_internal.h"
#include "file_defs/qry/qry_read.h"
#include "file_defs/qry/writer/qry_member.h"
#include "text/messages/messages.h"
#include "text/text.h"

// a record read out of a finished .qry, in a cell of its size retained until the next read of one
static unsigned char *s_read;

typedef struct
{
    const char *name;
    unsigned int length;
    const char *text;
    const QryRecord *record;
    const char *const *names;
    unsigned int count;
} WriterRecordsCtx;
// 1 where the `length` characters at `name` are the text `text`
EMBED_INLINE int query_name_is(const WriterRecordsCtx *args)
{
    return (cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) == args->length) &&
           (memor.cmp(&(MemoriaCfg){.src = args->name, .other = args->text, .bytes = args->length}) == 0);
}

int query_writer_latest(const QueryCountNameCtx *args)
{
    const unsigned char **bytes = args->bytes_u8s;
    unsigned long long *size = args->size_pointer;
    if (query_count_name_internal.writer_is_member(args))
    {
        return qry_member_blob(args->name, bytes, size, EMBED_NULL);
    }
    unsigned long long mapped_size = 0ULL;
    const unsigned char *const mapped = platform_file_mapped(args->writer->qry, &mapped_size);
    if (mapped == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    const QryRecord *latest = EMBED_NULL;
    while (qry_record_read(mapped, mapped_size, &at, &record))
    {
        latest = EMBED_CALL(query_name_is, WriterRecordsCtx, .name = QRY_RECORD_NAME(record),
                            .length = record->name_length, .text = args->name)
                     ? record
                     : latest;
    }
    g_platform_guard->buf_release(s_read, g_query_owner);
    // one byte past the blob. Thus an empty blob is a cell too
    // The caller reads the blob until the next call for a record: the persistent tier
    s_read = (latest != EMBED_NULL) ? g_platform_guard->persistent_buf_alloc(latest->blob_length + 1ULL, g_query_owner)
                                    : EMBED_NULL;
    if (s_read != EMBED_NULL)
    {
        // a record fits half a ring, whose bytes an embed_word counts
        memor.cpy(
            &(MemoriaCfg){.dst = s_read, .src = QRY_RECORD_BLOB(latest), .bytes = (embed_word)latest->blob_length});
        *bytes = s_read;
        *size = latest->blob_length;
    }
    platform_file_unmapped(mapped, mapped_size);
    return s_read != EMBED_NULL;
}

// Every record of `name` joined into `joined`, in the order the writer wrote them: in the run while this process is a
// member, from the .qry after. 1, or 0 where none was there or they did not fit
int query_writer_read(const QueryCountNameCtx *args)
{
    if (query_count_name_internal.writer_is_member(args))
    {
        const unsigned long long capacity = args->joined->capacity - args->joined->at;
        const unsigned long long gathered =
            qry_member_gathered(args->name, (unsigned char *)(args->joined->out + args->joined->at), capacity);
        if ((gathered == PLATFORM_UNREAD) || (gathered == 0ULL))
        {
            return 0;
        }
        args->joined->at += gathered;
        return 1;
    }
    unsigned long long mapped_size = 0ULL;
    const unsigned char *const mapped = platform_file_mapped(args->writer->qry, &mapped_size);
    if (mapped == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    int found = 0;
    while (qry_record_read(mapped, mapped_size, &at, &record))
    {
        if (EMBED_CALL(query_name_is, WriterRecordsCtx, .name = QRY_RECORD_NAME(record), .length = record->name_length,
                       .text = args->name))
        {
            mmgr_line_put_n(args->joined, (const char *)QRY_RECORD_BLOB(record), record->blob_length);
            found = 1;
        }
    }
    platform_file_unmapped(mapped, mapped_size);
    return found && mmgr_line_ok(args->joined);
}

// the bytes every record of `name` takes, in the run this process is a member of
EMBED_INLINE unsigned long long query_member_name_size(const WriterRecordsCtx *args)
{
    unsigned long long at = 0ULL;
    unsigned long long size = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while (qry_member_read(&at, &record))
    {
        size += EMBED_CALL(query_name_is, WriterRecordsCtx, .name = QRY_RECORD_NAME(record),
                           .length = record->name_length, .text = args->name)
                    ? record->blob_length
                    : 0ULL;
    }
    return size;
}

// the records of the name joined in a cell, which the caller gives back before it returns: the temporary tier
char *query_writer_read_alloc(const QueryCountNameCtx *args)
{
    unsigned long long *size = args->size_pointer;
    if (query_count_name_internal.writer_is_member(args))
    {
        for (;;)
        {
            const unsigned long long named = EMBED_CALL(query_member_name_size, WriterRecordsCtx, .name = args->name);
            char *const joined =
                (named > 0ULL) ? g_platform_guard->temporary_buf_alloc(named + 1ULL, g_query_owner) : EMBED_NULL;
            if (joined == EMBED_NULL)
            {
                return EMBED_NULL;
            }
            const unsigned long long gathered = qry_member_gathered(args->name, (unsigned char *)joined, named);
            if (gathered != PLATFORM_UNREAD)
            {
                joined[gathered] = '\0';
                *size = gathered;
                return joined;
            }
            // records of the name came between the count and the gather. Thus the call counts them again
            g_platform_guard->buf_release(joined, g_query_owner);
        }
    }
    unsigned long long mapped_size = 0ULL;
    const unsigned char *const mapped = platform_file_mapped(args->writer->qry, &mapped_size);
    if (mapped == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    unsigned long long at = 0ULL;
    unsigned long long named = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while (qry_record_read(mapped, mapped_size, &at, &record))
    {
        named += EMBED_CALL(query_name_is, WriterRecordsCtx, .name = QRY_RECORD_NAME(record),
                            .length = record->name_length, .text = args->name)
                     ? record->blob_length
                     : 0ULL;
    }
    char *const joined =
        (named > 0ULL) ? g_platform_guard->temporary_buf_alloc(named + 1ULL, g_query_owner) : EMBED_NULL;
    unsigned long long put = 0ULL;
    at = 0ULL;
    while ((joined != EMBED_NULL) && qry_record_read(mapped, mapped_size, &at, &record))
    {
        if (EMBED_CALL(query_name_is, WriterRecordsCtx, .name = QRY_RECORD_NAME(record), .length = record->name_length,
                       .text = args->name))
        {
            // a record fits half a ring, whose bytes an embed_word counts
            memor.cpy(&(MemoriaCfg){
                .dst = joined + put, .src = QRY_RECORD_BLOB(record), .bytes = (embed_word)record->blob_length});
            put += record->blob_length;
        }
    }
    platform_file_unmapped(mapped, mapped_size);
    if (joined != EMBED_NULL)
    {
        joined[put] = '\0';
        *size = put;
    }
    return joined;
}

// The file at `path` as the run stores it: its latest record, or the file where the run stores none, at `bytes`
int query_writer_current(const QueryCountNameCtx *args)
{
    return query_count_name_internal.writer_is_member(args) &&
           qry_member_file_blob(args->path, args->bytes_u8s, args->size_pointer);
}

// whether `record` is of a carried name: one of the `count` of `names`, or any where the caller names none
EMBED_INLINE int query_record_wanted(const WriterRecordsCtx *args)
{
    int required = (args->count == 0u);
    for (unsigned int each = 0u; !required && (each < args->count); each += 1u)
    {
        required = EMBED_CALL(query_name_is, WriterRecordsCtx, .name = QRY_RECORD_NAME(args->record),
                              .length = args->record->name_length, .text = args->names[each]);
    }
    return required;
}

int query_writer_records_import(const QueryCountNameCtx *args)
{
    if (!query_count_name_internal.writer_is_member(args))
    {
        mmgr_line_put(args->err_msg, command_line_message("writer-records.records-import-process-member"));
        return 0;
    }
    unsigned long long mapped_size = 0ULL;
    const unsigned char *const mapped = platform_file_mapped(args->from, &mapped_size);
    if (mapped == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "writer-records.could-not-read-whole",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"from"},
                                               .values = (const char *const[]){args->from},
                                               .count = 1u});
        return 0;
    }
    // the carried records counted, then the latest record of each carried name, where it is in the mapped .qry. They go
    // in a cell of one place for each
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    unsigned int records = 0u;
    while (qry_record_read(mapped, mapped_size, &at, &record))
    {
        records += EMBED_CALL(query_record_wanted, WriterRecordsCtx, .record = record, .names = args->names,
                              .count = args->count)
                       ? 1u
                       : 0u;
    }
    const QryRecord **const latest =
        (records > 0u) ? g_platform_guard->temporary_buf_alloc((unsigned long long)records * EMBED_SIZEOF(QryRecord *),
                                                               g_query_owner)
                       : EMBED_NULL;
    unsigned int latests = 0u;
    at = 0ULL;
    while ((latest != EMBED_NULL) && qry_record_read(mapped, mapped_size, &at, &record))
    {
        if (!EMBED_CALL(query_record_wanted, WriterRecordsCtx, .record = record, .names = args->names,
                        .count = args->count))
        {
            continue;
        }
        const char *const name = QRY_RECORD_NAME(record);
        unsigned int found_at = 0u;
        while ((found_at < latests) &&
               ((latest[found_at]->name_length != record->name_length) ||
                (memor.cmp(&(MemoriaCfg){
                     .src = QRY_RECORD_NAME(latest[found_at]), .other = name, .bytes = record->name_length}) != 0)))
        {
            found_at += 1u;
        }
        latests += (found_at == latests) ? 1u : 0u;
        latest[found_at] = record;
    }
    const int whole = (records == 0u) || ((latest != EMBED_NULL) && (at == mapped_size));
    unsigned int carried = 0u;
    for (unsigned int each = 0u; whole && (each < latests); each += 1u)
    {
        char name[QRY_NAME_MAX_LEN + 1u];
        memor.cpy(&(MemoriaCfg){.dst = name, .src = QRY_RECORD_NAME(latest[each]), .bytes = latest[each]->name_length});
        name[latest[each]->name_length] = '\0';
        carried +=
            (qry_member_append(name, QRY_RECORD_BLOB(latest[each]), latest[each]->blob_length, QRY_ORDINARY) != 0ULL)
                ? 1u
                : 0u;
    }
    g_platform_guard->buf_release((void *)latest, g_query_owner);
    qry_member_settled();
    platform_file_unmapped(mapped, mapped_size);
    if (!whole)
    {
        command_line_message_put(&(MessageCfg){.id = "writer-records.could-not-read-whole",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"from"},
                                               .values = (const char *const[]){args->from},
                                               .count = 1u});
        return 0;
    }
    command_line_message_put(&(MessageCfg){.id = "writer-records.records-carried",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"from"},
                                           .values = (const char *const[]){args->from},
                                           .count = 1u,
                                           .number_names = (const char *const[]){"carried"},
                                           .numbers = (const unsigned long long[]){(unsigned long long)(carried)},
                                           .number_count = 1u});
    return 1;
}

// The names listed in `list_entries`, one a line, carried from the finished .qry at `from`. The call reports what it
// carried
int query_writer_records_import_list(const QueryFromWriterCtx *args)
{
    // the list copied into a cell of its size, each name trimmed of the spaces about it and ended by a 0 in place. Also
    // a place for each line in a cell of their count
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = args->list_entries, .cap = POOL_BYTES});
    char *const names = g_platform_guard->temporary_buf_alloc(size + 1u, g_query_owner);
    unsigned int lines = 1u;
    for (embed_word at = 0u; at < size; at += 1u)
    {
        lines += (args->list_entries[at] == '\n') ? 1u : 0u;
    }
    const char **const named =
        (names != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc((unsigned long long)lines * EMBED_SIZEOF(char *), g_query_owner)
            : EMBED_NULL;
    if (named == EMBED_NULL)
    {
        g_platform_guard->buf_release(names, g_query_owner);
        mmgr_line_put(args->err_msg, command_line_message("writer-records.names-carried-could-not"));
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = names, .src = args->list_entries, .bytes = size + 1u});
    unsigned int count = 0u;
    char *line = names;
    while (*line != '\0')
    {
        const embed_word length = EMBED_CALL(text_set_table.upto, TextSetCfg, .text = line, .set = "\r\n");
        embed_word first = 0u;
        first = (embed_word)EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = line, .at = first,
                                       .size = length, .set = " \t");
        embed_word last = length;
        last = (embed_word)(first + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                                               .text = line + first, .at = last - first, .set = " \t"));
        const embed_word gap = EMBED_CALL(text_set_table.over, TextSetCfg, .text = line + length, .set = "\r\n");
        if ((last > first) && ((last - first) <= QRY_NAME_MAX_LEN))
        {
            line[last] = '\0';
            named[count] = line + first;
            count += 1u;
        }
        line += length + gap;
    }
    const int carried = (count == 0u) || EMBED_CALL(query_count_name_internal.writer_records_import, QueryCountNameCtx,
                                                    .writer = args->writer, .from = args->from, .names = named,
                                                    .count = count, .err_msg = args->err_msg);
    if (count == 0u)
    {
        command_line_message_put(&(MessageCfg){.id = "writer-records.no-records-carried",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"from"},
                                               .values = (const char *const[]){args->from},
                                               .count = 1u});
    }
    g_platform_guard->buf_release((void *)named, g_query_owner);
    g_platform_guard->buf_release(names, g_query_owner);
    return carried;
}
