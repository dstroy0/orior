// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_transfer.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/posix/linux/linux_transfer.c
//
// Its cases come from the first suite test_transfer.
//
// test_transfer.c: shared regions: a region passed over contains what was written, a region declared larger than it is
// is refused, a region shared on Windows reads and cannot be written, and a region on Linux is sealed against every
// change
#include "embed_types.h"
#include "includes/transfer/transfer.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include "includes/platform/posix/posix_kernel.h"
#endif

#define REGION_BYTES (CLI_TRANSFER_SMALL * 3u + 7u)

static unsigned char s_bytes[REGION_BYTES];

static char s_error[512];

static VerbaLinea s_err_msg;

static CliRegion s_region;

static CliRegion s_opened;

// `length` bytes of the pattern into s_bytes
static void pattern_written(unsigned long long length)
{
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        // the pattern's byte is below 251
        s_bytes[at] = (unsigned char)((at * 31ULL) % 251ULL);
    }
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_region, .val = 0, .bytes = sizeof(s_region)});
    memor.set(&(MemoriaCfg){.dst = &s_opened, .val = 0, .bytes = sizeof(s_opened)});
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
    pattern_written(REGION_BYTES);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_transfer_region_bytes.region_with, CliTransferRegionBytesCfg, .region = &s_region,
                                .bytes = s_bytes, .size = REGION_BYTES, .err_msg = &s_err_msg));
}

void tearDown(void)
{
    EMBED_CALL(cli_transfer_region_bytes.region_close, CliTransferRegionBytesCfg, .region = &s_region);
    EMBED_CALL(cli_transfer_region_bytes.region_close, CliTransferRegionBytesCfg, .region = &s_opened);
}

void test_linux_a_sealed_region_cannot_shrink(void)
{
#if defined(__linux__)
    // the region's descriptor is stored in its section, an int's worth
    TEST_ASSERT_NOT_EQUAL(0, kernel_ftruncate((int)s_region.section, 10));
#else
    TEST_IGNORE_MESSAGE("a Linux memfd seal");
#endif
}

void test_linux_a_sealed_region_cannot_grow(void)
{
#if defined(__linux__)
    // the region's descriptor is stored in its section, an int's worth
    TEST_ASSERT_NOT_EQUAL(0, kernel_ftruncate((int)s_region.section, (kernel_offset)REGION_BYTES + 4096));
#else
    TEST_IGNORE_MESSAGE("a Linux memfd seal");
#endif
}

void test_linux_a_sealed_region_cannot_be_written(void)
{
#if defined(__linux__)
    // the region's descriptor is stored in its section, an int's worth
    TEST_ASSERT_EQUAL_INT(-1, (int)kernel_pwrite((int)s_region.section, s_bytes, 1u, 0));
#else
    TEST_IGNORE_MESSAGE("a Linux memfd seal");
#endif
}
