// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_containers.c: an action on a container that is not start, stop or restart is refused before docker runs
#include "ui/cli/src/deploy/containers.h"
#include "ui/cli/src/deploy/containers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_an_unknown_action_is_refused(void)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ull};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers.act, CliContainersCfg, .name = "loose", .act = "remove", .err_msg = &err_msg));
}
