// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_max_tree_device_overlap.cu: the checks of an overlap request, and the place of each step in the arrays of the
// caller. The macros below stand in for the device. A cell is a part of one store of the suite, and no kernel runs.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/engine_config.h"
#include "src/cu/engine/nbody/max_tree/max_tree.h"
#include "src/cu/engine/nbody/max_tree/max_tree_device_internal.h"
#include "unity.h"

#define OVERLAP_TEST_VOXELS 8u
#define OVERLAP_TEST_STORE_WORDS 256u
#define OVERLAP_TEST_STEPS 3u
#define OVERLAP_TEST_TOP 5u

static unsigned long long s_store[OVERLAP_TEST_STORE_WORDS];
static unsigned long long s_store_words;
static unsigned int s_cells;
static unsigned int s_given;
static int s_waited;

static int overlap_test_room(const void *from, unsigned long long bytes, void **cell)
{
    s_cells += 1u;
    *cell = &s_store[s_store_words];
    s_store_words += (bytes + 7ULL) / 8ULL;
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(OVERLAP_TEST_STORE_WORDS, s_store_words);
    if ((from != EMBED_NULL) && (bytes != 0ULL))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = *cell, .src = from, .bytes = (embed_word)bytes);
    }
    return 1;
}

static int overlap_test_copied(void *into, const void *from, unsigned long long bytes)
{
    if (bytes != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)bytes);
    }
    return 1;
}

// the tallies of a step cross out as 1 to 10, and every other cell as it is
static int overlap_test_crossed_out(void *into, const void *from, unsigned long long bytes)
{
    if (bytes != (MAX_TREE_OVERLAP_TALLIES * EMBED_SIZEOF(unsigned int)))
    {
        return overlap_test_copied(into, from, bytes);
    }
    for (unsigned int tally = 0u; tally < MAX_TREE_OVERLAP_TALLIES; tally += 1u)
    {
        ((unsigned int *)into)[tally] = tally + 1u;
    }
    return 1;
}

static int overlap_test_cleared(void *cell, unsigned long long bytes)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .bytes = (embed_word)bytes, .val = 0);
    return 1;
}

#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_LAUNCH(...) ((void)0)
#define platform_device_waited() (s_waited)
#define platform_device_keys_sorted_u64(keys_, scratch_, count_) (1)
#define max_tree_cc(ranges_, depth_, height_, width_, parent_, moved_, error_) (1)
#define tessera_job_cells_in(cells_, from_, bytes_, cell_) overlap_test_room((from_), (bytes_), (cell_))
#define tessera_job_cells_room(cells_, bytes_, cell_) overlap_test_room(EMBED_NULL, (bytes_), (cell_))
#define tessera_job_cells_given(cells_) (s_given += 1u)
#define tessera_job_crossed_into(cell_, from_, bytes_) overlap_test_copied((cell_), (from_), (bytes_))
#define tessera_job_crossed_out(into_, cell_, bytes_) overlap_test_crossed_out((into_), (cell_), (bytes_))
#define tessera_job_cleared(cell_, bytes_) overlap_test_cleared((cell_), (bytes_))
#include "engine/nbody/max_tree/max_tree_device_overlap_wrap.cu"
#undef tessera_job_cleared
#undef tessera_job_crossed_out
#undef tessera_job_crossed_into
#undef tessera_job_cells_given
#undef tessera_job_cells_room
#undef tessera_job_cells_in
#undef max_tree_cc
#undef platform_device_keys_sorted_u64
#undef platform_device_waited

static unsigned int s_values[(OVERLAP_TEST_TOP + 1u) * ENGINE_RESIDUAL_LIMBS];
static const unsigned int s_earlier_levels[1] = {2u};
static const unsigned int s_later_levels[1] = {4u};
static const unsigned int s_first_voxels[2] = {0u, 7u};
static const unsigned int s_second_voxels[1] = {3u};
static const unsigned int s_links[4] = {0u, 0u, 1u, 0u};
static MaxTreeOverlapProbe s_probes[7];
static unsigned char s_present[5];
static MaxTreeOverlapStep s_steps[OVERLAP_TEST_STEPS];
static unsigned int s_step_count;
static EngineError s_error;
static MaxTreeOverlapRequest s_request;

void setUp(void)
{
    MaxTreeResident *const resident = &g_max_tree_resident;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_store, .bytes = EMBED_SIZEOF(s_store), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_request, .bytes = EMBED_SIZEOF(s_request), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_probes, .bytes = EMBED_SIZEOF(s_probes), .val = 0x55);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_present, .bytes = EMBED_SIZEOF(s_present), .val = 0x55);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_steps, .bytes = EMBED_SIZEOF(s_steps), .val = 0x55);
    resident->retaining_frames = 1;
    resident->voxels = OVERLAP_TEST_VOXELS;
    resident->last_depth = 2u;
    resident->last_height = 2u;
    resident->last_width = 2u;
    // the earlier frame is at place 0, and the later one at place 1
    resident->frame_current = 1u;
    resident->frame_ready[0] = 1u;
    resident->frame_ready[1] = 1u;
    resident->frame_top[0] = OVERLAP_TEST_TOP - 1u;
    resident->frame_top[1] = OVERLAP_TEST_TOP;
    resident->frame_values[0] = s_values;
    resident->frame_values[1] = s_values;
    s_request.earlier_levels = s_earlier_levels;
    s_request.earlier_level_count = 1u;
    s_request.later_levels = s_later_levels;
    s_request.later_level_count = 1u;
    s_request.probe_voxels[0] = s_first_voxels;
    s_request.probe_voxels[1] = s_second_voxels;
    s_request.probe_counts[0] = 2u;
    s_request.probe_counts[1] = 1u;
    s_request.probe_links = s_links;
    s_request.link_count = 2u;
    s_request.probes = s_probes;
    s_request.links_present = s_present;
    s_request.steps = s_steps;
    s_request.step_capacity = OVERLAP_TEST_STEPS;
    s_request.step_count = &s_step_count;
    s_request.error = &s_error;
    s_step_count = 77u;
    s_store_words = 0ULL;
    s_cells = 0u;
    s_given = 0u;
    s_waited = 1;
}

void tearDown(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &g_max_tree_resident, .bytes = EMBED_SIZEOF(g_max_tree_resident),
               .val = 0);
}

// the call refuses the request before it takes a cell. A new test state follows
static void refused(void)
{
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_overlap(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_cells);
    TEST_ASSERT_EQUAL_UINT(77u, s_step_count);
    setUp();
}

void test_a_step_names_its_level_and_has_the_tallies_of_the_device(void)
{
    TEST_ASSERT_EQUAL_INT64(0, max_tree_overlap(&s_request));
    TEST_ASSERT_EQUAL_UINT(2u, s_step_count);
    TEST_ASSERT_EQUAL_UINT(0u, s_steps[0].origin);
    TEST_ASSERT_EQUAL_UINT(2u, s_steps[0].level);
    TEST_ASSERT_EQUAL_UINT(1u, s_steps[1].origin);
    TEST_ASSERT_EQUAL_UINT(4u, s_steps[1].level);
    // no kernel moves a threshold, thus each is one past the top of its frame
    TEST_ASSERT_EQUAL_UINT(OVERLAP_TEST_TOP, s_steps[0].earlier_code);
    TEST_ASSERT_EQUAL_UINT(OVERLAP_TEST_TOP + 1u, s_steps[0].later_code);
    const unsigned int tallies[MAX_TREE_OVERLAP_TALLIES] = {s_steps[0].earlier_components, s_steps[0].later_components,
                                                            s_steps[0].earlier_one,        s_steps[0].later_one,
                                                            s_steps[0].earlier_unpaired,   s_steps[0].earlier_mutual,
                                                            s_steps[0].earlier_forked,     s_steps[0].later_unpaired,
                                                            s_steps[0].later_mutual,       s_steps[0].later_forked};
    for (unsigned int tally = 0u; tally < MAX_TREE_OVERLAP_TALLIES; tally += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(tally + 1u, tallies[tally]);
    }
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
}

void test_each_step_has_its_own_probes_and_links(void)
{
    TEST_ASSERT_EQUAL_INT64(0, max_tree_overlap(&s_request));
    // three probes and two links in each of the two steps, and nothing past them
    for (unsigned int probe = 0u; probe < 6u; probe += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(0u, s_probes[probe].root);
    }
    TEST_ASSERT_EQUAL_UINT(0x55555555u, s_probes[6].root);
    TEST_ASSERT_EQUAL_UINT(0u, s_present[3]);
    TEST_ASSERT_EQUAL_UINT(0x55u, s_present[4]);
    TEST_ASSERT_EQUAL_UINT(0x55555555u, s_steps[2].level);
}

void test_more_steps_than_the_caller_has_room_for_are_refused(void)
{
    s_request.step_capacity = 1u;
    refused();
}

void test_a_count_of_levels_that_passes_a_word_is_refused(void)
{
    // the sum is 2^32 + 1, which 32 bits hold as 1
    s_request.earlier_level_count = 0xFFFFFFFFu;
    s_request.later_level_count = 2u;
    s_waited = 0;
    refused();
}

void test_a_count_of_probes_that_passes_a_word_needs_its_room(void)
{
    // the first voxel is past the frame, which ends the call where the check of the room does not
    static const unsigned int past[1] = {OVERLAP_TEST_VOXELS};
    s_request.probe_voxels[0] = past;
    s_request.probe_counts[0] = 0x80000000u;
    s_request.probe_counts[1] = 0x80000000u;
    s_request.probes = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_overlap(&s_request));
    TEST_ASSERT_EQUAL_UINT64((unsigned long long)(embed_word)&s_request.probes, (unsigned long long)s_error.evacaddr);
}

void test_a_level_outside_its_frame_is_refused_and_the_cells_go_back(void)
{
    static const unsigned int levels[2] = {0u, OVERLAP_TEST_TOP};
    for (unsigned int level = 0u; level < 2u; level += 1u)
    {
        s_request.earlier_levels = &levels[level];
        TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_overlap(&s_request));
        TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
        TEST_ASSERT_EQUAL_UINT(1u, s_given);
        TEST_ASSERT_EQUAL_UINT(77u, s_step_count);
        setUp();
    }
}

void test_a_probe_or_a_link_past_its_end_is_refused(void)
{
    static const unsigned int voxels[1] = {OVERLAP_TEST_VOXELS};
    static const unsigned int links[4] = {0u, 0u, 1u, 1u};
    s_request.probe_voxels[1] = voxels;
    refused();
    s_request.probe_links = links;
    refused();
}

void test_a_state_without_two_frames_is_refused(void)
{
    g_max_tree_resident.frame_ready[0] = 0u;
    refused();
    g_max_tree_resident.retaining_frames = 0;
    refused();
    g_max_tree_resident.last_depth = 0u;
    refused();
}

void test_a_request_that_lacks_a_part_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_overlap(EMBED_NULL));
    s_request.steps = EMBED_NULL;
    refused();
    s_request.step_count = EMBED_NULL;
    refused();
    s_request.earlier_levels = EMBED_NULL;
    refused();
    s_request.later_levels = EMBED_NULL;
    refused();
    s_request.probe_voxels[0] = EMBED_NULL;
    refused();
    s_request.probe_voxels[1] = EMBED_NULL;
    refused();
    s_request.links_present = EMBED_NULL;
    refused();
    s_request.error = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_overlap(&s_request));
}

void test_a_kernel_that_errors_is_an_error_and_the_cells_go_back(void)
{
    s_waited = 0;
    TEST_ASSERT_EQUAL_INT64(MAX_TREE_ERROR, max_tree_overlap(&s_request));
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
    TEST_ASSERT_EQUAL_UINT(77u, s_step_count);
}
