// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_entropy_history_device.cu: the device body of the entropy history, with the device replaced. The macros below
// take each cell of the device from the pool of the host. The launch runs the count of each voxel in a loop, with the
// function that the kernel calls. The history and the cloud must equal the count of entropy_history_case.h.
#include "includes/compute/instrument/entropy_history/entropy_history_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "unity.h"
#include "utils/test/includes/compute/instrument/entropy_history/entropy_history_case.h"

#define ENTROPY_UNIT_CELLS 4u
// the most voxels whose cloud a word holds: 2^64 - 1 over the square of the largest density
#define ENTROPY_UNIT_VOXELS_MAX (~0ULL / (ENTROPY_HISTORY_DENSITY_MAX * ENTROPY_HISTORY_DENSITY_MAX))

static void *s_taken[ENTROPY_UNIT_CELLS];
static unsigned int s_taken_count;
static unsigned int s_given_count;
static int s_given_in_order;
// the cells that the device gives, and its answers to a wait and to a crossing out
static unsigned int s_room;
static int s_waited;
static int s_crosses_out;
// the voxels that the launch reports as broken beside those that it finds
static unsigned long long s_breaks;

static int entropy_unit_taken(unsigned long long bytes, unsigned int place, void **cell)
{
    if (s_taken_count >= s_room)
    {
        return 0;
    }
    *cell = platform_cell_cleared(1ULL, bytes, place, PLATFORM_TIER_TEMPORARY);
    s_taken[s_taken_count] = *cell;
    s_taken_count += 1u;
    return (*cell != EMBED_NULL) ? 1 : 0;
}

static void entropy_unit_given(void *cell, unsigned int place)
{
    if (cell != EMBED_NULL)
    {
        s_given_count += 1u;
        s_given_in_order = s_given_in_order && (cell == s_taken[s_taken_count - s_given_count]);
        platform_cell_released(cell, place);
    }
}

static int entropy_unit_copied(void *into, const void *from, unsigned long long bytes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)bytes);
    return 1;
}

static void entropy_unit_ran(const unsigned short *lanes, unsigned long long frames, unsigned long long voxels,
                             unsigned int windows, unsigned long long *history, unsigned long long *broken,
                             unsigned long long *cloud)
{
    *broken = s_breaks;
    for (unsigned long long voxel = 0ULL; voxel < voxels; voxel += 1ULL)
    {
        unsigned int density[ENGINE_HISTORY_WINDOWS_MAX];
        *broken += (entropy_history_voxel(lanes, frames, voxels, voxel, history, density) != 0u) ? 0ULL : 1ULL;
        for (unsigned int one = 0u; one < windows; one += 1u)
        {
            for (unsigned int other = one; other < windows; other += 1u)
            {
                cloud[(one * windows) + other] += (unsigned long long)density[one] * density[other];
            }
        }
    }
}

#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, threads_, shared_, ...) entropy_unit_ran(__VA_ARGS__)
#define platform_device_room_taken(bytes_, place_, ephemeral_, cell_) entropy_unit_taken((bytes_), (place_), (cell_))
#define platform_device_given(cell_, place_) entropy_unit_given((cell_), (place_))
#define platform_device_crossed_into(into_, from_, bytes_) entropy_unit_copied((into_), (from_), (bytes_))
#define platform_device_crossed_out(into_, from_, bytes_)                                                              \
    ((s_crosses_out != 0) && entropy_unit_copied((into_), (from_), (bytes_)))
#define platform_device_waited() (s_waited)
#include "compute/instrument/entropy_history/entropy_history_device_wrap.cu"
#undef platform_device_waited
#undef platform_device_crossed_out
#undef platform_device_crossed_into
#undef platform_device_given
#undef platform_device_room_taken

static EntropyTestCase s_case;
static EngineHistory s_history;
static EntropyHistoryProjectRequest s_request;
static EngineError s_error;
static unsigned long long s_broken;

static long windows_of(unsigned long long frames, unsigned long long depth, unsigned long long height,
                       unsigned long long width)
{
    const unsigned long long extent[4] = {frames, depth, height, width};
    s_error.type = (EngineErrorType)0;
    return entropy_history_windows(extent, &s_error);
}

// the projection fails with an error of this type, and every cell that it took goes back in order
static void projection_fails(EngineErrorType type, unsigned int cells)
{
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, entropy_history_project(&s_request, &s_broken));
    TEST_ASSERT_EQUAL_INT((int)type, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(cells, s_taken_count);
    TEST_ASSERT_EQUAL_UINT(cells, s_given_count);
    TEST_ASSERT_TRUE(s_given_in_order);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_history.windows);
}

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_case, .bytes = EMBED_SIZEOF(s_case), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_history, .bytes = EMBED_SIZEOF(s_history), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_request, .bytes = EMBED_SIZEOF(s_request), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    entropy_test_drawn_volume(&s_case);
    s_history.history = s_case.history[0];
    s_history.cloud = s_case.cloud[0];
    s_request.volume = s_case.volume;
    s_request.extent[0] = ENTROPY_TEST_FRAMES;
    s_request.extent[1] = ENTROPY_TEST_DEPTH;
    s_request.extent[2] = ENTROPY_TEST_HEIGHT;
    s_request.extent[3] = ENTROPY_TEST_WIDTH;
    s_request.history = &s_history;
    s_request.place = (unsigned int)platform_place_g_program_owner;
    s_request.error = &s_error;
    s_taken_count = 0u;
    s_given_count = 0u;
    s_given_in_order = 1;
    s_room = ENTROPY_UNIT_CELLS;
    s_waited = 1;
    s_crosses_out = 1;
    s_breaks = 0ULL;
    s_broken = 77ULL;
}

void tearDown(void)
{
}

void test_a_window_has_eleven_transitions_and_the_last_has_the_rest(void)
{
    TEST_ASSERT_EQUAL_INT64(1, windows_of(2ULL, 1ULL, 1ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(1, windows_of(12ULL, 1ULL, 1ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(2, windows_of(13ULL, 1ULL, 1ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(16, windows_of(177ULL, 1ULL, 1ULL, 1ULL));
}

void test_an_extent_past_the_windows_or_with_no_transition_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, windows_of(178ULL, 1ULL, 1ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, windows_of(1ULL, 1ULL, 1ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, windows_of(2ULL, 1ULL, 0ULL, 1ULL));
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, entropy_history_windows(EMBED_NULL, &s_error));
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, entropy_history_windows(s_request.extent, EMBED_NULL));
}

void test_the_voxels_end_where_the_cloud_could_pass_a_word(void)
{
    TEST_ASSERT_EQUAL_INT64(1, windows_of(2ULL, 1ULL, 1ULL, ENTROPY_UNIT_VOXELS_MAX));
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, windows_of(2ULL, 1ULL, 1ULL, ENTROPY_UNIT_VOXELS_MAX + 1ULL));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
}

void test_a_volume_whose_count_of_voxels_passes_a_word_is_refused(void)
{
    // the product is 2^65 + 1, which a word holds as 1
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, windows_of(2ULL, 1ULL, 0xAAAAAAAAAAAAAAABULL, 3ULL));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
}

void test_the_bytes_are_those_of_the_four_cells(void)
{
    // 13 frames of 6 voxels: 78 lanes, two windows of 6 words, the count of the breaks and a cloud of 2 by 2
    const unsigned long long extent[4] = {13ULL, 1ULL, 2ULL, 3ULL};
    TEST_ASSERT_EQUAL_UINT64(platform_cell_bytes(156ULL) + platform_cell_bytes(96ULL) + platform_cell_bytes(8ULL) +
                                 platform_cell_bytes(32ULL),
                             entropy_history_project_bytes(extent));
    const unsigned long long one_frame[4] = {1ULL, 1ULL, 2ULL, 3ULL};
    TEST_ASSERT_EQUAL_UINT64(0ULL, entropy_history_project_bytes(one_frame));
}

void test_the_history_and_the_cloud_are_the_count_of_the_host(void)
{
    entropy_test_counted(&s_case);
    TEST_ASSERT_EQUAL_INT64(0, entropy_history_project(&s_request, &s_broken));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_broken);
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_case.history[0], .other = s_case.history[1],
                                        .bytes = EMBED_SIZEOF(s_case.history[0])));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_case.cloud[0], .other = s_case.cloud[1],
                                        .bytes = EMBED_SIZEOF(s_case.cloud[0])));
    TEST_ASSERT_EQUAL_UINT64(ENTROPY_TEST_WINDOWS, s_history.windows);
    TEST_ASSERT_EQUAL_UINT64(ENTROPY_TEST_WIDTH, s_history.extent[3]);
}

void test_the_four_cells_go_back_last_first(void)
{
    TEST_ASSERT_EQUAL_INT64(0, entropy_history_project(&s_request, &s_broken));
    TEST_ASSERT_EQUAL_UINT(ENTROPY_UNIT_CELLS, s_given_count);
    TEST_ASSERT_TRUE(s_given_in_order);
}

void test_a_device_with_no_room_fails_the_projection(void)
{
    s_room = 2u;
    projection_fails(ENGINE_ERROR_RESOURCE, 2u);
    // no voxel broke its parity: the device refused
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_broken);
}

void test_a_crossing_that_the_device_refuses_fails_the_projection(void)
{
    s_crosses_out = 0;
    projection_fails(ENGINE_ERROR_RESOURCE, ENTROPY_UNIT_CELLS);
    // no voxel broke its parity: the device refused
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_broken);
}

void test_a_wait_that_the_device_refuses_fails_the_projection(void)
{
    s_waited = 0;
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, entropy_history_project(&s_request, &s_broken));
    TEST_ASSERT_EQUAL_UINT(ENTROPY_UNIT_CELLS, s_given_count);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_history.windows);
    // no voxel broke its parity: the device refused
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_broken);
}

void test_a_voxel_that_breaks_its_parity_fails_the_projection(void)
{
    s_breaks = 1ULL;
    projection_fails(ENGINE_ERROR_LOGIC, ENTROPY_UNIT_CELLS);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_broken);
}

void test_a_request_that_lacks_a_part_takes_no_cell(void)
{
    s_request.volume = EMBED_NULL;
    projection_fails(ENGINE_ERROR_REQUEST, 0u);
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, entropy_history_project(EMBED_NULL, &s_broken));
    s_request.volume = s_case.volume;
    TEST_ASSERT_EQUAL_INT64(ENTROPY_HISTORY_ERROR, entropy_history_project(&s_request, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, s_taken_count);
}
