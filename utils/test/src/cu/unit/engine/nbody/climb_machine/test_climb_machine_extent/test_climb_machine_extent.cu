// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_climb_machine_extent.cu: the extents of the leaves of a frame and the close of a machine, on the host. The
// macros below stand in for the device: the suite holds the cell of the device. The suite counts each cell that
// the close gives back.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/nbody/climb_machine/climb_machine_internal.h"
#include "unity.h"

#define EXTENT_TEST_RESIDENTS 2u
#define EXTENT_TEST_LEAVES 2u
#define EXTENT_TEST_FIELDS (EXTENT_TEST_LEAVES * CLIMB_MACHINE_EXTENT_FIELDS)
#define EXTENT_TEST_RUN_CAPACITY 10u
#define EXTENT_TEST_NONE 0xFFFFFFFFu

static unsigned int s_device[EXTENT_TEST_FIELDS + 1u];
static unsigned long long s_taken_bytes;
static int s_taken;
static int s_launched;
static unsigned int s_given;
static unsigned int s_released;
static unsigned int s_device_given;
static unsigned int s_blocks;
static const unsigned int *s_launch_start;

static int extent_test_taken(unsigned long long bytes, void **cell)
{
    s_taken_bytes = bytes;
    *cell = (s_taken != 0) ? s_device : EMBED_NULL;
    return s_taken;
}

static int extent_test_crossed(void *into, const void *from, unsigned long long bytes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)bytes);
    return 1;
}

// the kernel of the suite puts one place in the second leaf
static void extent_test_launch(unsigned int blocks, const unsigned int *run_start, unsigned int *extents)
{
    s_blocks = blocks;
    s_launch_start = run_start;
    for (unsigned int field = 0u; field < CLIMB_MACHINE_EXTENT_FIELDS; field += 1u)
    {
        extents[CLIMB_MACHINE_EXTENT_FIELDS + field] = 5u + field;
    }
}

static void extent_test_device_given(void **cell)
{
    s_device_given += (*cell != EMBED_NULL) ? 1u : 0u;
    *cell = EMBED_NULL;
}

static void extent_test_released(void *cell, unsigned int place)
{
    s_released += (cell != EMBED_NULL) ? 1u : 0u;
    platform_cell_released(cell, place);
}

#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, threads_, shared_, start_, length_, leaf_, runs_, geometry_,          \
                               extents_)                                                                               \
    extent_test_launch((blocks_), (start_), (extents_))
#define machine_launched() (s_launched)
#define tessera_job_cell_taken(bytes_, place_, cell_) extent_test_taken((bytes_), (cell_))
#define tessera_job_crossed_into(cell_, from_, bytes_) extent_test_crossed((cell_), (from_), (bytes_))
#define tessera_job_crossed_out(into_, cell_, bytes_) extent_test_crossed((into_), (cell_), (bytes_))
#define tessera_job_given(cell_, place_) (s_given += ((cell_) != EMBED_NULL) ? 1u : 0u)
#define machine_cell_given(cell_) extent_test_device_given(cell_)
#define platform_cell_released(cell_, place_) extent_test_released((cell_), (unsigned int)(place_))
#include "engine/nbody/climb_machine/climb_machine_extent_wrap.cu"
#undef platform_cell_released
#undef machine_cell_given
#undef tessera_job_given
#undef tessera_job_crossed_out
#undef tessera_job_crossed_into
#undef tessera_job_cell_taken
#undef machine_launched

static ClimbMachine s_machine;
static unsigned int s_frame[EXTENT_TEST_RESIDENTS];
static unsigned int s_leaves[EXTENT_TEST_RESIDENTS];
static unsigned int s_runs[EXTENT_TEST_RESIDENTS];
static unsigned int s_words[EXTENT_TEST_RESIDENTS * EXTENT_TEST_RUN_CAPACITY];
static unsigned int s_extents[EXTENT_TEST_FIELDS];
static ClimbMachineExtentsRequest s_request;

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_machine, .bytes = EMBED_SIZEOF(s_machine), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_extents, .bytes = EMBED_SIZEOF(s_extents), .val = 0);
    s_frame[0] = 30u;
    s_frame[1] = 31u;
    s_leaves[0] = 1u;
    s_leaves[1] = EXTENT_TEST_LEAVES;
    s_runs[0] = 1u;
    s_runs[1] = EXTENT_TEST_RUN_CAPACITY;
    s_machine.capacity = EXTENT_TEST_RESIDENTS;
    s_machine.resident_frame = s_frame;
    s_machine.resident_leaves = s_leaves;
    s_machine.resident_runs = s_runs;
    s_machine.run_capacity = EXTENT_TEST_RUN_CAPACITY;
    s_machine.run_start = s_words;
    s_machine.run_length = s_words;
    s_machine.run_leaf = s_words;
    s_request.frame = 31u;
    s_request.extents = s_extents;
    s_extents[0] = 77u;
    s_taken = 1;
    s_launched = 1;
    s_given = 0u;
    s_released = 0u;
    s_device_given = 0u;
    s_blocks = 0u;
    s_launch_start = EMBED_NULL;
}

void tearDown(void)
{
}

void test_a_leaf_of_no_run_keeps_the_empty_extent(void)
{
    static const unsigned int expected[EXTENT_TEST_FIELDS] = {
        EXTENT_TEST_NONE, EXTENT_TEST_NONE, EXTENT_TEST_NONE, 0u, 0u, 0u, 5u, 6u, 7u, 8u, 9u, 10u};
    TEST_ASSERT_EQUAL_INT(1, climb_machine_extents(&s_machine, &s_request));
    TEST_ASSERT_EQUAL_UINT32_ARRAY(expected, s_extents, EXTENT_TEST_FIELDS);
    TEST_ASSERT_EQUAL_UINT64((EXTENT_TEST_FIELDS + 1ULL) * EMBED_SIZEOF(unsigned int), s_taken_bytes);
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
    TEST_ASSERT_EQUAL_UINT(1u, s_released);
}

void test_the_launch_reads_the_runs_of_the_frame(void)
{
    TEST_ASSERT_EQUAL_INT(1, climb_machine_extents(&s_machine, &s_request));
    TEST_ASSERT_EQUAL_PTR(&s_words[EXTENT_TEST_RUN_CAPACITY], s_launch_start);
    TEST_ASSERT_EQUAL_UINT(1u, s_blocks);
    s_runs[1] = CLIMB_MACHINE_BLOCK + 1u;
    TEST_ASSERT_EQUAL_INT(1, climb_machine_extents(&s_machine, &s_request));
    TEST_ASSERT_EQUAL_UINT(2u, s_blocks);
}

void test_a_frame_of_no_run_has_no_launch(void)
{
    s_runs[1] = 0u;
    TEST_ASSERT_EQUAL_INT(1, climb_machine_extents(&s_machine, &s_request));
    TEST_ASSERT_EQUAL_UINT(0u, s_blocks);
    TEST_ASSERT_EQUAL_UINT(EXTENT_TEST_NONE, s_extents[CLIMB_MACHINE_EXTENT_FIELDS]);
}

void test_a_frame_that_the_machine_does_not_hold_is_refused(void)
{
    s_request.frame = 32u;
    TEST_ASSERT_EQUAL_INT(0, climb_machine_extents(&s_machine, &s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_machine.error.type);
    TEST_ASSERT_EQUAL_UINT(77u, s_extents[0]);
}

void test_a_request_that_lacks_a_part_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT(0, climb_machine_extents(EMBED_NULL, &s_request));
    TEST_ASSERT_EQUAL_INT(0, climb_machine_extents(&s_machine, EMBED_NULL));
    s_request.extents = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(0, climb_machine_extents(&s_machine, &s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_machine.error.type);
}

void test_a_device_that_refuses_leaves_the_extents_and_gives_its_cells_back(void)
{
    s_taken = 0;
    TEST_ASSERT_EQUAL_INT(0, climb_machine_extents(&s_machine, &s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_RESOURCE, (int)s_machine.error.type);
    TEST_ASSERT_EQUAL_UINT(1u, s_released);
    s_taken = 1;
    s_launched = 0;
    TEST_ASSERT_EQUAL_INT(0, climb_machine_extents(&s_machine, &s_request));
    TEST_ASSERT_EQUAL_UINT(1u, s_given);
    TEST_ASSERT_EQUAL_UINT(2u, s_released);
    TEST_ASSERT_EQUAL_UINT(77u, s_extents[0]);
}

// one word of the host for the machine
static void *word_taken(void)
{
    void *const cell =
        platform_cell_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    TEST_ASSERT_NOT_NULL(cell);
    return cell;
}

// a table of the machine with a cell for each of its residents
static unsigned int **table_taken(void)
{
    unsigned int **const table = (unsigned int **)platform_cell_taken(
        EXTENT_TEST_RESIDENTS * EMBED_SIZEOF(unsigned int *), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    TEST_ASSERT_NOT_NULL(table);
    for (unsigned int resident = 0u; resident < EXTENT_TEST_RESIDENTS; resident += 1u)
    {
        table[resident] = (unsigned int *)word_taken();
    }
    return table;
}

static ClimbMachine *machine_taken(void)
{
    ClimbMachine *const machine = (ClimbMachine *)platform_cell_cleared(
        1u, EMBED_SIZEOF(ClimbMachine), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    TEST_ASSERT_NOT_NULL(machine);
    machine->capacity = EXTENT_TEST_RESIDENTS;
    return machine;
}

void test_the_close_gives_each_cell_of_the_host_back(void)
{
    ClimbMachine *const machine = machine_taken();
    unsigned int **const words[] = {
        &machine->resident_frame, &machine->resident_leaves,     &machine->resident_runs,  &machine->row_counts,
        &machine->order,          &machine->leaf_counts,         &machine->side_residents, &machine->climber_side,
        &machine->climber_peak,   &machine->climber_entry_start, &machine->active,         &machine->landed,
        &machine->final_score,    &machine->entry_first,         &machine->entry_end,      &machine->entry_climber};
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(words) / EMBED_SIZEOF(words[0]));
    for (unsigned int word = 0u; word < count; word += 1u)
    {
        *words[word] = (unsigned int *)word_taken();
    }
    machine->centers = (int *)word_taken();
    machine->resident_leaf_bundles = table_taken();
    machine->resident_bundle_first = table_taken();
    machine->resident_bundle_end = table_taken();
    machine->resident_contact_start = table_taken();
    machine->resident_contacts = table_taken();
    climb_machine_close(machine);
    // the words, the centers, the five tables with their cells, and the machine
    TEST_ASSERT_EQUAL_UINT(count + 1u + (5u * (1u + EXTENT_TEST_RESIDENTS)) + 1u, s_released);
    TEST_ASSERT_EQUAL_UINT(0u, s_device_given);
}

void test_the_close_gives_each_cell_of_the_device_back(void)
{
    ClimbMachine *const machine = machine_taken();
    unsigned int **const words[] = {&machine->scratch_labels,
                                    &machine->row_first,
                                    &machine->run_start,
                                    &machine->run_length,
                                    &machine->run_leaf,
                                    &machine->run_at_row,
                                    &machine->device_peaks,
                                    &machine->device_row_counts,
                                    &machine->device_row_offsets,
                                    &machine->device_unsorted_start,
                                    &machine->device_unsorted_length,
                                    &machine->device_unsorted_leaf,
                                    &machine->device_order,
                                    &machine->device_side_residents,
                                    &machine->device_final_score,
                                    &machine->device_climber_side,
                                    &machine->device_climber_peak,
                                    &machine->device_climber_entry_start,
                                    &machine->device_active,
                                    &machine->device_landed,
                                    &machine->device_entry_first,
                                    &machine->device_entry_end,
                                    &machine->device_entry_climber,
                                    &machine->device_scores,
                                    &machine->device_moved};
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(words) / EMBED_SIZEOF(words[0]));
    for (unsigned int word = 0u; word < count; word += 1u)
    {
        *words[word] = s_device;
    }
    static unsigned long long positive[1];
    static int places[1];
    machine->positive = positive;
    machine->device_map = places;
    machine->device_centers = places;
    machine->device_spiral = places;
    climb_machine_close(machine);
    TEST_ASSERT_EQUAL_UINT(count + 4u, s_device_given);
    TEST_ASSERT_EQUAL_UINT(1u, s_released);
}

void test_the_close_of_no_machine_does_nothing(void)
{
    climb_machine_close(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(0u, s_released);
    TEST_ASSERT_EQUAL_UINT(0u, s_device_given);
}
