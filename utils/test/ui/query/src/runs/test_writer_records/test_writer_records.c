// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_writer_records.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/runs/writer_records.c
//
// Stand-ins take this process's membership of a run and the member's calls into the run's ring. The ring is records
// that the case puts, each with its CRC. A finished .qry is a file of such records that the tree's own reader maps.
// The pool's guard refuses its cells in turn where a case asks
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/file_defs/qry/qry_read.h"
#include "includes/file_defs/qry/writer/qry_member.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the steps taken, each a word after a space
static char s_calls[2048];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// The run's ring: records end to end, each on a whole word. Then whether this process is a member. Then whether the
// ring's gather fails once with records that came between. Last, whether the file blob is there, and the name that the
// append does not take
static unsigned long long s_ring_words[1024];
static unsigned long long s_ring_size;
static int s_member;
static int s_gather_moves;
static int s_file_blob;
static const char *s_append_refused;

// the record of `name` and `blob` put at the end of the `size` bytes at `bytes`
static void record_put(unsigned char *bytes, unsigned long long *size, const char *name, const char *blob)
{
    const unsigned int name_length = (unsigned int)CLI_UNITY_LENGTH(name);
    const unsigned long long blob_length = CLI_UNITY_LENGTH(blob);
    const unsigned long long total = QRY_RECORD_BYTES(name_length, blob_length);
    unsigned char *const at = bytes + *size;
    const QryRecord head = {0ULL, blob_length, name_length, QRY_ORDINARY};
    memor.set(&(MemoriaCfg){.dst = at, .val = 0, .bytes = (embed_word)total});
    memor.cpy(&(MemoriaCfg){.dst = at, .src = &head, .bytes = EMBED_SIZEOF(head)});
    memor.cpy(&(MemoriaCfg){.dst = at + EMBED_SIZEOF(head), .src = name, .bytes = name_length});
    memor.cpy(
        &(MemoriaCfg){.dst = at + EMBED_SIZEOF(head) + name_length, .src = blob, .bytes = (embed_word)blob_length});
    const unsigned long long crc = qry_record_crc(at, total - 8ULL);
    memor.cpy(&(MemoriaCfg){.dst = at + total - 8ULL, .src = &crc, .bytes = 8u});
    *size += total;
}

// a record of the ring
static void ring_put(const char *name, const char *blob)
{
    record_put((unsigned char *)s_ring_words, &s_ring_size, name, blob);
}

// whether the record's name is `name`
static int named_as(const QryRecord *record, const char *name)
{
    return (record->name_length == CLI_UNITY_LENGTH(name)) &&
           (memor.cmp(&(MemoriaCfg){.src = QRY_RECORD_NAME(record), .other = name, .bytes = record->name_length}) == 0);
}

static int member_given(const QueryCountNameCtx *args)
{
    (void)args;
    return s_member;
}

static int member_blob_given(const char *name, const unsigned char **blob, unsigned long long *size,
                             unsigned long long *place)
{
    (void)place;
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    int found = 0;
    while (qry_record_read((const unsigned char *)s_ring_words, s_ring_size, &at, &record))
    {
        if (named_as(record, name))
        {
            *blob = QRY_RECORD_BLOB(record);
            *size = record->blob_length;
            found = 1;
        }
    }
    return found;
}

static unsigned long long member_gathered_given(const char *name, unsigned char *gathered, unsigned long long room)
{
    called("gather");
    if (s_gather_moves)
    {
        s_gather_moves = 0;
        return QRY_MEMBER_UNREAD;
    }
    unsigned long long at = 0ULL;
    unsigned long long put = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while (qry_record_read((const unsigned char *)s_ring_words, s_ring_size, &at, &record))
    {
        if (named_as(record, name))
        {
            if ((put + record->blob_length) > room)
            {
                return QRY_MEMBER_UNREAD;
            }
            memor.cpy(&(MemoriaCfg){
                .dst = gathered + put, .src = QRY_RECORD_BLOB(record), .bytes = (embed_word)record->blob_length});
            put += record->blob_length;
        }
    }
    return put;
}

static int member_read_given(unsigned long long *at, const QryRecord **record)
{
    return qry_record_read((const unsigned char *)s_ring_words, s_ring_size, at, record);
}

static int member_file_blob_given(const char *path, const unsigned char **blob, unsigned long long *size)
{
    (void)path;
    *blob = (const unsigned char *)"file";
    *size = 4ULL;
    return s_file_blob;
}

static unsigned long long member_append_given(const char *name, const void *blob, unsigned long long blob_length,
                                              unsigned int priority)
{
    (void)blob;
    (void)priority;
    called(name);
    const int refused = (s_append_refused != EMBED_NULL) &&
                        cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_append_refused, .cap = 64u});
    return refused ? 0ULL : (blob_length + 1ULL);
}

static unsigned long long member_settled_given(void)
{
    called("settled");
    return 0ULL;
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses its s_refused_cell'th cell, counted from 1, 0 for none. The persistent
// and the temporary cells count together
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static unsigned int s_refused_cell;
static unsigned int s_cells;

static void *persistent_counted(embed_word size, const CellOwner *owner)
{
    s_cells += 1u;
    return (s_cells == s_refused_cell) ? EMBED_NULL : pool_guard()->persistent_buf_alloc(size, owner);
}

static void *temporary_counted(embed_word size, const CellOwner *owner)
{
    s_cells += 1u;
    return (s_cells == s_refused_cell) ? EMBED_NULL : pool_guard()->temporary_buf_alloc(size, owner);
}

static const QueryCountNameNs s_test_names = {.writer_is_member = member_given,
                                              .writer_records_import = query_writer_records_import};

// the source compiled here, with the test's membership, member calls and guard
#define g_platform_guard s_test_guard
#define query_count_name_internal s_test_names
#define qry_member_blob member_blob_given
#define qry_member_gathered member_gathered_given
#define qry_member_read member_read_given
#define qry_member_file_blob member_file_blob_given
#define qry_member_append member_append_given
#define qry_member_settled member_settled_given
#include "includes/develop/runs/writer_records.c"
#undef g_platform_guard
#undef query_count_name_internal
#undef qry_member_blob
#undef qry_member_gathered
#undef qry_member_read
#undef qry_member_file_blob
#undef qry_member_append
#undef qry_member_settled

// the case's folder, its finished .qry and its writer, and why a call failed
static char s_folder[QUERY_PATH_MAX_LEN];
static QueryWriter s_writer;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

void setUp(void)
{
    cli_unity_begun();
    s_calls[0] = '\0';
    s_ring_size = 0ULL;
    s_member = 0;
    s_gather_moves = 0;
    s_file_blob = 1;
    s_append_refused = EMBED_NULL;
    s_guard = *pool_guard();
    s_guard.persistent_buf_alloc = persistent_counted;
    s_guard.temporary_buf_alloc = temporary_counted;
    s_refused_cell = 0u;
    s_cells = 0u;
    cli_unity_folder("writer_records", s_folder);
    memor.set(&(MemoriaCfg){.dst = &s_writer, .val = 0, .bytes = EMBED_SIZEOF(s_writer)});
    VerbaLinea line = {s_writer.qry, EMBED_SIZEOF(s_writer.qry), 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/query1-a.qry");
    (void)mmgr_line_finish(&line);
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void tearDown(void)
{
    // the record that the latest read keeps until the next
    pool_guard()->buf_release(s_read, g_query_owner);
    s_read = EMBED_NULL;
    cli_unity_pool_emptied();
}

// the finished .qry written with the ring's records, and `tail` bytes of no record after them
static void qry_written(unsigned long long tail)
{
    static const unsigned char s_tail[16] = {1u, 2u, 3u};
    static unsigned char s_bytes[EMBED_SIZEOF(s_ring_words) + EMBED_SIZEOF(s_tail)];
    memor.cpy(&(MemoriaCfg){.dst = s_bytes, .src = s_ring_words, .bytes = (embed_word)s_ring_size});
    memor.cpy(&(MemoriaCfg){.dst = s_bytes + s_ring_size, .src = s_tail, .bytes = (embed_word)tail});
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_writer.qry,
                                .bytes = s_bytes, .size = s_ring_size + tail));
}

// the latest record of `name` read: whether there is one, its blob into `blob`
static int latest_of(const char *name, char *blob)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    const int found = query_writer_latest(
        &(QueryCountNameCtx){.writer = &s_writer, .name = name, .bytes_u8s = &bytes, .size_pointer = &size});
    blob[0] = '\0';
    if (found)
    {
        memor.cpy(&(MemoriaCfg){.dst = blob, .src = bytes, .bytes = (embed_word)size});
        blob[size] = '\0';
    }
    return found;
}

void test_the_latest_record_of_a_name_is_read_from_the_finished_qry(void)
{
    char blob[64];
    ring_put("a", "one");
    ring_put("ab", "other");
    ring_put("a", "two");
    ring_put("empty", "");
    qry_written(0ULL);
    TEST_ASSERT_TRUE(latest_of("a", blob));
    TEST_ASSERT_EQUAL_STRING("two", blob);
    TEST_ASSERT_TRUE(latest_of("empty", blob));
    TEST_ASSERT_EQUAL_STRING("", blob);
    TEST_ASSERT_FALSE(latest_of("none", blob));
    s_refused_cell = s_cells + 1u;
    TEST_ASSERT_FALSE(latest_of("a", blob));
}

void test_the_latest_record_of_a_name_is_the_members_while_it_is_one(void)
{
    char blob[64];
    s_member = 1;
    ring_put("a", "ring");
    TEST_ASSERT_TRUE(latest_of("a", blob));
    TEST_ASSERT_EQUAL_STRING("ring", blob);
    TEST_ASSERT_FALSE(latest_of("b", blob));
}

void test_no_finished_qry_gives_no_record(void)
{
    char blob[64];
    char joined[64];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
    unsigned long long size = 0ULL;
    TEST_ASSERT_FALSE(latest_of("a", blob));
    TEST_ASSERT_FALSE(query_writer_read(&(QueryCountNameCtx){.writer = &s_writer, .name = "a", .joined = &line}));
    TEST_ASSERT_NULL(
        query_writer_read_alloc(&(QueryCountNameCtx){.writer = &s_writer, .name = "a", .size_pointer = &size}));
}

// every record of `name` joined into `joined` of `capacity` bytes: whether they were
static int joined_of(const char *name, char *joined, unsigned long long capacity)
{
    VerbaLinea line = {joined, capacity, 0ULL};
    const int read = query_writer_read(&(QueryCountNameCtx){.writer = &s_writer, .name = name, .joined = &line});
    (void)mmgr_line_finish(&line);
    return read;
}

void test_every_record_of_a_name_is_joined_in_the_order_written(void)
{
    char joined[64];
    ring_put("a", "one,");
    ring_put("b", "x");
    ring_put("a", "two");
    qry_written(0ULL);
    TEST_ASSERT_TRUE(joined_of("a", joined, EMBED_SIZEOF(joined)));
    TEST_ASSERT_EQUAL_STRING("one,two", joined);
    TEST_ASSERT_FALSE(joined_of("none", joined, EMBED_SIZEOF(joined)));
    TEST_ASSERT_FALSE(joined_of("a", joined, 4u));
    s_member = 1;
    TEST_ASSERT_TRUE(joined_of("a", joined, EMBED_SIZEOF(joined)));
    TEST_ASSERT_EQUAL_STRING("one,two", joined);
    TEST_ASSERT_FALSE(joined_of("none", joined, EMBED_SIZEOF(joined)));
    TEST_ASSERT_FALSE(joined_of("a", joined, 4u));
}

// every record of `name` joined into a cell: the cell, its size into `size`
static char *alloc_of(const char *name, unsigned long long *size)
{
    return query_writer_read_alloc(&(QueryCountNameCtx){.writer = &s_writer, .name = name, .size_pointer = size});
}

void test_every_record_of_a_name_is_joined_into_a_cell_of_its_size(void)
{
    unsigned long long size = 0ULL;
    ring_put("a", "one,");
    ring_put("b", "x");
    ring_put("a", "two");
    qry_written(0ULL);
    char *joined = alloc_of("a", &size);
    TEST_ASSERT_EQUAL_STRING("one,two", joined);
    TEST_ASSERT_EQUAL_UINT64(7ULL, size);
    pool_guard()->buf_release(joined, g_query_owner);
    TEST_ASSERT_NULL(alloc_of("none", &size));
    s_refused_cell = s_cells + 1u;
    TEST_ASSERT_NULL(alloc_of("a", &size));
}

void test_a_members_records_of_a_name_are_gathered_again_where_more_came(void)
{
    unsigned long long size = 0ULL;
    s_member = 1;
    ring_put("a", "one,");
    ring_put("a", "two");
    s_gather_moves = 1;
    char *joined = alloc_of("a", &size);
    TEST_ASSERT_EQUAL_STRING("one,two", joined);
    TEST_ASSERT_EQUAL_STRING(" gather gather", s_calls);
    pool_guard()->buf_release(joined, g_query_owner);
    TEST_ASSERT_NULL(alloc_of("none", &size));
    s_refused_cell = s_cells + 1u;
    TEST_ASSERT_NULL(alloc_of("a", &size));
}

void test_a_file_as_the_run_stores_it_is_the_members_alone(void)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    const QueryCountNameCtx current = {.path = "x", .bytes_u8s = &bytes, .size_pointer = &size};
    TEST_ASSERT_FALSE(query_writer_current(&current));
    s_member = 1;
    TEST_ASSERT_TRUE(query_writer_current(&current));
    TEST_ASSERT_EQUAL_UINT64(4ULL, size);
    s_file_blob = 0;
    TEST_ASSERT_FALSE(query_writer_current(&current));
}

// the records of `count` `names` carried from the finished .qry: whether they were
static int imported(const char *const *names, unsigned int count)
{
    s_err.at = 0ULL;
    return query_writer_records_import(
        &(QueryCountNameCtx){.from = s_writer.qry, .names = names, .count = count, .err_msg = &s_err});
}

// `text` after the case's folder and the .qry's name
static const char *about_qry(const char *text)
{
    static char s_text[QUERY_PATH_MAX_LEN + 64u];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_put(&line, text);
    mmgr_line_put(&line, s_writer.qry);
    (void)mmgr_line_finish(&line);
    return s_text;
}

// the case's .qry with `text` after it
static const char *after_qry(const char *text)
{
    static char s_text[QUERY_PATH_MAX_LEN + 64u];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_put(&line, s_writer.qry);
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
    return s_text;
}

void test_the_latest_record_of_each_name_is_carried_from_a_finished_qry(void)
{
    ring_put("a", "one");
    ring_put("b", "x");
    ring_put("a", "two");
    ring_put("c", "y");
    qry_written(0ULL);
    s_member = 1;
    static const char *const s_names[2] = {"a", "b"};
    TEST_ASSERT_TRUE(imported(s_names, 2u));
    TEST_ASSERT_EQUAL_STRING(about_qry("2 records carried from "), why_read());
    TEST_ASSERT_EQUAL_STRING(" a b settled", s_calls);
    s_calls[0] = '\0';
    s_append_refused = "c";
    TEST_ASSERT_TRUE(imported(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(about_qry("2 records carried from "), why_read());
    TEST_ASSERT_EQUAL_STRING(" a b c settled", s_calls);
}

void test_a_qry_with_none_of_the_names_carries_nothing(void)
{
    ring_put("a", "one");
    qry_written(0ULL);
    s_member = 1;
    static const char *const s_names[1] = {"z"};
    TEST_ASSERT_TRUE(imported(s_names, 1u));
    TEST_ASSERT_EQUAL_STRING(about_qry("0 records carried from "), why_read());
}

void test_records_are_carried_only_into_a_run_this_process_is_a_member_of(void)
{
    TEST_ASSERT_FALSE(imported(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("records import: this process is a member of no run", why_read());
    s_member = 1;
    TEST_ASSERT_FALSE(imported(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(after_qry(" could not be read whole"), why_read());
}

void test_a_qry_not_read_whole_carries_nothing(void)
{
    ring_put("a", "one");
    s_member = 1;
    // bytes after the last record that are no record
    qry_written(16ULL);
    TEST_ASSERT_FALSE(imported(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(after_qry(" could not be read whole"), why_read());
    TEST_ASSERT_EQUAL_STRING(" settled", s_calls);
    // the cell of the latest records refused
    qry_written(0ULL);
    s_refused_cell = s_cells + 1u;
    TEST_ASSERT_FALSE(imported(EMBED_NULL, 0u));
}

// the names of `list` carried from the finished .qry: whether they were
static int list_imported(const char *list)
{
    s_err.at = 0ULL;
    return query_writer_records_import_list(
        &(QueryFromWriterCtx){.from = s_writer.qry, .writer = &s_writer, .err_msg = &s_err, .list_entries = list});
}

void test_the_names_of_a_list_are_carried_each_trimmed(void)
{
    ring_put("a", "one");
    ring_put("b c", "two");
    ring_put("d", "three");
    qry_written(0ULL);
    s_member = 1;
    static char s_list[400];
    VerbaLinea line = {s_list, EMBED_SIZEOF(s_list), 0ULL};
    mmgr_line_put(&line, "  a \r\n\n\t b c\t\r\n   \n");
    // a name past a record's room names none
    for (unsigned int at = 0u; at < (QRY_NAME_MAX_LEN + 1u); at += 1u)
    {
        mmgr_line_ch(&line, 'n');
    }
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(list_imported(s_list));
    TEST_ASSERT_EQUAL_STRING(" a b c settled", s_calls);
}

void test_a_list_that_names_nothing_carries_nothing(void)
{
    TEST_ASSERT_TRUE(list_imported(" \n\t\r\n"));
    TEST_ASSERT_EQUAL_STRING(about_qry("no records carried from "), why_read());
    TEST_ASSERT_TRUE(list_imported(""));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_list_whose_cells_are_refused_carries_nothing(void)
{
    for (unsigned int at = 1u; at <= 2u; at += 1u)
    {
        s_cells = 0u;
        s_refused_cell = at;
        TEST_ASSERT_FALSE(list_imported("a\nb"));
        TEST_ASSERT_EQUAL_STRING("the names carried could not be stored", why_read());
    }
}
