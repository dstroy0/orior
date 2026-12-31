// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_climb_machine_score.cu: the launch of the climb as one job, on the host. The macros below stand in for the
// grid of the device, and the suite keeps the arguments that the kernel would take.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/nbody/climb_machine/climb_machine_internal.h"
#include "unity.h"

#define SCORE_TEST_BLOCKS 7u

static MachineClimbJob s_launched;
static unsigned int s_launches;
static unsigned int s_blocks;
static unsigned int s_threads;
static int s_grid;
static int s_waited;

static void score_test_launch(unsigned int blocks, const MachineClimbJob &job)
{
    s_launched = job;
    s_blocks = blocks;
    s_launches += 1u;
}

// the run of a job as the platform makes it: no launch where the grid refuses
template <typename Launch> static int score_test_ran(unsigned int threads, Launch launch)
{
    s_threads = threads;
    if (s_grid != 0)
    {
        launch(SCORE_TEST_BLOCKS);
    }
    return ((s_grid != 0) && (s_waited != 0)) ? 1 : 0;
}

#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, threads_, shared_, job_) score_test_launch((blocks_), (job_))
#define platform_device_job_ran(threads_, ...) score_test_ran((threads_), __VA_ARGS__)
#include "engine/nbody/climb_machine/climb_machine_score_wrap.cu"
#undef platform_device_job_ran

static MachineClimbJob s_job;

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_job, .bytes = EMBED_SIZEOF(s_job), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_launched, .bytes = EMBED_SIZEOF(s_launched), .val = 0);
    s_job.entries = 3u;
    s_job.climbers = 2u;
    s_job.geometry.width = 5u;
    s_job.moved = &s_blocks;
    s_launches = 0u;
    s_grid = 1;
    s_waited = 1;
}

void tearDown(void)
{
}

void test_the_climb_is_one_launch_of_the_job(void)
{
    TEST_ASSERT_EQUAL_INT(1, machine_climbed(&s_job));
    TEST_ASSERT_EQUAL_UINT(1u, s_launches);
    TEST_ASSERT_EQUAL_UINT(SCORE_TEST_BLOCKS, s_blocks);
    TEST_ASSERT_EQUAL_UINT(CLIMB_MACHINE_BLOCK, s_threads);
    TEST_ASSERT_EQUAL_MEMORY(&s_job, &s_launched, EMBED_SIZEOF(s_job));
}

void test_a_grid_that_refuses_has_no_launch(void)
{
    s_grid = 0;
    TEST_ASSERT_EQUAL_INT(0, machine_climbed(&s_job));
    TEST_ASSERT_EQUAL_UINT(0u, s_launches);
}

void test_a_kernel_that_errors_is_an_error(void)
{
    s_waited = 0;
    TEST_ASSERT_EQUAL_INT(0, machine_climbed(&s_job));
}
