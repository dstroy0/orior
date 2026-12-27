// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_qry.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/qry.c
//
// Its cases come from the first suite test_qry.
//
// test_qry.c: the suite reads a finished run whole, and then from where a read stopped. A run's bytes open as its
// names, each joined. The suite lists a tree's runs, reads a lesson line, and skips any other line. With no run, a file
// that the suite writes lands whole on the disk
#include "includes/file_defs/qry/qry.h"
#include "includes/file_defs/qry/qry_read.h"
#include "includes/file_defs/qry/writer/qry_member.h"
#include "includes/file_defs/qry/writer/qry_writer_internal.h"
#include "ui/cli/src/runs/qry.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"
// The source compiles here too, under stand-ins. The pool's guard refuses each movable cell where a case says. The
// pause between the looks of a wait for a run takes no time. A case makes a run's shared memory as its writer makes
// pause between the looks of a wait for a run takes no time. A case makes a run's shared memory as its writer makes
// it, in this process, and plays its writer
static int s_movable_refused;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static const CarcerMovableEntry *movable_given(embed_word size, const CellOwner *owner)
{
    return s_movable_refused ? EMBED_NULL : g_platform_guard->movable_buf_alloc(size, owner);
}

static void pause_given(const QueryMillisecondsCtx *args)
{
    (void)args;
}

static const QueryMillisecondsNs s_test_pause = {.pause = pause_given};

#define g_platform_guard s_test_guard
#define query_milliseconds_internal s_test_pause
#include "ui/cli/src/runs/qry.c"
#undef g_platform_guard
#undef query_milliseconds_internal

// a run's bytes begin on a whole word, as qry_record_read takes them
static EMBED_ALIGN(8) unsigned char s_run[4096];

static char s_out[1u << 16u];

// a record of `name` that holds `blob`, written at `time` with `priority`, placed after the `at` bytes of s_run: the
// bytes after it
static unsigned long long record_append(unsigned long long at, const char *name, const char *blob,
                                        unsigned long long time, unsigned int priority)
{
    const unsigned long long name_size = CLI_UNITY_LENGTH(name);
    const unsigned long long blob_size = CLI_UNITY_LENGTH(blob);
    const unsigned long long filled = 24ULL + name_size + blob_size;
    const unsigned long long whole = ((filled + 7ULL) & ~7ULL) + 8ULL;
    unsigned char *const bytes = s_run + at;
    memor.set(&(MemoriaCfg){.dst = bytes, .val = 0, .bytes = whole});
    const unsigned long long fields[4] = {time, blob_size, name_size, priority};
    const unsigned int widths[4] = {8u, 8u, 4u, 4u};
    unsigned int place = 0u;
    for (unsigned int field = 0u; field < 4u; field += 1u)
    {
        for (unsigned int each = 0u; each < widths[field]; each += 1u)
        {
            // a byte of the field, its low eight bits
            bytes[place + each] = (unsigned char)((fields[field] >> (8u * each)) & 0xffu);
        }
        place += widths[field];
    }
    memor.cpy(&(MemoriaCfg){.dst = bytes + 24u, .src = name, .bytes = name_size});
    memor.cpy(&(MemoriaCfg){.dst = bytes + 24u + name_size, .src = blob, .bytes = blob_size});
    const unsigned long long crc = qry_record_crc(bytes, whole - 8ULL);
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        // a byte of the CRC, its low eight bits
        bytes[whole - 8ULL + each] = (unsigned char)((crc >> (8u * each)) & 0xffu);
    }
    return at + whole;
}

// a run of three records, two names: its size
static unsigned long long two_names_written(void)
{
    unsigned long long size = record_append(0ULL, "b.txt", "1", 1ULL, QRY_ORDINARY);
    size = record_append(size, "a.txt", "2", 2ULL, QRY_ORDINARY);
    return record_append(size, "b.txt", "3", 3ULL, QRY_ORDINARY);
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.movable_buf_alloc = movable_given;
    s_movable_refused = 0;
}

void tearDown(void)
{
}

void test_a_runs_names_come_in_the_order_of_their_first_records(void)
{
    const unsigned long long size = two_names_written();
    char names[4][NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_qry_data.member_names, CliQryDataCfg, .data = s_run, .size = size,
                                          .names = names, .capacity = 4u));
    TEST_ASSERT_EQUAL_STRING("b.txt", names[0]);
    TEST_ASSERT_EQUAL_STRING("a.txt", names[1]);
}

void test_a_names_records_are_joined(void)
{
    const unsigned long long size = two_names_written();
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(cli_qry_out.member_join, CliQryOutCfg, .data = s_run, .size = size, .name = "b.txt", .out = &out);
    CLI_TEST_ASSERT_TEXT("13", s_out, out.at);
}

void test_another_names_records_are_joined(void)
{
    const unsigned long long size = two_names_written();
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(cli_qry_out.member_join, CliQryOutCfg, .data = s_run, .size = size, .name = "a.txt", .out = &out);
    CLI_TEST_ASSERT_TEXT("2", s_out, out.at);
}

void test_a_members_joined_size_is_its_blobs_and_a_run_that_is_not_there_is_not_live(void)
{
    char folder[PATH_MAX_LEN];
    char none[PATH_MAX_LEN];
    unsigned long long panicked = 0ULL;
    const unsigned long long size = two_names_written();
    TEST_ASSERT_EQUAL_UINT64(
        2ULL, EMBED_CALL(cli_qry_out.member_size, CliQryOutCfg, .data = s_run, .size = size, .name = "b.txt"));
    TEST_ASSERT_EQUAL_UINT64(
        1ULL, EMBED_CALL(cli_qry_out.member_size, CliQryOutCfg, .data = s_run, .size = size, .name = "a.txt"));
    TEST_ASSERT_EQUAL_UINT64(
        0ULL, EMBED_CALL(cli_qry_out.member_size, CliQryOutCfg, .data = s_run, .size = size, .name = "c.txt"));
    cli_unity_folder("qry_runs", folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "none", .joined = none);
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_qry_path_panicked.existing, CliQryPathPanickedCfg, .path = none, .panicked = &panicked));
    EMBED_CALL(cli_qry_out_root.runs_lose, CliQryOutRootCfg, .root = folder);
}

void test_a_file_written_with_no_run_lands_whole_on_the_disk(void)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    cli_unity_folder("qry_written", folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "written.txt", .joined = path);
    TEST_ASSERT_NULL(qry_member_run());
    TEST_ASSERT_EQUAL_UINT64(0ULL, qry_member_filed(path, "abc", 3ULL));
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, qry_member_written(path, "abc", 3ULL));
    TEST_ASSERT_TRUE(platform_file_read(path, s_out, EMBED_SIZEOF(s_out), &size));
    CLI_TEST_ASSERT_TEXT("abc", s_out, size);
}

void test_a_file_read_with_no_run_is_written_again_in_its_place(void)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    const unsigned char *blob = EMBED_NULL;
    unsigned long long size = 0ULL;
    cli_unity_folder("qry_rewritten", folder);
    cli_unity_file(folder, "rewritten.txt", "abc");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "rewritten.txt", .joined = path);
    TEST_ASSERT_TRUE(qry_member_file_blob(path, &blob, &size));
    CLI_TEST_ASSERT_TEXT("abc", (const char *)blob, size);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, qry_member_written(path, "defg", 4ULL));
    TEST_ASSERT_TRUE(platform_file_read(path, s_out, EMBED_SIZEOF(s_out), &size));
    CLI_TEST_ASSERT_TEXT("defg", s_out, size);
}

void test_a_file_for_a_tool_with_no_run_lands_on_the_disk_and_the_tool_reads_its_path(void)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char read[PATH_MAX_LEN];
    char again[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    cli_unity_folder("qry_tool", folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "tool.cubin", .joined = path);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, qry_member_tool_written(path, "abc", 3ULL, read, EMBED_SIZEOF(read)));
    TEST_ASSERT_EQUAL_STRING(path, read);
    TEST_ASSERT_TRUE(qry_member_tool_path(path, again, EMBED_SIZEOF(again)));
    TEST_ASSERT_EQUAL_STRING(path, again);
    TEST_ASSERT_TRUE(platform_file_read(read, s_out, EMBED_SIZEOF(s_out), &size));
    CLI_TEST_ASSERT_TEXT("abc", s_out, size);
}

void test_a_path_for_a_tool_that_does_not_fit_its_room_is_refused(void)
{
    char read[4];
    TEST_ASSERT_FALSE(qry_member_tool_path("folder/tool.cubin", read, EMBED_SIZEOF(read)));
    TEST_ASSERT_EQUAL_UINT64(0ULL, qry_member_tool_written("folder/tool.cubin", "abc", 3ULL, read, EMBED_SIZEOF(read)));
}

void test_a_stream_reads_back_at_the_path_of_its_qry_a_colon_and_its_name(void)
{
    char folder[PATH_MAX_LEN];
    char qry[PATH_MAX_LEN];
    char stream[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    cli_unity_folder("qry_stream", folder);
    cli_unity_file(folder, "run.qry", "held");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "run.qry", .joined = qry);
    TEST_ASSERT_TRUE(qry_writer_stream_put(qry, "listing", 7u, (const unsigned char *)"abcd", 4ULL));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "run.qry:listing", .joined = stream);
    TEST_ASSERT_TRUE(platform_file_size(stream, &size));
    TEST_ASSERT_EQUAL_UINT64(4ULL, size);
    TEST_ASSERT_TRUE(platform_file_read(stream, s_out, EMBED_SIZEOF(s_out), &size));
    CLI_TEST_ASSERT_TEXT("abcd", s_out, size);
    TEST_ASSERT_TRUE(platform_file_read(qry, s_out, EMBED_SIZEOF(s_out), &size));
    CLI_TEST_ASSERT_TEXT("held", s_out, size);
}

void test_a_stream_whose_write_fails_is_removed_and_the_error_of_the_system_stays(void)
{
    char folder[PATH_MAX_LEN];
    char qry[PATH_MAX_LEN];
    char stream[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    cli_unity_folder("qry_stream_failed", folder);
    cli_unity_file(folder, "run.qry", "held");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "run.qry", .joined = qry);
    // the stream opens, and its write fails: the system reads no bytes at an EMBED_NULL address
    TEST_ASSERT_FALSE(qry_writer_stream_put(qry, "listing", 7u, EMBED_NULL, 16ULL));
    TEST_ASSERT_NOT_EQUAL_INT(0, platform_error_last());
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "run.qry:listing", .joined = stream);
    TEST_ASSERT_FALSE(platform_file_size(stream, &size));
    TEST_ASSERT_TRUE(platform_file_read(qry, s_out, EMBED_SIZEOF(s_out), &size));
    CLI_TEST_ASSERT_TEXT("held", s_out, size);
}

// ---- runs whose writer writes ----

// A run at `path` made in this process's shared memory, as its writer lays it out. The first `size` bytes of s_run are
// its records, each placed in its schedule. The region's whole goes in last, as the writer writes it
static QryShared *shared_made(const char *path, unsigned long long size)
{
    unsigned long long members = 0ULL;
    unsigned long long places = 0ULL;
    unsigned long long run_bytes = 0ULL;
    const unsigned long long whole = qry_shared_positioned(1ULL << 20u, &members, &places, &run_bytes);
    QryShared *const shared = qry_writer_shared_made(path, whole);
    TEST_ASSERT_NOT_NULL(shared);
    const unsigned long long head = (EMBED_SIZEOF(QryShared) + 63ULL) & ~63ULL;
    shared->members = members;
    shared->places = places;
    shared->run_bytes = run_bytes;
    shared->rings_at = head;
    shared->schedule_at = head + (members * EMBED_SIZEOF(QryRing));
    shared->records_at = shared->schedule_at + (((places * 8ULL) + 63ULL) & ~63ULL);
    memor.cpy(&(MemoriaCfg){.dst = qry_shared_records(shared), .src = s_run, .bytes = size});
    unsigned long long at = 0ULL;
    unsigned long long count = 0ULL;
    const QryRecord *record = EMBED_NULL;
    unsigned long long from = 0ULL;
    while (qry_record_read(s_run, size, &at, &record))
    {
        qry_shared_schedule(shared)[count] = from;
        count += 1ULL;
        from = at;
    }
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->scheduled, count);
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->whole, whole);
    return shared;
}

// a path of the case's own folder `folder`, `name` in it, into `path`
static void path_in(const char *folder, const char *name, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
}

// each record that the run gives, named into s_out, a `|` before each
static void record_named(const CliEachRecordCfg *args)
{
    VerbaLinea line = {s_out, EMBED_SIZEOF(s_out), CLI_UNITY_LENGTH(s_out)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put_n(&line, QRY_RECORD_NAME(args->record), args->record->name_length);
    (void)mmgr_line_finish(&line);
}

void test_a_run_whose_writer_writes_is_read_from_its_shared_memory(void)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    cli_unity_folder("qry_live", folder);
    path_in(folder, "live.qry", path);
    const unsigned long long size = two_names_written();
    QryShared *const shared = shared_made(path, size);
    // the run is there, its panic line shut, and then open
    unsigned long long panicked = 1ULL;
    TEST_ASSERT_TRUE(cli_qry_existing(&(CliQryPathPanickedCfg){.path = path, .panicked = &panicked}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, panicked);
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &shared->panicked, 5ULL);
    TEST_ASSERT_TRUE(cli_qry_existing(&(CliQryPathPanickedCfg){.path = path, .panicked = &panicked}));
    TEST_ASSERT_EQUAL_UINT64(5ULL, panicked);
    TEST_ASSERT_TRUE(cli_qry_ready(&(CliQryPathPanickedCfg){.path = path, .panicked = &panicked}));
    // a name's records joined, and each record named from where a read stopped
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    TEST_ASSERT_TRUE(
        cli_qry_joined_bytes(&(CliQryPathOutCfg){.path = path, .name = "b.txt", .out = &out, .err_msg = &err_msg}));
    CLI_TEST_ASSERT_TEXT("13", s_out, out.at);
    s_out[0] = '\0';
    unsigned long long next = 0ULL;
    unsigned long long rest = 1ULL;
    TEST_ASSERT_TRUE(cli_qry_records(&(CliQryPathFromEachCfg){
        .path = path, .from = 1ULL, .sequence = 0ULL, .each = record_named, .next = &next, .rest = &rest}));
    TEST_ASSERT_EQUAL_STRING("|a.txt|b.txt", s_out);
    TEST_ASSERT_EQUAL_UINT64(3ULL, next);
    TEST_ASSERT_EQUAL_UINT64(0ULL, rest);
    // a writer that stopped lets its view go, and the run then reads from its file, which is not there
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &shared->stop, 1u);
    TEST_ASSERT_FALSE(cli_qry_existing(&(CliQryPathPanickedCfg){.path = path, .panicked = &panicked}));
    out.at = 0ULL;
    TEST_ASSERT_FALSE(
        cli_qry_joined_bytes(&(CliQryPathOutCfg){.path = path, .name = "b.txt", .out = &out, .err_msg = &err_msg}));
    qry_writer_shared_released(shared);
    // a run that never comes is no run once the wait is over
    TEST_ASSERT_FALSE(cli_qry_ready(&(CliQryPathPanickedCfg){.path = path, .panicked = &panicked}));
}

void test_the_views_grow_as_more_runs_write_at_once_and_let_go_of_those_that_stopped(void)
{
    char folder[PATH_MAX_LEN];
    cli_unity_folder("qry_views", folder);
    // Four runs viewed at once fill the first views. The writer's own map of each goes, and the view stays, as its run
    // still writes
    char paths[5][PATH_MAX_LEN];
    unsigned long long panicked = 0ULL;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        char name[16];
        VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&named, "run");
        mmgr_line_decimal(&named, at, 1u);
        (void)mmgr_line_finish(&named);
        path_in(folder, name, paths[at]);
        QryShared *const shared = shared_made(paths[at], 0ULL);
        TEST_ASSERT_TRUE(cli_qry_existing(&(CliQryPathPanickedCfg){.path = paths[at], .panicked = &panicked}));
        qry_writer_shared_released(shared);
    }
    // a fifth path grows the views, and its run is not there; then the cell of more views refused
    path_in(folder, "none", paths[4]);
    TEST_ASSERT_FALSE(cli_qry_existing(&(CliQryPathPanickedCfg){.path = paths[4], .panicked = &panicked}));
    TEST_ASSERT_EQUAL_UINT(8u, s_views_capacity);
    // each view's writer stops, and the next look lets every one of them go
    for (unsigned int at = 0u; at < s_views_capacity; at += 1u)
    {
        CliView view;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_views, .offset = (embed_word)at * EMBED_SIZEOF(view), .dst = &view, .bytes = EMBED_SIZEOF(view)});
        if (view.run != EMBED_NULL)
        {
            EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &view.run->stop, 1u);
        }
    }
    TEST_ASSERT_FALSE(cli_qry_existing(&(CliQryPathPanickedCfg){.path = paths[0], .panicked = &panicked}));
}

void test_a_view_with_no_room_or_of_a_path_past_its_room_is_none(void)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    cli_unity_folder("qry_no_room", folder);
    path_in(folder, "live.qry", path);
    // the views' cell refused with every view in use: a run is there but gets no view
    QryShared *const shared = shared_made(path, 0ULL);
    const CarcerMovableEntry *const views = s_views;
    const unsigned int capacity = s_views_capacity;
    s_views = EMBED_NULL;
    s_views_capacity = 0u;
    s_movable_refused = 1;
    unsigned long long panicked = 0ULL;
    TEST_ASSERT_FALSE(cli_qry_existing(&(CliQryPathPanickedCfg){.path = path, .panicked = &panicked}));
    s_movable_refused = 0;
    s_views = views;
    s_views_capacity = capacity;
    // a path past the room of a view's, whose run is there
    static char s_long[PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'q', .bytes = EMBED_SIZEOF(s_long) - 1u});
    qry_writer_shared_released(shared);
    QryShared *const long_run = shared_made(s_long, 0ULL);
    TEST_ASSERT_FALSE(cli_qry_existing(&(CliQryPathPanickedCfg){.path = s_long, .panicked = &panicked}));
    qry_writer_shared_released(long_run);
}

void test_a_window_appends_to_a_run_whose_writer_writes_and_stops_it(void)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char other[PATH_MAX_LEN];
    char why[512];
    cli_unity_folder("qry_append", folder);
    path_in(folder, "one.qry", path);
    path_in(folder, "two.qry", other);
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // a record of a priority past ordinary, and a run that no writer writes
    TEST_ASSERT_FALSE(cli_qry_append(&(CliQryPathCfg){
        .path = path, .name = "a", .bytes = "x", .size = 1ULL, .priority = QRY_ORDINARY + 1u, .err_msg = &err_msg}));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("priority", why);
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(cli_qry_append(&(CliQryPathCfg){
        .path = path, .name = "a", .bytes = "x", .size = 1ULL, .priority = QRY_ORDINARY, .err_msg = &err_msg}));
    static char s_long[PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'q', .bytes = EMBED_SIZEOF(s_long) - 1u});
    TEST_ASSERT_FALSE(cli_qry_append(&(CliQryPathCfg){
        .path = s_long, .name = "a", .bytes = "x", .size = 1ULL, .priority = QRY_ORDINARY, .err_msg = &err_msg}));
    // the window joins the run, appends, and appends again as a member; a name the run takes no record of
    QryShared *const shared = shared_made(path, 0ULL);
    TEST_ASSERT_TRUE(cli_qry_append(&(CliQryPathCfg){
        .path = path, .name = "a", .bytes = "x", .size = 1ULL, .priority = QRY_ORDINARY, .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(cli_qry_append(&(CliQryPathCfg){
        .path = path, .name = "a", .bytes = "y", .size = 1ULL, .priority = QRY_ORDINARY, .err_msg = &err_msg}));
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(cli_qry_append(&(CliQryPathCfg){
        .path = path, .name = "", .bytes = "z", .size = 1ULL, .priority = QRY_ORDINARY, .err_msg = &err_msg}));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("record", why);
    // the case takes what the window passed, as the writer does, and the window parts for another run, not there
    QryRing *const ring = qry_shared_ring(shared, 0ULL);
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &ring->head,
               EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &ring->tail));
    TEST_ASSERT_FALSE(cli_qry_append(&(CliQryPathCfg){
        .path = other, .name = "a", .bytes = "x", .size = 1ULL, .priority = QRY_ORDINARY, .err_msg = &err_msg}));
    // the window stops the run, and then finds no writer of it
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    TEST_ASSERT_TRUE(cli_qry_stop(&(CliQryPathOutCfg){.path = path, .out = &out, .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &shared->stop));
    qry_writer_shared_released(shared);
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(cli_qry_stop(&(CliQryPathOutCfg){.path = path, .out = &out, .err_msg = &err_msg}));
    // a stop while the window is a member parts first
    QryShared *const again = shared_made(other, 0ULL);
    TEST_ASSERT_TRUE(cli_qry_append(&(CliQryPathCfg){
        .path = other, .name = "a", .bytes = "x", .size = 1ULL, .priority = QRY_ORDINARY, .err_msg = &err_msg}));
    QryRing *const again_ring = qry_shared_ring(again, 0ULL);
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, &again_ring->head,
               EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &again_ring->tail));
    TEST_ASSERT_TRUE(cli_qry_stop(&(CliQryPathOutCfg){.path = other, .out = &out, .err_msg = &err_msg}));
    qry_writer_shared_released(again);
}

void test_a_run_read_from_its_file_says_where_its_records_stop(void)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char why[512];
    cli_unity_folder("qry_file", folder);
    path_in(folder, "done.qry", path);
    // a file that ends inside its last record reads as far as its whole records
    const unsigned long long size = two_names_written();
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = (const char *)s_run, .size = size - 3ULL));
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    TEST_ASSERT_FALSE(
        cli_qry_joined_bytes(&(CliQryPathOutCfg){.path = path, .name = "b.txt", .out = &out, .err_msg = &err_msg}));
    CLI_TEST_ASSERT_TEXT("1", s_out, out.at);
    s_out[0] = '\0';
    unsigned long long next = 0ULL;
    unsigned long long rest = 0ULL;
    TEST_ASSERT_FALSE(cli_qry_records(&(CliQryPathFromEachCfg){
        .path = path, .from = 0ULL, .sequence = 0ULL, .each = record_named, .next = &next, .rest = &rest}));
    TEST_ASSERT_EQUAL_STRING("|b.txt|a.txt", s_out);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, rest);
    // a whole file reads whole
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = (const char *)s_run, .size = size));
    out.at = 0ULL;
    TEST_ASSERT_TRUE(
        cli_qry_joined_bytes(&(CliQryPathOutCfg){.path = path, .name = "b.txt", .out = &out, .err_msg = &err_msg}));
    CLI_TEST_ASSERT_TEXT("13", s_out, out.at);
    // the records of a whole file leave nothing, and a file that is not there gives none
    s_out[0] = '\0';
    TEST_ASSERT_FALSE(cli_qry_records(&(CliQryPathFromEachCfg){
        .path = path, .from = 0ULL, .sequence = 0ULL, .each = record_named, .next = &next, .rest = &rest}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, rest);
    char gone[PATH_MAX_LEN];
    path_in(folder, "gone.qry", gone);
    TEST_ASSERT_FALSE(cli_qry_records(&(CliQryPathFromEachCfg){
        .path = gone, .from = 0ULL, .sequence = 0ULL, .each = record_named, .next = &next, .rest = &rest}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, next);
    // a name of another length matches no record
    TEST_ASSERT_EQUAL_UINT64(
        0ULL, EMBED_CALL(cli_qry_out.member_size, CliQryOutCfg, .data = s_run, .size = size, .name = "longer.txt"));
    // the list takes no name past its room
    char names[1][NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(cli_qry_data.member_names, CliQryDataCfg, .data = s_run, .size = size,
                                          .names = names, .capacity = 1u));
}
