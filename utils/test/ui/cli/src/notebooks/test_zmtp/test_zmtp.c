// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_zmtp.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/zmtp.c
//
// Its cases come from the first suite test_notebook_kernel.
//
// test_notebook_kernel.c: the kernel of an open notebook. With no kernel, the checks read the tools of the bar and the
// text of the kernel box. Each kernel of the machine has a row.
//
// A code cell runs on a kernel that starts for it, and the step gives back its outputs and its run count. Every code
// cell runs in order. The kernel restarts and stops, and no cell continues to run. The checks skip the cases on a live
// kernel where the machine has no Python kernel
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/notebooks/notebook_cells_internal.h"
#include "ui/cli/src/notebooks/notebook_kernel.h"
#include "ui/cli/src/notebooks/zmtp.h"
#include "ui/query/src/query_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"
#include "utils/test/src/ui/cli/unit/support/notebook_model_unity.h"

static char s_why[512];

static VerbaLinea s_err_msg;

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
}

void tearDown(void)
{
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "kernel:a");
}

void test_a_message_is_written_whole_as_the_wire_carries_it(void)
{
    const CliZmtpFrame frames[2] = {{(const unsigned char *)"ab", 2ULL}, {(const unsigned char *)"c", 1ULL}};
    unsigned long long size = 0ULL;
    unsigned char *const message =
        EMBED_CALL(cli_zmtp.message_init, CliZmtpCfg, .frames = frames, .count = 2u, .size = &size);
    TEST_ASSERT_NOT_NULL(message);
    TEST_ASSERT_EQUAL_UINT64(7ULL, size);
    // each frame's head is its flags, MORE on every frame but the last, and its size; its body after it
    TEST_ASSERT_EQUAL_UINT8(0x01u, message[0]);
    TEST_ASSERT_EQUAL_UINT8(0x02u, message[1]);
    TEST_ASSERT_EQUAL_UINT8((unsigned char)'a', message[2]);
    TEST_ASSERT_EQUAL_UINT8((unsigned char)'b', message[3]);
    TEST_ASSERT_EQUAL_UINT8(0x00u, message[4]);
    TEST_ASSERT_EQUAL_UINT8(0x01u, message[5]);
    TEST_ASSERT_EQUAL_UINT8((unsigned char)'c', message[6]);
    g_platform_guard->buf_release(message, mmgr_owner_of_buf(platform_pool_series(), message));
}
