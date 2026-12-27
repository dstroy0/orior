// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_pool.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/platform_pool.c
//
// Its cases come from the first suite test_pool.
//
// test_pool.c: the memory pool. A pool that a request empties is idle. The pool counts a cell to the owner that the
// take names, and the audit lists it. The pool refuses a take past its size. The owner table holds the owners that
// the program declares.
//
// The cases measure a file of whole pages in a cell and search past its end. A movable cell moves at a quiet time
// with its bytes. The cases run in source order. The case of the mover is last, because the
// pool does not start again once the case sets the option
#include "embed_types.h"
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/pool/pool.h"
#include "includes/develop/code/symbols.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/symbols_internal.h"
#include "ui/cli/src/editor/files.h"
#include "ui/cli/src/editor/files_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define PAGE 4096ULL

static char s_list_result[1u << 14u];

static char s_bytes[2u * PAGE];

static char s_folder[PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("pool", s_folder);
    for (unsigned long long at = 0ULL; at < EMBED_SIZEOF(s_bytes); at += 1ULL)
    {
        // a character of the alphabet
        s_bytes[at] = (char)('a' + (at % 26ULL));
    }
}

void tearDown(void)
{
    cli_unity_parsed_released();
}

// the bytes in use the audit's line for the owner `name` gives, 0 where it has no line
static unsigned long long listed_in_use(const char *listing, const char *name)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 64u});
    const char *line = listing;
    while (*line != '\0')
    {
        if ((memor.cmp(&(MemoriaCfg){.src = line, .other = name, .bytes = length}) == 0) && (line[length] == '\t'))
        {
            return cellul.to_ulong(&(TransfiguroCfg){.src = line + length + 1u});
        }
        line += cellul.span_not(&(CatenaFinitaCfg){.src = line, .cap = POOL_BYTES, .other = "\n"});
        line += (*line != '\0') ? 1u : 0u;
    }
    return 0ULL;
}

void test_a_pool_emptied_for_a_request_is_idle_with_no_cell_allocated(void)
{
    TEST_ASSERT_TRUE(pool_made(64ULL << 20u));
    TEST_ASSERT_TRUE(mmgr_series_cellularum_idle(platform_pool_series()));
}

void test_a_request_past_the_pool_declared_is_refused(void)
{
    TEST_ASSERT_FALSE(pool_made(POOL_BYTES + 1ULL));
}

void test_a_cell_is_allocated_from_a_pool_emptied_for_a_request(void)
{
    TEST_ASSERT_TRUE(pool_made(64ULL << 20u));
    unsigned char *const cell = g_platform_guard->persistent_buf_alloc(1000ULL, g_checks_owner);
    TEST_ASSERT_NOT_NULL(cell);
    g_platform_guard->buf_release(cell, g_checks_owner);
}

void test_the_pool_is_not_emptied_while_a_cell_is_allocated(void)
{
    unsigned char *const cell = g_platform_guard->persistent_buf_alloc(1000ULL, g_checks_owner);
    const int made = pool_made(32ULL << 20u);
    g_platform_guard->buf_release(cell, g_checks_owner);
    TEST_ASSERT_FALSE(made);
}

void test_the_pool_is_emptied_once_the_cell_is_released(void)
{
    unsigned char *const cell = g_platform_guard->persistent_buf_alloc(1000ULL, g_checks_owner);
    g_platform_guard->buf_release(cell, g_checks_owner);
    TEST_ASSERT_TRUE(pool_made(32ULL << 20u));
}

void test_the_owner_table_holds_every_owner_declared_at_its_place(void)
{
    TEST_ASSERT_TRUE(mmgr_owner_table_count > 0u);
    TEST_ASSERT_TRUE(mmgr_owner_listed(g_checks_owner));
    TEST_ASSERT_EQUAL_PTR(&mmgr_owner_table[g_checks_owner->place - 1u], g_checks_owner);
    TEST_ASSERT_EQUAL_STRING("checks", g_checks_owner->name);
    TEST_ASSERT_FALSE(mmgr_owner_listed(EMBED_NULL));
}

void test_a_cell_takes_from_the_pool_the_bytes_that_platform_cell_bytes_counts(void)
{
    static const unsigned long long s_payloads[] = {0ULL, 1ULL, 7ULL, 8ULL, 9ULL, 1000ULL};
    // Explicit cast takes the pool's record to read its free bytes, which the read does not change
    SeriesCellularum *const series = (SeriesCellularum *)platform_pool_series();
    for (unsigned int at = 0u; at < (unsigned int)(EMBED_SIZEOF(s_payloads) / EMBED_SIZEOF(s_payloads[0])); at += 1u)
    {
        const unsigned long long before = (unsigned long long)mmgr_buf_available(series);
        void *const cell = g_platform_guard->persistent_buf_alloc((embed_word)s_payloads[at], g_checks_owner);
        TEST_ASSERT_NOT_NULL(cell);
        const unsigned long long after = (unsigned long long)mmgr_buf_available(series);
        g_platform_guard->buf_release(cell, g_checks_owner);
        TEST_ASSERT_EQUAL_UINT64(platform_cell_bytes(s_payloads[at]), before - after);
    }
}

void test_a_take_is_counted_to_its_owner(void)
{
    void *const counted = g_platform_guard->persistent_buf_alloc(1000ULL, g_checks_owner);
    TEST_ASSERT_NOT_NULL(counted);
    const unsigned long long in_use = mmgr_owner_in_use(g_checks_owner);
    g_platform_guard->buf_release(counted, g_checks_owner);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(1000ULL, in_use);
}

void test_a_text_is_counted_to_the_owner_at_its_place(void)
{
    static char s_page[4096];
    PlatformText text;
    const unsigned long long before = mmgr_owner_in_use(g_checks_owner);
    TEST_ASSERT_EQUAL_UINT(platform_place_g_checks_owner, platform_owner_place(g_checks_owner));
    platform_text_begun(&text, 1ULL << 20u, platform_owner_place(g_checks_owner), PLATFORM_TIER_MOVABLE);
    for (unsigned int page = 0u; page < 16u; page += 1u)
    {
        (void)mmgr_line_put_n(&text.line, s_page, EMBED_SIZEOF(s_page));
    }
    const unsigned long long in_use = mmgr_owner_in_use(g_checks_owner);
    const int whole = mmgr_line_ok(&text.line);
    platform_text_ended(&text);
    TEST_ASSERT_TRUE(whole);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(before + (32ULL << 10u), in_use);
}

void test_the_last_owner_of_the_table_takes_a_movable_cell(void)
{
    const CellOwner *const last = &mmgr_owner_table[mmgr_owner_table_count - 1u];
    const unsigned int place = platform_owner_place(last);
    const void *const cell = platform_movable_taken(1000ULL, place);
    TEST_ASSERT_NOT_NULL(cell);
    platform_movable_released(cell, place);
}

void test_the_audit_lists_the_owner_with_its_bytes(void)
{
    void *const counted = g_platform_guard->persistent_buf_alloc(1000ULL, g_checks_owner);
    VerbaLinea listing = {s_list_result, EMBED_SIZEOF(s_list_result), 0ULL};
    pool_owners_write(&listing);
    TEST_ASSERT_TRUE(mmgr_line_ok(&listing));
    (void)mmgr_line_finish(&listing);
    const unsigned long long in_use = mmgr_owner_in_use(g_checks_owner);
    const unsigned long long list_entries = listed_in_use(s_list_result, "checks");
    g_platform_guard->buf_release(counted, g_checks_owner);
    TEST_ASSERT_EQUAL_UINT64(in_use, list_entries);
}

void test_a_released_cell_comes_off_its_owner(void)
{
    void *const counted = g_platform_guard->persistent_buf_alloc(1000ULL, g_checks_owner);
    g_platform_guard->buf_release(counted, g_checks_owner);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_checks_owner));
}

void test_a_cell_answers_the_owner_it_counts_to(void)
{
    void *const counted = g_platform_guard->persistent_buf_alloc(1000ULL, g_checks_owner);
    TEST_ASSERT_EQUAL_PTR(g_checks_owner, mmgr_owner_of_buf(platform_pool_series(), counted));
    g_platform_guard->buf_release(counted, g_checks_owner);
    TEST_ASSERT_NULL(mmgr_owner_of_buf(platform_pool_series(), counted));
}

void test_a_take_past_the_pool_is_refused_and_counts_nothing(void)
{
    // the pool's size is an embed_word's on the machines this runs on
    TEST_ASSERT_NULL(g_platform_guard->persistent_buf_alloc((embed_word)POOL_BYTES, g_checks_owner));
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_checks_owner));
}

void test_a_grown_line_holds_a_long_text_whole(void)
{
    enum
    {
        PIECE = 1000,
        PIECES = 300
    };
    static char s_piece[PIECE];
    for (unsigned int at = 0u; at < PIECE; at += 1u)
    {
        // a byte of the pattern, a character of the alphabet
        s_piece[at] = (char)('a' + (at % 26u));
    }
    PlatformText grown;
    platform_text_begun(&grown, ((unsigned long long)PIECE * PIECES) + 1ULL, platform_place_g_checks_owner,
                        PLATFORM_TIER_TEMPORARY);
    for (unsigned int piece = 0u; piece < PIECES; piece += 1u)
    {
        mmgr_line_put_n(&grown.line, s_piece, PIECE);
    }
    TEST_ASSERT_TRUE(mmgr_line_ok(&grown.line));
    TEST_ASSERT_EQUAL_UINT64((unsigned long long)PIECE * PIECES, platform_text_size(&grown));
    TEST_ASSERT_EQUAL_CHAR('\0', grown.cell[platform_text_size(&grown)]);
    for (unsigned int piece = 0u; piece < PIECES; piece += 1u)
    {
        TEST_ASSERT_EQUAL_MEMORY(s_piece, grown.cell + ((unsigned long long)piece * PIECE), PIECE);
    }
    platform_text_ended(&grown);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_checks_owner));
}

void test_a_grown_line_fills_at_the_max_it_is_given(void)
{
    enum
    {
        PIECE = 65536
    };
    static char s_piece[PIECE];
    PlatformText grown;
    platform_text_begun(&grown, 3ULL * PIECE, platform_place_g_checks_owner, PLATFORM_TIER_TEMPORARY);
    for (unsigned int piece = 0u; piece < 4u; piece += 1u)
    {
        mmgr_line_put_n(&grown.line, s_piece, EMBED_SIZEOF(s_piece));
    }
    TEST_ASSERT_FALSE(mmgr_line_ok(&grown.line));
    TEST_ASSERT_EQUAL_UINT64((3ULL * PIECE) - 1ULL, platform_text_size(&grown));
    TEST_ASSERT_EQUAL_CHAR('\0', grown.cell[platform_text_size(&grown)]);
    platform_text_ended(&grown);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_checks_owner));
}

void test_a_grown_line_begun_over_again_holds_its_cell_at_the_size_it_grew_to(void)
{
    PlatformText grown;
    platform_text_begun(&grown, 1ULL << 20u, platform_place_g_checks_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&grown.line, "some text that grows the line past its first cell's worth of bytes");
    const unsigned long long capacity = grown.capacity;
    platform_text_reset(&grown);
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_text_size(&grown));
    TEST_ASSERT_EQUAL_UINT64(capacity, grown.capacity);
    mmgr_line_put(&grown.line, "ab");
    TEST_ASSERT_EQUAL_UINT64(2ULL, platform_text_size(&grown));
    TEST_ASSERT_EQUAL_MEMORY("ab", grown.cell, 2u);
    platform_text_ended(&grown);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_checks_owner));
}

void test_an_owners_usage_is_the_pools_bytes_its_peak_and_a_zero_and_the_reports_run_outside_a_run(void)
{
    char text[96];
    char pool[32];
    VerbaLinea out = mmgr_line_over(text, EMBED_SIZEOF(text));
    VerbaLinea pool_line = mmgr_line_over(pool, EMBED_SIZEOF(pool));
    void *const counted = g_platform_guard->persistent_buf_alloc(1000ULL, g_checks_owner);
    g_platform_guard->buf_release(counted, g_checks_owner);
    pool_owner_usage_write(g_checks_owner, &out);
    (void)mmgr_line_finish(&out);
    mmgr_line_decimal(&pool_line, POOL_BYTES, 1u);
    mmgr_line_ch(&pool_line, ' ');
    (void)mmgr_line_finish(&pool_line);
    TEST_ASSERT_TRUE_MESSAGE(cellul.starts(&(CatenaFinitaCfg){.src = text, .other = pool, .cap = EMBED_SIZEOF(text)}),
                             text);
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(text_size_suffix.ends, TextSizeSuffixCfg, .text = text, .size = out.at, .suffix = " 0"), text);
    TEST_ASSERT_EQUAL_UINT64(
        2ULL, EMBED_CALL(text_size_byte.count, TextSizeByteCfg, .text = text, .size = out.at, .byte = ' '));
    // a process in no run reports nothing, and the telemetry line goes to the error stream
    pool_peaks_report();
    pool_reported("checks", &out);
    pool_telemetry_log();
}

void test_a_span_of_a_text_reads_and_takes_new_bytes_in_its_cell_and_its_stage_with_no_copy_of_the_whole(void)
{
    enum
    {
        TEXT_BYTES = 3000,
        SPAN_BYTES = 600
    };
    static char s_written[TEXT_BYTES];
    static char s_read[SPAN_BYTES];
    for (unsigned int at = 0u; at < TEXT_BYTES; at += 1u)
    {
        // a byte of the pattern, a character of the alphabet
        s_written[at] = (char)('a' + ((at * 7u) % 26u));
    }
    const int tiers[2] = {PLATFORM_TIER_TEMPORARY, PLATFORM_TIER_MOVABLE};
    for (unsigned int tier = 0u; tier < 2u; tier += 1u)
    {
        PlatformText text;
        platform_text_begun(&text, 1ULL << 20u, platform_place_g_checks_owner, tiers[tier]);
        mmgr_line_put_n(&text.line, s_written, TEXT_BYTES);
        TEST_ASSERT_EQUAL_UINT64(TEXT_BYTES, platform_text_size(&text));
        // a span in the cell, a span across the cell and the stage, and the span at the text's end
        const unsigned long long offsets[3] = {100ULL, 1800ULL, TEXT_BYTES - SPAN_BYTES};
        for (unsigned int span = 0u; span < 3u; span += 1u)
        {
            TEST_ASSERT_TRUE(platform_text_read(&text, offsets[span], s_read, SPAN_BYTES));
            TEST_ASSERT_EQUAL_MEMORY(s_written + offsets[span], s_read, SPAN_BYTES);
        }
        TEST_ASSERT_FALSE_MESSAGE(platform_text_read(&text, TEXT_BYTES - SPAN_BYTES + 1ULL, s_read, SPAN_BYTES),
                                  "a span past the text's end");
        // a span written over the cell and the stage reads back, the bytes about it and the size the same
        static char s_over[SPAN_BYTES];
        for (unsigned int at = 0u; at < SPAN_BYTES; at += 1u)
        {
            // a byte of the pattern, a digit
            s_over[at] = (char)('0' + (at % 10u));
        }
        TEST_ASSERT_TRUE(platform_text_rewritten(&text, 1800ULL, s_over, SPAN_BYTES));
        TEST_ASSERT_EQUAL_UINT64(TEXT_BYTES, platform_text_size(&text));
        TEST_ASSERT_TRUE(platform_text_read(&text, 1800ULL, s_read, SPAN_BYTES));
        TEST_ASSERT_EQUAL_MEMORY(s_over, s_read, SPAN_BYTES);
        TEST_ASSERT_TRUE(platform_text_read(&text, 100ULL, s_read, SPAN_BYTES));
        TEST_ASSERT_EQUAL_MEMORY(s_written + 100, s_read, SPAN_BYTES);
        TEST_ASSERT_FALSE_MESSAGE(platform_text_rewritten(&text, TEXT_BYTES - 1ULL, s_over, 2ULL),
                                  "a span written past the text's end");
        platform_text_ended(&text);
    }
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_checks_owner));
}

void test_an_array_grows_on_each_tier_and_reads_back_each_element_with_new_elements_zero(void)
{
    enum
    {
        ELEMENTS = 3000
    };
    const int tiers[3] = {PLATFORM_TIER_PERSISTENT, PLATFORM_TIER_TEMPORARY, PLATFORM_TIER_MOVABLE};
    for (unsigned int tier = 0u; tier < 3u; tier += 1u)
    {
        PlatformArray array;
        platform_array_begun(&array, EMBED_SIZEOF(unsigned long long), platform_place_g_checks_owner, tiers[tier]);
        // the elements pass many pages of a movable copy, so that each growth moves the elements before it
        for (unsigned long long at = 0ULL; at < ELEMENTS; at += 1ULL)
        {
            const unsigned long long value = (at * 2654435761ULL) + 1ULL;
            TEST_ASSERT_TRUE(platform_array_appended(&array, &value));
        }
        TEST_ASSERT_EQUAL_UINT64(ELEMENTS, array.count);
        for (unsigned long long at = 0ULL; at < ELEMENTS; at += 1ULL)
        {
            unsigned long long value = 0ULL;
            TEST_ASSERT_TRUE(platform_array_read(&array, at, &value));
            TEST_ASSERT_EQUAL_UINT64((at * 2654435761ULL) + 1ULL, value);
        }
        unsigned long long past = 0ULL;
        TEST_ASSERT_FALSE_MESSAGE(platform_array_read(&array, ELEMENTS, &past), "an element past the count");
        // the elements counted past the last start at zero
        TEST_ASSERT_TRUE(platform_array_counted(&array, ELEMENTS + 700ULL));
        unsigned long long fresh = 1ULL;
        TEST_ASSERT_TRUE(platform_array_read(&array, ELEMENTS + 699ULL, &fresh));
        TEST_ASSERT_EQUAL_UINT64(0ULL, fresh);
        // an element written over reads back, and only the movable tier gives no address
        const unsigned long long over = 7ULL;
        TEST_ASSERT_TRUE(platform_array_written(&array, 5ULL, &over));
        unsigned long long read = 0ULL;
        TEST_ASSERT_TRUE(platform_array_read(&array, 5ULL, &read));
        TEST_ASSERT_EQUAL_UINT64(over, read);
        TEST_ASSERT_EQUAL_INT(tiers[tier] == PLATFORM_TIER_MOVABLE, platform_array_at(&array, 5ULL) == EMBED_NULL);
        platform_array_ended(&array);
    }
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_checks_owner));
}

// the cells of the compaction, and the byte that cell `at` holds at each place
#define COMPACT_CELLS 600u
static const CarcerMovableEntry *s_compact[COMPACT_CELLS];

static unsigned long long compact_bytes(unsigned int at)
{
    return 900ULL + ((unsigned long long)(at % 7u) * 64ULL);
}

void test_a_pool_told_to_compact_has_its_movable_cells_low_with_their_bytes(void)
{
    static char s_cell[2048];
    const SeriesCellularum *const pool = platform_pool_series();
    for (unsigned int at = 0u; at < COMPACT_CELLS; at += 1u)
    {
        s_compact[at] = g_platform_guard->movable_buf_alloc(compact_bytes(at), g_code_owner);
        TEST_ASSERT_NOT_NULL(s_compact[at]);
        memor.set(&(MemoriaCfg){.dst = s_cell, .val = (int)('a' + (at % 26u)), .bytes = compact_bytes(at)});
        TEST_ASSERT_TRUE(g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_compact[at], .src = s_cell, .bytes = compact_bytes(at)}));
    }
    // three cells of four go, and leave their holes
    unsigned long long left = 0ULL;
    for (unsigned int at = 0u; at < COMPACT_CELLS; at += 1u)
    {
        if ((at % 4u) != 3u)
        {
            TEST_ASSERT_TRUE(g_platform_guard->movable_buf_release(s_compact[at], g_code_owner));
            s_compact[at] = EMBED_NULL;
        }
        else
        {
            left += compact_bytes(at);
        }
    }
    const unsigned long long before = (unsigned long long)mmgr_series_cellularum_persistent_end(pool);
    const unsigned long long sorts = platform_pool_sorts();
    pool_compacted();
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(sorts, platform_pool_sorts(), "a sort of the mover beside the compaction");
    const unsigned long long after = (unsigned long long)mmgr_series_cellularum_persistent_end(pool);
    // the end of the tier comes down by more than the bytes of the cells that stay
    TEST_ASSERT_TRUE((before - after) > left);
    for (unsigned int at = 3u; at < COMPACT_CELLS; at += 4u)
    {
        TEST_ASSERT_TRUE(g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_compact[at], .dst = s_cell, .bytes = compact_bytes(at)}));
        for (unsigned long long byte = 0ULL; byte < compact_bytes(at); byte += 1ULL)
        {
            TEST_ASSERT_EQUAL_CHAR('a' + (at % 26u), s_cell[byte]);
        }
        TEST_ASSERT_TRUE(g_platform_guard->movable_buf_release(s_compact[at], g_code_owner));
    }
}

// What the mover reads before it sorts, into `text`, for the message of a case that waited for it in vain. The mover
// sorts where the tier has fragmentation, and where the lanes open are few for the processors
static void mover_state(char *text, embed_word capacity, unsigned long long sorts_before)
{
    const SeriesCellularum *const pool = platform_pool_series();
    VerbaLinea line = mmgr_line_over(text, capacity);
    mmgr_line_put(&line, "sorts ");
    mmgr_line_decimal(&line, platform_pool_sorts(), 1u);
    mmgr_line_put(&line, ", before the case ");
    mmgr_line_decimal(&line, sorts_before, 1u);
    mmgr_line_put(&line, ", fragmentation ");
    mmgr_line_decimal(&line, mmgr_series_cellularum_fragmentation(pool), 1u);
    mmgr_line_put(&line, ", end ");
    mmgr_line_decimal(&line, mmgr_series_cellularum_persistent_end(pool), 1u);
    mmgr_line_put(&line, ", lanes open ");
    mmgr_line_decimal(
        &line, EMBED_CALL(embed_turnstile_open_lane_count, EmbedTurnstileOpenLaneCountCfg, .set = &pool->turnstiles),
        1u);
    mmgr_line_put(&line, ", processors ");
    mmgr_line_decimal(&line, platform_processors(), 1u);
    (void)mmgr_line_finish(&line);
}

void test_a_movable_cell_moves_at_a_quiet_time_with_its_bytes(void)
{
    enum
    {
        CELL_BYTES = 4096,
        HOLE_BYTES = 1 << 20,
        PATIENCE_MS = 20000
    };
    static unsigned char s_written[CELL_BYTES];
    static unsigned char s_read[CELL_BYTES];
    static Wake s_wake = WAKE_INIT;
    const unsigned long long sorts_before = platform_pool_sorts();
    void *const hole = g_platform_guard->persistent_buf_alloc(HOLE_BYTES, g_checks_owner);
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(CELL_BYTES, g_checks_owner);
    TEST_ASSERT_NOT_NULL(hole);
    TEST_ASSERT_NOT_NULL(cell);
    for (unsigned int at = 0u; at < CELL_BYTES; at += 1u)
    {
        // a byte of the pattern, its low eight bits
        s_written[at] = (unsigned char)(at * 7u);
    }
    TEST_ASSERT_TRUE(
        g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = s_written, .bytes = CELL_BYTES}));
    TEST_ASSERT_FALSE_MESSAGE(g_platform_guard->movable_buf_write(
                                  &(CarcerMovableCfg){.cell = cell, .src = s_written, .bytes = CELL_BYTES + 1u}),
                              "a write past its end");
    const embed_word gap = g_platform_guard->buf_available();
    g_platform_guard->buf_release(hole, g_checks_owner);
    const unsigned long long began = clock_milliseconds();
    while ((g_platform_guard->buf_available() <= gap) && ((clock_milliseconds() - began) < PATIENCE_MS))
    {
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &s_wake, .milliseconds_u64 = 50ULL);
    }
    char state[160];
    mover_state(state, EMBED_SIZEOF(state), sorts_before);
    TEST_ASSERT_GREATER_THAN_UINT64_MESSAGE(gap, g_platform_guard->buf_available(), state);
    TEST_ASSERT_TRUE(
        g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = cell, .dst = s_read, .bytes = CELL_BYTES}));
    TEST_ASSERT_EQUAL_MEMORY(s_written, s_read, CELL_BYTES);
    TEST_ASSERT_TRUE(g_platform_guard->movable_buf_release(cell, g_checks_owner));
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_checks_owner));
    // a pool reset stops the mover first and then restarts it: a movable allocation succeeds after the reset as before
    TEST_ASSERT_TRUE_MESSAGE(pool_made(POOL_BYTES), "the pool made anew with the mover running");
    const CarcerMovableEntry *const again = g_platform_guard->movable_buf_alloc(CELL_BYTES, g_checks_owner);
    TEST_ASSERT_NOT_NULL_MESSAGE(again, "a movable cell taken from the pool made anew");
    TEST_ASSERT_TRUE(g_platform_guard->movable_buf_release(again, g_checks_owner));
}
