// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_max_tree_contract.cu: the contraction of a lattice, with no device. The host pass runs its kernel as
// host_kernel.h gives it. The device pass compiles the source alone. test_max_tree_label.cu holds the faces of a larger
// lattice against the tree of the host.
#include "compute/tessera/tessera_job.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "src/cu/engine/engine_config.h"
#include "src/cu/engine/nbody/max_tree/max_tree.h"
#include "unity.h"

#if defined(__CUDACC__)
#include "engine/nbody/max_tree/max_tree_contract_wrap.cu"
#else

#define CONTRACT_TEST_VOXELS 8u

#define HOST_KERNEL_STORE_WORDS 1u
// the order of these four decides what the source calls, and a sort breaks it
// clang-format off
#include "host_kernel/host_kernel.h"
#include "host_kernel/host_kernel_begun.h"
#include "engine/nbody/max_tree/max_tree_contract_wrap.cu"
#include "host_kernel/host_kernel_ended.h"
// clang-format on

static unsigned int s_residual[CONTRACT_TEST_VOXELS * ENGINE_RESIDUAL_LIMBS];
static unsigned char s_faces[CONTRACT_TEST_VOXELS];
static unsigned int s_belongs[CONTRACT_TEST_VOXELS];
static unsigned long long s_strongest[CONTRACT_TEST_VOXELS * MAX_TREE_KEY_WORDS];
static unsigned int s_partner[CONTRACT_TEST_VOXELS];
static unsigned char s_bound[CONTRACT_TEST_VOXELS * 3u];
static unsigned int s_moved[3];
static EngineError s_error;

static int contracted(const unsigned int values[CONTRACT_TEST_VOXELS], unsigned int depth, unsigned int height,
                      unsigned int width)
{
    for (unsigned int voxel = 0u; voxel < CONTRACT_TEST_VOXELS; voxel += 1u)
    {
        s_residual[voxel * ENGINE_RESIDUAL_LIMBS] = values[voxel];
    }
    return max_tree_contract(s_residual, depth, height, width, s_faces, s_belongs, s_strongest, s_partner, s_bound,
                             s_moved, &s_error);
}

void setUp(void)
{
    host_kernel_reset();
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_residual, .bytes = EMBED_SIZEOF(s_residual), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_bound, .bytes = EMBED_SIZEOF(s_bound), .val = 0x55);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    s_moved[2] = 0u;
}

void tearDown(void)
{
}

void test_a_row_binds_each_face_between_two_voxels_above_zero(void)
{
    const unsigned int row[CONTRACT_TEST_VOXELS] = {3u, 1u, 0u, 2u, 2u, 5u, 0u, 4u};
    const unsigned int bound[CONTRACT_TEST_VOXELS] = {1u, 0u, 0u, 1u, 1u, 0u, 0u, 0u};
    TEST_ASSERT_EQUAL_INT(1, contracted(row, 1u, 1u, CONTRACT_TEST_VOXELS));
    for (unsigned int voxel = 0u; voxel < CONTRACT_TEST_VOXELS; voxel += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(0u, s_bound[voxel * 3u]);
        TEST_ASSERT_EQUAL_UINT(0u, s_bound[(voxel * 3u) + 1u]);
        TEST_ASSERT_EQUAL_UINT(bound[voxel], s_bound[(voxel * 3u) + 2u]);
    }
    TEST_ASSERT_EQUAL_UINT(1u, s_host_kernel.launches);
    TEST_ASSERT_GREATER_THAN_UINT(0u, s_moved[2]);
}

void test_a_square_leaves_out_its_weakest_face(void)
{
    // the square 4 3 over 2 1 has two faces of its weakest voxel, and the lower name binds
    const unsigned int square[CONTRACT_TEST_VOXELS] = {4u, 3u, 2u, 1u, 0u, 0u, 0u, 0u};
    TEST_ASSERT_EQUAL_INT(1, contracted(square, 1u, 2u, 2u));
    TEST_ASSERT_EQUAL_UINT(1u, s_bound[2]);
    TEST_ASSERT_EQUAL_UINT(1u, s_bound[1]);
    TEST_ASSERT_EQUAL_UINT(1u, s_bound[(1u * 3u) + 1u]);
    TEST_ASSERT_EQUAL_UINT(0u, s_bound[(2u * 3u) + 2u]);
}

void test_a_negative_voxel_binds_to_nothing(void)
{
    const unsigned int cube[CONTRACT_TEST_VOXELS] = {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    unsigned int chosen = 0u;
    // the voxel 7 is negative, and the other seven are one component
    s_residual[(7u * ENGINE_RESIDUAL_LIMBS) + (ENGINE_RESIDUAL_LIMBS - 1u)] = 0x80000000u;
    TEST_ASSERT_EQUAL_INT(1, contracted(cube, 2u, 2u, 2u));
    for (unsigned int face = 0u; face < (CONTRACT_TEST_VOXELS * 3u); face += 1u)
    {
        chosen += s_bound[face];
    }
    TEST_ASSERT_EQUAL_UINT(6u, chosen);
    TEST_ASSERT_EQUAL_UINT(0u, s_bound[(3u * 3u) + 0u]);
    TEST_ASSERT_EQUAL_UINT(0u, s_bound[(5u * 3u) + 1u]);
    TEST_ASSERT_EQUAL_UINT(0u, s_bound[(6u * 3u) + 2u]);
}

void test_a_lattice_of_one_voxel_joins_nothing(void)
{
    const unsigned int one[CONTRACT_TEST_VOXELS] = {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    TEST_ASSERT_EQUAL_INT(1, contracted(one, 1u, 1u, 1u));
    TEST_ASSERT_EQUAL_UINT(0u, s_belongs[0]);
    TEST_ASSERT_EACH_EQUAL_UINT8(0u, s_bound, 3u);
    TEST_ASSERT_EQUAL_HEX(0x55u, s_bound[3]);
    TEST_ASSERT_EQUAL_UINT(0u, s_moved[2]);
}

void test_a_launch_that_the_device_refuses_is_an_error(void)
{
    const unsigned int one[CONTRACT_TEST_VOXELS] = {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    s_host_kernel.launch_refused = 1u;
    TEST_ASSERT_EQUAL_INT(0, contracted(one, 1u, 1u, 1u));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_RESOURCE, (int)s_error.type);
}

#endif
