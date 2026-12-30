// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cycle_prelude.cu: the prelude of cycle_prelude.cu, the text that each C lane opens with. It names the word types,
// the hot counters, the launch and the lane that a program defines.
#include "engine/analysis/cycle/cycle_prelude_wrap.cu"
#include "cellularum_laboro/cellularum_laboro.h"
#include "unity.h"

// the bound of a text that ends at its terminator
#define PRELUDE_TEST_TO_TERMINATOR (~(embed_word)0)

// 1 where the prelude holds `part`, else 0
static int prelude_holds(const char *part)
{
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = cycle_prelude(), .cap = PRELUDE_TEST_TO_TERMINATOR,
                      .other = part, .other_cap = PRELUDE_TEST_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL;
}

void setUp(void)
{
}

void tearDown(void)
{
}

void test_every_call_gives_the_same_text(void)
{
    TEST_ASSERT_NOT_NULL(cycle_prelude());
    TEST_ASSERT_EQUAL_PTR(cycle_prelude(), cycle_prelude());
}

void test_the_prelude_names_the_word_types(void)
{
    TEST_ASSERT_TRUE(prelude_holds("typedef unsigned int u32;"));
    TEST_ASSERT_TRUE(prelude_holds("typedef unsigned long long u64;"));
    TEST_ASSERT_TRUE(prelude_holds("typedef signed char s8;"));
}

void test_the_prelude_names_the_hot_counters_and_the_launch(void)
{
    TEST_ASSERT_TRUE(prelude_holds("struct CycleHot"));
    TEST_ASSERT_TRUE(prelude_holds("struct CycleCompiledLaunch"));
    TEST_ASSERT_TRUE(prelude_holds("u64 places;"));
}

void test_the_prelude_declares_the_lane_with_c_linkage_on_the_device(void)
{
    TEST_ASSERT_TRUE(prelude_holds("extern \"C\" __device__ void cycle_lane(const CycleCompiledLaunch *launch, u64 lane);"));
}

void test_the_prelude_holds_no_resident_kernel(void)
{
    TEST_ASSERT_FALSE(prelude_holds("__global__"));
}
