// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_sweep.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/runs/sweep.c
//
// A real sweep writes gigabytes and times them. Here stand-ins take the place of the run's writer, its clock and the
// files that the entries work in. Stand-ins also take the place of the run's start and end, its runs and records, and
// the pool's cells. The clock steps the same span each read, and so each entry's time is exact. The tree is a folder of
// the case, and the host's header lands there
#include "includes/file_defs/qry/writer/qry_writer_internal.h"
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "includes/develop/runs/retention_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// each call that the parts took and each line that the context printed, after a `|`
static char s_said[8192];

static void said(const char *word)
{
    VerbaLinea line = {s_said, sizeof(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

static void line_printed(const EachLineSizeCfg *args)
{
    VerbaLinea line = {s_said, sizeof(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put_n(&line, args->line, args->size);
    (void)mmgr_line_finish(&line);
}

// the run's clock, a span further on at each read
static unsigned long long s_clock;

static unsigned long long clock_given(void)
{
    s_clock += 1000ULL;
    return s_clock;
}

// the blob that the run appended last, and its size
static unsigned char s_appended[1024];
static unsigned long long s_appended_size;

static unsigned long long append_given(const char *name, const void *blob, unsigned long long blob_length,
                                       unsigned int priority)
{
    TEST_ASSERT_EQUAL_STRING("sweep", name);
    TEST_ASSERT_EQUAL_UINT(QRY_CRITICAL, priority);
    TEST_ASSERT_TRUE(blob_length <= sizeof(s_appended));
    memor.cpy(&(MemoriaCfg){.dst = s_appended, .src = blob, .bytes = blob_length});
    s_appended_size = blob_length;
    return blob_length;
}

// the region: its whole size, and whether the writer makes it, in a cell of the case
static unsigned long long s_region_whole;
static int s_region_made;
static unsigned char s_region[4u * 4096u];

static unsigned long long positioned_given(unsigned long long requested, unsigned long long *members,
                                           unsigned long long *places, unsigned long long *run_bytes)
{
    (void)requested;
    (void)members;
    (void)places;
    (void)run_bytes;
    return s_region_whole;
}

static QryShared *shared_made_given(const char *path, unsigned long long bytes)
{
    (void)path;
    TEST_ASSERT_EQUAL_UINT64(s_region_whole, bytes);
    return s_region_made ? (QryShared *)(void *)s_region : NULL;
}

static void shared_released_given(QryShared *shared)
{
    TEST_ASSERT_EQUAL_PTR(s_region, shared);
    said("released");
}

// the written file: whether it opens, the put that fails, 0 for none, and whether it closes
static int s_file_opens;
static unsigned int s_put_fails;
static unsigned int s_puts;
static int s_file_closes;

static long long file_made_given(const char *path)
{
    (void)path;
    return s_file_opens ? 3LL : -1LL;
}

static int file_put_given(long long file, const unsigned char *bytes, unsigned long long size)
{
    (void)bytes;
    (void)size;
    TEST_ASSERT_EQUAL_INT64(3LL, file);
    s_puts += 1u;
    return s_puts != s_put_fails;
}

static int file_closed_given(long long file)
{
    TEST_ASSERT_EQUAL_INT64(3LL, file);
    said("closed");
    return s_file_closes;
}

static int file_removed_given(const char *path)
{
    (void)path;
    said("removed");
    return 1;
}

// the mapped file: whether it maps, and its bytes, 8 of them or, where `s_maps_long`, 128 KiB of ones
static int s_maps;
static int s_maps_long;
static const unsigned char s_mapped[8] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u};
static unsigned char s_mapped_long[128u << 10u];
static unsigned int s_unmaps;

static const unsigned char *mapped_given(const char *path, unsigned long long *size)
{
    (void)path;
    *size = s_maps_long ? sizeof(s_mapped_long) : sizeof(s_mapped);
    if (!s_maps)
    {
        return NULL;
    }
    return s_maps_long ? s_mapped_long : s_mapped;
}

static void unmapped_given(const unsigned char *bytes, unsigned long long size)
{
    TEST_ASSERT_EQUAL_PTR(s_maps_long ? s_mapped_long : s_mapped, bytes);
    TEST_ASSERT_EQUAL_UINT64(s_maps_long ? sizeof(s_mapped_long) : sizeof(s_mapped), size);
    s_unmaps += 1u;
}

// The slice's scratch file never reaches the disk, and its write answers `s_scratch_written`. The stand-in writes any
// other file to the disk
static int s_scratch_written;
static const char *s_scratch_path;

static int file_write_given(const QueryPathBytesSizeCtx *args)
{
    if ((s_scratch_path != NULL) &&
        cellul.eq(&(CatenaFinitaCfg){.src = args->path, .other = s_scratch_path, .cap = QUERY_PATH_MAX_LEN}))
    {
        return s_scratch_written;
    }
    return EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = args->path,
                      .bytes = args->bytes, .size = args->size);
}

// the moment the sweeps' run last changed, and whether it reads
static int s_modify_reads;
static unsigned long long s_modified;

static int remove_given(const QueryPathSecondsCtx *args)
{
    (void)args;
    said("scratch-removed");
    return 1;
}

static int modify_given(const QueryPathSecondsCtx *args)
{
    *args->seconds = s_modified;
    return s_modify_reads;
}

// the hours between sweeps that the environment sets, NULL for none
static const char *s_hours;

static int environment_read_given(const QueryNameValueCtx *args)
{
    TEST_ASSERT_EQUAL_STRING("QRY_SWEEP_HOURS", args->name);
    if (s_hours == NULL)
    {
        return 0;
    }
    VerbaLinea line = {args->value_out, args->capacity, 0ULL};
    mmgr_line_put(&line, s_hours);
    (void)mmgr_line_finish(&line);
    return 1;
}

// whether the run starts and ends, and why it does not start
static int s_run_starts;
static int s_run_ends;
static const char *s_start_why;

static int context_start_given(const QueryLoopsContextRunCfg *args)
{
    said("started");
    if (!s_run_starts)
    {
        mmgr_line_put(args->err_msg, s_start_why);
    }
    return s_run_starts;
}

static int context_end_given(const QueryLoopsContextRunCfg *args)
{
    (void)args;
    said("ended");
    return s_run_ends;
}

// The recorded sweeps: their count, and each one's record `sweep`. A run with no record has size 0
static unsigned int s_run_count;
// a record's bytes: the 17 entries' 3 rounds, a word each. An assert below checks it against the source's sizes
#define SWEEP_RECORD_BYTES (17u * 3u * 8u)
static unsigned char s_records[6][SWEEP_RECORD_BYTES];
static unsigned long long s_record_sizes[6];

static int runs_alloc_given(const QueryFolderRunsCtx *args)
{
    args->runs->count = s_run_count;
    args->runs->number = NULL;
    args->runs->path = NULL;
    if (s_run_count == 0u)
    {
        return 0;
    }
    args->runs->number = g_platform_guard->persistent_buf_alloc(s_run_count * 8ULL, g_query_owner);
    args->runs->path = g_platform_guard->persistent_buf_alloc(s_run_count * QUERY_PATH_MAX_LEN, g_query_owner);
    for (unsigned int at = 0u; at < s_run_count; at += 1u)
    {
        args->runs->number[at] = at;
        // the run's place as its path, one digit
        args->runs->path[at][0] = (char)('0' + at);
        args->runs->path[at][1] = '\0';
    }
    return 1;
}

static void writer_get_given(const QueryRetentionOwnCtx *args)
{
    memor.cpy(&(MemoriaCfg){.dst = args->writer->qry, .src = args->qry, .bytes = 2u});
}

static int writer_latest_given(const QueryCountNameCtx *args)
{
    TEST_ASSERT_EQUAL_STRING("sweep", args->name);
    const unsigned int at = (unsigned int)(args->writer->qry[0] - '0');
    *args->bytes_u8s = s_records[at];
    *args->size_pointer = s_record_sizes[at];
    return s_record_sizes[at] != 0ULL;
}

// the pool's cells, the one the sweep takes at count `s_refused` refused, none where it is 0. The persistent and the
// temporary cells count together
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *persistent_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->persistent_buf_alloc(size, owner);
}

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const QueryLoopsContextRunNs s_test_context = {.context_start = context_start_given,
                                                      .context_end = context_end_given};
static const QueryFolderRunsNs s_test_runs = {.runs_alloc = runs_alloc_given};
static const QueryRetentionOwnNs s_test_own = {.writer_get = writer_get_given};
static const QueryCountNameNs s_test_count = {.writer_latest = writer_latest_given};
static const QueryPathBytesSizeNs s_test_bytes = {.file_write = file_write_given};
static const QueryPathSecondsNs s_test_seconds = {.remove = remove_given, .modify = modify_given};
static const QueryNameValueNs s_test_value = {.environment_read = environment_read_given};

#define qry_member_clock clock_given
#define qry_member_append append_given
#define qry_shared_positioned positioned_given
#define qry_writer_shared_made shared_made_given
#define qry_writer_shared_released shared_released_given
#define platform_file_made file_made_given
#define platform_file_put file_put_given
#define platform_file_closed file_closed_given
#define platform_file_removed file_removed_given
#define platform_file_mapped mapped_given
#define platform_file_unmapped unmapped_given
#define g_platform_guard s_test_guard
#define query_loops_context_run s_test_context
#define query_folder_runs_internal s_test_runs
#define query_retention_own_internal s_test_own
#define query_count_name_internal s_test_count
#define query_path_bytes_size_internal s_test_bytes
#define query_path_seconds_internal s_test_seconds
#define query_name_value_internal s_test_value
#include "includes/develop/runs/sweep.c"
#undef qry_member_clock
#undef qry_member_append
#undef qry_shared_positioned
#undef qry_writer_shared_made
#undef qry_writer_shared_released
#undef platform_file_made
#undef platform_file_put
#undef platform_file_closed
#undef platform_file_removed
#undef platform_file_mapped
#undef platform_file_unmapped
#undef g_platform_guard
#undef query_loops_context_run
#undef query_folder_runs_internal
#undef query_retention_own_internal
#undef query_count_name_internal
#undef query_path_bytes_size_internal
#undef query_path_seconds_internal
#undef query_name_value_internal

_Static_assert(SWEEP_RECORD_BYTES == (QUERY_SWEEP_ENTRIES * QUERY_SWEEP_ROUNDS * 8u), "a record holds every round");

// ---- the fixture ----

static char s_root[QUERY_PATH_MAX_LEN];
static QueryPrograms s_programs;
static QueryContext s_context;
static const QueryWriter s_own;

// the header's line of the write size
static const char s_header_line[] = "#define PLATFORM_FILE_PIECE_BYTES ";

// the folder of the host's header made under the tree
static void header_folder_made(void)
{
    char folder[QUERY_PATH_MAX_LEN];
    cli_unity_folder("sweep/includes/platform", folder);
}

// the host's header as the tree holds it, into `text`, sized 1024: its size
static unsigned long long header_read(char *text)
{
    char path[QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = QUERY_SWEEP_HOST_HEADER,
               .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)text, 1023ULL);
    text[(size < 1024ULL) ? size : 0ULL] = '\0';
    return size;
}

// sweep `run`'s record, each entry's rounds at its median and a step either side: `median` at its entry, 0 for an
// entry that did nothing. Where `gapped`, the first entry's middle round did nothing
static void record_written(unsigned int run, const unsigned long long *median, int gapped)
{
    for (unsigned int entry = 0u; entry < QUERY_SWEEP_ENTRIES; entry += 1u)
    {
        const unsigned long long rounds[QUERY_SWEEP_ROUNDS] = {
            (median[entry] != 0ULL) ? (median[entry] + 1ULL) : 0ULL,
            ((median[entry] != 0ULL) && !(gapped && (entry == 0u))) ? (median[entry] - 1ULL) : 0ULL, median[entry]};
        memor.cpy(&(MemoriaCfg){
            .dst = s_records[run] + (entry * QUERY_SWEEP_ROUNDS * 8u), .src = rounds, .bytes = sizeof(rounds)});
    }
    s_record_sizes[run] = sizeof(s_records[run]);
}

// the medians of the swept host: the region's fastest at 256 MiB, the write's at 16 MiB, and the slice's at 256 KiB
// with 128 KiB within its margin. The slice at 2 MiB did nothing
static const unsigned long long s_medians[QUERY_SWEEP_ENTRIES] = {40ULL,  30ULL, 10ULL, 20ULL, 60ULL, 50ULL,
                                                                  40ULL,  30ULL, 20ULL, 25ULL, 100ULL, 52ULL,
                                                                  50ULL,  70ULL, 80ULL, 90ULL, 0ULL};

// the sweeps picked from: what the call answers
static int picked(void)
{
    return EMBED_CALL(sweep_pick, SweepCtx, .context = &s_context, .own = &s_own);
}

// the run of the sweep with no words: what the call answers, why into `why`
static int swept(char *why, unsigned long long capacity)
{
    VerbaLinea err_msg = {why, capacity, 0ULL};
    const int code = query_sweep_run(&(QueryLoopCfg){.context = &s_context, .words = NULL, .count = 0u,
                                                     .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    return code;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("sweep", s_root);
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    s_programs = query_on_path();
    s_context =
        (QueryContext){s_root, &s_programs, {line_printed, NULL}, QUERY_LEAVE_ALL, query_terminal(), {{0}}, 0u, ""};
    s_guard = *g_platform_guard;
    s_guard.persistent_buf_alloc = persistent_given;
    s_guard.temporary_buf_alloc = temporary_given;
    s_said[0] = '\0';
    s_clock = 0ULL;
    s_appended_size = 0ULL;
    s_region_whole = sizeof(s_region);
    s_region_made = 1;
    memor.set(&(MemoriaCfg){.dst = s_region, .val = 0, .bytes = sizeof(s_region)});
    s_file_opens = 1;
    s_put_fails = 0u;
    s_puts = 0u;
    s_file_closes = 1;
    s_maps = 1;
    s_maps_long = 0;
    memor.set(&(MemoriaCfg){.dst = s_mapped_long, .val = 1, .bytes = sizeof(s_mapped_long)});
    s_unmaps = 0u;
    s_scratch_written = 1;
    s_scratch_path = s_scratch;
    s_modify_reads = 1;
    s_modified = 0ULL;
    s_hours = NULL;
    s_run_starts = 1;
    s_run_ends = 1;
    s_start_why = "start refused";
    s_run_count = 0u;
    memor.set(&(MemoriaCfg){.dst = s_record_sizes, .val = 0, .bytes = sizeof(s_record_sizes)});
    s_refused = 0u;
    s_taken = 0u;
}

void tearDown(void)
{
}

// ---- the entries ----

void test_a_region_is_made_whole_and_each_page_past_its_first_touched(void)
{
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_region), sweep_region(&(QuerySizeCfg){.size = 16ULL << 20u}));
    TEST_ASSERT_EQUAL_UINT8(0u, s_region[0]);
    TEST_ASSERT_EQUAL_UINT8(1u, s_region[4096]);
    TEST_ASSERT_EQUAL_UINT8(1u, s_region[3u * 4096u]);
    TEST_ASSERT_EQUAL_STRING("|released", s_said);
}

void test_a_region_the_writer_does_not_make_does_nothing(void)
{
    s_region_made = 0;
    TEST_ASSERT_EQUAL_UINT64(0ULL, sweep_region(&(QuerySizeCfg){.size = 16ULL << 20u}));
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

void test_a_write_puts_its_bytes_a_size_at_a_time_then_closes_and_removes_its_file(void)
{
    TEST_ASSERT_EQUAL_UINT64(QUERY_SWEEP_WRITE_BYTES, sweep_write(&(QuerySizeCfg){.size = 64ULL << 20u}));
    TEST_ASSERT_EQUAL_UINT(4u, s_puts);
    TEST_ASSERT_EQUAL_STRING("|closed|removed", s_said);
}

void test_a_write_whose_file_does_not_open_does_nothing_and_closes_nothing(void)
{
    s_file_opens = 0;
    TEST_ASSERT_EQUAL_UINT64(0ULL, sweep_write(&(QuerySizeCfg){.size = 64ULL << 20u}));
    TEST_ASSERT_EQUAL_UINT(0u, s_puts);
    TEST_ASSERT_EQUAL_STRING("|removed", s_said);
}

void test_a_write_whose_put_fails_stops_there_and_does_nothing(void)
{
    s_put_fails = 2u;
    TEST_ASSERT_EQUAL_UINT64(0ULL, sweep_write(&(QuerySizeCfg){.size = 64ULL << 20u}));
    TEST_ASSERT_EQUAL_UINT(2u, s_puts);
    TEST_ASSERT_EQUAL_STRING("|closed|removed", s_said);
}

void test_a_write_whose_file_does_not_close_does_nothing(void)
{
    s_file_closes = 0;
    TEST_ASSERT_EQUAL_UINT64(0ULL, sweep_write(&(QuerySizeCfg){.size = 64ULL << 20u}));
    TEST_ASSERT_EQUAL_STRING("|closed|removed", s_said);
}

void test_a_slice_reads_each_of_its_maps_then_removes_its_file(void)
{
    TEST_ASSERT_EQUAL_UINT64(QUERY_SWEEP_READ_BYTES, sweep_slice(&(QuerySizeCfg){.size = 2ULL << 20u}));
    // 32 slices map the file, and only the first reaches its 8 bytes
    TEST_ASSERT_EQUAL_UINT(32u, s_unmaps);
    TEST_ASSERT_EQUAL_UINT64(36ULL, s_read_sum);
    TEST_ASSERT_EQUAL_STRING("|scratch-removed", s_said);
}

void test_a_slice_shorter_than_the_map_reads_its_own_bytes_alone(void)
{
    s_maps_long = 1;
    TEST_ASSERT_EQUAL_UINT64(QUERY_SWEEP_READ_BYTES, sweep_slice(&(QuerySizeCfg){.size = 64ULL << 10u}));
    // 1024 slices map the file, and the first two read 64 KiB of ones each
    TEST_ASSERT_EQUAL_UINT(1024u, s_unmaps);
    TEST_ASSERT_EQUAL_UINT64(128ULL << 10u, s_read_sum);
}

void test_a_slice_whose_file_does_not_map_reads_nothing(void)
{
    s_maps = 0;
    TEST_ASSERT_EQUAL_UINT64(QUERY_SWEEP_READ_BYTES, sweep_slice(&(QuerySizeCfg){.size = 64ULL << 20u}));
    TEST_ASSERT_EQUAL_UINT(0u, s_unmaps);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_read_sum);
}

void test_a_slice_whose_file_is_not_written_does_nothing(void)
{
    s_scratch_written = 0;
    TEST_ASSERT_EQUAL_UINT64(0ULL, sweep_slice(&(QuerySizeCfg){.size = 64ULL << 20u}));
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

// ---- the timings and the sizes ----

void test_an_entry_is_timed_in_nanoseconds_a_mib_and_one_that_did_nothing_is_0(void)
{
    // the clock steps 1000 across the region's 16 KiB: 1000 * 64 a MiB
    TEST_ASSERT_EQUAL_UINT64(64000ULL, EMBED_CALL(sweep_time, SweepCtx, .entry = &s_entries[0]));
    s_region_made = 0;
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(sweep_time, SweepCtx, .entry = &s_entries[0]));
}

void test_a_median_is_the_middle_of_its_timings_sorted_and_0_for_none(void)
{
    unsigned long long timed[5] = {9ULL, 3ULL, 7ULL, 1ULL, 5ULL};
    TEST_ASSERT_EQUAL_UINT64(5ULL, EMBED_CALL(sweep_median, SweepCtx, .timed = timed, .count = 5u));
    TEST_ASSERT_EQUAL_UINT64(1ULL, timed[0]);
    TEST_ASSERT_EQUAL_UINT64(9ULL, timed[4]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(sweep_median, SweepCtx, .timed = timed, .count = 0u));
}

void test_the_size_picked_is_the_fastest_or_the_smallest_within_the_margin(void)
{
    TEST_ASSERT_EQUAL_UINT64(256ULL << 20u, EMBED_CALL(sweep_alloc, SweepCtx, .what = "region", .adjacent = 0ULL,
                                                       .median = s_medians));
    TEST_ASSERT_EQUAL_UINT64(16ULL << 20u, EMBED_CALL(sweep_alloc, SweepCtx, .what = "write", .adjacent = 0ULL,
                                                      .median = s_medians));
    TEST_ASSERT_EQUAL_UINT64(256ULL << 10u, EMBED_CALL(sweep_alloc, SweepCtx, .what = "slice", .adjacent = 0ULL,
                                                       .median = s_medians));
    TEST_ASSERT_EQUAL_UINT64(128ULL << 10u, EMBED_CALL(sweep_alloc, SweepCtx, .what = "slice",
                                                       .adjacent = QUERY_SWEEP_SLICE_ADJACENT, .median = s_medians));
    const unsigned long long none[QUERY_SWEEP_ENTRIES] = {0ULL};
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(sweep_alloc, SweepCtx, .what = "write", .adjacent = 0ULL,
                                              .median = none));
}

// ---- sweep_pick and sweep_on_write ----

void test_the_host_header_is_written_from_the_medians_of_the_sweeps(void)
{
    header_folder_made();
    s_run_count = 5u;
    for (unsigned int run = 0u; run < 3u; run += 1u)
    {
        record_written(run, s_medians, run == 0u);
    }
    // the fourth run recorded no sweep, and the fifth's record is of another size
    record_written(4u, s_medians, 0);
    s_record_sizes[4] = 8ULL;
    TEST_ASSERT_EQUAL_INT(0, picked());
    TEST_ASSERT_EQUAL_STRING("|  includes/platform/platform_host.h written", s_said);
    char text[1024];
    (void)header_read(text);
    CLI_TEST_ASSERT_CONTAINS("#define PLATFORM_FILE_PIECE_BYTES 16777216ull\n", text);
    s_said[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, picked());
    TEST_ASSERT_EQUAL_STRING("|  includes/platform/platform_host.h stays as it was", s_said);
}

void test_a_header_whose_folder_is_missing_could_not_be_written(void)
{
    s_run_count = 3u;
    for (unsigned int run = 0u; run < 3u; run += 1u)
    {
        record_written(run, s_medians, 0);
    }
    TEST_ASSERT_EQUAL_INT(0, picked());
    TEST_ASSERT_EQUAL_STRING("|  includes/platform/platform_host.h could not be written", s_said);
}

void test_fewer_sweeps_than_the_least_write_no_header(void)
{
    header_folder_made();
    s_run_count = 2u;
    record_written(0u, s_medians, 0);
    record_written(1u, s_medians, 0);
    TEST_ASSERT_EQUAL_INT(1, picked());
    TEST_ASSERT_EQUAL_STRING("|  fewer sweeps report than the host's sizes are written from", s_said);
    char path[QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = QUERY_SWEEP_HOST_HEADER,
               .joined = path);
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path));
    s_said[0] = '\0';
    s_run_count = 0u;
    TEST_ASSERT_EQUAL_INT(1, picked());
    TEST_ASSERT_EQUAL_STRING("|  fewer sweeps report than the host's sizes are written from", s_said);
}

void test_sweeps_with_no_write_or_no_slice_timed_write_no_header(void)
{
    header_folder_made();
    s_run_count = 3u;
    unsigned long long medians[QUERY_SWEEP_ENTRIES];
    memor.cpy(&(MemoriaCfg){.dst = medians, .src = s_medians, .bytes = sizeof(medians)});
    // the writes, entries 4 to 9, did nothing
    for (unsigned int entry = 4u; entry < 10u; entry += 1u)
    {
        medians[entry] = 0ULL;
    }
    for (unsigned int run = 0u; run < 3u; run += 1u)
    {
        record_written(run, medians, 0);
    }
    TEST_ASSERT_EQUAL_INT(1, picked());
    TEST_ASSERT_EQUAL_STRING("|  fewer sweeps report than the host's sizes are written from", s_said);
    // the writes timed, and the slices, entries 10 to 16, did nothing
    memor.cpy(&(MemoriaCfg){.dst = medians, .src = s_medians, .bytes = sizeof(medians)});
    for (unsigned int entry = 10u; entry < QUERY_SWEEP_ENTRIES; entry += 1u)
    {
        medians[entry] = 0ULL;
    }
    for (unsigned int run = 0u; run < 3u; run += 1u)
    {
        record_written(run, medians, 0);
    }
    s_said[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, picked());
    TEST_ASSERT_EQUAL_STRING("|  fewer sweeps report than the host's sizes are written from", s_said);
}

void test_sweeps_whose_timings_the_pool_refuses_write_no_header(void)
{
    s_run_count = 3u;
    for (unsigned int run = 0u; run < 3u; run += 1u)
    {
        record_written(run, s_medians, 0);
    }
    s_refused = 1u;
    TEST_ASSERT_EQUAL_INT(1, picked());
    TEST_ASSERT_EQUAL_STRING("|  fewer sweeps report than the host's sizes are written from", s_said);
}

// ---- query_sweep_run ----

void test_a_sweep_takes_no_words(void)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const char *const words[1] = {"more"};
    TEST_ASSERT_EQUAL_INT(-1, query_sweep_run(&(QueryLoopCfg){.context = &s_context, .words = words, .count = 1u,
                                                              .err_msg = &err_msg}));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING(command_line_message("sweep.sweep-takes-no-words"), why);
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

void test_a_sweep_whose_run_does_not_start_says_why(void)
{
    s_run_starts = 0;
    char why[256];
    TEST_ASSERT_EQUAL_INT(-1, swept(why, sizeof(why)));
    TEST_ASSERT_EQUAL_STRING("start refused", why);
    TEST_ASSERT_EQUAL_STRING("|started", s_said);
}

void test_a_sweep_times_each_entry_records_it_and_writes_the_header_from_its_runs(void)
{
    header_folder_made();
    char why[256];
    // the three runs that the sweep reads hold no record yet, and so it writes no header
    s_run_count = 3u;
    TEST_ASSERT_EQUAL_INT(1, swept(why, sizeof(why)));
    CLI_TEST_ASSERT_CONTAINS("|ended|  fewer sweeps report than the host's sizes are written from", s_said);
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_records[0]), s_appended_size);
    // then each holds this run's own record
    for (unsigned int run = 0u; run < 3u; run += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_records[run], .src = s_appended, .bytes = sizeof(s_records[run])});
        s_record_sizes[run] = sizeof(s_records[run]);
    }
    const unsigned long long *const rates = (const unsigned long long *)(const void *)s_appended;
    // each entry took the clock's step: 1000 * 64 a MiB over the region's 16 KiB, 3 over the write's 256 MiB, and 15
    // over the slice's 64 MiB
    TEST_ASSERT_EQUAL_UINT64(64000ULL, rates[0]);
    TEST_ASSERT_EQUAL_UINT64(3ULL, rates[4u * QUERY_SWEEP_ROUNDS]);
    TEST_ASSERT_EQUAL_UINT64(15ULL, rates[(QUERY_SWEEP_ENTRIES - 1u) * QUERY_SWEEP_ROUNDS]);
    s_said[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, picked());
    char text[1024];
    (void)header_read(text);
    // every write took as long, and so the pick takes the smallest
    CLI_TEST_ASSERT_CONTAINS("#define PLATFORM_FILE_PIECE_BYTES 65536ull\n", text);
    CLI_TEST_ASSERT_CONTAINS(s_header_line, text);
}

void test_a_sweep_whose_bytes_the_pool_refuses_ends_its_run_and_says_so(void)
{
    s_refused = 1u;
    char why[256];
    TEST_ASSERT_EQUAL_INT(-1, swept(why, sizeof(why)));
    TEST_ASSERT_EQUAL_STRING(command_line_message("sweep.sweep-s-bytes-could"), why);
    TEST_ASSERT_EQUAL_STRING("|started|ended", s_said);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_appended_size);
}

void test_a_sweep_whose_run_does_not_end_fails(void)
{
    s_refused = 1u;
    s_run_ends = 0;
    char why[256];
    TEST_ASSERT_EQUAL_INT(-1, swept(why, sizeof(why)));
    TEST_ASSERT_EQUAL_STRING("", why);
    TEST_ASSERT_EQUAL_STRING("|started|ended", s_said);
}

// ---- query_swept_again ----

void test_a_sweep_newer_than_12_hours_is_not_run_again(void)
{
    s_run_count = 1u;
    s_modified = query_now() - 7200ULL;
    query_swept_again(&(QueryRetentionContextCtx){.context = &s_context});
    TEST_ASSERT_EQUAL_STRING("|  a sweep of the host is newer than QRY_SWEEP_HOURS: none is run", s_said);
}

void test_hours_that_are_not_a_number_are_12(void)
{
    s_hours = "x";
    s_run_count = 1u;
    s_modified = query_now() - 7200ULL;
    query_swept_again(&(QueryRetentionContextCtx){.context = &s_context});
    TEST_ASSERT_EQUAL_STRING("|  a sweep of the host is newer than QRY_SWEEP_HOURS: none is run", s_said);
}

void test_a_sweep_older_than_its_hours_runs_again_and_prints_why_it_failed(void)
{
    s_hours = "1";
    s_run_count = 1u;
    s_modified = query_now() - 7200ULL;
    s_run_starts = 0;
    query_swept_again(&(QueryRetentionContextCtx){.context = &s_context});
    TEST_ASSERT_EQUAL_STRING("|started|start refused", s_said);
}

void test_a_sweep_whose_time_does_not_read_runs_again_and_prints_no_empty_why(void)
{
    s_run_count = 1u;
    s_modify_reads = 0;
    s_run_starts = 0;
    s_start_why = "";
    query_swept_again(&(QueryRetentionContextCtx){.context = &s_context});
    TEST_ASSERT_EQUAL_STRING("|started", s_said);
}

void test_a_host_with_no_sweep_runs_one(void)
{
    query_swept_again(&(QueryRetentionContextCtx){.context = &s_context});
    // the sweep runs each entry, and the host has no sweep to pick from. The pick's own line is the last
    TEST_ASSERT_EQUAL_STRING_LEN("|started|", s_said, 9u);
    const char last[] = "|ended|  fewer sweeps report than the host's sizes are written from";
    const unsigned long long length = CLI_UNITY_LENGTH(s_said);
    TEST_ASSERT_TRUE(length > (sizeof(last) - 1u));
    TEST_ASSERT_EQUAL_STRING(last, s_said + length - (sizeof(last) - 1u));
}
